#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Controlled launch and persistent receipt for one catalog request."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import signal
import subprocess
import sys
import tempfile
import time
import uuid

from catalogo import HelperUnavailable, Preempted, quarantine_corrupt_file, sync_dir
from produttore import (InvalidInput, MAX_ENTRY, SourceUnavailable, bounded_read,
                        interactive_wanted, produce, read_object, recipe, validate)

DEFAULT_WORKER = (Path(__file__).resolve().parent / "worker.sh").resolve()


def save(path, result):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
        temporary = Path(file.name)
        try:
            file.write(json.dumps(result, indent=2, ensure_ascii=False).encode())
            file.flush()
            os.fsync(file.fileno())
            os.replace(temporary, path)
            sync_dir(path.parent)
        finally:
            temporary.unlink(missing_ok=True)


def _is_owned_prewarm_process(pid):
    if pid <= 1 or pid == os.getpid():
        return False
    proc = Path(f"/proc/{pid}")
    try:
        if proc.stat().st_uid != os.getuid():
            return False
        cmdline = (proc / "cmdline").read_bytes()
    except OSError:
        return False
    return b"produttore.py" in cmdline or b"prewarm.py" in cmdline


def _preempt_active_prewarm(queue, timeout_s=2.0):
    """Signal any active prewarm worker/orchestrator to yield the single producer lock."""
    pids = []
    for name in (".prewarm.pid", ".prewarm.orchestrator.pid"):
        pid_file = queue / name
        try:
            if pid_file.is_file() and not pid_file.is_symlink():
                pid = int(pid_file.read_text(encoding="utf-8").strip())
                if _is_owned_prewarm_process(pid):
                    pids.append(pid)
        except (OSError, ValueError):
            pass
    if not pids:
        return False
    for pid in pids:
        try:
            os.kill(pid, signal.SIGTERM)
        except ProcessLookupError:
            pass
        except OSError:
            pass
    deadline = time.monotonic() + timeout_s
    worker_pid_file = queue / ".prewarm.pid"
    while time.monotonic() < deadline:
        # Check if worker lock is free now.
        try:
            with (queue / ".worker.lock").open("a") as lock:
                try:
                    fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
                    return True
                except BlockingIOError:
                    pass
        except OSError:
            break
        if not worker_pid_file.exists():
            time.sleep(0.02)
            continue
        time.sleep(0.03)
    # Escalate SIGKILL only for verified prewarm worker PID if still holding the lock.
    for pid in pids:
        if _is_owned_prewarm_process(pid):
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
    time.sleep(0.05)
    return True


