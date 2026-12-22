#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Q05 declarative static wallpaper gallery prewarm with low priority and clean preemption."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import time
import urllib.parse
import uuid

from catalogo import (BatchTranslator, MAX_ENTRY, cleanup_incomplete_staging, encode,
                      file_sha256, quarantine_corrupt_file, recipe, validate)
from produttore import interactive_wanted, read_object
from tentativo import DEFAULT_WORKER, attempt

DEFAULT_LAUNCHER = (Path(__file__).resolve().parent / "launcher.sh").resolve()
MAX_IMAGE_BYTES = 64 * 1024 * 1024
IMAGE_EXTENSIONS = {".png", ".jpg", ".jpeg", ".webp"}


def is_supported_image(path):
    try:
        info = path.stat()
        if not path.is_file() or path.is_symlink() or info.st_size <= 0 or info.st_size > MAX_IMAGE_BYTES:
            return False
        with path.open("rb") as stream:
            header = stream.read(32)
    except OSError:
        return False
    if header.startswith(b"\x89PNG\r\n\x1a\n") or header.startswith(b"\xff\xd8\xff"):
        return True
    if len(header) >= 12 and header[:4] == b"RIFF" and header[8:12] == b"WEBP":
        # Reject animated WebP (VP8X animation flag bit 0x02 at byte 20).
        if len(header) >= 21 and header[12:16] == b"VP8X" and (header[20] & 0x02):
            return False
        return True
    return False


def recipe_id_qt_compat(policy):
    """Compact JSON SHA-256 matching QJsonDocument::Compact sorted-key identity."""
    canonical = json.dumps(policy, sort_keys=True, separators=(",", ":"), ensure_ascii=False).encode("utf-8")
    return hashlib.sha256(canonical).hexdigest()


def discover_gallery_entries(gallery_dirs=None, gallery_model_json=None, extra_gallery_dirs=None):
    """Discover static wallpaper candidates (direct files and Wallpaper/Images KPackages)."""
    entries = []
    if gallery_model_json is not None:
        model = json.loads(Path(gallery_model_json).read_text(encoding="utf-8"))
        for row in model.get("rows", []):
            src = row.get("source")
            if not isinstance(src, str) or not src:
                continue
            if "#day-night" in src:
                continue
            is_pkg = src.endswith("/") or Path(urllib.parse.unquote(urllib.parse.urlparse(src).path)).is_dir()
            entries.append({"uri": src, "is_package": is_pkg})
        return entries

    dirs = []
    if gallery_dirs:
        dirs = [Path(d) for d in gallery_dirs]
    else:
        data_home = os.environ.get("XDG_DATA_HOME") or str(Path.home() / ".local/share")
        data_dirs = os.environ.get("XDG_DATA_DIRS") or "/usr/local/share:/usr/share"
        for root in [data_home, *data_dirs.split(":")]:
            if root:
                dirs.append(Path(root) / "wallpapers")
    if extra_gallery_dirs:
        for extra in extra_gallery_dirs:
            if extra:
                dirs.append(Path(extra))

    seen = set()
    for base in dirs:
        if not base.is_dir():
            continue
        for child in sorted(base.iterdir(), key=lambda p: p.name):
            if child.name.startswith("."):
                continue
            try:
                resolved = child.resolve()
            except OSError:
                continue
            key = str(resolved)
            if key in seen:
                continue
            if child.is_dir():
                if (child / "metadata.json").is_file() or (child / "contents" / "images").is_dir():
                    seen.add(key)
                    uri = "file://" + urllib.parse.quote(str(child.absolute())) + "/"
                    entries.append({"uri": uri, "is_package": True})
                else:
                    # Also discover direct static images inside flat wallpaper folders (e.g. cachyos-wallpapers/)
                    for sub in sorted(child.iterdir(), key=lambda p: p.name):
                        if sub.is_file() and sub.suffix.lower() in IMAGE_EXTENSIONS:
                            sub_key = str(sub.resolve())
                            if sub_key not in seen:
                                seen.add(sub_key)
                                uri = "file://" + urllib.parse.quote(str(sub.absolute()))
                                entries.append({"uri": uri, "is_package": False})
            elif child.is_file() and child.suffix.lower() in IMAGE_EXTENSIONS:
                seen.add(key)
                uri = "file://" + urllib.parse.quote(str(child.absolute()))
                entries.append({"uri": uri, "is_package": False})
    return entries


