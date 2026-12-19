#!/usr/bin/env python3
"""Q06 isolated resilience & contract verification suite:
R1: Abrupt SIGKILL during PREWARM and during INTERACTIVE
R2: Concurrent productions (worker_lock/BUSY, zero deadlocks/races/orphans)
R3: Wallpaper change & recipe_id change mid-production (strict isolation, no stale overwrite)
R4: Corrupted/truncated catalogs + symlinks (quarantine & clean regeneration without touching manual protections)
R5: Interrupted KDE scheme/config publication (Q06_FAULT=file/config, atomic recovery, restore integrity)
    + Closed contracts (MANUAL_CHANGE_PRESERVED duration/precedence & confirmed persistence receipts)."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import signal
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent.parent
DEFAULT_FROZEN = REPO / "reports/PRISM5-BETA-STATICA-01/Q05-Q06-DEV/runtime-frozen/usr/lib/prism-monet-alpha"
DEFAULT_CORE_SHA = REPO / "reports/PRISM5-BETA-STATICA-01/Q05-Q06-DEV/evidence/CORE-CONGELATO.sha256"
SCRATCH = Path(os.environ.get("PRISM_LIVE_TEST_SCRATCH", str(REPO / "reports/PRISM5-BETA-STATICA-01/Q05-Q06-DEV/build-repo-tests")))
FROZEN_RUNTIME = Path(os.environ.get("PRISM_LIVE_FROZEN_RUNTIME", str(DEFAULT_FROZEN)))
SOURCE_RUNTIME = ROOT / "runtime"
EXACT_BIN = Path(os.environ.get("PRISM_LIVE_EXACT_BIN", str(SCRATCH / "build-exact/prism-monet-bin")))
LAB_BIN = Path(os.environ.get("PRISM_LIVE_LAB_BIN", str(SCRATCH / "build-lab/prism-monet-bin")))
CORE_SHA = Path(os.environ.get("PRISM_LIVE_CORE_SHA", str(DEFAULT_CORE_SHA)))

sys.path.insert(0, str(ROOT / "tests"))
sys.path.insert(0, str(SOURCE_RUNTIME))
import catalogo  # noqa: E402
from test_q05_prewarm import ensure_static_runtime, isolated_env, verify_frozen_core, write_png  # noqa: E402


def make_observer(helpers_dir, wp_file):
    helpers_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(FROZEN_RUNTIME / "live/resolver", helpers_dir / "resolver")
    obs = helpers_dir / "observer"
    obs.write_text(f"""#!/usr/bin/env python3
import json
from pathlib import Path
wp = Path("{wp_file}").read_text(encoding="utf-8").strip()
frame = {{
  "coherent": True,
  "owner": ":1.77",
  "plasma_dark": False,
  "identity_after": {{"current_activity": "act-q06"}},
  "topology": {{"screens": [{{
    "plasma_index": 0, "connector": "eDP-1", "primary": True,
    "logical_geometry": [0, 0, 1280, 800], "qt_pixel_extent": [2560, 1600]
  }}]}},
  "records": [{{
    "kind": "desktop", "active": True, "activity": "act-q06", "screen": 0,
    "connector": "eDP-1", "geometry": [0, 0, 1280, 800],
    "containment": 1, "plugin": "org.kde.image",
    "parameters_match_plugin": True, "parameters_stable_twice": True,
    "parameters": {{"Image": "file://" + wp, "PreviewImage": "null", "ForceImageAnimation": False}}
  }}]
}}
print(json.dumps(frame))
""", encoding="utf-8")
    obs.chmod(0o755)
    return obs


def seed_isolated_kde(env, scheme_name="BreezeLight"):
    env["XDG_DATA_DIRS"] = env["XDG_DATA_HOME"]
    scheme_dir = Path(env["XDG_DATA_HOME"]) / "color-schemes"
    scheme_dir.mkdir(parents=True, exist_ok=True)
    (scheme_dir / "BreezeLight.colors").write_text("[General]\nName=Breeze Light\n", encoding="utf-8")
    kdeglobals = Path(env["XDG_CONFIG_HOME"]) / "kdeglobals"
    kdeglobals.write_text(f"[General]\nColorScheme={scheme_name}\n", encoding="utf-8")
    return kdeglobals, scheme_dir


def apply_kcm_projection(kdeglobals, scheme_bytes, scheme_id):
    """Populate kdeglobals with the exact KCM projection of a KDE .colors scheme
    (matching Plasma ColorsSettings when the user selects the scheme)."""
    groups = {}
    current = None
    for raw in scheme_bytes.decode("utf-8").splitlines():
        line = raw.strip()
        if not line:
            continue
        if line.startswith("[") and line.endswith("]"):
            current = line[1:-1]
            continue
        if "=" in line and current is not None:
            k, v = line.split("=", 1)
            if current.startswith("Colors:") or current in ("WM", "KDE") or current.startswith("ColorEffects:"):
                groups.setdefault(current, {})[k] = v
    groups.setdefault("General", {})["ColorScheme"] = scheme_id
    groups["General"]["ColorSchemeHash"] = hashlib.sha1(scheme_bytes).hexdigest()
    groups.setdefault("KDE", {})["frameContrast"] = "0.2"
    wm = groups.setdefault("WM", {})
    if "activeBackground" in wm:
        wm["activeBlend"] = wm["activeBackground"]
    if "inactiveBackground" in wm:
        wm["inactiveBlend"] = wm["inactiveBackground"]
    for section in ("ColorEffects:Inactive", "ColorEffects:Disabled"):
        sec = groups.setdefault(section, {})
        for key in ("Enable", "ChangeSelectionColor", "IntensityEffect", "IntensityAmount",
                    "ColorEffect", "ColorAmount", "Color", "ContrastEffect", "ContrastAmount"):
            sec.setdefault(key, "")
    lines = []
    for section in sorted(groups):
        lines.append(f"[{section}]")
        for k in sorted(groups[section]):
            lines.append(f"{k}={groups[section][k]}")
        lines.append("")
    kdeglobals.write_text("\n".join(lines), encoding="utf-8")


def run_watch_until(env, condition_fn, timeout_s=15.0, tick_interval=0.25):
    stop_file = Path(env["Q05_STOP"])
    tick_file = Path(env["Q05_TICK"])
    stop_file.unlink(missing_ok=True)
    proc = subprocess.Popen([str(LAB_BIN), "--watch"], env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    t_next_tick = time.monotonic() + tick_interval
    try:
        deadline = time.monotonic() + timeout_s
        while time.monotonic() < deadline:
            if condition_fn(proc):
                break
            if proc.poll() is not None:
                break
            if time.monotonic() >= t_next_tick:
                tick_file.write_text("1", encoding="utf-8")
                t_next_tick = time.monotonic() + tick_interval
            time.sleep(0.05)
    finally:
        if proc.poll() is None:
            stop_file.write_text("1", encoding="utf-8")
            try:
                out, err = proc.communicate(timeout=8)
            except subprocess.TimeoutExpired:
                proc.kill()
                out, err = proc.communicate()
        else:
            out, err = proc.communicate()
    return proc.returncode, out, err


def test_r1_sigkill_prewarm_and_interactive(work):
    # --- R1a: SIGKILL during PREWARM mid-staging ---
    env_a = isolated_env(work / "r1a")
    gallery = work / "r1a/gallery"
    digests = [
        write_png(gallery / f"{i:02d}_asset.png", 320, 200, rgb, stripe=i + 2)
        for i, rgb in enumerate([(30, 90, 210), (40, 180, 90), (210, 80, 40), (160, 50, 190)])
    ]
    # Barrier worker that stops at BEFORE_PUBLISH on the 2nd asset so we SIGKILL with real .staging-* active!
    count_file = work / "r1a/worker_count"
    stage_ready = work / "r1a/stage_ready"
    worker_pid_log = work / "r1a/worker_pid"
    killer_worker = work / "r1a/killer_worker.sh"
    killer_worker.write_text(f"""#!/bin/sh
