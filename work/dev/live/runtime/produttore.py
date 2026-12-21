#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Process one pending request in a private, trusted queue."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import signal
import subprocess
import tempfile

from catalogo import (HelperUnavailable, MAX_ENTRY, MAX_SOURCE, Preempted, SourceChanged,
                      bounded_read, cleanup_incomplete_staging, digest, file_sha256, generate,
                      publish, quarantine_corrupt_file, recipe, validate)


class SourceUnavailable(Exception):
    """The requested source could not be read with the expected digest."""


class InvalidInput(Exception):
    """A verified structural inconsistency."""


def structural(function, *args):
    try:
        return function(*args)
    except (ValueError, KeyError, TypeError) as error:
        raise InvalidInput(str(error)) from error


def read_object(path):
    value = json.loads(bounded_read(path, MAX_ENTRY))
    if not isinstance(value, dict):
        raise ValueError("oggetto JSON atteso")
    return value


def barrier(phase, selected):
    if phase == selected:
        print(phase, flush=True)
        if input() != "continue":
            raise ValueError("barriera interrotta")


def interactive_wanted(queue):
    """Return True if a live interactive attempt currently holds a .want lock.
    Automatically unlinks orphaned .want files left behind after SIGKILL."""
    wants = queue / ".interactive.wants"
    if not wants.is_dir() or wants.is_symlink():
        return False
    for p in list(wants.iterdir()):
        if p.is_symlink() or not p.is_file():
            continue
        fd = -1
        try:
            fd = os.open(p, os.O_RDWR | os.O_NOFOLLOW | os.O_CLOEXEC)
        except OSError:
            continue
        try:
            try:
                fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                return True
            # Lock acquired -> creator process is dead (orphaned .want); clean it safely.
            p.unlink(missing_ok=True)
        finally:
            os.close(fd)
    return False


def check_preempt(priority, queue):
    if priority == "prewarm" and interactive_wanted(queue):
        raise Preempted("interactive_pending")


def _write_pid(path):
    tmp = path.with_name(path.name + f".{os.getpid()}.tmp")
    tmp.write_text(f"{os.getpid()}\n", encoding="utf-8")
    os.replace(tmp, path)


def _clear_pid(path):
    try:
        if path.is_file() and not path.is_symlink():
            if path.read_text(encoding="utf-8").strip() == str(os.getpid()):
                path.unlink(missing_ok=True)
    except OSError:
        pass


