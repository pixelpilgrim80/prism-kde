#!/usr/bin/env python3
"""Activation-free private D-Bus, private XDG, real KDE CLI and open Qt client."""
import argparse
import json
import os
from pathlib import Path
import queue
import struct
import subprocess
import sys
import tempfile
import threading
import time
from unittest.mock import patch
import zlib

ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT/'controllers/theme'))
sys.path.insert(0, str(ROOT/'adapters/wallpaper/tests'))
from controller import load_generation, read, ini, Invalid
import native
from private_bus import private_bus


class Lines:
    def __init__(self, process):
        self.items = queue.Queue()
        self.log = []
        def receive():
            for line in process.stdout:
                self.items.put(json.loads(line))
        self.thread = threading.Thread(target=receive, daemon=True)
        self.thread.start()

    def wait(self, predicate, timeout=15):
        end = time.monotonic()+timeout
        while time.monotonic() < end:
            try:
                value = self.items.get(timeout=min(0.2, max(0.001, end-time.monotonic())))
            except queue.Empty:
                continue
            self.log.append(value)
            if predicate(value):
                return value
        raise AssertionError('event timeout; log='+json.dumps(self.log))


def png(path, rgb):
    def chunk(name, data):
        return struct.pack('>I', len(data))+name+data+struct.pack('>I', zlib.crc32(name+data))
    path.write_bytes(b'\x89PNG\r\n\x1a\n'+
        chunk(b'IHDR', struct.pack('>IIBBBBB', 32, 32, 8, 2, 0, 0, 0))+
        chunk(b'IDAT', zlib.compress((b'\0'+bytes(rgb)*32)*32))+chunk(b'IEND', b''))