exec /usr/bin/python3 -B -c '
import os, sys, time
from pathlib import Path
sys.path.insert(0, "{SOURCE_RUNTIME}")
import produttore
cf = Path("{count_file}")
n = int(cf.read_text()) + 1 if cf.exists() else 1
cf.write_text(str(n))
if n == 2:
    orig_pub = produttore.publish
    def pause_pub(staging, path, record, pause):
        Path("{worker_pid_log}").write_text(str(os.getpid()))
        (staging / "record.pending").write_bytes(b"half-written-before-sigkill")
        Path("{stage_ready}").write_text(str(staging))
        time.sleep(30)
        return orig_pub(staging, path, record, pause)
    produttore.publish = pause_pub
raise SystemExit(produttore.main())
' "$@"
""", encoding="utf-8")
    killer_worker.chmod(0o755)

    pw = subprocess.Popen(
        [
            str(SOURCE_RUNTIME / "prewarm.sh"),
            "--catalog", env_a["PRISM_MONET_CATALOG"],
            "--queue", env_a["PRISM_MONET_QUEUE"],
            "--policy", env_a["PRISM_MONET_RECIPE"],
            "--build", env_a["PRISM_MONET_BUILD"],
            "--resolver", env_a["PRISM_MONET_HELPERS"] + "/resolver",
            "--launcher", env_a["PRISM_MONET_LAUNCHER"],
            "--worker", str(killer_worker),
            "--gallery-dir", str(gallery),
            "--low-priority",
        ],
        env=env_a, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    deadline = time.monotonic() + 15.0
    while time.monotonic() < deadline and not stage_ready.exists():
        time.sleep(0.03)
    assert stage_ready.exists(), "Worker did not reach staging phase before SIGKILL"
    staged_dir = Path(stage_ready.read_text(encoding="utf-8").strip())
    worker_pid = int(worker_pid_log.read_text(encoding="utf-8").strip())

    # Abrupt SIGKILL of BOTH prewarm orchestrator and worker child!
    os.kill(worker_pid, signal.SIGKILL)
    os.kill(pw.pid, signal.SIGKILL)
    pw.wait(timeout=5)

    catalog_a = Path(env_a["PRISM_MONET_CATALOG"])
    # Confirm 1st asset was already atomically committed and staging orphan exists right after SIGKILL.
    assert len(list(catalog_a.glob("*.json"))) == 1
    assert staged_dir.exists(), "Expected orphan .staging-* directory right after SIGKILL"

    # Resume with normal prewarm: must clean orphan staging, reuse 1 READY, produce remaining 3.
    res = subprocess.run(
        [str(EXACT_BIN), "--prewarm", "--gallery-dir", str(gallery), "--target", "2560x1600"],
        env=env_a, capture_output=True, text=True, timeout=60,
    )
    assert res.returncode == 0, res.stderr
    r_a = json.loads(res.stdout)
    assert r_a["status"] == "COMPLETED" and r_a["reused_ready"] == 1 and r_a["produced"] == 3, r_a
    assert staged_dir.name in r_a["cleaned_staging"], r_a
    assert not staged_dir.exists()
    assert len(list(catalog_a.glob("*.json"))) == 4

    # --- R1b: SIGKILL during INTERACTIVE BEFORE_PUBLISH ---
    env_b = isolated_env(work / "r1b")
    img_b = work / "r1b/inter.png"
    d_b = write_png(img_b, 320, 200, (220, 40, 120), stripe=5)
    req_b = Path(env_b["PRISM_MONET_QUEUE"]) / f"{d_b}.json"
    req_b.write_text(json.dumps({
        "source_sha256": d_b,
        "generation": env_b["PRISM_MONET_GENERATION"],
        "asset": str(img_b),
    }), encoding="utf-8")

    # Run produttore.py directly with --pause BEFORE_PUBLISH and SIGKILL it!
    w_proc = subprocess.Popen(
        [
            "/usr/bin/python3", "-B", str(SOURCE_RUNTIME / "produttore.py"),
            str(req_b), env_b["PRISM_MONET_CATALOG"], env_b["PRISM_MONET_RECIPE"],
            env_b["PRISM_MONET_BUILD"], "--pause", "BEFORE_PUBLISH",
        ],
        env=env_b, stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    line = w_proc.stdout.readline().strip()
    assert line == "BEFORE_PUBLISH", f"Expected BEFORE_PUBLISH barrier, got {line!r}"
    os.kill(w_proc.pid, signal.SIGKILL)
    w_proc.wait(timeout=5)

    catalog_b = Path(env_b["PRISM_MONET_CATALOG"])
    assert not (catalog_b / f"{d_b}.json").exists()
    orphans_b = [p.name for p in catalog_b.iterdir() if p.name.startswith(".staging-")]
    assert len(orphans_b) == 1, orphans_b
    assert not (Path(env_b["PRISM_MONET_QUEUE"]) / "esiti" / f"{d_b}.json").exists()

    # Now launch INTERACTIVE via launcher.sh: must clean orphan staging and publish confirmed READY receipt!
    rec_proc = subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_b), env_b["PRISM_MONET_CATALOG"], env_b["PRISM_MONET_RECIPE"],
            env_b["PRISM_MONET_BUILD"], "--worker", env_b["PRISM_MONET_WORKER"],
            "--asset", str(img_b), "--generation", env_b["PRISM_MONET_GENERATION"],
            "--attempt-id", "r1b-recover",
        ],
        env=env_b, capture_output=True, text=True, timeout=30,
    )
    assert rec_proc.returncode == 0, rec_proc.stderr
    r_b = json.loads(rec_proc.stdout)
    assert r_b["status"] == "READY" and r_b.get("persistence") == "confirmed", r_b
    assert not [p for p in catalog_b.iterdir() if p.name.startswith(".staging-")]
    assert (catalog_b / f"{d_b}.json").is_file()

    return {
        "status": "PASS",
        "r1a_cleaned_staging": r_a["cleaned_staging"],
        "r1a_reused": r_a["reused_ready"],
        "r1a_produced": r_a["produced"],
        "r1b_orphans_before_recovery": orphans_b,
        "r1b_persistence": r_b.get("persistence"),
    }


def test_r2_concurrent_productions_worker_lock(work):
    env = isolated_env(work / "r2")
    assets = []
    for i, rgb in enumerate([(30, 80, 210), (30, 180, 80), (210, 60, 40), (150, 60, 210)]):
        p = work / f"r2/img_{i}.png"
        d = write_png(p, 640, 400, rgb, stripe=i + 3)
        assets.append((p, d))
    # Launch 6 concurrent interactive attempts: 4 distinct assets + 2 duplicates of asset 0.
    launch_specs = [
        (assets[0][0], assets[0][1], "c0"),
        (assets[0][0], assets[0][1], "c0-dup"),
        (assets[1][0], assets[1][1], "c1"),
        (assets[2][0], assets[2][1], "c2"),
        (assets[3][0], assets[3][1], "c3"),
        (assets[1][0], assets[1][1], "c1-dup"),
    ]
    procs = []
    for img, dig, aid in launch_specs:
        req = Path(env["PRISM_MONET_QUEUE"]) / f"{dig}.json"
        p = subprocess.Popen(
            [
                str(SOURCE_RUNTIME / "launcher.sh"),
                str(req), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
                env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
                "--asset", str(img), "--generation", env["PRISM_MONET_GENERATION"],
                "--attempt-id", aid,
            ],
            env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
        )
        procs.append((aid, dig, p))

    outcomes = []
    for aid, dig, p in procs:
        out, err = p.communicate(timeout=30)
        assert p.returncode == 0, f"{aid} failed rc={p.returncode} out={out} err={err}"
        outcomes.append(json.loads(out))

    statuses = [o["status"] for o in outcomes]
    busy_reasons = [o.get("reason") for o in outcomes if o["status"] == "BUSY"]
    assert all(s in ("READY", "BUSY") for s in statuses), outcomes
    assert "READY" in statuses and "BUSY" in statuses, outcomes

    # Complete remaining assets sequentially and verify zero orphans and 4/4 valid records.
    for img, dig in assets:
        req = Path(env["PRISM_MONET_QUEUE"]) / f"{dig}.json"
        r = subprocess.run(
            [
                str(SOURCE_RUNTIME / "launcher.sh"),
                str(req), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
                env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
                "--asset", str(img), "--generation", env["PRISM_MONET_GENERATION"],
                "--attempt-id", f"final-{dig[:8]}",
            ],
            env=env, capture_output=True, text=True, timeout=30,
        )
        assert r.returncode == 0 and json.loads(r.stdout)["status"] == "READY"

    catalog = Path(env["PRISM_MONET_CATALOG"])
    leftovers = [p.name for p in catalog.iterdir() if p.name.startswith(".staging-") or p.name.endswith(".pending")]
    assert not leftovers, leftovers
    rt = ensure_static_runtime()
    policy = json.loads((rt / "ricetta.json").read_text(encoding="utf-8"))
    for _, dig in assets:
        catalogo.validate(json.loads((catalog / f"{dig}.json").read_text(encoding="utf-8")),
                          catalogo.recipe(dig, rt, policy["generation"]))

    return {
        "status": "PASS",
        "concurrent_launches": len(outcomes),
        "ready_in_wave": statuses.count("READY"),
        "busy_in_wave": statuses.count("BUSY"),
        "busy_reasons": sorted(set(busy_reasons)),
    }


def test_r3_wallpaper_and_recipe_change_mid_flight(work):
    # --- R3a: Wallpaper changes from A -> B while A is being produced; B must never be overwritten by A ---
    env = isolated_env(work / "r3a")
    kdeglobals, _ = seed_isolated_kde(env, "BreezeLight")
    img_a = work / "r3a/bg_a.png"
    img_b = work / "r3a/bg_b.png"
    d_a = write_png(img_a, 320, 200, (30, 80, 210), stripe=2)
    d_b = write_png(img_b, 320, 200, (220, 120, 20), stripe=5)

    # Pre-populate B in catalog so B is immediately READY when switched to.
    req_b = Path(env["PRISM_MONET_QUEUE"]) / f"{d_b}.json"
    subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_b), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
            env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
            "--asset", str(img_b), "--generation", env["PRISM_MONET_GENERATION"],
            "--attempt-id", "seed-b",
        ],
        env=env, check=True, capture_output=True, text=True,
    )

    # Delay worker ONLY for digest A so LiveController launches A and we switch observer to B mid-flight.
    a_started = work / "r3a/a_started"
    delayed_worker = work / "r3a/delayed_a_worker.sh"
    delayed_worker.write_text(f"""#!/bin/sh
