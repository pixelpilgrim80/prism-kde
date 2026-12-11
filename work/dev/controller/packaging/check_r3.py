#!/usr/bin/env python3
"""Inspect archive and run its extracted CLI; never install a package."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT/'dist/theme-controller-r3'
sys.path.insert(0, str(ROOT/'controllers/theme'))
from transaction import initialize


def main():
    package = next((OUT/'controller').glob('*.pkg.tar.zst'))
    members = subprocess.check_output(['bsdtar', '-tf', str(package)], text=True).splitlines()
    assert all(not Path(name).is_absolute() and '..' not in Path(name).parts for name in members)
    assert not any('/hooks/' in name or '/systemd/' in name or '/autostart/' in name
                   for name in members)
    listing = subprocess.check_output(['pacman', '-Qlp', str(package)], text=True)
    (OUT/'evidence/pacman-archive-files.txt').write_text(listing)
    lab = initialize()
    try:
        with tempfile.TemporaryDirectory(prefix='r3-package-', dir=OUT) as stage:
            subprocess.run(['bsdtar', '-xf', str(package), '-C', stage], check=True)
            extracted = Path(stage)
            for name in ('controller.py', 'transaction.py', 'automatic.py'):
                assert (extracted/'usr/lib/monet-kde-theme-controller'/name).read_bytes() == \
                    (ROOT/'controllers/theme'/name).read_bytes()
            state = lab/'config/kdeglobals'
            original = (ROOT/'controllers/theme/tests/fixtures/MonetKDELight.colors').read_bytes()
            state.write_bytes(original)
            env = dict(os.environ, HOME=str(lab), XDG_CONFIG_HOME=str(lab/'config'),
                       XDG_DATA_HOME=str(lab/'data'),
                       DBUS_SESSION_BUS_ADDRESS='unix:path='+str(lab/'absent-bus'))
            cli = extracted/'usr/bin/monet-kde-theme-controller'
            command = [str(cli), '--watch', '--test-root', str(lab), '--generation',
                       str(OUT/'ruby-r3/publications/current.json'), '--mode', 'dark',
                       '--iterations', '2', '--interval', '0.05']
            run = subprocess.run(command, env=env, check=True, capture_output=True, text=True)
            events = [json.loads(line) for line in run.stdout.splitlines()]
            assert len(events) == 2 and events[0]['phase'] == 'committed'
            assert events[1]['phase'] == 'stopped' and events[1]['polls'] == 2
            subprocess.run([str(cli), '--rollback', '--test-root', str(lab)],
                           env=env, check=True, stdout=subprocess.DEVNULL)
            assert state.read_bytes() == original
            reject = subprocess.run([str(cli), '--watch', '--test-root', '/',
                                     '--generation', str(OUT/'ruby-r3/publications/current.json'),
                                     '--iterations', '1'], env=env, capture_output=True, text=True)
            assert reject.returncode == 2
            result = dict(status='PASS', package=package.name,
                          sha256=hashlib.sha256(package.read_bytes()).hexdigest(),
                          module_bytes_match=True, extracted_cli_events=events,
                          rollback_exact=True, live_root_rejected=True,
                          pacman_archive_read=True, package_installed=False)
            (OUT/'evidence/package-check.json').write_text(json.dumps(result, indent=2)+'\n')
            print(json.dumps(result))
    finally:
        shutil.rmtree(lab)


if __name__ == '__main__':
    main()