def attempt(request, catalog, policy_file, build, worker, retry=False, asset=None,
            generation=None, attempt_id=None, priority="interactive", cold_cache=False,
            batch_worker=None):
    key = request.stem
    if len(key) != 64 or any(c not in "0123456789abcdef" for c in key):
        raise ValueError("chiave richiesta non valida")
    policy = read_object(policy_file)
    expected = recipe(key, build, policy["generation"])
    if expected != {**policy, "source_sha256": key} or (
            generation is not None and generation != policy["generation"]):
        raise ValueError("build o politica incompatibile")
    identity = {"generation": policy["generation"], "source_sha256": key}
    if attempt_id is not None:
        identity.update(attempt_id=attempt_id, asset=asset)
    queue = request.parent
    if priority == "prewarm" and interactive_wanted(queue):
        return {**identity, "status": "PREEMPTED", "reason": "interactive_pending"}
    receipts = queue / "esiti"
    receipts.mkdir(mode=0o700, exist_ok=True)
    want_file = None
    want_fd = -1
    if priority == "interactive":
        wants = queue / ".interactive.wants"
        wants.mkdir(mode=0o700, exist_ok=True)
        want_file = wants / f"{os.getpid()}-{uuid.uuid4().hex[:8]}.want"
        want_fd = os.open(want_file, os.O_RDWR | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW | os.O_CLOEXEC, 0o600)
        fcntl.flock(want_fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        os.write(want_fd, f"{key}\n".encode("utf-8"))
    try:
        if priority == "interactive":
            _preempt_active_prewarm(queue)
        with (receipts / (key + ".lock")).open("a") as lock:
            try:
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                return {**identity, "status": "BUSY", "reason": "attempt_lock"}
            receipt = receipts / (key + ".json")
            target = catalog / (key + ".json")
            if target.is_symlink() or receipt.is_symlink() or request.is_symlink():
                raise ValueError("link inatteso nella coda o nel catalogo")
            previous = {}
            if receipt.exists():
                try:
                    previous = read_object(receipt)
                except (ValueError, KeyError, TypeError):
                    quarantine_corrupt_file(receipt, "corrupt_receipt")
                    previous = {}
            if previous and any(previous.get(k) != identity[k] for k in ("generation", "source_sha256")):
                raise ValueError("ricevuta di altra richiesta")
            count = previous.get("attempts", 0)
            if type(count) is not int or count < 0:
                raise ValueError("contatore ricevuta non valido")
            if target.exists():
                try:
                    rec = read_object(target)
                except (ValueError, KeyError, TypeError):
                    quarantine_corrupt_file(target, "corrupt_json")
                else:
                    if rec.get("recipe") != expected:
                        if isinstance(rec.get("recipe"), dict) and rec["recipe"].get("schema") == 1:
                            raise ValueError("ricetta o coppia non corrispondente")
                        quarantine_corrupt_file(target, "corrupt_recipe")
                    else:
                        try:
                            validate(rec, expected)
                            return {**identity, "status": "READY", "attempts": count, "reason": "catalog_already_ready"}
                        except (ValueError, KeyError, TypeError):
                            quarantine_corrupt_file(target, "corrupt_payload")
            if priority == "prewarm" and interactive_wanted(queue):
                return {**identity, "status": "PREEMPTED", "reason": "interactive_pending"}
            if asset is None and previous.get("status") == "FAILED" and not retry:
                return {**previous, "action": "RETRY_EXPLICITO_RICHIESTO"}
            if asset is not None:
                current = read_object(request) if request.exists() else None
                if (not Path(asset).is_absolute() or current is not None and (
                        current.get("source_sha256") != key or current.get("generation") != generation
                        or not isinstance(current.get("asset"), str) or not Path(current["asset"]).is_absolute())):
                    raise ValueError("richiesta incompatibile o non valida")
                if current is None or current["asset"] != asset:
                    save(request, {"source_sha256": key, "generation": generation, "asset": asset})
            result = {**identity, "attempts": count + 1}
            use_in_process = False
            try:
                use_in_process = (not worker.is_symlink()) and (worker.resolve() == DEFAULT_WORKER)
            except OSError:
                use_in_process = False
            if use_in_process:
                try:
                    answer = produce(request.resolve(), catalog, policy_file, build,
                                     pause=None, priority=priority, cold_cache=cold_cache,
                                     batch_worker=batch_worker)
                except Preempted as error:
                    if not target.exists():
                        return {**identity, "status": "PREEMPTED", "reason": str(error)}
                    validate(read_object(target), expected)
                    result.update(status="READY", reason="catalog_published",
                                  persistence="confirmed", exit_code=0)
                except HelperUnavailable as error:
                    result.update(status="TEMPORARY", reason=error.reason, helper=error.tool,
                                  exit_code=2, detail=str(error)[-4096:])
                except (SourceUnavailable, InvalidInput, OSError, ValueError, KeyError, TypeError,
                        subprocess.SubprocessError) as error:
                    status = ("TEMPORARY" if isinstance(error, SourceUnavailable)
                              else "INVALID" if isinstance(error, InvalidInput) else "UNKNOWN")
                    result.update(status=status, reason="worker_outcome", exit_code=2,
                                  detail=str(error)[-4096:])
                else:
                    if answer == "PREEMPTED" and not target.exists():
                        return {**identity, "status": "PREEMPTED", "reason": "interactive_pending"}
                    if answer == "BUSY" and not target.exists():
                        return {**identity, "status": "BUSY", "reason": "worker_lock"}
                    if target.is_symlink():
                        raise ValueError("record READY inatteso: link")
                    if target.exists():
                        validate(read_object(target), expected)
                        result.update(status="READY", reason="catalog_published",
                                      persistence="confirmed", exit_code=0)
                    else:
                        result.update(status="UNKNOWN", reason="worker_outcome", exit_code=2,
                                      detail=f"unexpected producer answer: {answer}")
            else:
                cmd = [worker, request, catalog, policy_file, build]
                if priority != "interactive":
                    cmd.extend(["--priority", priority])
                if cold_cache:
                    cmd.append("--cold-cache")
                preempted_sig = {"hit": False}
                worker_proc = {"proc": None}
                prev_term = None
                if priority == "prewarm":
                    def _on_term(_signum, _frame):
                        preempted_sig["hit"] = True
                        child = worker_proc["proc"]
                        if child is not None and child.poll() is None:
                            try:
                                child.terminate()
                            except OSError:
                                pass
                    prev_term = signal.signal(signal.SIGTERM, _on_term)
                try:
                    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
                    worker_proc["proc"] = proc
                    try:
                        stdout, stderr = proc.communicate(timeout=130)
                    except subprocess.TimeoutExpired as error:
                        proc.kill()
                        proc.communicate()
                        raise error
                    finally:
                        worker_proc["proc"] = None
                    process = subprocess.CompletedProcess(cmd, proc.returncode, stdout, stderr)
                except (OSError, subprocess.TimeoutExpired) as error:
                    result.update(status="TEMPORARY", reason="worker_launch_or_timeout", detail=str(error))
                else:
                    if preempted_sig["hit"] and not target.exists():
                        return {**identity, "status": "PREEMPTED", "reason": "sigterm"}
                    if target.is_symlink():
                        raise ValueError("record READY inatteso: link")
                    if target.exists():
                        validate(read_object(target), expected)
                        result.update(status="READY", reason="catalog_published",
                                      persistence="confirmed", exit_code=process.returncode)
                    else:
                        try:
                            output = json.loads(process.stdout)
                            status = output.get("status") if isinstance(output, dict) else None
                        except (ValueError, UnicodeError):
                            output = None
                            status = None
                        if status == "PREEMPTED" and process.returncode == 3:
                            return {**identity, "status": "PREEMPTED",
                                    "reason": (output or {}).get("reason", "preempted")}
                        if status == "BUSY" and process.returncode == 0:
                            return {**identity, "status": "BUSY", "reason": "worker_lock"}
                        if status not in ("TEMPORARY", "INVALID", "UNKNOWN") or process.returncode != 2:
                            status = "UNKNOWN"
                        result.update(status=status, reason="worker_outcome", exit_code=process.returncode,
                                      detail=(process.stdout + process.stderr)[-4096:].decode(errors="replace"))
                        if (status == "TEMPORARY" and output.get("reason") in
                                ("helper_failed_to_start", "helper_timeout")
                                and output.get("helper") in ("prism-seed-5.x", "prism-monet-translator")):
                            result.update(reason=output["reason"], helper=output["helper"])
                finally:
                    if prev_term is not None:
                        signal.signal(signal.SIGTERM, prev_term)
            series = previous.get("series", 0)
            same = (previous.get("asset") == asset and previous.get("status") == result["status"]
                    and type(series) is int and 0 <= series < 1000000)
            result["series"] = series + 1 if same else 1
            if asset is None and result["status"] in ("TEMPORARY", "UNKNOWN"):
                result["status"] = "FAILED"
            save(receipt, result)
            return result
    finally:
        if want_file is not None:
            want_file.unlink(missing_ok=True)
        if want_fd >= 0:
            os.close(want_fd)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("request", "catalog", "policy", "build"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--worker", type=Path, default=Path(__file__).with_name("worker.sh"))
    parser.add_argument("--retry", action="store_true")
    parser.add_argument("--asset")
    parser.add_argument("--generation")
    parser.add_argument("--attempt-id")
    parser.add_argument("--priority", choices=("interactive", "prewarm"), default="interactive")
    parser.add_argument("--cold-cache", action="store_true")
    args = parser.parse_args()
    managed = (args.asset, args.generation, args.attempt_id)
    if any(v is not None for v in managed) and (not all(managed) or args.retry):
        parser.error("identità incompleta del tentativo gestito")
    try:
        # Keep the request and worker paths lexical to check links and preserve
        # the selected invocation path. Directory roots remain canonical.
        result = attempt(args.request.absolute(), args.catalog.resolve(), args.policy.resolve(),
                         args.build.resolve(), args.worker.absolute(), retry=args.retry,
                         asset=args.asset, generation=args.generation, attempt_id=args.attempt_id,
                         priority=args.priority, cold_cache=args.cold_cache)
    except (OSError, ValueError, KeyError, TypeError) as error:
        result = {"status": "TEMPORARY" if isinstance(error, OSError) else "INVALID",
                  "reason": "launcher_precondition", "detail": str(error)}
        if args.attempt_id:
            result.update(attempt_id=args.attempt_id, source_sha256=args.request.stem,
                          generation=args.generation, asset=args.asset)
    print(json.dumps(result), flush=True)
    if result["status"] == "PREEMPTED":
        return 3
    return 0 if result["status"] in ("READY", "BUSY") else 2


if __name__ == "__main__":
    raise SystemExit(main())