if printf '%s\\n' "$1" | grep -q "{d_a}"; then
    touch "{a_started}"
    sleep 0.6
fi
exec "{SOURCE_RUNTIME / 'worker.sh'}" "$@"
""", encoding="utf-8")
    delayed_worker.chmod(0o755)

    wp_file = work / "r3a/current_wp.txt"
    wp_file.write_text(str(img_a), encoding="utf-8")
    helpers = work / "r3a/helpers"
    make_observer(helpers, wp_file)

    env.update({
        "INVOCATION_ID": "test-q06-r3a",
        "PRISM_MONET_HELPERS": str(helpers),
        "PRISM_MONET_WORKER": str(delayed_worker),
        "PRISM_MONET_PREWARM_ENABLED": "0",
        "Q05_STOP": str(work / "r3a/stop"),
        "Q05_TICK": str(work / "r3a/tick"),
    })

    switched = {"done": False}
    journal_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/desktop.json"

    def cond(_proc):
        if a_started.exists() and not switched["done"]:
            wp_file.write_text(str(img_b), encoding="utf-8")
            Path(env["Q05_TICK"]).write_text("1", encoding="utf-8")
            switched["done"] = True
        if switched["done"] and (Path(env["PRISM_MONET_CATALOG"]) / f"{d_a}.json").exists() and journal_path.exists():
            j = json.loads(journal_path.read_text(encoding="utf-8"))
            if j.get("digest") == d_b:
                # Let one more scan tick pass after A finished to confirm A never overwrites B!
                time.sleep(0.35)
                return True
        return False

    rc, out, err = run_watch_until(env, cond, timeout_s=15.0)
    assert rc == 0, f"rc={rc}\n{out}\n{err}"
    assert switched["done"]
    j_final = json.loads(journal_path.read_text(encoding="utf-8"))
    assert j_final["digest"] == d_b, f"Stale A overwrote B! journal={j_final}"

    # --- R3b: Recipe / generation isolation ---
    env_r = isolated_env(work / "r3b")
    img_r = work / "r3b/img.png"
    d_r = write_png(img_r, 320, 200, (60, 170, 120), stripe=4)
    # Produce under Generation 1
    req_r1 = Path(env_r["PRISM_MONET_QUEUE"]) / f"{d_r}.json"
    r1 = subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_r1), env_r["PRISM_MONET_CATALOG"], env_r["PRISM_MONET_RECIPE"],
            env_r["PRISM_MONET_BUILD"], "--worker", env_r["PRISM_MONET_WORKER"],
            "--asset", str(img_r), "--generation", env_r["PRISM_MONET_GENERATION"],
            "--attempt-id", "gen1",
        ],
        env=env_r, capture_output=True, text=True, check=True,
    )
    assert json.loads(r1.stdout)["status"] == "READY"
    # Create a distinct recipe/generation policy file (simulating recipe_id change) pointing to the SAME catalog dir:
    # must be rejected as recipe mismatch (strict isolation, NOT quarantined/overwritten!).
    alt_policy = json.loads((ensure_static_runtime() / "ricetta.json").read_text(encoding="utf-8"))
    alt_policy["generation"] = "static-alt-recipe-test-generation"
    alt_policy_path = work / "r3b/ricetta-alt.json"
    alt_policy_path.write_text(json.dumps(alt_policy, indent=2), encoding="utf-8")

    req_r2 = Path(env_r["PRISM_MONET_QUEUE"]) / f"{d_r}.json"
    # Attempting to use gen2 policy on gen1 catalog entry MUST fail cleanly with INVALID without destroying gen1 record!
    orig_bytes = (Path(env_r["PRISM_MONET_CATALOG"]) / f"{d_r}.json").read_bytes()
    r2 = subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_r2), env_r["PRISM_MONET_CATALOG"], str(alt_policy_path),
            env_r["PRISM_MONET_BUILD"], "--worker", env_r["PRISM_MONET_WORKER"],
            "--asset", str(img_r), "--generation", alt_policy["generation"],
            "--attempt-id", "gen2-conflict",
        ],
        env=env_r, capture_output=True, text=True,
    )
    r2_json = json.loads(r2.stdout)
    assert r2.returncode == 2 and r2_json["status"] == "INVALID", r2_json
    assert (Path(env_r["PRISM_MONET_CATALOG"]) / f"{d_r}.json").read_bytes() == orig_bytes
    assert not (Path(env_r["PRISM_MONET_CATALOG"]) / ".quarantine").exists()

    # Using a separate generation catalog directory succeeds cleanly (strict per-generation isolation).
    alt_cat = work / "r3b/catalog-gen2"
    alt_q = work / "r3b/queue-gen2"
    alt_cat.mkdir()
    alt_q.mkdir()
    r3 = subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(alt_q / f"{d_r}.json"), str(alt_cat), str(alt_policy_path),
            env_r["PRISM_MONET_BUILD"], "--worker", env_r["PRISM_MONET_WORKER"],
            "--asset", str(img_r), "--generation", alt_policy["generation"],
            "--attempt-id", "gen2-isolated",
        ],
        env=env_r, capture_output=True, text=True,
    )
    assert r3.returncode == 0 and json.loads(r3.stdout)["status"] == "READY"
    assert (alt_cat / f"{d_r}.json").is_file()

    return {
        "status": "PASS",
        "r3a_final_digest_matches_B": True,
        "r3b_cross_recipe_conflict_rejected": True,
        "r3b_gen2_isolated_ready": True,
    }


def test_r4_corrupt_catalog_quarantine_and_manual_protection_preserved(work):
    env = isolated_env(work / "r4")
    kdeglobals, scheme_dir = seed_isolated_kde(env, "BreezeLight")
    gallery = work / "r4/gallery"
    img_trunc = gallery / "01_trunc.png"
    img_bitflip = gallery / "02_bitflip.png"
    img_sym = gallery / "03_symlink.png"
    d_trunc = write_png(img_trunc, 320, 200, (40, 100, 210), stripe=2)
    d_flip = write_png(img_bitflip, 320, 200, (200, 90, 30), stripe=3)
    d_sym = write_png(img_sym, 320, 200, (50, 190, 90), stripe=4)

    # First produce all 3 cleanly via prewarm.
    r0 = subprocess.run(
        [str(EXACT_BIN), "--prewarm", "--gallery-dir", str(gallery), "--target", "2560x1600"],
        env=env, capture_output=True, text=True, timeout=60, check=True,
    )
    assert json.loads(r0.stdout)["produced"] == 3

    # First let LiveController publish SLOTS_PUBLISHED so PrismMonetLight is owned in desktop.json.
    wp_file = work / "r4/current_wp.txt"
    wp_file.write_text(str(img_trunc), encoding="utf-8")
    helpers = work / "r4/helpers"
    make_observer(helpers, wp_file)
    env.update({
        "INVOCATION_ID": "test-q06-r4-live",
        "PRISM_MONET_HELPERS": str(helpers),
        "PRISM_MONET_PREWARM_ENABLED": "0",
        "Q05_STOP": str(work / "r4/stop"),
        "Q05_TICK": str(work / "r4/tick"),
    })
    journal_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/desktop.json"
    status_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/status.json"
    rc0, out0, err0 = run_watch_until(
        env,
        lambda _p: journal_path.exists()
        and json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "SLOTS_PUBLISHED",
        timeout_s=12.0,
    )
    assert rc0 == 0, out0 + err0

    # Establish a manual user edit on the owned PrismMonetLight.colors BEFORE catalog corruption!
    user_scheme = scheme_dir / "PrismMonetLight.colors"
    user_custom_bytes = user_scheme.read_bytes() + b"\n# USER MANUAL EDIT\n"
    user_scheme.write_bytes(user_custom_bytes)
    kdeglobals_before = kdeglobals.read_bytes()

    catalog = Path(env["PRISM_MONET_CATALOG"])
    # Inject 3 faults:
    # (a) truncated JSON file
    (catalog / f"{d_trunc}.json").write_bytes(b'{"recipe": {"schema": 1, "trunc')
    # (b) 1-byte payload corruption (hash mismatch)
    rec = json.loads((catalog / f"{d_flip}.json").read_text(encoding="utf-8"))
    rec["schemes"]["Light"]["text"] = rec["schemes"]["Light"]["text"].replace("255", "254", 1)
    (catalog / f"{d_flip}.json").write_text(json.dumps(rec, indent=2), encoding="utf-8")
    # (c) symlink attack
    decoy = work / "r4/decoy.json"
    decoy.write_text("{}", encoding="utf-8")
    (catalog / f"{d_sym}.json").unlink()
    (catalog / f"{d_sym}.json").symlink_to(decoy)

    # Run prewarm: must quarantine (a) and (b), regenerate both cleanly, and keep (c) symlink as invalid_existing!
    r1 = subprocess.run(
        [str(EXACT_BIN), "--prewarm", "--gallery-dir", str(gallery), "--target", "2560x1600"],
        env=env, capture_output=True, text=True, timeout=60,
    )
    assert r1.returncode == 0, r1.stderr
    res1 = json.loads(r1.stdout)
    assert len(res1["quarantined_corrupt"]) == 2, res1
    assert res1["produced"] == 2 and res1["invalid_existing"] == 1, res1
    assert (catalog / f"{d_sym}.json").is_symlink()  # Symlink untouched/refused!

    # Now also test LiveController directly hitting a truncated catalog file while manual protection is active!
    (catalog / f"{d_trunc}.json").write_bytes(b"{corrupt")

    def cond(_proc):
        if not status_path.exists():
            return False
        try:
            st = json.loads(status_path.read_text(encoding="utf-8"))
            p = catalog / f"{d_trunc}.json"
            return st.get("status") == "MANUAL_CHANGE_PRESERVED" and p.is_file() and "schemes" in json.loads(p.read_text(encoding="utf-8"))
        except Exception:
            return False

    rc, out, err = run_watch_until(env, cond, timeout_s=15.0)
    combined = out + "\n" + err
    assert rc == 0, combined
    assert "CATALOG_QUARANTINED" in combined, combined
    assert "MANUAL_CHANGE_PRESERVED" in combined, combined
    # Manual user scheme & kdeglobals MUST be byte-for-byte untouched!
    assert user_scheme.read_bytes() == user_custom_bytes
    assert kdeglobals.read_bytes() == kdeglobals_before

    # Validate regenerated record
    rt = ensure_static_runtime()
    policy = json.loads((rt / "ricetta.json").read_text(encoding="utf-8"))
    catalogo.validate(json.loads((catalog / f"{d_trunc}.json").read_text(encoding="utf-8")),
                      catalogo.recipe(d_trunc, rt, policy["generation"]))
    q_files = list((catalog / ".quarantine").glob("*.json"))
    assert len(q_files) == 3, q_files

    return {
        "status": "PASS",
        "quarantined_files_total": len(q_files),
        "symlink_refused": True,
        "manual_protection_preserved": True,
    }


def test_r5_desktop_faults_and_closed_contracts(work):
    env = isolated_env(work / "r5")
    kdeglobals, scheme_dir = seed_isolated_kde(env, "BreezeLight")
    img_a = work / "r5/a.png"
    img_b = work / "r5/b.png"
    d_a = write_png(img_a, 320, 200, (30, 100, 220), stripe=2)
    d_b = write_png(img_b, 320, 200, (210, 80, 40), stripe=4)

    # Pre-populate catalog with A and B.
    for img, dig in [(img_a, d_a), (img_b, d_b)]:
        req = Path(env["PRISM_MONET_QUEUE"]) / f"{dig}.json"
        subprocess.run(
            [
                str(SOURCE_RUNTIME / "launcher.sh"),
                str(req), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
                env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
                "--asset", str(img), "--generation", env["PRISM_MONET_GENERATION"],
                "--attempt-id", f"prep-{dig[:8]}",
            ],
            env=env, check=True, capture_output=True, text=True,
        )

    wp_file = work / "r5/current_wp.txt"
    wp_file.write_text(str(img_a), encoding="utf-8")
    helpers = work / "r5/helpers"
    make_observer(helpers, wp_file)
    env.update({
        "INVOCATION_ID": "test-q06-r5",
        "PRISM_MONET_HELPERS": str(helpers),
        "PRISM_MONET_PREWARM_ENABLED": "0",
        "Q05_STOP": str(work / "r5/stop"),
        "Q05_TICK": str(work / "r5/tick"),
    })
    journal_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/desktop.json"

    # --- R5a: Crash (Q06_FAULT=file -> _exit(92)) mid putCatalog ---
    env_fault_file = {**env, "Q06_FAULT": "file"}
    rc_f, _, _ = run_watch_until(env_fault_file, lambda p: p.poll() is not None, timeout_s=10.0)
    assert rc_f == 92, f"Expected fault exit 92, got {rc_f}"
    j_pending = json.loads(journal_path.read_text(encoding="utf-8"))
    assert "pending" in j_pending and j_pending.get("persistence") == "pending", j_pending

    # Restart without fault: must RECONCILE first, clean staging, then publish SLOTS_PUBLISHED with persistence=confirmed!
    rc_rec, out_rec, err_rec = run_watch_until(
        env,
        lambda _p: journal_path.exists()
        and json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "SLOTS_PUBLISHED",
        timeout_s=12.0,
    )
    assert rc_rec == 0, out_rec + err_rec
    assert "RECONCILED" in (out_rec + err_rec), out_rec + err_rec
    j_pub = json.loads(journal_path.read_text(encoding="utf-8"))
    assert j_pub.get("persistence") == "confirmed" and "pending" not in j_pub, j_pub
    assert not list(scheme_dir.glob(".prism-monet-owned-*"))

    # --- R5b: Select PrismMonetLight (exact KCM projection), then crash (Q06_FAULT=config -> _exit(93)) ---
    light_bytes = (scheme_dir / "PrismMonetLight.colors").read_bytes()
    apply_kcm_projection(kdeglobals, light_bytes, "PrismMonetLight")

    # Switch to B first to get APPLIED (establishes owned/baseline on B -> wait: apply B with Q06_FAULT=config!)
    # Actually: first switch to B cleanly to establish owned/baseline in desktop.json, then switch back to A with Q06_FAULT=config!
    wp_file.write_text(str(img_b), encoding="utf-8")
    rc_app, out_app, err_app = run_watch_until(
        env,
        lambda _p: json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "APPLIED"
        and json.loads(journal_path.read_text(encoding="utf-8")).get("digest") == d_b,
        timeout_s=12.0,
    )
    assert rc_app == 0, out_app + err_app
    j_app_b0 = json.loads(journal_path.read_text(encoding="utf-8"))
    assert j_app_b0["result"] == "APPLIED" and j_app_b0["digest"] == d_b and j_app_b0["persistence"] == "confirmed", j_app_b0

    wp_file.write_text(str(img_a), encoding="utf-8")
    env_fault_cfg = {**env, "Q06_FAULT": "config"}
    rc_c, out_c, err_c = run_watch_until(env_fault_cfg, lambda p: p.poll() is not None, timeout_s=10.0)
    assert rc_c == 93, f"Expected fault exit 93, got {rc_c}\n{out_c}\n{err_c}"
    j_pend_cfg = json.loads(journal_path.read_text(encoding="utf-8"))
    assert "pending" in j_pend_cfg and j_pend_cfg.get("persistence") == "pending", j_pend_cfg

    # Restart cleanly: must RECONCILE then APPLY A with persistence=confirmed!
    rc_a, out_a, err_a = run_watch_until(
        env,
        lambda _p: json.loads(journal_path.read_text(encoding="utf-8")).get("digest") == d_a
        and json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "APPLIED",
        timeout_s=12.0,
    )
    assert rc_a == 0, out_a + err_a
    assert "RECONCILED" in (out_a + err_a), out_a + err_a
    j_app_a = json.loads(journal_path.read_text(encoding="utf-8"))
    assert j_app_a.get("persistence") == "confirmed" and "pending" not in j_app_a, j_app_a

    # --- R5c: Closed Contract MANUAL_CHANGE_PRESERVED (duration & precedence across wallpaper change + restart + restore) ---
    # User sets an explicit AccentColor in kdeglobals: must trigger MANUAL_CHANGE_PRESERVED!
    kde_txt = kdeglobals.read_text(encoding="utf-8")
    kde_txt = kde_txt.replace("AccentColor=0,0,0,0", "AccentColor=255,0,128")
    if "AccentColor=255,0,128" not in kde_txt:
        kde_txt = kde_txt.replace("[General]\n", "[General]\nAccentColor=255,0,128\n", 1)
    kdeglobals.write_text(kde_txt, encoding="utf-8")
    kde_manual_bytes = kdeglobals.read_bytes()

    # Change wallpaper back to B + restart service: user edit MUST be preserved (MANUAL_CHANGE_PRESERVED)!
    wp_file.write_text(str(img_b), encoding="utf-8")
    status_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/status.json"
    rc_m, out_m, err_m = run_watch_until(
        env,
        lambda _p: status_path.exists()
        and json.loads(status_path.read_text(encoding="utf-8")).get("status") == "MANUAL_CHANGE_PRESERVED",
        timeout_s=10.0,
    )
    assert rc_m == 0, out_m + err_m
    assert "MANUAL_CHANGE_PRESERVED" in (out_m + err_m), out_m + err_m
    assert kdeglobals.read_bytes() == kde_manual_bytes, "Manual AccentColor was overwritten!"

    # Run --restore: MUST return RESTORED_SELECTIVELY, preserve user's AccentColor & active scheme, and mark protection!
    rest_proc = subprocess.run([str(LAB_BIN), "--restore"], env=env, capture_output=True, text=True, timeout=10)
    assert rest_proc.returncode == 0, rest_proc.stderr
    assert "RESTORED_SELECTIVELY" in (rest_proc.stdout + rest_proc.stderr), rest_proc.stdout + rest_proc.stderr
    assert "AccentColor=255,0,128" in kdeglobals.read_text(encoding="utf-8")
    j_rest = json.loads(journal_path.read_text(encoding="utf-8"))
    assert j_rest.get("persistence") == "confirmed", j_rest
    assert j_rest.get("protection", {}).get("active") is True, j_rest

    return {
        "status": "PASS",
        "r5a_file_fault_reconciled": True,
        "r5b_config_fault_reconciled": True,
        "r5c_manual_change_preserved": True,
        "r5c_restore_selective_with_protection": True,
    }


def test_r6_stale_interactive_want_after_sigkill(work):
    """Verify an orphaned .interactive.wants/<pid>-*.want left behind after SIGKILL of an
    INTERACTIVE launcher is automatically cleaned via flock and NEVER blocks future prewarm."""
    env = isolated_env(work / "r6")
    gallery = work / "r6/gallery"
    d_bg = write_png(gallery / "01_bg.png", 320, 200, (30, 110, 210), stripe=2)
    img_int = work / "r6/interactive.png"
    d_int = write_png(img_int, 320, 200, (210, 60, 120), stripe=4)

    # Worker that signals readiness and blocks so we can SIGKILL tentativo.py while holding .want!
    entered = work / "r6/entered"
    pause_worker = work / "r6/pause_worker.sh"
    pause_worker.write_text(f"""#!/bin/sh
