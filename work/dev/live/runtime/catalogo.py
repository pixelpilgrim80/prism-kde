#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Produce and inspect one isolated PRISM catalog record."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import select
import shutil
import subprocess
import tempfile
import time

MODES = ("Light", "Dark")
POLICY = "prism-m3e-p06"
PROFILE = {"requested_spec": 2025, "effective_spec": 2025, "variant": "expressive",
           "catalog": "m3e", "grammar": "5.3.10", "contrast": 0, "rmcc": "v2-conservative-aa"}
MAX_SOURCE = 128 * 1024 * 1024
MAX_ENTRY = 1024 * 1024


class Preempted(Exception):
    """Production was cleanly preempted by higher-priority interactive work."""


class SourceChanged(Exception):
    """Source file bytes changed between digest check and seed extraction."""


_BUILD_DIGEST_CACHE = {}


def sync_dir(path):
    flags = os.O_RDONLY | getattr(os, "O_DIRECTORY", 0)
    fd = os.open(path, flags)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def cleanup_incomplete_staging(catalog):
    """Remove orphaned .staging-* dirs and *.pending files left by interrupted runs."""
    cleaned = []
    if not catalog.is_dir():
        return cleaned
    for entry in sorted(catalog.iterdir(), key=lambda p: p.name):
        if entry.is_symlink():
            continue
        if entry.name.startswith(".staging-") and entry.is_dir():
            shutil.rmtree(entry, ignore_errors=False)
            cleaned.append(entry.name)
        elif entry.name.endswith(".pending") and entry.is_file():
            entry.unlink()
            cleaned.append(entry.name)
    if cleaned:
        sync_dir(catalog)
    return cleaned


def quarantine_corrupt_file(path, reason):
    """Atomically move a corrupt regular file into a sibling .quarantine/ directory.
    Never follows or moves symlinks."""
    if not path.exists() or path.is_symlink() or not path.is_file():
        return None
    qdir = path.parent / ".quarantine"
    qdir.mkdir(mode=0o700, parents=True, exist_ok=True)
    safe_reason = re.sub(r"[^a-zA-Z0-9._-]+", "_", str(reason))[:48] or "corrupt"
    stamp = time.strftime("%Y%m%dT%H%M%SZ", time.gmtime())
    dest = qdir / f"{path.stem}-{stamp}-{os.getpid()}-{safe_reason}{path.suffix}"
    os.replace(path, dest)
    sync_dir(qdir)
    sync_dir(path.parent)
    return dest


def digest(data):
    return hashlib.sha256(data).hexdigest()


def file_sha256(path, limit=MAX_SOURCE, cold_cache=False):
    """Stream-hash a regular file in 1 MiB chunks without buffering the whole image in RAM."""
    h = hashlib.sha256()
    total = 0
    fd = os.open(path, os.O_RDONLY)
    try:
        if cold_cache and hasattr(os, "posix_fadvise"):
            try:
                os.posix_fadvise(fd, 0, 0, os.POSIX_FADV_DONTNEED)
            except OSError:
                pass
        with os.fdopen(fd, "rb") as stream:
            fd = -1
            while True:
                chunk = stream.read(1024 * 1024)
                if not chunk:
                    break
                total += len(chunk)
                if limit is not None and total > limit:
                    raise ValueError(f"file oltre il limite: {path}")
                h.update(chunk)
    finally:
        if fd >= 0:
            os.close(fd)
    return h.hexdigest()


def _cached_file_digest(path):
    st = os.stat(path)
    sig = (st.st_dev, st.st_ino, st.st_size, st.st_mtime_ns)
    key = str(path)
    cached = _BUILD_DIGEST_CACHE.get(key)
    if cached is not None and cached[0] == sig:
        return cached[1]
    val = file_sha256(path, limit=None)
    _BUILD_DIGEST_CACHE[key] = (sig, val)
    return val


def encode(value):
    return json.dumps(value, sort_keys=True, ensure_ascii=False, indent=2).encode("utf-8")


def bounded_read(path, limit):
    with path.open("rb") as stream:
        data = stream.read(limit + 1)
    if len(data) > limit:
        raise ValueError(f"file oltre il limite: {path}")
    return data


def recipe(source_digest, build, generation):
    names = ("seed/prism-seed-5.x", "translator/prism-monet-translator",
             "m3e/libprism_m3e.a", "rmcc/libprism_rmcc.a")
    return {"schema": 1, "source_sha256": source_digest, "generation": generation,
            "build_sha256": {name: _cached_file_digest(build / name) for name in names},
            "policy": POLICY, "profile": PROFILE, "seed_selection": 1,
            "translator_mode": "m3e-expressive-rmcc"}


