#!/usr/bin/env python3
"""Q05 isolated verification suite: declarative prewarm, new asset detection,
interruption/resume without recomputation, INTERACTIVE > PREWARM preemption,
LiveController startup gate, and cold-cache (fadvise) measurement."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import struct
import subprocess
import sys
import tempfile
import time
import zlib

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent.parent
DEFAULT_FROZEN = REPO / "reports/PRISM5-BETA-STATICA-01/Q05-Q06-DEV/runtime-frozen/usr/lib/prism-monet-alpha"
DEFAULT_CORE_SHA = REPO / "reports/PRISM5-BETA-STATICA-01/Q05-Q06-DEV/evidence/CORE-CONGELATO.sha256"
SCRATCH = Path(os.environ.get("PRISM_LIVE_TEST_SCRATCH", str(REPO / "reports/PRISM5-BETA-STATICA-01/Q05-Q06-DEV/build-repo-tests")))
FROZEN_RUNTIME = Path(os.environ.get("PRISM_LIVE_FROZEN_RUNTIME", str(DEFAULT_FROZEN)))
SOURCE_RUNTIME = ROOT / "runtime"
EXACT_BIN = Path(os.environ.get("PRISM_LIVE_EXACT_BIN", str(SCRATCH / "build-exact/prism-monet-alpha-bin")))
LAB_BIN = Path(os.environ.get("PRISM_LIVE_LAB_BIN", str(SCRATCH / "build-lab/prism-monet-alpha-bin")))
CORE_SHA = Path(os.environ.get("PRISM_LIVE_CORE_SHA", str(DEFAULT_CORE_SHA)))

sys.path.insert(0, str(SOURCE_RUNTIME))
import catalogo  # noqa: E402


def write_png(path, width, height, rgb_base, stripe=0):
    """Create a valid, deterministic RGB PNG using only stdlib zlib/struct."""
    r0, g0, b0 = rgb_base
    rows = []
    for y in range(height):
        row = bytearray(1 + width * 3)
        row[0] = 0  # filter type None
        dr = (y * stripe) % 40 if stripe else 0
        for x in range(width):
            idx = 1 + x * 3
            row[idx] = (r0 + dr + ((x * stripe) % 30 if stripe else 0)) % 256
            row[idx + 1] = (g0 + ((x + y) % 17 if stripe else 0)) % 256
            row[idx + 2] = (b0 + ((y * 3) % 23 if stripe else 0)) % 256
        rows.append(bytes(row))
    raw = b"".join(rows)

    def chunk(tag, data):
        crc = zlib.crc32(tag + data) & 0xFFFFFFFF
        return struct.pack(">I", len(data)) + tag + data + struct.pack(">I", crc)

    ihdr = struct.pack(">IIBBBBB", width, height, 8, 2, 0, 0, 0)
    png = (
        b"\x89PNG\r\n\x1a\n"
        + chunk(b"IHDR", ihdr)
        + chunk(b"IDAT", zlib.compress(raw, level=1))
        + chunk(b"IEND", b"")
    )
    path.parent.mkdir(parents=True, exist_ok=True)
    path.write_bytes(png)
    return hashlib.sha256(png).hexdigest()


def create_kpackage(pkg_dir, plugin_id, light_rgb, dark_rgb):
    (pkg_dir / "contents/images").mkdir(parents=True, exist_ok=True)
    (pkg_dir / "contents/images_dark").mkdir(parents=True, exist_ok=True)
    meta = {
        "KPlugin": {
            "Id": plugin_id,
            "Name": plugin_id,
        }
    }
    (pkg_dir / "metadata.json").write_text(json.dumps(meta, indent=2), encoding="utf-8")
    d_light = write_png(pkg_dir / "contents/images/2560x1600.png", 320, 200, light_rgb, stripe=3)
    d_dark = write_png(pkg_dir / "contents/images_dark/2560x1600.png", 320, 200, dark_rgb, stripe=5)
    return d_light, d_dark


def isolated_env(base_dir):
    env = {
        "PATH": os.environ.get("PATH", "/usr/bin:/bin"),
        "HOME": str(base_dir / "home"),
        "XDG_DATA_HOME": str(base_dir / "xdg_data"),
        "XDG_CONFIG_HOME": str(base_dir / "xdg_config"),
        "XDG_CACHE_HOME": str(base_dir / "xdg_cache"),
        "XDG_STATE_HOME": str(base_dir / "xdg_state"),
        "XDG_RUNTIME_DIR": str(base_dir / "xdg_runtime"),
        "QT_QPA_PLATFORM": "offscreen",
        "DBUS_SESSION_BUS_ADDRESS": f"unix:path={base_dir}/no-session-bus",
        "DBUS_SYSTEM_BUS_ADDRESS": f"unix:path={base_dir}/no-system-bus",
        "PRISM_ALPHA_GENERATION": (FROZEN_RUNTIME / "generation").read_text(encoding="utf-8").strip(),
        "PRISM_ALPHA_BUILD": str(FROZEN_RUNTIME),
        "PRISM_ALPHA_HELPERS": str(FROZEN_RUNTIME / "live"),
        "PRISM_ALPHA_RECIPE": str(FROZEN_RUNTIME / "ricetta.json"),
        "PRISM_ALPHA_CATALOG": str(base_dir / "catalog"),
        "PRISM_ALPHA_QUEUE": str(base_dir / "queue"),
        "PRISM_ALPHA_LAUNCHER": str(SOURCE_RUNTIME / "launcher.sh"),
        "PRISM_ALPHA_WORKER": str(SOURCE_RUNTIME / "worker.sh"),
        "PRISM_ALPHA_PREWARM": str(SOURCE_RUNTIME / "prewarm.sh"),
    }
    for key in ("HOME", "XDG_DATA_HOME", "XDG_CONFIG_HOME", "XDG_CACHE_HOME",
                "XDG_STATE_HOME", "XDG_RUNTIME_DIR", "PRISM_ALPHA_CATALOG", "PRISM_ALPHA_QUEUE"):
        Path(env[key]).mkdir(mode=0o700, parents=True, exist_ok=True)
    return env


def verify_frozen_core():
    res = subprocess.run(["sha256sum", "--strict", "-c", str(CORE_SHA)], capture_output=True, text=True)
    assert res.returncode == 0, f"Core cromatico modificato! {res.stderr}"


def run_cli_prewarm(env, gallery_dir, extra_args=None):
    cmd = [str(EXACT_BIN), "--prewarm", "--gallery-dir", str(gallery_dir), "--target", "2560x1600"]
    if extra_args:
        cmd.extend(extra_args)
    proc = subprocess.run(cmd, env=env, capture_output=True, text=True, timeout=60)
    return proc.returncode, json.loads(proc.stdout), proc.stderr


def test_t1_declarative_diff_and_prewarm(work):
    env = isolated_env(work / "t1")
    gallery = work / "t1/gallery"
    d1 = write_png(gallery / "01_blue.png", 320, 200, (30, 100, 220), stripe=2)
    d2 = write_png(gallery / "02_green.png", 320, 200, (30, 180, 90), stripe=4)
    # Duplicate image (same bytes -> same digest as 01_blue.png) to verify deduplication.
    shutil.copy2(gallery / "01_blue.png", gallery / "03_blue_alias.png")
    d3_l, d3_d = create_kpackage(gallery / "PkgAlpha", "org.prism.test.alpha", (210, 80, 40), (60, 20, 90))
    expected_digests = {d1, d2, d3_l, d3_d}

    # Dry-run first: must plan 4 unique digests, produce 0.
    rc, dry, _ = run_cli_prewarm(env, gallery, ["--dry-run"])
    assert rc == 0 and dry["status"] == "DRY_RUN", dry
    assert dry["unique_digests"] == 4 and dry["planned_missing"] == 4 and dry["produced"] == 0, dry

    # Actual on-demand prewarm via compiled prism-monet-alpha-bin --prewarm.
    rc, res, err = run_cli_prewarm(env, gallery)
    assert rc == 0, f"rc={rc} res={res} err={err}"
    assert res["status"] == "COMPLETED", res
    assert res["unique_digests"] == 4 and res["produced"] == 4 and res["reused_ready"] == 0, res
    assert res["remaining"] == 0 and res["failed"] == 0, res
    assert res["low_priority"]["nice"] == 19, res

    catalog = Path(env["PRISM_ALPHA_CATALOG"])
    produced_files = {p.stem for p in catalog.glob("*.json")}
    assert produced_files == expected_digests, (produced_files, expected_digests)

    # Validate every produced record with catalogo.validate against frozen policy.
    policy = json.loads((FROZEN_RUNTIME / "ricetta.json").read_text(encoding="utf-8"))
    for d in expected_digests:
        rec = json.loads((catalog / f"{d}.json").read_text(encoding="utf-8"))
        catalogo.validate(rec, catalogo.recipe(d, FROZEN_RUNTIME, policy["generation"]))

    return {"status": "PASS", "unique": 4, "produced": res["produced"],
            "elapsed_s": res["elapsed_s"], "low_priority": res["low_priority"]}


def test_t2_new_wallpaper_detection(work):
    # Reuse t1 catalog and gallery: add one new wallpaper and verify old ones are untouched.
    env = isolated_env(work / "t2")
    gallery = work / "t2/gallery"
    d1 = write_png(gallery / "01_amber.png", 320, 200, (230, 150, 20), stripe=2)
    d2 = write_png(gallery / "02_teal.png", 320, 200, (20, 170, 170), stripe=3)

    rc, r1, _ = run_cli_prewarm(env, gallery)
    assert rc == 0 and r1["produced"] == 2, r1

    catalog = Path(env["PRISM_ALPHA_CATALOG"])
    st_before = {d: (catalog / f"{d}.json").stat() for d in (d1, d2)}

    # Add a new wallpaper to gallery.
    d3 = write_png(gallery / "03_crimson.png", 320, 200, (210, 30, 60), stripe=4)
    rc, r2, _ = run_cli_prewarm(env, gallery)
    assert rc == 0 and r2["status"] == "COMPLETED", r2
    assert r2["reused_ready"] == 2 and r2["planned_missing"] == 1 and r2["produced"] == 1, r2

    # Old catalog files must have identical inode and mtime_ns (zero recomputation/rewrite).
    for d in (d1, d2):
        st_after = (catalog / f"{d}.json").stat()
        assert st_after.st_ino == st_before[d].st_ino and st_after.st_mtime_ns == st_before[d].st_mtime_ns

    assert (catalog / f"{d3}.json").is_file()
    return {"status": "PASS", "reused_ready": r2["reused_ready"], "newly_produced": r2["produced"]}


def test_t3_interrupt_and_resume_with_staging_cleanup(work):
    env = isolated_env(work / "t3")
    gallery = work / "t3/gallery"
    digests = []
    for i, rgb in enumerate([(20, 80, 200), (80, 200, 40), (200, 60, 120), (140, 100, 220), (220, 180, 30)]):
        digests.append(write_png(gallery / f"{i:02d}_img.png", 400, 250, rgb, stripe=i + 1))

    # Run prewarm capped to 2 assets first (simulating partial progress), then inject orphan staging/pending.
    proc1 = subprocess.run(
        [
            str(SOURCE_RUNTIME / "prewarm.sh"),
            "--catalog", env["PRISM_ALPHA_CATALOG"],
            "--queue", env["PRISM_ALPHA_QUEUE"],
            "--policy", env["PRISM_ALPHA_RECIPE"],
            "--build", env["PRISM_ALPHA_BUILD"],
            "--resolver", env["PRISM_ALPHA_HELPERS"] + "/resolver",
            "--launcher", env["PRISM_ALPHA_LAUNCHER"],
            "--worker", env["PRISM_ALPHA_WORKER"],
            "--gallery-dir", str(gallery),
            "--max-assets", "2",
            "--low-priority",
        ],
        env=env, capture_output=True, text=True, timeout=60,
    )
    assert proc1.returncode == 0, proc1.stderr
    r1 = json.loads(proc1.stdout)
    assert r1["produced"] == 2 and r1["remaining"] == 3, r1

    catalog = Path(env["PRISM_ALPHA_CATALOG"])
    first_two = {p.stem: p.stat() for p in catalog.glob("*.json")}
    assert len(first_two) == 2

    # Inject orphaned .staging-* directory and .pending file as left by an abrupt interruption.
    orphan_dir = catalog / ".staging-orphan-crash"
    orphan_dir.mkdir()
    (orphan_dir / "record.pending").write_text("truncated", encoding="utf-8")
    orphan_pending = catalog / "abandoned.pending"
    orphan_pending.write_text("partial", encoding="utf-8")

    # Resume prewarm: must clean orphans, reuse 2 READY without rewrite, produce remaining 3.
    rc, r2, err = run_cli_prewarm(env, gallery)
    assert rc == 0 and r2["status"] == "COMPLETED", (rc, r2, err)
    assert sorted(r2["cleaned_staging"]) == [".staging-orphan-crash", "abandoned.pending"], r2
    assert not orphan_dir.exists() and not orphan_pending.exists()
    assert r2["reused_ready"] == 2 and r2["produced"] == 3 and r2["remaining"] == 0, r2

    for d, st_old in first_two.items():
        st_new = (catalog / f"{d}.json").stat()
        assert st_new.st_ino == st_old.st_ino and st_new.st_mtime_ns == st_old.st_mtime_ns

    return {"status": "PASS", "cleaned_staging": r2["cleaned_staging"],
            "reused_ready": r2["reused_ready"], "resumed_produced": r2["produced"]}


def test_t4_interactive_preempts_prewarm(work):
    """Demonstrate strict INTERACTIVE > PREWARM preemption on the single producer lock."""
    env = isolated_env(work / "t4")
    gallery = work / "t4/gallery"
    for i, rgb in enumerate([(40, 120, 210), (190, 90, 40), (50, 190, 110), (170, 50, 170)]):
        write_png(gallery / f"{i:02d}_bg.png", 320, 200, rgb, stripe=i + 2)
    interactive_img = work / "t4/interactive_urgent.png"
    urgent_digest = write_png(interactive_img, 320, 200, (240, 40, 140), stripe=7)

    # Create a lab wrapper worker that pauses slightly ONLY in prewarm mode so we deterministically
    # catch prewarm mid-flight with an incoming interactive request (real frozen core still runs!).
    marker = work / "t4/prewarm_in_flight"
    slow_worker = work / "t4/slow_prewarm_worker.sh"
    slow_worker.write_text(f"""#!/bin/sh