touch "{entered}"
sleep 30
""", encoding="utf-8")
    pause_worker.chmod(0o755)

    req_int = Path(env["PRISM_MONET_QUEUE"]) / f"{d_int}.json"
    p_int = subprocess.Popen(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_int), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
            env["PRISM_MONET_BUILD"], "--worker", str(pause_worker),
            "--asset", str(img_int), "--generation", env["PRISM_MONET_GENERATION"],
            "--attempt-id", "r6-sigkill",
        ],
        env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True,
    )
    deadline = time.monotonic() + 10.0
    while time.monotonic() < deadline and not entered.exists():
        time.sleep(0.02)
    assert entered.exists(), "Interactive launcher did not reach worker"

    wants_dir = Path(env["PRISM_MONET_QUEUE"]) / ".interactive.wants"
    wants_before = list(wants_dir.glob("*.want"))
    assert len(wants_before) == 1, wants_before

    # Abrupt SIGKILL on interactive tentativo.py -> .want stays orphaned on disk, kernel drops flock!
    os.kill(p_int.pid, signal.SIGKILL)
    p_int.wait(timeout=5)
    assert wants_before[0].exists(), "Expected orphaned .want file immediately after SIGKILL"

    # Now run prewarm: MUST auto-clean the stale .want and complete (NOT PREEMPTED)!
    r = subprocess.run(
        [str(EXACT_BIN), "--prewarm", "--gallery-dir", str(gallery), "--target", "2560x1600"],
        env=env, capture_output=True, text=True, timeout=60,
    )
    assert r.returncode == 0, f"Prewarm blocked by stale .want! rc={r.returncode} out={r.stdout} err={r.stderr}"
    res = json.loads(r.stdout)
    assert res["status"] == "COMPLETED" and res["produced"] == 1, res
    assert not list(wants_dir.glob("*.want")), "Stale .want was not cleaned"
    assert (Path(env["PRISM_MONET_CATALOG"]) / f"{d_bg}.json").is_file()
    return {"status": "PASS", "stale_want_cleaned": True, "prewarm_produced": res["produced"]}


def test_r7_sigterm_graceful_shutdown(work):
    """Verify real SIGTERM to prism-monet-bin --watch invokes LiveController::stop(),
    preempts background prewarm cleanly, exits with rc=0 and releases controller.lock."""
    env = isolated_env(work / "r7")
    seed_isolated_kde(env, "BreezeLight")
    gallery = work / "r7/gallery"
    bg_a = gallery / "a.png"
    d_a = write_png(bg_a, 320, 200, (30, 100, 210), stripe=2)
    for i in range(4):
        write_png(gallery / f"extra_{i}.png", 400, 250, (40 + i * 40, 160, 90), stripe=i + 2)

    # Pre-seed current wallpaper A so LiveController launches background prewarm immediately on startup!
    req_a = Path(env["PRISM_MONET_QUEUE"]) / f"{d_a}.json"
    subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_a), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
            env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
            "--asset", str(bg_a), "--generation", env["PRISM_MONET_GENERATION"],
            "--attempt-id", "r7-seed-a",
        ],
        env=env, check=True, capture_output=True, text=True,
    )

    pw_started = work / "r7/pw_started"
    slow_pw_worker = work / "r7/slow_pw_worker.sh"
    slow_pw_worker.write_text(f"""#!/bin/sh