def resolve_gallery(entries, resolver_path, target_w, target_h):
    """Resolve discovered gallery entries using the native KDE resolver in batch mode."""
    requests = []
    for entry in entries:
        modes = ("light", "dark") if entry["is_package"] else ("light",)
        for mode in modes:
            requests.append({"uri": entry["uri"], "target": [target_w, target_h], "palette": mode})
    if not requests:
        return []
    env = os.environ.copy()
    env.setdefault("QT_QPA_PLATFORM", "offscreen")
    proc = subprocess.run(
        [str(resolver_path), "--batch-json"],
        input=json.dumps(requests).encode("utf-8"),
        capture_output=True,
        env=env,
        timeout=60,
        check=False,
    )
    if proc.returncode != 0:
        raise RuntimeError(f"resolver fallito (exit={proc.returncode}): {proc.stderr.decode(errors='replace').strip()}")
    responses = json.loads(proc.stdout.decode("utf-8"))
    if not isinstance(responses, list) or len(responses) != len(requests):
        raise RuntimeError("risposta batch resolver non coerente")
    return responses


def build_declarative_diff(responses, catalog, policy, build, cold_cache=False, quarantine_corrupt=False):
    """Deduplicate resolved static images by digest and diff against READY catalog entries."""
    unique_assets = {}
    skipped_unsupported = 0
    for resp in responses:
        if resp.get("source_status") != "SOURCE_RESOLVED":
            skipped_unsupported += 1
            continue
        paths = resp.get("resolved_paths") or []
        if len(paths) != 1 or not isinstance(paths[0], str):
            skipped_unsupported += 1
            continue
        asset = Path(paths[0])
        if not asset.is_absolute() or not is_supported_image(asset):
            skipped_unsupported += 1
            continue
        digest_hex = file_sha256(asset, cold_cache=cold_cache)
        if digest_hex not in unique_assets:
            unique_assets[digest_hex] = str(asset)

    ready = []
    missing = []
    invalid = []
    quarantined = []
    for digest_hex in sorted(unique_assets):
        asset_path = unique_assets[digest_hex]
        entry = catalog / f"{digest_hex}.json"
        expected = recipe(digest_hex, build, policy["generation"])
        if not entry.exists() and not entry.is_symlink():
            missing.append({"digest": digest_hex, "asset": asset_path})
            continue
        if entry.is_symlink():
            invalid.append({"digest": digest_hex, "asset": asset_path, "error": "symlink"})
            continue
        try:
            rec = read_object(entry)
        except (OSError, ValueError, KeyError, TypeError) as error:
            if quarantine_corrupt:
                moved = quarantine_corrupt_file(entry, "corrupt_json")
                quarantined.append({"digest": digest_hex, "quarantined_to": str(moved), "error": str(error)})
                missing.append({"digest": digest_hex, "asset": asset_path})
            else:
                invalid.append({"digest": digest_hex, "asset": asset_path, "error": str(error)})
            continue
        if rec.get("recipe") != expected and isinstance(rec.get("recipe"), dict) and rec["recipe"].get("schema") == 1:
            invalid.append({"digest": digest_hex, "asset": asset_path, "error": "recipe_mismatch"})
            continue
        try:
            validate(rec, expected)
            ready.append({"digest": digest_hex, "asset": asset_path})
        except (OSError, ValueError, KeyError, TypeError) as error:
            if quarantine_corrupt:
                moved = quarantine_corrupt_file(entry, "corrupt_payload")
                quarantined.append({"digest": digest_hex, "quarantined_to": str(moved), "error": str(error)})
                missing.append({"digest": digest_hex, "asset": asset_path})
            else:
                invalid.append({"digest": digest_hex, "asset": asset_path, "error": str(error)})

    return {
        "unique_digests": len(unique_assets),
        "skipped_unsupported": skipped_unsupported,
        "ready": ready,
        "missing": missing,
        "invalid": invalid,
        "quarantined": quarantined,
    }