def validate(record, expected):
    if record["recipe"] != expected or set(record["schemes"]) != set(MODES):
        raise ValueError("ricetta o coppia non corrispondente")
    seed = record["seed"]
    if (seed["sha256"] != expected["source_sha256"] or seed["policy"] != POLICY
            or not isinstance(seed["used_fallback"], bool)
            or not re.fullmatch(r"0xFF[0-9A-F]{6}", seed["argb"], re.I)):
        raise ValueError("provenienza Seed non valida")
    meta = record["translator"]
    if meta["seed_argb"] != int(seed["argb"], 16) or any(
        meta[key] != value for key, value in PROFILE.items()
    ):
        raise ValueError("metadati Translator non corrispondenti")
    for mode, scheme in record["schemes"].items():
        text = scheme["text"]
        if digest(text.encode()) != scheme["sha256"]:
            raise ValueError(f"digest {mode} divergente")
        if f"Name=Monet KDE {mode}" not in text.splitlines():
            raise ValueError(f"nome {mode} non valido")


class HelperUnavailable(ValueError):
    """A helper could not start or exceeded its execution deadline."""

    def __init__(self, tool, reason, error):
        self.tool = tool.name
        self.reason = reason
        super().__init__(f"{self.tool}: {error}")


def _isolated_env(folder):
    env = os.environ.copy()
    for name in ("HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME", "XDG_RUNTIME_DIR"):
        private = folder / name
        private.mkdir(mode=0o700, exist_ok=True)
        env[name] = str(private)
    env.pop("DISPLAY", None)
    env.pop("WAYLAND_DISPLAY", None)
    env.update(QT_QPA_PLATFORM="offscreen",
               DBUS_SESSION_BUS_ADDRESS=f"unix:path={folder}/no-bus")
    return env


