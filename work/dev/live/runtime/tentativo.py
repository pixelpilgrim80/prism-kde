#!/usr/bin/env python3
"""Controlled launch and persistent receipt for one catalog request."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

from produttore import MAX_ENTRY, bounded_read, recipe, validate, read_object


def save(path, result):
    with tempfile.NamedTemporaryFile(dir=path.parent, delete=False) as file:
        temporary = Path(file.name)
        try:
            file.write(json.dumps(result, indent=2, ensure_ascii=False).encode())
            file.flush()
            os.fsync(file.fileno())
            os.replace(temporary, path)
        finally:
            temporary.unlink(missing_ok=True)


def attempt(request, catalog, policy_file, build, worker, retry=False, asset=None,
            generation=None, attempt_id=None):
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
    receipts = request.parent / "esiti"
    receipts.mkdir(mode=0o700, exist_ok=True)
    with (receipts / (key + ".lock")).open("a") as lock:
        try:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return {**identity, "status": "BUSY", "reason": "attempt_lock"}
        receipt = receipts / (key + ".json")
        target = catalog / (key + ".json")
        if target.is_symlink() or receipt.is_symlink() or request.is_symlink():
            raise ValueError("link inatteso nella coda o nel catalogo")
        previous = read_object(receipt) if receipt.exists() else {}
        if previous and any(previous.get(k) != identity[k] for k in ("generation", "source_sha256")):
            raise ValueError("ricevuta di altra richiesta")
        count = previous.get("attempts", 0)
        if type(count) is not int or count < 0:
            raise ValueError("contatore ricevuta non valido")
        if target.exists():
            validate(read_object(target), expected)
            return {**identity, "status": "READY", "attempts": count, "reason": "catalog_already_ready"}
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
        try:
            process = subprocess.run([worker, request, catalog, policy_file, build],
                                     capture_output=True, timeout=130)
        except (OSError, subprocess.TimeoutExpired) as error:
            result.update(status="TEMPORARY", reason="worker_launch_or_timeout", detail=str(error))
        else:
            if target.is_symlink():
                raise ValueError("record READY inatteso: link")
            if target.exists():
                validate(read_object(target), expected)
                result.update(status="READY", reason="catalog_published", exit_code=process.returncode)
            else:
                try:
                    output = json.loads(process.stdout)
                    status = output.get("status") if isinstance(output, dict) else None
                except (ValueError, UnicodeError):
                    output = None
                    status = None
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
        series = previous.get("series", 0)
        same = (previous.get("asset") == asset and previous.get("status") == result["status"]
                and type(series) is int and 0 <= series < 1000000)
        result["series"] = series + 1 if same else 1
        if asset is None and result["status"] in ("TEMPORARY", "UNKNOWN"):
            result["status"] = "FAILED"
        save(receipt, result)
        return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    for name in ("request", "catalog", "policy", "build"):
        parser.add_argument(name, type=Path)
    parser.add_argument("--worker", type=Path, default=Path(__file__).with_name("worker.sh"))
    parser.add_argument("--retry", action="store_true")
    parser.add_argument("--asset")
    parser.add_argument("--generation")
    parser.add_argument("--attempt-id")
    args = parser.parse_args()
    managed = (args.asset, args.generation, args.attempt_id)
    if any(v is not None for v in managed) and (not all(managed) or args.retry):
        parser.error("identità incompleta del tentativo gestito")
    try:
        # Keep the request and worker paths lexical to check links and preserve
        # the selected invocation path. Directory roots remain canonical.
        result = attempt(args.request.absolute(), args.catalog.resolve(), args.policy.resolve(),
                         args.build.resolve(), args.worker.absolute(), retry=args.retry,
                         asset=args.asset, generation=args.generation, attempt_id=args.attempt_id)
    except (OSError, ValueError, KeyError, TypeError) as error:
        result = {"status": "TEMPORARY" if isinstance(error, OSError) else "INVALID",
                  "reason": "launcher_precondition", "detail": str(error)}
        if args.attempt_id:
            result.update(attempt_id=args.attempt_id, source_sha256=args.request.stem,
                          generation=args.generation, asset=args.asset)
    print(json.dumps(result), flush=True)
    return 0 if result["status"] in ("READY", "BUSY") else 2


if __name__ == "__main__":
    raise SystemExit(main())