def _apply_low_priority():
    applied = {"nice": None, "ionice": None}
    try:
        current_nice = os.nice(0)
        if current_nice < 19:
            applied["nice"] = os.nice(19 - current_nice)
        else:
            applied["nice"] = current_nice
    except OSError:
        pass
    ionice = shutil.which("ionice")
    if ionice:
        pid = str(os.getpid())
        if subprocess.run([ionice, "-c", "3", "-p", pid], capture_output=True, check=False).returncode == 0:
            applied["ionice"] = "idle(-c3)"
        elif subprocess.run([ionice, "-c", "2", "-n", "7", "-p", pid], capture_output=True, check=False).returncode == 0:
            applied["ionice"] = "best-effort(-c2-n7)"
    return applied


def _detect_ionice_prefix():
    ionice = shutil.which("ionice")
    if not ionice:
        return [], None
    # Probe once per prewarm run: idle class (-c 3) with fallback to lowest best-effort (-c 2 -n 7).
    probe = subprocess.run([ionice, "-c", "3", "true"], capture_output=True, check=False)
    if probe.returncode == 0:
        return [ionice, "-c", "3"], "idle(-c3)"
    probe_be = subprocess.run([ionice, "-c", "2", "-n", "7", "true"], capture_output=True, check=False)
    if probe_be.returncode == 0:
        return [ionice, "-c", "2", "-n", "7"], "best-effort(-c2-n7)"
    return [], None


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