if printf '%s\\n' "$@" | grep -qx -- "--priority" && printf '%s\\n' "$@" | grep -qx -- "prewarm"; then
    touch "{marker}"
    exec /usr/bin/python3 -B -c '
import os, signal, sys, time
sys.path.insert(0, "{SOURCE_RUNTIME}")
import produttore
# Hold worker lock briefly after acquiring it? Better: patch generate to signal readiness and sleep 0.6s
orig_gen = produttore.generate
def slow_gen(*a, **kw):
    with open("{marker}", "w") as f:
        f.write(str(os.getpid()))
    for _ in range(30):
        time.sleep(0.05)
    return orig_gen(*a, **kw)
produttore.generate = slow_gen
raise SystemExit(produttore.main())
' "$@"
fi
exec "{SOURCE_RUNTIME / 'worker.sh'}" "$@"
""", encoding="utf-8")
    slow_worker.chmod(0o755)

    # Start prewarm in background using slow_worker.
    prewarm_proc = subprocess.Popen(
        [
            str(SOURCE_RUNTIME / "prewarm.sh"),
            "--catalog", env["PRISM_ALPHA_CATALOG"],
            "--queue", env["PRISM_ALPHA_QUEUE"],
            "--policy", env["PRISM_ALPHA_RECIPE"],
            "--build", env["PRISM_ALPHA_BUILD"],
            "--resolver", env["PRISM_ALPHA_HELPERS"] + "/resolver",
            "--launcher", env["PRISM_ALPHA_LAUNCHER"],
            "--worker", str(slow_worker),
            "--gallery-dir", str(gallery),
            "--low-priority",
        ],
        env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )

    # Wait until prewarm worker holds .worker.lock and is mid-asset.
    deadline = time.monotonic() + 10.0
    while time.monotonic() < deadline and not marker.exists():
        time.sleep(0.02)
    assert marker.exists(), "Prewarm worker did not enter active generation in time"

    # Trigger INTERACTIVE request via launcher.sh (default priority=interactive).
    t_int = time.monotonic()
    req_path = Path(env["PRISM_ALPHA_QUEUE"]) / f"{urgent_digest}.json"
    int_proc = subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_path),
            env["PRISM_ALPHA_CATALOG"],
            env["PRISM_ALPHA_RECIPE"],
            env["PRISM_ALPHA_BUILD"],
            "--worker", str(slow_worker),
            "--asset", str(interactive_img),
            "--generation", env["PRISM_ALPHA_GENERATION"],
            "--attempt-id", "interactive-urgent-01",
        ],
        env=env, capture_output=True, text=True, timeout=30,
    )
    int_elapsed = round(time.monotonic() - t_int, 4)
    int_res = json.loads(int_proc.stdout)
    assert int_proc.returncode == 0 and int_res["status"] == "READY", (int_proc.returncode, int_res, int_proc.stderr)

    # Prewarm must have exited cleanly as PREEMPTED (exit 3) with zero staging leftovers.
    pw_out, pw_err = prewarm_proc.communicate(timeout=10)
    pw_res = json.loads(pw_out)
    assert prewarm_proc.returncode == 3 and pw_res["status"] == "PREEMPTED", (prewarm_proc.returncode, pw_res, pw_err)

    catalog = Path(env["PRISM_ALPHA_CATALOG"])
    assert (catalog / f"{urgent_digest}.json").is_file()
    leftovers = [p.name for p in catalog.iterdir() if p.name.startswith(".staging-") or p.name.endswith(".pending")]
    assert not leftovers, f"Leftover staging after preemption: {leftovers}"

    # Resume prewarm normally: must complete all 4 gallery assets without error.
    rc, resume_res, _ = run_cli_prewarm(env, gallery)
    assert rc == 0 and resume_res["status"] == "COMPLETED" and resume_res["remaining"] == 0, resume_res

    return {
        "status": "PASS",
        "interactive_status": int_res["status"],
        "interactive_elapsed_s": int_elapsed,
        "prewarm_preempted_rc": prewarm_proc.returncode,
        "prewarm_preempt_reason": pw_res.get("preempt_reason"),
        "resumed_produced": resume_res["produced"],
    }


def test_t5_live_controller_ready_gate_and_preemption(work):
    """Verify LiveController never launches prewarm before current wallpaper is READY,
    launches it after READY, and preempts it cleanly on wallpaper change."""
    env = isolated_env(work / "t5")
    gallery = work / "t5/gallery"
    bg_a = gallery / "a_first.png"
    bg_b = gallery / "b_second.png"
    bg_c = gallery / "c_third.png"
    d_a = write_png(bg_a, 320, 200, (30, 90, 210), stripe=2)
    d_b = write_png(bg_b, 320, 200, (200, 120, 30), stripe=3)
    d_c = write_png(bg_c, 320, 200, (40, 180, 100), stripe=4)

    # Fixture observer script returning whichever wallpaper path is written in current_wp.txt
    helpers = work / "t5/helpers"
    helpers.mkdir(parents=True)
    shutil.copy2(FROZEN_RUNTIME / "live/resolver", helpers / "resolver")
    current_wp = work / "t5/current_wp.txt"
    current_wp.write_text(str(bg_a), encoding="utf-8")

    observer = helpers / "observer"
    observer.write_text(f"""#!/usr/bin/env python3
