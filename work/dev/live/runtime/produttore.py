#!/usr/bin/env python3
"""Process one pending request in a private, trusted queue."""
import argparse
import fcntl
import json
import subprocess
from pathlib import Path
import tempfile

from catalogo import (HelperUnavailable, MAX_ENTRY, MAX_SOURCE, bounded_read, digest, generate,
                      publish, recipe, validate)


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


def produce(request_path, catalog, policy_file, build, pause=None):
    policy = structural(read_object, policy_file)
    source_digest = request_path.stem
    if len(source_digest) != 64 or any(c not in "0123456789abcdef" for c in source_digest):
        raise InvalidInput("chiave richiesta non valida")
    expected = structural(lambda: recipe(source_digest, build, policy["generation"]))
    if expected != {**policy, "source_sha256": source_digest}:
        raise InvalidInput("build o politica incompatibile")
    queue = request_path.parent
    catalog.mkdir(mode=0o700, parents=True, exist_ok=True)
    target = catalog / (source_digest + ".json")
    with (queue / ".worker.lock").open("a") as worker:
        try:
            fcntl.flock(worker, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return "BUSY"
        request = structural(read_object, request_path)
        if request.get("generation") != expected["generation"]:
            raise InvalidInput("generazione della richiesta incompatibile")
        if target.is_file():
            structural(lambda: validate(read_object(target), expected))
            return "ALREADY_READY"
        asset = request.get("asset")
        if (request.get("source_sha256") != source_digest or not isinstance(asset, str)
                or not Path(asset).is_absolute()):
            raise InvalidInput("richiesta incoerente")
        path = Path(asset)
        try:
            payload = bounded_read(path, MAX_SOURCE)
        except OSError as error:
            raise SourceUnavailable(str(error)) from error
        if digest(payload) != source_digest:
            raise SourceUnavailable("asset sostituito dopo la richiesta")
        with tempfile.TemporaryDirectory(prefix=".staging-", dir=catalog) as stage:
            folder = Path(stage)
            result = generate(path, payload, build, expected, folder)
            if recipe(source_digest, build, policy["generation"]) != expected:
                raise InvalidInput("build cambiata durante l'elaborazione")
            barrier("BEFORE_PUBLISH", pause)
            publish(folder, target, result, False)
            barrier("AFTER_PUBLISH", pause)
        return "READY"


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("request", type=Path)
    parser.add_argument("catalog", type=Path)
    parser.add_argument("policy", type=Path)
    parser.add_argument("build", type=Path)
    parser.add_argument("--pause", choices=("BEFORE_PUBLISH", "AFTER_PUBLISH"))
    args = parser.parse_args()
    try:
        answer = produce(*(p.resolve() for p in (args.request, args.catalog, args.policy, args.build)),
                         pause=args.pause)
        print(json.dumps({"status": answer}))
        return 0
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