def produce(request_path, catalog, policy_file, build, pause=None, priority="interactive",
            cold_cache=False, batch_worker=None):
    policy = structural(read_object, policy_file)
    source_digest = request_path.stem
    if len(source_digest) != 64 or any(c not in "0123456789abcdef" for c in source_digest):
        raise InvalidInput("chiave richiesta non valida")
    expected = structural(lambda: recipe(source_digest, build, policy["generation"]))
    if expected != {**policy, "source_sha256": source_digest}:
        raise InvalidInput("build o politica incompatibile")
    queue = request_path.parent
    check_preempt(priority, queue)
    catalog.mkdir(mode=0o700, parents=True, exist_ok=True)
    target = catalog / (source_digest + ".json")
    pid_file = queue / ".prewarm.pid"
    previous_sigterm = None
    if priority == "prewarm":
        def _on_sigterm(_signum, _frame):
            raise Preempted("sigterm")
        previous_sigterm = signal.signal(signal.SIGTERM, _on_sigterm)
    try:
        with (queue / ".worker.lock").open("a") as worker:
            try:
                fcntl.flock(worker, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                return "PREEMPTED" if priority == "prewarm" and interactive_wanted(queue) else "BUSY"
            check_preempt(priority, queue)
            if priority == "prewarm":
                _write_pid(pid_file)
            try:
                cleanup_incomplete_staging(catalog)
                request = structural(read_object, request_path)
                if request.get("generation") != expected["generation"]:
                    raise InvalidInput("generazione della richiesta incompatibile")
                if target.is_symlink():
                    raise InvalidInput("record READY inatteso: link")
                if target.is_file():
                    try:
                        rec = read_object(target)
                    except (OSError, ValueError, KeyError, TypeError) as error:
                        quarantine_corrupt_file(target, "corrupt_json")
                    else:
                        if rec.get("recipe") != expected:
                            # Distinct recipe in same directory is a structural mismatch, not corruption.
                            if isinstance(rec.get("recipe"), dict) and rec["recipe"].get("schema") == 1:
                                raise InvalidInput("ricetta o coppia non corrispondente")
                            quarantine_corrupt_file(target, "corrupt_recipe")
                        else:
                            try:
                                validate(rec, expected)
                                return "ALREADY_READY"
                            except (ValueError, KeyError, TypeError):
                                quarantine_corrupt_file(target, "corrupt_payload")
                asset = request.get("asset")
                if (request.get("source_sha256") != source_digest or not isinstance(asset, str)
                        or not Path(asset).is_absolute()):
                    raise InvalidInput("richiesta incoerente")
                path = Path(asset)
                try:
                    actual_digest = file_sha256(path, limit=MAX_SOURCE, cold_cache=cold_cache)
                except OSError as error:
                    raise SourceUnavailable(str(error)) from error
                if actual_digest != source_digest:
                    raise SourceUnavailable("asset sostituito dopo la richiesta")
                check_preempt(priority, queue)
                with tempfile.TemporaryDirectory(prefix=".staging-", dir=catalog) as stage:
                    folder = Path(stage)
                    try:
                        if batch_worker is not None:
                            result = generate(path, None, build, expected, folder,
                                              batch_worker=batch_worker)
                        else:
                            result = generate(path, None, build, expected, folder)
                    except SourceChanged as error:
                        raise SourceUnavailable(str(error)) from error
                    check_preempt(priority, queue)
                    if recipe(source_digest, build, policy["generation"]) != expected:
                        raise InvalidInput("build cambiata durante l'elaborazione")
                    barrier("BEFORE_PUBLISH", pause)
                    check_preempt(priority, queue)
                    publish(folder, target, result, False)
                    barrier("AFTER_PUBLISH", pause)
                return "READY"
            finally:
                if priority == "prewarm":
                    _clear_pid(pid_file)
    finally:
        if previous_sigterm is not None:
            signal.signal(signal.SIGTERM, previous_sigterm)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("request", type=Path)
    parser.add_argument("catalog", type=Path)
    parser.add_argument("policy", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("--pause", choices=("BEFORE_PUBLISH", "AFTER_PUBLISH"))
    parser.add_argument("--priority", choices=("interactive", "prewarm"), default="interactive")
    parser.add_argument("--cold-cache", action="store_true")
    args = parser.parse_args()
    try:
        answer = produce(*(p.resolve() for p in (args.request, args.catalog, args.policy, args.build)),
                         pause=args.pause, priority=args.priority, cold_cache=args.cold_cache)
        if answer == "PREEMPTED":
            print(json.dumps({"status": "PREEMPTED", "reason": "interactive_pending"}))
            return 3
        print(json.dumps({"status": answer}))
        return 0
    except Preempted as error:
        print(json.dumps({"status": "PREEMPTED", "reason": str(error)}))
        return 3
    except HelperUnavailable as error:
        print(json.dumps({"status": "TEMPORARY", "reason": error.reason,
                          "helper": error.tool, "detail": str(error)}))
        return 2
    except (SourceUnavailable, InvalidInput, OSError, ValueError, KeyError, TypeError,
            subprocess.SubprocessError) as error:
        status = ("TEMPORARY" if isinstance(error, SourceUnavailable)
                  else "INVALID" if isinstance(error, InvalidInput) else "UNKNOWN")
        print(json.dumps({"status": status, "detail": str(error)}))
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