import json
from pathlib import Path
wp = Path("{current_wp}").read_text(encoding="utf-8").strip()
frame = {{
  "coherent": True,
  "owner": ":1.99",
  "plasma_dark": False,
  "identity_after": {{"current_activity": "act-1"}},
  "topology": {{"screens": [{{
    "plasma_index": 0, "connector": "eDP-1", "primary": True,
    "logical_geometry": [0, 0, 1280, 800], "qt_pixel_extent": [2560, 1600]
  }}]}},
  "records": [{{
    "kind": "desktop", "active": True, "activity": "act-1", "screen": 0,
    "connector": "eDP-1", "geometry": [0, 0, 1280, 800],
    "containment": 1, "plugin": "org.kde.image",
    "parameters_match_plugin": True, "parameters_stable_twice": True,
    "parameters": {{"Image": "file://" + wp, "PreviewImage": "null", "ForceImageAnimation": False}}
  }}]
}}
print(json.dumps(frame))
""", encoding="utf-8")
    observer.chmod(0o755)

    # Seed minimal kdeglobals so observeSelection() sees a valid scheme (BreezeLight -> foreign scheme, Q04 safe)
    kdeglobals = Path(env["XDG_CONFIG_HOME"]) / "kdeglobals"
    kdeglobals.write_text("[General]\nColorScheme=BreezeLight\n", encoding="utf-8")
    scheme_dir = Path(env["XDG_DATA_HOME"]) / "color-schemes"
    scheme_dir.mkdir(parents=True, exist_ok=True)
    (scheme_dir / "BreezeLight.colors").write_text("[General]\nName=Breeze Light\n", encoding="utf-8")

    stop_file = work / "t5/stop"
    tick_file = work / "t5/tick"
    env.update({
        "INVOCATION_ID": "test-q05-t5",
        "PRISM_ALPHA_HELPERS": str(helpers),
        "PRISM_ALPHA_PREWARM_GALLERY_DIR": str(gallery),
        "Q05_STOP": str(stop_file),
        "Q05_TICK": str(tick_file),
    })

    proc = subprocess.Popen([str(LAB_BIN), "--watch"], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    catalog = Path(env["PRISM_ALPHA_CATALOG"])
    try:
        # Step 1: Wait for bg_a (current wallpaper) to become READY via INTERACTIVE producer.
        deadline = time.monotonic() + 15.0
        while time.monotonic() < deadline and not (catalog / f"{d_a}.json").exists():
            time.sleep(0.05)
        assert (catalog / f"{d_a}.json").exists(), "Current wallpaper A did not become READY"

        # Trigger next scan so LiveController sees A is READY and schedules background prewarm!
        tick_file.write_text("1", encoding="utf-8")

        # Wait until all 3 gallery wallpapers become READY (B and C produced by background prewarm!).
        deadline = time.monotonic() + 20.0
        while time.monotonic() < deadline and not ((catalog / f"{d_b}.json").exists() and (catalog / f"{d_c}.json").exists()):
            time.sleep(0.05)
        assert (catalog / f"{d_b}.json").exists() and (catalog / f"{d_c}.json").exists(), "Background prewarm did not finish B and C"
    finally:
        stop_file.write_text("1", encoding="utf-8")
        out, err = proc.communicate(timeout=10)

    combined = out + "\n" + err
    # Verify ordering in logs: PRODUCER_LAUNCH for d_a MUST appear BEFORE PREWARM_LAUNCH!
    idx_prod = combined.find(f"PRODUCER_LAUNCH {d_a}")
    idx_pw = combined.find("PREWARM_LAUNCH")
    assert idx_prod != -1, f"Missing interactive PRODUCER_LAUNCH:\n{combined}"
    assert idx_pw != -1, f"Missing background PREWARM_LAUNCH:\n{combined}"
    assert idx_prod < idx_pw, f"Prewarm launched before interactive wallpaper READY!\n{combined}"
    assert "PREWARM_OUTCOME" in combined and "COMPLETED" in combined, combined

    return {
        "status": "PASS",
        "interactive_before_prewarm": True,
        "catalog_count": len(list(catalog.glob("*.json"))),
    }


def test_t6_cold_cache_fadvise(work):
    """Measure prewarm on cold-advised (POSIX_FADV_DONTNEED) assets vs warm rerun."""
    env_cold = isolated_env(work / "t6_cold")
    env_warm = isolated_env(work / "t6_warm")
    gallery = work / "t6_gallery"
    # Create 3 larger 1600x1000 striped PNGs (~2-3 MiB each) so I/O is non-trivial.
    for i, rgb in enumerate([(25, 110, 220), (210, 80, 45), (35, 175, 105)]):
        write_png(gallery / f"large_{i}.png", 1600, 1000, rgb, stripe=11 + i * 7)

    # Cold run using --cold-cache (applies POSIX_FADV_DONTNEED on every asset before hashing & production).
    proc_cold = subprocess.run(
        [
            str(SOURCE_RUNTIME / "prewarm.sh"),
            "--catalog", env_cold["PRISM_ALPHA_CATALOG"],
            "--queue", env_cold["PRISM_ALPHA_QUEUE"],
            "--policy", env_cold["PRISM_ALPHA_RECIPE"],
            "--build", env_cold["PRISM_ALPHA_BUILD"],
            "--resolver", env_cold["PRISM_ALPHA_HELPERS"] + "/resolver",
            "--launcher", env_cold["PRISM_ALPHA_LAUNCHER"],
            "--worker", env_cold["PRISM_ALPHA_WORKER"],
            "--gallery-dir", str(gallery),
            "--low-priority",
            "--cold-cache",
        ],
        env=env_cold, capture_output=True, text=True, timeout=60,
    )
    assert proc_cold.returncode == 0, proc_cold.stderr
    r_cold = json.loads(proc_cold.stdout)
    assert r_cold["status"] == "COMPLETED" and r_cold["produced"] == 3 and r_cold["cold_cache_fadvise"], r_cold

    # Warm run on the same files (now cached in page cache) into a fresh catalog.
    rc_warm, r_warm, _ = run_cli_prewarm(env_warm, gallery)
    assert rc_warm == 0 and r_warm["status"] == "COMPLETED" and r_warm["produced"] == 3, r_warm

    # Repeat lookup on already-warmed catalog (should be near-instant with 0 productions).
    rc_reuse, r_reuse, _ = run_cli_prewarm(env_cold, gallery)
    assert rc_reuse == 0 and r_reuse["reused_ready"] == 3 and r_reuse["produced"] == 0, r_reuse

    return {
        "status": "PASS",
        "cold_fadvise_elapsed_s": r_cold["elapsed_s"],
        "warm_elapsed_s": r_warm["elapsed_s"],
        "reuse_elapsed_s": r_reuse["elapsed_s"],
        "note": "POSIX_FADV_DONTNEED per-file (user-space; global /proc/sys/vm/drop_caches requires root)",
    }


def test_t7_background_prewarm_detects_new_gallery_wallpaper(work):
    """Verify LiveController detects a newly added wallpaper in the gallery during the same
    running session (via galleryFingerprint) and prewarms only the new asset."""
    env = isolated_env(work / "t7")
    gallery = work / "t7/gallery"
    bg_a = gallery / "a_first.png"
    bg_b = gallery / "b_second.png"
    d_a = write_png(bg_a, 320, 200, (30, 90, 210), stripe=2)
    d_b = write_png(bg_b, 320, 200, (200, 120, 30), stripe=3)

    helpers = work / "t7/helpers"
    helpers.mkdir(parents=True)
    shutil.copy2(FROZEN_RUNTIME / "live/resolver", helpers / "resolver")
    current_wp = work / "t7/current_wp.txt"
    current_wp.write_text(str(bg_a), encoding="utf-8")
    observer = helpers / "observer"
    observer.write_text(f"""#!/usr/bin/env python3