def helper(tool, args, folder, env):
    try:
        process = subprocess.Popen([str(tool), *map(str, args)], cwd=folder, env=env,
                                   stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    except OSError as error:
        raise HelperUnavailable(tool, "helper_failed_to_start", error) from error
    with process:
        try:
            stdout, diagnostic = process.communicate(timeout=120)
        except subprocess.TimeoutExpired as error:
            process.kill()
            raise HelperUnavailable(tool, "helper_timeout", error) from error
        except BaseException:
            process.kill()
            process.wait()
            raise
    if process.returncode:
        raise ValueError(f"{tool.name}: {diagnostic.strip()}")
    return stdout


class BatchTranslator:
    """Persistent headless C++20 worker (prism-monet-translator --batch-jsonl) for prewarm."""

    def __init__(self, build):
        self._tool = Path(build) / "translator/prism-monet-translator"
        self._tmp = None
        self._proc = None

    def _ensure_started(self):
        if self._proc is not None and self._proc.poll() is None:
            return
        self.close()
        self._tmp = tempfile.TemporaryDirectory(prefix="prism-batch-")
        folder = Path(self._tmp.name)
        env = _isolated_env(folder)
        try:
            self._proc = subprocess.Popen(
                [str(self._tool), "--batch-jsonl"],
                cwd=folder,
                env=env,
                stdin=subprocess.PIPE,
                stdout=subprocess.PIPE,
                stderr=subprocess.PIPE,
                text=True,
                bufsize=1,
            )
        except OSError as error:
            self.close()
            raise HelperUnavailable(self._tool, "helper_failed_to_start", error) from error

    def produce_image(self, image_path, select_pos=1, timeout=120):
        self._ensure_started()
        req = {
            "image": str(image_path),
            "variant": PROFILE["variant"],
            "spec": PROFILE["requested_spec"],
            "contrast": PROFILE["contrast"],
            "select": select_pos,
        }
        line = json.dumps(req, separators=(",", ":"), ensure_ascii=False) + "\n"
        try:
            self._proc.stdin.write(line)
            self._proc.stdin.flush()
            ready, _, _ = select.select([self._proc.stdout], [], [], timeout)
            if not ready:
                self.terminate_now()
                raise HelperUnavailable(self._tool, "helper_timeout", "batch worker timeout")
            response_line = self._proc.stdout.readline()
        except HelperUnavailable:
            raise
        except BaseException:
            self.terminate_now()
            raise
        if not response_line:
            err = ""
            if self._proc is not None and self._proc.stderr is not None:
                try:
                    err = self._proc.stderr.read().strip()
                except OSError:
                    pass
            self.close()
            raise ValueError(f"{self._tool.name}: {err or 'batch worker exited unexpectedly'}")
        resp = json.loads(response_line)
        if not isinstance(resp, dict) or not resp.get("ok"):
            raise ValueError(f"{self._tool.name}: {(resp or {}).get('error', 'batch request failed')}")
        return resp

    def terminate_now(self):
        proc = self._proc
        self._proc = None
        if proc is not None:
            try:
                if proc.poll() is None:
                    proc.kill()
                proc.wait(timeout=2)
            except (OSError, subprocess.SubprocessError):
                pass
        if self._tmp is not None:
            try:
                self._tmp.cleanup()
            except OSError:
                pass
            self._tmp = None

    def close(self):
        proc = self._proc
        self._proc = None
        if proc is not None:
            try:
                if proc.stdin is not None:
                    proc.stdin.close()
            except OSError:
                pass
            try:
                proc.wait(timeout=2)
            except subprocess.TimeoutExpired:
                proc.kill()
                proc.wait(timeout=2)
            except OSError:
                pass
        if self._tmp is not None:
            try:
                self._tmp.cleanup()
            except OSError:
                pass
            self._tmp = None

    def __enter__(self):
        return self

    def __exit__(self, _exc_type, _exc, _tb):
        self.close()
        return False


def _record_from_worker_response(image, expected, resp):
    seed = resp["seed"]
    if seed.get("sha256") != expected["source_sha256"]:
        raise SourceChanged("asset sostituito durante l'elaborazione")
    raw_schemes = resp["schemes"]
    schemes = {}
    for mode in MODES:
        text = raw_schemes[mode]
        schemes[mode] = {"text": text, "sha256": digest(text.encode())}
    record = {
        "recipe": expected,
        "source_path": str(image),
        "seed": {
            "sha256": seed["sha256"],
            "argb": seed["argb"],
            "policy": seed["policy"],
            "used_fallback": seed["used_fallback"],
        },
        "translator": resp["translator"],
        "schemes": schemes,
    }
    validate(record, expected)
    return record


def generate(image, payload, build, expected, staging, batch_worker=None):
    if payload is not None and not Path(image).is_file():
        suffix = ".png" if payload.startswith(b"\x89PNG\r\n\x1a\n") else ".jpg"
        source_arg = staging / ("source" + suffix)
        source_arg.write_bytes(payload)
    else:
        source_arg = Path(image)
    if batch_worker is not None:
        resp = batch_worker.produce_image(source_arg, select_pos=1)
        return _record_from_worker_response(image, expected, resp)
    env = _isolated_env(staging)
    t_args = [
        "--image", source_arg,
        "--select", 1,
        "--variant", PROFILE["variant"],
        "--spec", PROFILE["requested_spec"],
        "--contrast", PROFILE["contrast"],
        "--json-stdout",
    ]
    raw_json = helper(build / "translator/prism-monet-translator", t_args, staging, env)
    resp = json.loads(raw_json)
    if not isinstance(resp, dict) or not resp.get("ok"):
        raise ValueError(f"prism-monet-translator: {(resp or {}).get('error', 'invalid response')}")
    return _record_from_worker_response(image, expected, resp)


def publish(staging, path, record, pause):
    pending = staging / "record.pending"
    with pending.open("xb") as stream:
        stream.write(encode(record))
        stream.flush()
        os.fsync(stream.fileno())
    if pause:
        print("BEFORE_PUBLISH", flush=True)
        if input() != "publish":
            raise ValueError("pubblicazione annullata")
    os.replace(pending, path)
    sync_dir(path.parent)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("command", choices=("produce", "lookup"))
    parser.add_argument("--asset", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--generation", required=True)
    parser.add_argument("--catalog", type=Path, required=True)
    parser.add_argument("--pause-before-publish", action="store_true")
    args = parser.parse_args()
    image, build, catalog = (item.absolute() for item in (args.asset, args.build, args.catalog))
    try:
        payload = bounded_read(image, MAX_SOURCE)
        expected = recipe(digest(payload), build, args.generation)
        key = digest(encode(expected))
        entry = catalog / (key + ".json")
        if args.command == "lookup":
            try:
                record = json.loads(bounded_read(entry, MAX_ENTRY))
            except FileNotFoundError:
                print(json.dumps({"status": "NOT_FOUND", "key": key}))
                return 3
            validate(record, expected)
            print(json.dumps({"status": "READY", "key": key, "entry": str(entry)}))
            return 0
        catalog.mkdir(mode=0o700, parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(prefix=".staging-", dir=catalog) as directory:
            staging = Path(directory)
            record = generate(image, payload, build, expected, staging)
            if recipe(digest(payload), build, args.generation) != expected:
                raise ValueError("artefatti di build modificati durante la generazione")
            publish(staging, entry, record, args.pause_before_publish)
        print(json.dumps({"status": "PUBLISHED", "key": key, "entry": str(entry)}))
        return 0
    except (OSError, ValueError, KeyError, TypeError, subprocess.SubprocessError) as error:
        print(json.dumps({"status": "INVALID_OR_FAILED", "error": str(error)}))
        return 2


if __name__ == "__main__":
    raise SystemExit(main())
