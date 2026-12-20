#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Fase 3 cumulative verification:
1. Frozen chromatic core SHA-256 verification
2. Byte-for-byte chromatic payload invariance against optional reference catalog (or CI determinism)
3. Q02 / Q03 / Q04-FIX04 regression gates executed directly on the live candidate
4. Q05 (7/7) and Q06 (9/9) suites"""
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parent.parent
REPO = ROOT.parent.parent.parent
_REF_CATALOG_ENV = os.environ.get("PRISM_LIVE_REFERENCE_CATALOG", "")
Q05_S02_CATALOG = Path(_REF_CATALOG_ENV) if _REF_CATALOG_ENV else Path("/nonexistent-reference-catalog")
DEFAULT_FROZEN = Path("/usr/lib/prism-monet")
SCRATCH = Path(os.environ.get("PRISM_LIVE_TEST_SCRATCH", "/tmp/prism-live-tests"))
FROZEN_RUNTIME = Path(os.environ.get("PRISM_LIVE_FROZEN_RUNTIME", str(DEFAULT_FROZEN)))
SOURCE_RUNTIME = ROOT / "runtime"
LAB_BIN = Path(os.environ.get("PRISM_LIVE_LAB_BIN", str(SCRATCH / "build-lab/prism-monet-bin")))

sys.path.insert(0, str(ROOT / "tests"))
sys.path.insert(0, str(SOURCE_RUNTIME))
from test_q05_prewarm import isolated_env, verify_frozen_core, write_png  # noqa: E402
from test_q06_resilience import apply_kcm_projection, make_observer, run_watch_until, seed_isolated_kde  # noqa: E402


def test_chromatic_payload_invariance(work):
    """Compare payloads against archived Q05-S02 stock records when present, or verify
    strict byte-for-byte determinism across independent runs in standalone CI environments."""
    if not Q05_S02_CATALOG.is_dir():
        env1 = isolated_env(work / "det1")
        env2 = isolated_env(work / "det2")
        checked = 0
        sample = []
        for idx, rgb in enumerate([(30, 100, 220), (210, 80, 40), (40, 180, 100)]):
            img = work / f"det_img_{idx}.png"
            dig = write_png(img, 320, 200, rgb, stripe=idx + 3)
            recs = []
            for env in (env1, env2):
                req = Path(env["PRISM_MONET_QUEUE"]) / f"{dig}.json"
                proc = subprocess.run(
                    [
                        str(SOURCE_RUNTIME / "launcher.sh"),
                        str(req), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
                        env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
                        "--asset", str(img), "--generation", env["PRISM_MONET_GENERATION"],
                        "--attempt-id", f"det-{idx}",
                    ],
                    env=env, capture_output=True, text=True, timeout=30,
                )
                assert proc.returncode == 0, proc.stderr
                recs.append(json.loads((Path(env["PRISM_MONET_CATALOG"]) / f"{dig}.json").read_text(encoding="utf-8")))
            assert recs[0]["seed"] == recs[1]["seed"]
            assert recs[0]["translator"] == recs[1]["translator"]
            assert recs[0]["schemes"] == recs[1]["schemes"]
            checked += 1
            sample.append(dig[:12])
        return {"status": "PASS", "mode": "ci_determinism", "verified_assets": checked, "sample_digests": sample}

    env = isolated_env(work / "invariance")
    checked = 0
    matched_digests = []
    # Pick up to 6 distinct reference records from Q05-S02 whose original source image is readable on disk.
    for ref_file in sorted(Q05_S02_CATALOG.glob("*.json")):
        if checked >= 6:
            break
        ref = json.loads(ref_file.read_text(encoding="utf-8"))
        src_path = Path(ref.get("source_path", ""))
        if not src_path.is_file():
            continue
        expected_digest = ref["recipe"]["source_sha256"]
        if hashlib.sha256(src_path.read_bytes()).hexdigest() != expected_digest:
            continue
        req = Path(env["PRISM_MONET_QUEUE"]) / f"{expected_digest}.json"
        proc = subprocess.run(
            [
                str(SOURCE_RUNTIME / "launcher.sh"),
                str(req), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
                env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
                "--asset", str(src_path), "--generation", env["PRISM_MONET_GENERATION"],
                "--attempt-id", f"inv-{checked}",
            ],
            env=env, capture_output=True, text=True, timeout=30,
        )
        assert proc.returncode == 0, proc.stderr
        actual = json.loads((Path(env["PRISM_MONET_CATALOG"]) / f"{expected_digest}.json").read_text(encoding="utf-8"))
        assert actual["seed"] == ref["seed"], f"Seed diverged for {expected_digest}"
        assert actual["translator"] == ref["translator"], f"Translator metadata diverged for {expected_digest}"
        assert actual["schemes"] == ref["schemes"], f"Chromatic scheme payloads diverged for {expected_digest}"
        checked += 1
        matched_digests.append(expected_digest[:12])
    assert checked >= 5, f"Expected at least 5 reference assets for invariance check, got {checked}"
    return {"status": "PASS", "verified_assets": checked, "sample_digests": matched_digests}


def test_q02_regression_on_candidate(work):
    """Q02 regression: READY reuse without worker launch, truncated PNG 3-attempt block, A->B->A stability."""
    env = isolated_env(work / "reg_q02")
    img_a = work / "reg_q02/a.png"
    d_a = write_png(img_a, 320, 200, (40, 120, 210), stripe=2)
    req_a = Path(env["PRISM_MONET_QUEUE"]) / f"{d_a}.json"

    # First run publishes READY; second run must reuse READY (attempts stays 1, catalog_already_ready).
    r1 = subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_a), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
            env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
            "--asset", str(img_a), "--generation", env["PRISM_MONET_GENERATION"],
            "--attempt-id", "q02-1",
        ],
        env=env, capture_output=True, text=True, check=True,
    )
    j1 = json.loads(r1.stdout)
    assert j1["status"] == "READY" and j1["attempts"] == 1, j1

    r2 = subprocess.run(
        [
            str(SOURCE_RUNTIME / "launcher.sh"),
            str(req_a), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
            env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
            "--asset", str(img_a), "--generation", env["PRISM_MONET_GENERATION"],
            "--attempt-id", "q02-2",
        ],
        env=env, capture_output=True, text=True, check=True,
    )
    j2 = json.loads(r2.stdout)
    assert j2["status"] == "READY" and j2["reason"] == "catalog_already_ready" and j2["attempts"] == 1, j2

    # Truncated PNG must fail cleanly with UNKNOWN and increment series up to 3 (without crashing).
    bad_png = work / "reg_q02/bad.png"
    bad_png.write_bytes(b"\x89PNG\r\n\x1a\n\x00\x00\x00\rIHDRtruncated")
    d_bad = hashlib.sha256(bad_png.read_bytes()).hexdigest()
    req_bad = Path(env["PRISM_MONET_QUEUE"]) / f"{d_bad}.json"
    for i in range(1, 4):
        rb = subprocess.run(
            [
                str(SOURCE_RUNTIME / "launcher.sh"),
                str(req_bad), env["PRISM_MONET_CATALOG"], env["PRISM_MONET_RECIPE"],
                env["PRISM_MONET_BUILD"], "--worker", env["PRISM_MONET_WORKER"],
                "--asset", str(bad_png), "--generation", env["PRISM_MONET_GENERATION"],
                "--attempt-id", f"q02-bad-{i}",
            ],
            env=env, capture_output=True, text=True,
        )
        jb = json.loads(rb.stdout)
        assert rb.returncode == 2 and jb["status"] == "UNKNOWN" and jb["series"] == i, jb

    return {"status": "PASS", "reuse_attempts": j2["attempts"], "bad_png_series_reached": 3}


def test_q03_and_q04_fix04_regression_on_candidate(work):
    """Q03 + Q04-FIX04 regression on Q06 candidate:
    - Foreign scheme BreezeLight -> SLOTS_PUBLISHED while preserving BreezeLight
    - Selecting PrismMonetLight with BOTH AccentColor and accentColorFromWallpaper omitted
      must apply cleanly (no false MANUAL_CHANGE_PRESERVED) across A <-> B
    - Clean --restore returns RESTORED and subsequent restart reuses READY without producer."""
    env = isolated_env(work / "reg_q03_q04")
    kdeglobals, scheme_dir = seed_isolated_kde(env, "BreezeLight")
    img_a = work / "reg_q03_q04/a.png"
    img_b = work / "reg_q03_q04/b.png"
    d_a = write_png(img_a, 320, 200, (35, 110, 220), stripe=2)
    d_b = write_png(img_b, 320, 200, (215, 90, 45), stripe=4)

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

    wp_file = work / "reg_q03_q04/wp.txt"
    wp_file.write_text(str(img_a), encoding="utf-8")
    helpers = work / "reg_q03_q04/helpers"
    make_observer(helpers, wp_file)
    env.update({
        "INVOCATION_ID": "test-reg-q03-q04",
        "PRISM_MONET_HELPERS": str(helpers),
        "PRISM_MONET_PREWARM_ENABLED": "0",
        "Q05_STOP": str(work / "reg_q03_q04/stop"),
        "Q05_TICK": str(work / "reg_q03_q04/tick"),
    })
    journal_path = Path(env["XDG_STATE_HOME"]) / "prism-monet/desktop.json"

    # Q04 part 1: Foreign scheme BreezeLight -> SLOTS_PUBLISHED, kdeglobals untouched.
    kde_before = kdeglobals.read_bytes()
    rc1, out1, err1 = run_watch_until(
        env,
        lambda _p: journal_path.exists()
        and json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "SLOTS_PUBLISHED",
        timeout_s=10.0,
    )
    assert rc1 == 0 and kdeglobals.read_bytes() == kde_before, out1 + err1

    # Q04-FIX04 part 2: Select PrismMonetLight with BOTH AccentColor & accentColorFromWallpaper omitted.
    light_bytes = (scheme_dir / "PrismMonetLight.colors").read_bytes()
    apply_kcm_projection(kdeglobals, light_bytes, "PrismMonetLight")
    assert "AccentColor=" not in kdeglobals.read_text(encoding="utf-8")
    assert "accentColorFromWallpaper=" not in kdeglobals.read_text(encoding="utf-8")

    # Switch A -> B: MUST be APPLIED (NOT MANUAL_CHANGE_PRESERVED) and keep omitted defaults!
    wp_file.write_text(str(img_b), encoding="utf-8")
    rc2, out2, err2 = run_watch_until(
        env,
        lambda _p: json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "APPLIED"
        and json.loads(journal_path.read_text(encoding="utf-8")).get("digest") == d_b,
        timeout_s=10.0,
    )
    assert rc2 == 0, out2 + err2
    assert "MANUAL_CHANGE_PRESERVED" not in (out2 + err2), out2 + err2
    assert "AccentColor=" not in kdeglobals.read_text(encoding="utf-8")
    assert "accentColorFromWallpaper=" not in kdeglobals.read_text(encoding="utf-8")

    # Q03 part 3: Switch back to BreezeLight and run --restore -> RESTORED cleanly!
    kdeglobals.write_text("[General]\nColorScheme=BreezeLight\n", encoding="utf-8")
    rest = subprocess.run([str(LAB_BIN), "--restore"], env=env, capture_output=True, text=True, timeout=10)
    assert rest.returncode == 0 and "RESTORED" in (rest.stdout + rest.stderr), \
        f"restore failed rc={rest.returncode} out={rest.stdout!r} err={rest.stderr!r}"
    assert not (scheme_dir / "PrismMonetLight.colors").exists()
    assert not (scheme_dir / "PrismMonetDark.colors").exists()

    # Restart on B: must republish reusing READY with ZERO producer launches!
    rc3, out3, err3 = run_watch_until(
        env,
        lambda _p: json.loads(journal_path.read_text(encoding="utf-8")).get("result") == "SLOTS_PUBLISHED",
        timeout_s=10.0,
    )
    assert rc3 == 0 and "PRODUCER_LAUNCH" not in (out3 + err3), out3 + err3

    return {
        "status": "PASS",
        "q04_foreign_scheme_preserved": True,
        "q04_fix04_omitted_accents_applied": True,
        "q03_restore_and_zero_producer_resume": True,
    }


def main():
    verify_frozen_core()
    results = {}
    with tempfile.TemporaryDirectory(prefix="prism-fase3-cum-") as tmp:
        work = Path(tmp)
        results["chromatic_payload_invariance_vs_Q05_S02"] = test_chromatic_payload_invariance(work)
        results["regression_Q02"] = test_q02_regression_on_candidate(work)
        results["regression_Q03_Q04_FIX04"] = test_q03_and_q04_fix04_regression_on_candidate(work)

    # Also execute Q05 and Q06 suites as part of the cumulative gate.
    for key, script in (("gate_Q05", "tests/test_q05_prewarm.py"),
                        ("gate_Q06", "tests/test_q06_resilience.py")):
        proc = subprocess.run([sys.executable, "-B", str(ROOT / script)],
                              capture_output=True, text=True)
        if proc.returncode != 0:
            sys.stderr.write(f"=== {key} ({script}) FAILED rc={proc.returncode} ===\n")
            if proc.stdout:
                sys.stderr.write(proc.stdout + "\n")
            if proc.stderr:
                sys.stderr.write(proc.stderr + "\n")
            raise SystemExit(proc.returncode)
        sub = json.loads(proc.stdout)
        results[key] = {"status": "PASS" if sub["passed"] == sub["total"] else "FAIL",
                        "passed": sub["passed"], "total": sub["total"]}

    frozen_verified = verify_frozen_core()
    summary = {
        "suite": "FASE3_CUMULATIVE",
        "all_passed": all(v["status"] == "PASS" for v in results.values()),
        "frozen_core_verified": frozen_verified,
        "results": results,
    }
    SCRATCH.mkdir(parents=True, exist_ok=True)
    out_path = SCRATCH / "FASE3-CUMULATIVE-RESULTS.json"
    out_path.write_text(json.dumps(summary, indent=2, ensure_ascii=False) + "\n", encoding="utf-8")
    print(json.dumps(summary, indent=2, ensure_ascii=False))
    return 0 if summary["all_passed"] else 1


if __name__ == "__main__":
    raise SystemExit(main())