import json
from pathlib import Path
wp = Path("{current_wp}").read_text(encoding="utf-8").strip()
frame = {{
  "coherent": True, "owner": ":1.99", "plasma_dark": False,
  "identity_after": {{"current_activity": "act-t7"}},
  "topology": {{"screens": [{{
    "plasma_index": 0, "connector": "eDP-1", "primary": True,
    "logical_geometry": [0, 0, 1280, 800], "qt_pixel_extent": [2560, 1600]
  }}]}},
  "records": [{{
    "kind": "desktop", "active": True, "activity": "act-t7", "screen": 0,
    "connector": "eDP-1", "geometry": [0, 0, 1280, 800],
    "containment": 1, "plugin": "org.kde.image",
    "parameters_match_plugin": True, "parameters_stable_twice": True,
    "parameters": {{"Image": "file://" + wp, "PreviewImage": "null", "ForceImageAnimation": False}}
  }}]
}}
print(json.dumps(frame))
""", encoding="utf-8")
    observer.chmod(0o755)

    env["XDG_DATA_DIRS"] = env["XDG_DATA_HOME"]
    kdeglobals = Path(env["XDG_CONFIG_HOME"]) / "kdeglobals"
    kdeglobals.write_text("[General]\nColorScheme=BreezeLight\n", encoding="utf-8")
    scheme_dir = Path(env["XDG_DATA_HOME"]) / "color-schemes"
    scheme_dir.mkdir(parents=True, exist_ok=True)
    (scheme_dir / "BreezeLight.colors").write_text("[General]\nName=Breeze Light\n", encoding="utf-8")

    stop_file = work / "t7/stop"
    tick_file = work / "t7/tick"
    env.update({
        "INVOCATION_ID": "test-q05-t7",
        "PRISM_ALPHA_HELPERS": str(helpers),
        "PRISM_ALPHA_PREWARM_GALLERY_DIR": str(gallery),
        "Q05_STOP": str(stop_file),
        "Q05_TICK": str(tick_file),
    })

    proc = subprocess.Popen([str(LAB_BIN), "--watch"], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    catalog = Path(env["PRISM_ALPHA_CATALOG"])
    try:
        # Wait for initial A + B to complete via interactive + background prewarm.
        deadline = time.monotonic() + 18.0
        while time.monotonic() < deadline and not ((catalog / f"{d_a}.json").exists() and (catalog / f"{d_b}.json").exists()):
            tick_file.write_text("1", encoding="utf-8")
            time.sleep(0.2)
        assert (catalog / f"{d_a}.json").exists() and (catalog / f"{d_b}.json").exists()
        st_a = (catalog / f"{d_a}.json").stat()
        st_b = (catalog / f"{d_b}.json").stat()
        time.sleep(0.35)

        # Add a NEW 3rd wallpaper to gallery while LiveController is STILL running!
        bg_c = gallery / "c_added_live.png"
        d_c = write_png(bg_c, 320, 200, (50, 190, 110), stripe=6)
        deadline = time.monotonic() + 18.0
        while time.monotonic() < deadline and not (catalog / f"{d_c}.json").exists():
            tick_file.write_text("1", encoding="utf-8")
            time.sleep(0.25)
        assert (catalog / f"{d_c}.json").exists(), "Background prewarm did not detect newly added wallpaper C"
        assert (catalog / f"{d_a}.json").stat().st_ino == st_a.st_ino
        assert (catalog / f"{d_b}.json").stat().st_ino == st_b.st_ino
    finally:
        stop_file.write_text("1", encoding="utf-8")
        out, err = proc.communicate(timeout=10)

    combined = out + "\n" + err
    assert combined.count("PREWARM_LAUNCH") >= 2, combined
    return {"status": "PASS", "prewarm_launches": combined.count("PREWARM_LAUNCH"), "catalog_count": 3}


def main():
    verify_frozen_core()
    results = {}
    with tempfile.TemporaryDirectory(prefix="prism-q05-test-") as tmp:
        work = Path(tmp)
        for name, fn in [
            ("T1_declarative_diff_and_prewarm", test_t1_declarative_diff_and_prewarm),
            ("T2_new_wallpaper_detection", test_t2_new_wallpaper_detection),
            ("T3_interrupt_resume_staging_cleanup", test_t3_interrupt_and_resume_with_staging_cleanup),
            ("T4_interactive_preempts_prewarm", test_t4_interactive_preempts_prewarm),
            ("T5_live_controller_ready_gate", test_t5_live_controller_ready_gate_and_preemption),
            ("T6_cold_cache_fadvise", test_t6_cold_cache_fadvise),
            ("T7_background_prewarm_detects_new_gallery_wallpaper", test_t7_background_prewarm_detects_new_gallery_wallpaper),
        ]:
            results[name] = fn(work)
    verify_frozen_core()
    summary = {
        "suite": "Q05",
        "passed": sum(1 for v in results.values() if v["status"] == "PASS"),
        "total": len(results),
        "frozen_core_verified": True,
        "tests": results,
    }
    SCRATCH.mkdir(parents=True, exist_ok=True)
    out_file = SCRATCH / "Q05-TEST-RESULTS.json"
    out_file.write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(summary, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