def run(args):
    output = Path(args.output).absolute()
    output.mkdir(parents=True, exist_ok=True)
    children = []
    result = {'classification': ['IMPLEMENTED', 'TESTED_ISOLATED', 'PENDING_LIVE_VALIDATION'],
              'real_kde_cli': True, 'wayland_graphics_observed': False}
    with tempfile.TemporaryDirectory(prefix='monet-r4-') as tmp, private_bus() as bus:
        root = Path(tmp)
        env = dict(bus)
        for key, name in [('HOME', 'home'), ('XDG_CONFIG_HOME', 'config'),
                          ('XDG_DATA_HOME', 'data'), ('XDG_CACHE_HOME', 'cache'),
                          ('XDG_CONFIG_DIRS', 'empty-config'), ('XDG_DATA_DIRS', 'empty-data')]:
            (root/name).mkdir(mode=0o700)
            env[key] = str(root/name)
        env.pop('KDE_COLOR_SCHEME_PATH', None)
        env.pop('QT_STYLE_OVERRIDE', None)
        env['KDE_SKIP_KDERC'] = '1'
        env['LC_ALL'] = 'C.UTF-8'
        assert env['DBUS_SESSION_BUS_ADDRESS'] != os.environ.get('DBUS_SESSION_BUS_ADDRESS')
        with patch.dict(os.environ, env, clear=True):
            def start(command, **kw):
                child = subprocess.Popen(command, stdout=subprocess.PIPE, text=True, **kw)
                children.append(child)
                return child
            def command(command):
                return subprocess.check_output(command, text=True, timeout=15)
            def apply(publication, mode):
                return native.apply_generation(publication, mode, probe=args.probe)
            def inspect():
                return native.inspect_kde(args.probe)
            def configure(image, plugin='org.kde.image'):
                parameters = {'wallpaperPlugin': plugin, 'Image': str(image),
                              'PreviewImage': 'null', 'ForceImageAnimation': False}
                command(['qdbus6', 'org.kde.plasmashell', '/PlasmaShell',
                         'org.kde.PlasmaShell.configure', json.dumps(parameters)])
            try:
                a, b = root/'a.png', root/'b.png'
                png(a, (230, 30, 20))
                png(b, (20, 60, 230))
                publications = root/'manual'
                command([args.publisher, '--image', str(a), '--output', str(publications), '--json'])
                pointer = publications/'current.json'
                first = load_generation(pointer)
                result['light_application'] = apply(pointer, 'light')
                client_env = dict(os.environ, QT_QPA_PLATFORMTHEME='kde')
                client = start([args.palette_client], env=client_env)
                palette = Lines(client)
                ready = palette.wait(lambda event: event['event'] == 'ready')
                result['dark_application'] = apply(pointer, 'dark')
                changed = palette.wait(lambda event: event['event'] == 'palette-changed' and
                                        event['window'] == inspect()['sets']['Window']['background'])
                assert changed['window'] != ready['window']
                result['open_qt_client_palette_changed'] = {'before': ready, 'after': changed,
                                                           'backend': 'offscreen, KDE platform theme'}
                for mode in ('light', 'dark'):
                    apply(pointer, mode)
                    sets = inspect()['sets']
                    for name in sets:
                        source = first[2][mode][2]['Colors:'+name]
                        for role, key in [('BackgroundNormal', 'background'), ('ForegroundNormal', 'foreground')]:
                            rgb = tuple(map(int, source[role].split(',')))
                            assert sets[name][key] == '#%02x%02x%02x' % rgb
                result['active_roles_light_dark'] = '7 sets x 2 primary roles x 2 modes exact'
                result['follow_dark'] = apply(pointer, 'follow-kde')['mode'] == 'dark'
                apply(pointer, 'light')
                result['follow_light'] = apply(pointer, 'follow-kde')['mode'] == 'light'
                # Existing user accent is owned by KDE; Monet never clears it.
                state = root/'config/kdeglobals'
                original = state.read_bytes()
                state.write_bytes(original.replace(b'[General]\n', b'[General]\nAccentColor=20,150,80\n'))
                apply(pointer, 'dark')
                assert inspect()['accent'] == '20,150,80'
                result['user_accent_preserved'] = True
                # Fixture reset only; this is the private XDG configuration.
                state.write_bytes(original)
                # Mock implements only the read-only Plasma contract and source notifications.
                mock = start([args.mock, 'mock'])
                for attempt in range(100):
                    if subprocess.run(['qdbus6', 'org.kde.plasmashell', '/PlasmaShell',
                                       'org.kde.PlasmaShell.readCalls'], capture_output=True).returncode == 0:
                        break
                    time.sleep(0.03)
                else:
                    raise AssertionError('mock did not register')
                configure(a)
                auto_output = root/'automatic'
                runner = "import sys;sys.path.insert(0,sys.argv[1]);import native;native.observe(sys.argv[2],['--screen','0'],'dark',sys.argv[3],sys.argv[4])"
                automation = start([sys.executable, '-c', runner, str(ROOT/'controllers/theme'),
                                    str(auto_output), args.publisher, args.probe])
                auto = Lines(automation)
                applied_a = auto.wait(lambda e: e.get('status') == 'applied')
                # A separately selected user scheme, outside the Monet namespace.
                manual = 'ManualFixture'
                (root/'data/color-schemes/ManualFixture.colors').write_bytes(first[2]['light'][1])
                command(['/usr/bin/plasma-apply-colorscheme', manual])
                configure(a)
                auto.wait(lambda e: e.get('producer', {}).get('status') == 'unchanged')
                assert inspect()['scheme'] == manual
                result['manual_selection_not_overridden_on_duplicate'] = True
                configure(b)
                applied_b = auto.wait(lambda e: e.get('status') == 'applied')
                assert applied_b['scheme'] != applied_a['scheme']
                assert inspect()['scheme'] == applied_b['scheme']
                result['wallpaper_A_B'] = [applied_a, applied_b]
                # Missing and unsupported sources leave KDE's current scheme intact.
                for image, plugin in [(root/'missing.png', 'org.kde.image'), (b, 'org.kde.slideshow')]:
                    configure(image, plugin)
                    auto.wait(lambda e: e.get('producer', {}).get('status') == 'error')
                    assert inspect()['scheme'] == applied_b['scheme']
                result['invalid_sources_no_application'] = True
                automation.terminate()
                assert automation.wait(timeout=12) == 0
                configure(a)
                assert inspect()['scheme'] == applied_b['scheme']
                result['disable_stops_automation'] = True
                result['manual_return_to_monet'] = apply(pointer, 'light')['status'] == 'applied'
                # KConfig immutable policy is read through KF6, never bypassed.
                state.write_bytes(b'[General]\nColorScheme[$i]=AdministratorScheme\n')
                try:
                    apply(pointer, 'dark')
                except Invalid as error:
                    assert 'immutable' in str(error)
                else:
                    raise AssertionError('immutable policy bypassed')
                result['immutable_respected'] = True
                (output/'automation-events.json').write_text(json.dumps(auto.log, indent=2)+'\n')
                result['status'] = 'PASS'
                (output/'result.json').write_text(json.dumps(result, indent=2)+'\n')
                print(json.dumps(result))
            finally:
                for child in reversed(children):
                    if child.poll() is None:
                        child.terminate()
                    try:
                        child.wait(timeout=5)
                    except subprocess.TimeoutExpired:
                        child.kill()
                        child.wait()
                    if child.stdout:
                        child.stdout.close()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    for name in ('probe', 'publisher', 'mock', 'palette-client', 'output'):
        parser.add_argument('--'+name, required=True)
    args = parser.parse_args()
    for name in ('probe', 'publisher', 'mock', 'palette_client'):
        setattr(args, name, str(Path(getattr(args, name)).absolute()))
    run(args)