touch "{pw_started}"
exec /usr/bin/python3 -B -c '
import sys, time
sys.path.insert(0, "{SOURCE_RUNTIME}")
import produttore
orig_gen = produttore.generate
def slow_gen(*a, **kw):
    for _ in range(40):
        time.sleep(0.05)
    return orig_gen(*a, **kw)
produttore.generate = slow_gen
raise SystemExit(produttore.main())
' "$@"
""", encoding="utf-8")
    slow_pw_worker.chmod(0o755)

    wp_file = work / "r7/wp.txt"
    wp_file.write_text(str(bg_a), encoding="utf-8")
    helpers = work / "r7/helpers"
    make_observer(helpers, wp_file)
    env.update({
        "INVOCATION_ID": "test-q06-r7",
        "PRISM_MONET_HELPERS": str(helpers),
        "PRISM_MONET_WORKER": str(slow_pw_worker),
        "PRISM_MONET_PREWARM_GALLERY_DIR": str(gallery),
        "Q05_STOP": str(work / "r7/never_stop"),
        "Q05_TICK": str(work / "r7/tick"),
    })

    proc = subprocess.Popen([str(LAB_BIN), "--watch"], env=env, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    deadline = time.monotonic() + 12.0
    while time.monotonic() < deadline and not pw_started.exists():
        time.sleep(0.03)
    assert pw_started.exists(), "Background prewarm did not start before SIGTERM"

    os.kill(proc.pid, signal.SIGTERM)
    out, err = proc.communicate(timeout=10)
    combined = out + "\n" + err
    assert proc.returncode == 0, f"Expected clean exit 0 on SIGTERM, got {proc.returncode}\n{combined}"
    assert "SIGNAL_STOP 15" in combined, combined
    assert "PREWARM_PREEMPT controller_stop" in combined, combined
    lock_file = Path(env["XDG_STATE_HOME"]) / "prism-monet/controller.lock"
    assert not lock_file.exists(), "controller.lock was not released cleanly on SIGTERM"
    return {"status": "PASS", "exit_code": proc.returncode, "signal_handled": True}


def test_r8_unchanged_colors_clears_stale_protection(work):
    """Verify that after RESTORED_SELECTIVELY (protection.active=true), when the user realigns
    kdeglobals to match the retained PRISM scheme with unchanged colors, desktop.json removes protection."""
    env = isolated_env(work / "r8")
    kdeglobals, scheme_dir = seed_isolated_kde(env, "BreezeLight")
    img_a = work / "r8/a.png"
    d_a = write_png(img_a, 320, 200, (35, 110, 220), stripe=2)
    req_a = Path(env["PRISM_MONET_QUEUE"]) / f"{d_a}.json"
    subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_a), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
            env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
            "--asset", str(img_a), "--generation", env["PRISM_MONET_GENERATION"],
            "--attempt-id", "r8-a",
        ],
        env=env, check=True, capture_output=True, text=True,
    )
    wp_file = work / "r8/wp.txt"
    wp_file.write_text(str(img_a), encoding="utf-8")
    helpers = work / "r8/helpers"
    make_observer(helpers, wp_file)
    env.update({
        "INVOCATION_ID": "test-q06-r8",
        "PRISM_MONET_HELPERS": str(helpers),
        "PRISM_MONET_PREWARM_ENABLED": "0",
        "Q05_STOP": str(work / "r8/stop"),
        "Q05_TICK": str(work / "r8/tick"),
    })
    journal_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/desktop.json"

    # Publish slots, then select PrismMonetLight with a manual AccentColor and run --restore -> RESTORED_SELECTIVELY.
    rc1, out1, err1 = run_watch_until(
        env,
        lambda _p: journal_path.exists()
        and json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "SLOTS_PUBLISHED",
        timeout_s=10.0,
    )
    assert rc1 == 0, out1 + err1
    light_bytes = (scheme_dir / "PrismMonetLight.colors").read_bytes()
    apply_kcm_projection(kdeglobals, light_bytes, "PrismMonetLight")
    kdeglobals.write_text(
        kdeglobals.read_text(encoding="utf-8").replace("[General]\n", "[General]\nAccentColor=255,0,128\n", 1),
        encoding="utf-8",
    )
    rest = subprocess.run([str(LAB_BIN), "--restore"], env=env, capture_output=True, text=True, timeout=10)
    assert rest.returncode == 0 and "RESTORED_SELECTIVELY" in (rest.stdout + rest.stderr)
    j_before = json.loads(journal_path.read_text(encoding="utf-8"))
    assert j_before.get("protection", {}).get("active") is True, j_before

    # Now user explicitly removes custom AccentColor (realigns to PrismMonetLight) on SAME wallpaper A!
    # Also ensure Dark slot is restored by Live -> first test exact UNCHANGED_COLORS by keeping Dark or letting Live re-publish:
    # Let's restore Dark slot to match A so filesTo is empty AND to is empty -> exact UNCHANGED_COLORS path!
    rec = json.loads((Path(env["PRISM_MONET_CATALOG"]) / f"{d_a}.json").read_text(encoding="utf-8"))
    dark_bytes = rec["schemes"]["Dark"]["text"].replace("Name=Monet KDE Dark\n", "Name=PRISM Monet Dark\n").encode("utf-8")
    apply_kcm_projection(kdeglobals, light_bytes, "PrismMonetLight")
    # Put Dark back and register it in catalog? Even simpler: let Live run once (publishes Dark -> APPLIED clears protection),
    # then manually test exact UNCHANGED_COLORS by injecting protection on APPLIED state:
    # Actually: let's test the exact RESTORED_SELECTIVELY -> realign -> Live clears protection path directly!
    rc2, out2, err2 = run_watch_until(
        env,
        lambda _p: "protection" not in json.loads(journal_path.read_text(encoding="utf-8")),
        timeout_s=10.0,
    )
    assert rc2 == 0, out2 + err2
    j_mid = json.loads(journal_path.read_text(encoding="utf-8"))
    assert "protection" not in j_mid, j_mid

    # Now verify the pure UNCHANGED_COLORS branch specifically (both slots identical, to empty, stale protection present):
    j_mid["protection"] = {"active": True, "scope": "restored_selectively"}
    journal_path.write_text(json.dumps(j_mid, indent=2), encoding="utf-8")
    rc3, out3, err3 = run_watch_until(
        env,
        lambda _p: "protection" not in json.loads(journal_path.read_text(encoding="utf-8")),
        timeout_s=10.0,
    )
    assert rc3 == 0, out3 + err3
    j_after = json.loads(journal_path.read_text(encoding="utf-8"))
    assert "protection" not in j_after and j_after.get("persistence") == "confirmed", j_after
    return {"status": "PASS", "stale_protection_cleared_on_unchanged_colors": True}


def test_r9_config_watcher_and_adaptive_poll(work):
    """Verify adaptive idle poll (PRISM_MONET_POLL_MS=30000) and instant QFileSystemWatcher
    reaction to external kdeglobals ColorScheme changes without waiting for the poll timer."""
    env = isolated_env(work / "r9")
    kdeglobals, scheme_dir = seed_isolated_kde(env, "BreezeLight")
    img_a = work / "r9/a.png"
    d_a = write_png(img_a, 320, 200, (35, 110, 220), stripe=2)
    req_a = Path(env["PRISM_MONET_QUEUE"]) / f"{d_a}.json"
    subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_a), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
            env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
            "--asset", str(img_a), "--generation", env["PRISM_MONET_GENERATION"],
            "--attempt-id", "r9-a",
        ],
        env=env, check=True, capture_output=True, text=True,
    )
    wp_file = work / "r9/wp.txt"
    wp_file.write_text(str(img_a), encoding="utf-8")
    helpers = work / "r9/helpers"
    make_observer(helpers, wp_file)
    stop_file = work / "r9/stop"
    env.update({
        "INVOCATION_ID": "test-q06-r9",
        "PRISM_MONET_HELPERS": str(helpers),
        "PRISM_MONET_PREWARM_ENABLED": "0",
        "PRISM_MONET_POLL_MS": "30000",
        "Q05_STOP": str(stop_file),
        "Q05_TICK": str(work / "r9/unused_tick"),
    })
    journal_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/desktop.json"

    proc = subprocess.Popen([str(LAB_BIN), "--watch"], env=env,
                            stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    try:
        # 1. Wait for startup scan to publish slots (with zero manual ticks).
        deadline = time.monotonic() + 8.0
        while time.monotonic() < deadline:
            if journal_path.exists() and json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "SLOTS_PUBLISHED":
                break
            time.sleep(0.05)
        assert journal_path.exists() and json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "SLOTS_PUBLISHED"

        # 2. Switch kdeglobals to PrismMonetLight while poll interval is 30s and NO Q05_TICK is sent!
        light_bytes = (scheme_dir / "PrismMonetLight.colors").read_bytes()
        t_change = time.monotonic()
        apply_kcm_projection(kdeglobals, light_bytes, "PrismMonetLight")

        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline:
            if json.loads(journal_path.read_text(encoding="utf-8")).get("result") in ("APPLIED", "UNCHANGED_COLORS"):
                break
            time.sleep(0.05)
        reaction_s = round(time.monotonic() - t_change, 4)
        final_res = json.loads(journal_path.read_text(encoding="utf-8")).get("result")
        assert final_res in ("APPLIED", "UNCHANGED_COLORS"), \
            f"QFileSystemWatcher did not react to kdeglobals change before 30s poll (got {final_res!r})"
    finally:
        stop_file.write_text("1", encoding="utf-8")
        out, err = proc.communicate(timeout=8)

    combined = out + "\n" + err
    assert proc.returncode == 0, combined
    assert "POLL_INTERVAL 30000" in combined, combined
    assert "POLL_INTERVAL 5000" not in combined, combined
    assert "CONFIG_CHANGED kdeglobals" in combined, combined
    return {"status": "PASS", "adaptive_poll_30s": True, "result": final_res, "config_watcher_reaction_s": reaction_s}


def main():
    verify_frozen_core()
    results = {}
    with tempfile.TemporaryDirectory(prefix="prism-q06-test-") as tmp:
        work = Path(tmp)
        for name, fn in [
            ("R1_sigkill_prewarm_and_interactive", test_r1_sigkill_prewarm_and_interactive),
            ("R2_concurrent_productions_worker_lock", test_r2_concurrent_productions_worker_lock),
            ("R3_wallpaper_and_recipe_change_mid_flight", test_r3_wallpaper_and_recipe_change_mid_flight),
            ("R4_corrupt_catalog_quarantine_and_protection", test_r4_corrupt_catalog_quarantine_and_manual_protection_preserved),
            ("R5_desktop_faults_and_closed_contracts", test_r5_desktop_faults_and_closed_contracts),
            ("R6_stale_interactive_want_after_sigkill", test_r6_stale_interactive_want_after_sigkill),
            ("R7_sigterm_graceful_shutdown", test_r7_sigterm_graceful_shutdown),
            ("R8_unchanged_colors_clears_stale_protection", test_r8_unchanged_colors_clears_stale_protection),
            ("R9_config_watcher_and_adaptive_poll", test_r9_config_watcher_and_adaptive_poll),
        ]:
            results[name] = fn(work)
    frozen_verified = verify_frozen_core()
    summary = {
        "suite": "Q06",
        "passed": sum(1 for v in results.values() if v["status"] == "PASS"),
        "total": len(results),
        "frozen_core_verified": frozen_verified,
        "tests": results,
    }
    SCRATCH.mkdir(parents=True, exist_ok=True)
    out_file = SCRATCH / "Q06-TEST-RESULTS.json"
    out_file.write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(summary, indent=2, ensure_ascii=False))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