def run_prewarm(args):
    t0 = time.monotonic()
    catalog = args.catalog.resolve()
    queue = args.queue.resolve()
    policy_file = args.policy.resolve()
    build = args.build.resolve()
    resolver = args.resolver.resolve()
    launcher = args.launcher.absolute()
    worker = args.worker.absolute()

    policy = read_object(policy_file)
    generation = policy.get("generation")
    if not isinstance(generation, str) or not generation:
        raise ValueError("generazione politica non valida")
    # Verify build matches frozen policy upfront.
    dummy_digest = "0" * 64
    if recipe(dummy_digest, build, generation) != {**policy, "source_sha256": dummy_digest}:
        raise ValueError("build o politica incompatibile")
    rec_id = recipe_id_qt_compat(policy)

    target_parts = args.target.lower().split("x")
    if len(target_parts) != 2:
        raise ValueError("target deve essere WxH")
    target_w, target_h = int(target_parts[0]), int(target_parts[1])
    if target_w <= 0 or target_h <= 0:
        raise ValueError("dimensioni target non valide")

    catalog.mkdir(mode=0o700, parents=True, exist_ok=True)
    queue.mkdir(mode=0o700, parents=True, exist_ok=True)

    prio_info = _apply_low_priority() if args.low_priority else {"nice": None, "ionice": None}
    use_in_process = False
    try:
        use_in_process = (
            not launcher.is_symlink() and not worker.is_symlink()
            and launcher.resolve() == DEFAULT_LAUNCHER
            and worker.resolve() == DEFAULT_WORKER
        )
    except OSError:
        use_in_process = False
    ionice_prefix = []
    if args.low_priority and not use_in_process and prio_info["ionice"] is None:
        ionice_prefix, prio_info["ionice"] = _detect_ionice_prefix()

    prewarm_lock_path = queue / ".prewarm.lock"
    with prewarm_lock_path.open("a") as plock:
        try:
            fcntl.flock(plock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError:
            return {
                "status": "ALREADY_RUNNING",
                "generation": generation,
                "recipe_id": rec_id,
                "elapsed_s": round(time.monotonic() - t0, 4),
            }, 0

        # Cleanup orphaned staging/pending under .worker.lock when idle (non-blocking).
        cleaned_staging = []
        with (queue / ".worker.lock").open("a") as wlock:
            try:
                fcntl.flock(wlock, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                pass
            else:
                cleaned_staging = cleanup_incomplete_staging(catalog)

        entries = discover_gallery_entries(args.gallery_dir, args.gallery_model_json, args.extra_gallery_dir)
        responses = resolve_gallery(entries, resolver, target_w, target_h)
        diff = build_declarative_diff(
            responses, catalog, policy, build,
            cold_cache=args.cold_cache,
            quarantine_corrupt=not args.dry_run,
        )

        summary = {
            "status": "DRY_RUN" if args.dry_run else "COMPLETED",
            "generation": generation,
            "recipe_id": rec_id,
            "target": f"{target_w}x{target_h}",
            "low_priority": prio_info,
            "cold_cache_fadvise": bool(args.cold_cache),
            "cleaned_staging": cleaned_staging,
            "quarantined_corrupt": diff["quarantined"],
            "gallery_entries": len(entries),
            "unique_digests": diff["unique_digests"],
            "skipped_unsupported": diff["skipped_unsupported"],
            "reused_ready": len(diff["ready"]),
            "invalid_existing": len(diff["invalid"]),
            "planned_missing": len(diff["missing"]),
            "produced": 0,
            "failed": 0,
            "preempted": False,
            "remaining": len(diff["missing"]),
            "assets": [],
        }
        if args.dry_run or not diff["missing"]:
            summary["elapsed_s"] = round(time.monotonic() - t0, 4)
            return summary, 0

        stop_reason = {"reason": None}
        active_child = {"proc": None}
        active_batch = {"worker": None}

        def _on_signal(signum, _frame):
            stop_reason["reason"] = f"signal_{signum}"
            child = active_child["proc"]
            if child is not None and child.poll() is None:
                try:
                    child.terminate()
                except OSError:
                    pass
            bw = active_batch["worker"]
            if bw is not None:
                bw.terminate_now()

        prev_term = signal.signal(signal.SIGTERM, _on_signal)
        prev_int = signal.signal(signal.SIGINT, _on_signal)
        pid_file = queue / ".prewarm.orchestrator.pid"
        _write_pid(pid_file)
        batch_ctx = BatchTranslator(build) if use_in_process else None
        active_batch["worker"] = batch_ctx
        try:
            to_process = diff["missing"]
            if args.max_assets is not None:
                to_process = to_process[: args.max_assets]
            for item in to_process:
                if stop_reason["reason"] is not None or interactive_wanted(queue):
                    summary["preempted"] = True
                    summary["status"] = "PREEMPTED"
                    summary["preempt_reason"] = stop_reason["reason"] or "interactive_pending"
                    break
                digest_hex = item["digest"]
                asset_path = item["asset"]
                req_path = queue / f"{digest_hex}.json"
                attempt_id = f"prewarm-{uuid.uuid4().hex[:12]}"
                t_asset = time.monotonic()
                if use_in_process:
                    try:
                        outcome = attempt(
                            req_path.absolute(), catalog, policy_file, build, worker.absolute(),
                            retry=False, asset=asset_path, generation=generation,
                            attempt_id=attempt_id, priority="prewarm", cold_cache=args.cold_cache,
                            batch_worker=batch_ctx,
                        )
                    except (OSError, ValueError, KeyError, TypeError) as error:
                        outcome = {"status": "TEMPORARY" if isinstance(error, OSError) else "INVALID",
                                   "reason": "launcher_precondition", "detail": str(error)}
                    dt_asset = round(time.monotonic() - t_asset, 4)
                else:
                    base_cmd = [
                        str(launcher),
                        str(req_path),
                        str(catalog),
                        str(policy_file),
                        str(build),
                        "--worker", str(worker),
                        "--asset", asset_path,
                        "--generation", generation,
                        "--attempt-id", attempt_id,
                        "--priority", "prewarm",
                    ]
                    if args.cold_cache:
                        base_cmd.append("--cold-cache")
                    cmd = [*ionice_prefix, *base_cmd] if ionice_prefix else base_cmd

                    proc = subprocess.Popen(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
                    active_child["proc"] = proc
                    try:
                        stdout, stderr = proc.communicate(timeout=135)
                    except subprocess.TimeoutExpired:
                        proc.kill()
                        stdout, stderr = proc.communicate()
                    finally:
                        active_child["proc"] = None
                    dt_asset = round(time.monotonic() - t_asset, 4)

                    try:
                        outcome = json.loads(stdout) if stdout.strip() else {}
                    except ValueError:
                        outcome = {"status": "UNKNOWN", "detail": (stdout + stderr)[-512:]}
                status = outcome.get("status", "UNKNOWN")
                if status == "READY":
                    summary["produced"] += 1
                    summary["remaining"] -= 1
                    summary["assets"].append({"digest": digest_hex, "status": "READY", "elapsed_s": dt_asset})
                elif status in ("PREEMPTED", "BUSY") or stop_reason["reason"] is not None:
                    summary["preempted"] = True
                    summary["status"] = "PREEMPTED"
                    summary["preempt_reason"] = (
                        stop_reason["reason"]
                        or outcome.get("reason")
                        or ("worker_busy" if status == "BUSY" else "preempted")
                    )
                    summary["assets"].append({"digest": digest_hex, "status": "PREEMPTED", "elapsed_s": dt_asset})
                    break
                else:
                    summary["failed"] += 1
                    summary["assets"].append({
                        "digest": digest_hex,
                        "status": status,
                        "reason": outcome.get("reason", ""),
                        "elapsed_s": dt_asset,
                    })
        finally:
            active_batch["worker"] = None
            if batch_ctx is not None:
                batch_ctx.close()
            _clear_pid(pid_file)
            signal.signal(signal.SIGTERM, prev_term)
            signal.signal(signal.SIGINT, prev_int)

        summary["elapsed_s"] = round(time.monotonic() - t0, 4)
        exit_code = 3 if summary["preempted"] else (0 if summary["failed"] == 0 else 2)
        return summary, exit_code


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--catalog", type=Path, required=True)
    parser.add_argument("--queue", type=Path, required=True)
    parser.add_argument("--policy", type=Path, required=True)
    parser.add_argument("--build", type=Path, required=True)
    parser.add_argument("--resolver", type=Path, required=True)
    parser.add_argument("--launcher", type=Path, default=Path(__file__).with_name("launcher.sh"))
    parser.add_argument("--worker", type=Path, default=Path(__file__).with_name("worker.sh"))
    parser.add_argument("--gallery-dir", action="append", default=None)
    parser.add_argument("--extra-gallery-dir", action="append", default=None)
    parser.add_argument("--gallery-model-json", type=Path, default=None)
    parser.add_argument("--target", default="2560x1600")
    parser.add_argument("--low-priority", action="store_true")
    parser.add_argument("--cold-cache", action="store_true")
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--max-assets", type=int, default=None)
    parser.add_argument("--output-json", type=Path, default=None)
    args = parser.parse_args()
    try:
        summary, code = run_prewarm(args)
    except Exception as error:
        summary = {"status": "ERROR", "detail": str(error)}
        code = 2
    text = json.dumps(summary, indent=2, ensure_ascii=False)
    if args.output_json is not None:
        args.output_json.write_text(text + "\n", encoding="utf-8")
    print(text, flush=True)
    return code


if __name__ == "__main__":
    raise SystemExit(main())
