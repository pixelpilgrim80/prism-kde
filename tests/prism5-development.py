"""Offline developer tests, using only private fixture/output directories."""
import hashlib
import importlib.util
import json
import os
from pathlib import Path
import runpy
import shutil
import subprocess
import sys
import tempfile
import unittest
from contextlib import nullcontext
from unittest.mock import patch

ROOT = Path(__file__).resolve().parents[1]
CYCLE = Path('prism-kde-5.1.0-ciclo-unico-20261204')
CONTROLLER = CYCLE/'sources/controller/monet-kde-theme-controller-4.0.0rc1'
WALLPAPER = CYCLE/'sources/wallpaper/monet-kde-4.0.0rc1'
BRIDGE = CYCLE/'sources/bridge'
AUTO = CYCLE/'auto-follow-autostart-fix-20261204/sources'
READER = WALLPAPER/'integration/reused/controller_contract/controller.py'
CLASSIC_ARCHIVE = '4db72135fdd32505a0824595f942e74841cefb0d82d1db3ab68d272c9eae6af0'


def load(name, path):
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    sys.modules[name] = module
    spec.loader.exec_module(module)
    return module


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def json_write(path, data):
    path.write_text(json.dumps(data), encoding='utf-8')
    path.chmod(0o600)


def stage(root):
    patch_file = ROOT/'patches/prism5-development.diff'
    for line in patch_file.read_text().splitlines():
        if line.startswith('--- a/'):
            relative = Path(line[6:])
            if relative.is_absolute() or '..' in relative.parts:
                raise ValueError(f'Unsafe patch path: {relative}')
            target = root/relative
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(ROOT/relative, target)
    subprocess.run(['git', 'apply', str(patch_file)], cwd=root, check=True)
    subprocess.run(['git', 'apply', '-R', '--check', str(patch_file)], cwd=root, check=True)
    lib = root/'prefix/lib'
    for relative, name in [(CONTROLLER, 'monet-kde-theme-controller'), (BRIDGE, 'prism-kde-wallpaper-bridge'),
                           (AUTO, 'prism-kde-auto-follow')]:
        package = lib/name
        package.mkdir(parents=True)
        for file in (root/relative).iterdir():
            if file.is_file():
                shutil.copyfile(file, package/file.name)
    installed_reader = lib/'monet-kde-wallpaper/integration/reused/controller_contract/controller.py'
    installed_reader.parent.mkdir(parents=True)
    installed_reader.symlink_to(ROOT/READER)
    integration = lib/'monet-kde-wallpaper/integration'
    for name in ('consumer.py', 'contracts.py', 'support.py'):
        (integration/name).symlink_to(ROOT/WALLPAPER/'integration'/name)
    legacy_reader = lib/'monet-kde-wallpaper/orchestrator/controller_contract/controller.py'
    legacy_reader.parent.mkdir(parents=True)
    shutil.copyfile(root/WALLPAPER/'orchestrator/controller_contract/controller.py', legacy_reader)
    (lib/'prism-kde-wallpaper-bridge/authority_location.py').write_bytes((ROOT/BRIDGE/'authority_location.py').read_bytes())
    return lib


class ReceiptV2(unittest.TestCase):
    def setUp(self):
        self.private = tempfile.TemporaryDirectory()
        self.addCleanup(self.private.cleanup)
        home = Path(self.private.name)
        self.output = home/'generation'
        self.image = ROOT/WALLPAPER/'upstream/adapters/wallpaper/tests/fixtures/orange-cube.png'
        env = os.environ | {'MONET_KDE_LAB_ROOT': str(home),
                            'DBUS_SESSION_BUS_ADDRESS': 'unix:path=/nonexistent-r77-bus'}
        result = subprocess.run([str(WALLPAPER_BIN), '--lab-color-worker', '--image', str(self.image),
                                 '--output', str(self.output), '--expected-sha256', digest(self.image)],
                                env=env, capture_output=True, check=True)
        self.assertFalse(json.loads(result.stdout)['applied'])
        self.current = self.output/'current.json'
        self.metadata = json.loads(self.current.read_text())
        self.generation = self.output/self.metadata['generation']
        self.receipt = self.generation/'receipt.json'

    def reject_all(self):
        for reader in READERS:
            with self.subTest(reader=reader), self.assertRaises((ValueError, OSError, KeyError)):
                reader(self.current)

    def test_valid(self):
        expected = READERS[0](self.current)
        self.assertEqual(expected[1]['version'], 2)
        for reader in READERS[1:]:
            self.assertEqual(reader(self.current), expected)

    def test_native_delivery_rereads_after_initial_validation(self):
        consumer = DELIVERY.ControllerConsumer(self.output/'ledger.json', self.output)
        envelope = {'sources': [{'source_id': 'fixture',
                                 'producer_current_json': str(self.current),
                                 'producer_generation': self.metadata['generation']}]}
        receipt = {'selected_source_id': 'fixture',
                   'selected_file_sha256': self.metadata['source_sha256']}
        with patch.object(DELIVERY.DeliveryConsumer, 'consume', return_value=receipt):
            self.assertFalse(consumer.consume(envelope)['applied'])

        def changed_after_validation(*args):
            json_write(self.current, self.metadata | {'variant': 'vibrant'})
            return receipt

        with patch.object(DELIVERY.DeliveryConsumer, 'consume', side_effect=changed_after_validation):
            with self.assertRaisesRegex(ValueError, 'obsolete or conflicting'):
                consumer.consume(envelope)

    def test_changed_digest(self):
        path = self.generation/'MonetKDELight.colors'
        path.write_bytes(path.read_bytes()+b'\n')
        self.reject_all()

    def test_changed_source(self):
        receipt = json.loads(self.receipt.read_text())
        receipt['source_sha256'] = '0'*64
        json_write(self.receipt, receipt)
        self.reject_all()

    def test_obsolete_generation(self):
        json_write(self.current, self.metadata | {'variant': 'vibrant'})
        self.reject_all()

    def test_incomplete_receipt(self):
        json_write(self.receipt, json.loads(self.receipt.read_text()) | {'complete': False})
        self.reject_all()

    def test_invalid_path(self):
        path = self.generation/'MonetKDELight.colors'
        path.rename(self.generation/'retained.colors')
        path.symlink_to('retained.colors')
        self.reject_all()


class Authority(unittest.TestCase):
    def setUp(self):
        self.private = tempfile.TemporaryDirectory()
        self.addCleanup(self.private.cleanup)
        home = Path(self.private.name)
        runtime = home/'runtime'
        runtime.mkdir(mode=0o700)
        env = patch.dict(os.environ, XDG_STATE_HOME=str(home/'state'), XDG_RUNTIME_DIR=str(runtime))
        env.start()
        self.addCleanup(env.stop)
        self.state = GUARD.state_path()/'auto-follow/state.json'
        self.state.parent.mkdir(parents=True, mode=0o700)
        self.state.parent.parent.chmod(0o700)
        self.candidate = (['owner', 'activity', 0, 12, 'DP-1', 'edid', {}], Path('/fixture.png'), 'digest')

    def test_pending_survives_and_blocks_both_export_origins(self):
        child = os.fork()
        if child == 0:
            try:
                json_write(self.state, {'version': 1, 'phase': 'PENDING', 'intent': {'scheme': 'fixture'}})
                os._exit(73)
            finally:
                os._exit(74)
        _, code = os.waitpid(child, 0)
        self.assertEqual(os.waitstatus_to_exitcode(code), 73)
        original = self.state.read_bytes()
        for origin in ('bridge', 'controller'):
            with self.assertRaisesRegex(GUARD.WriterDenied, 'Auto Follow PENDING'):
                GUARD.export_schemes({'light': b'light', 'dark': b'dark'}, origin)
        self.assertEqual(self.state.read_bytes(), original)

    def test_invalid_state_holds(self):
        json_write(self.state, {'version': 1, 'phase': 'UNKNOWN'})
        with self.assertRaisesRegex(GUARD.WriterDenied, 'invalid Auto Follow'):
            with GUARD.authority():
                self.fail('unexpected admission')

    def test_private_export_and_revocation(self):
        json_write(self.state, {'version': 1, 'phase': 'DISARMED'})
        first = GUARD.export_schemes({'light': b'L', 'dark': b'D'}, 'bridge')
        GUARD.revoke('controller')
        self.assertEqual((first/'PRISM-Classic-Light.colors').read_bytes(), b'L')
        journal = json.loads((GUARD.state_path()/'journal.json').read_text())
        self.assertEqual(journal['state'], 'REVOKED')
        self.assertEqual(journal['epoch'], 2)

    def test_cooperating_writer_busy(self):
        with GUARD.authority():
            with self.assertRaisesRegex(GUARD.WriterDenied, 'busy'):
                with GUARD.authority():
                    self.fail('concurrent admission')

    def test_consent_and_revocation(self):
        with patch.object(AUTOFOLLOW, 'legacy_stopped'), \
             patch.object(AUTOFOLLOW, 'kde', return_value={'scheme': 'fixture'}), \
             patch.object(AUTOFOLLOW, 'bus_id', return_value='offline-bus'), \
             patch.object(AUTOFOLLOW, 'command') as command:
            for action, expected in [('arm', 'ARMED'), ('disarm', 'DISARMED')]:
                with patch.object(sys, 'argv', ['autofollow', action]):
                    self.assertEqual(AUTOFOLLOW.main(), 0)
                self.assertEqual(json.loads(self.state.read_text())['phase'], expected)
            command.assert_not_called()

    def test_restart_pending_never_resumes(self):
        json_write(self.state, {'version': 1, 'phase': 'PENDING', 'intent': {'scheme': 'fixture'}})
        original = self.state.read_bytes()
        with patch.object(sys, 'argv', ['autofollow', 'run']), \
             patch.object(AUTOFOLLOW, 'watch') as watch, patch.object(AUTOFOLLOW, 'command') as command:
            self.assertEqual(AUTOFOLLOW.main(), 0)
            watch.assert_not_called()
            command.assert_not_called()
        self.assertEqual(self.state.read_bytes(), original)

    def test_relogin_checks_physical_binding(self):
        binding = self.candidate[0]
        state = {'version': 1, 'phase': 'ARMED', 'bus': 'old', 'mode': 'Light',
                 'screen': 0, 'binding': binding}
        updated = ['new-owner', *binding[1:]]
        with patch.object(AUTOFOLLOW, 'bus_id', return_value='new'), \
             patch.object(AUTOFOLLOW, 'guarded_kde', return_value={'scheme': 'fixture'}), \
             patch.object(AUTOFOLLOW, 'verify_owned_selection'), \
             patch.object(AUTOFOLLOW, 'fresh', return_value=(updated, None, None)) as fresh:
            AUTOFOLLOW.resume_session(self.state, state)
            self.assertEqual(json.loads(self.state.read_text())['binding'], updated)
            state['bus'] = 'old'
            fresh.return_value = (updated[:4]+['DP-9', 'other', {}], None, None)
            with self.assertRaisesRegex(AUTOFOLLOW.Hold, 'display fisico'):
                AUTOFOLLOW.resume_session(self.state, state)

    def test_manual_kde_change_aborts(self):
        state = {'phase': 'ARMED', 'screen': 0, 'binding': self.candidate[0], 'digest': 'previous'}
        with patch.object(AUTOFOLLOW, 'guarded_kde', side_effect=AUTOFOLLOW.Hold('KCM changed')), \
             patch.object(AUTOFOLLOW, 'publish') as publish:
            with self.assertRaisesRegex(AUTOFOLLOW.Hold, 'KCM changed'):
                AUTOFOLLOW.step(self.state, state, self.candidate)
            publish.assert_not_called()

    def test_uncertain_commit_leaves_catalog_untouched(self):
        state = {'phase': 'ARMED', 'screen': 0, 'binding': self.candidate[0], 'digest': 'previous'}
        with patch.object(AUTOFOLLOW.common, 'authority', side_effect=nullcontext),              patch.object(AUTOFOLLOW, 'guarded_kde'), patch.object(AUTOFOLLOW, 'legacy_stopped'),              patch.object(AUTOFOLLOW, 'fresh', return_value=self.candidate) as fresh,              patch.object(AUTOFOLLOW, 'publish') as publish, patch.object(AUTOFOLLOW, 'command') as command:
            with self.assertRaisesRegex(AUTOFOLLOW.Hold, 'commit condizionale'):
                AUTOFOLLOW.step(self.state, state, self.candidate)
            fresh.return_value = (*self.candidate[:2], 'changed')
            with self.assertRaisesRegex(AUTOFOLLOW.Unsupported, 'sorgente sostituita'):
                AUTOFOLLOW.step(self.state, state, self.candidate)
            wrong_monitor = (['owner','activity',0,12,'DP-2','other',{}], *self.candidate[1:])
            with self.assertRaisesRegex(AUTOFOLLOW.Hold, 'attività o output'):
                AUTOFOLLOW.step(self.state, state, wrong_monitor)
            publish.assert_not_called()
            command.assert_not_called()
        self.assertFalse(self.state.exists())


class Bridge(unittest.TestCase):
    def test_legacy_live_is_rejected(self):
        result = subprocess.run([sys.executable, '-B', str(BRIDGE_CLI), '--live'],
                                capture_output=True, text=True)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn('SAFE_MANUAL', result.stderr)

    def test_manual_private_export_remains_available(self):
        image = ROOT/WALLPAPER/'upstream/adapters/wallpaper/tests/fixtures/orange-cube.png'
        with tempfile.TemporaryDirectory() as tmp:
            directory = Path(tmp)
            data = directory/'catalog'
            result = subprocess.run([sys.executable, '-B', str(BRIDGE_CLI),
                                     '--export-private', str(image), '--no-replay'],
                                    env=os.environ | {'XDG_STATE_HOME': str(directory/'state'),
                                                      'XDG_DATA_HOME': str(data)},
                                    capture_output=True, text=True)
            self.assertEqual(result.returncode, 0, result.stderr)
            export = Path(result.stdout.strip().splitlines()[-1])
            self.assertTrue(export.is_relative_to(directory))
            self.assertTrue((export/'PRISM-Classic-Light.colors').is_file())
            self.assertTrue((export/'PRISM-Classic-Dark.colors').is_file())
            self.assertFalse(data.exists())

    def test_replay_is_optional_without_color_changes(self):
        image = ROOT/WALLPAPER/'upstream/adapters/wallpaper/tests/fixtures/orange-cube.png'
        phases = []
        for option in ([], ['--no-replay']):
            with tempfile.TemporaryDirectory() as tmp:
                result = subprocess.run([sys.executable,'-B',str(BRIDGE_CLI),'--analyze',str(image),*option],
                                        env=os.environ | {'XDG_STATE_HOME':tmp}, capture_output=True, text=True)
                self.assertEqual(result.returncode,0,result.stderr)
                path = Path(result.stdout.strip())
                files = path/'analysis/schemes'
                event = json.loads((path/'events.jsonl').read_text().splitlines()[0])
                self.assertEqual(event['provider_sha256'], CLASSIC_ARCHIVE)
                self.assertEqual(event['image_sha256'],digest(image))
                self.assertEqual((path/'analysis/roles.tsv').exists(),not option)
                self.assertEqual(event['argb_sha256'] is None,bool(option))
                phases.append(tuple((files/f'MonetKDE{mode}.colors').read_bytes() for mode in ('Light','Dark')) +
                              ((path/'analysis/analysis-private.colors').read_bytes(),))
        self.assertEqual(*phases)


if __name__ == '__main__':
    build = Path(sys.argv[1]).resolve()
    if not build.is_relative_to(ROOT) or build == ROOT:
        sys.exit('Use a private build directory inside prism-5.')
    WALLPAPER_BIN = build/'wallpaper/monet-kde-wallpaper'
    with tempfile.TemporaryDirectory(dir=build/'scratch') as tmp:
        tmp=Path(tmp)
        os.environ.update(TMPDIR=str(tmp), HOME=str(tmp), QT_QPA_PLATFORM='offscreen',
                          DBUS_SESSION_BUS_ADDRESS='unix:path=/nonexistent-r77-bus',
                          DBUS_SYSTEM_BUS_ADDRESS=f'unix:path={tmp}/no-system-bus')
        for name in ('CONFIG', 'DATA', 'CACHE', 'STATE', 'RUNTIME'):
            directory = tmp/name.lower()
            directory.mkdir(mode=0o700)
            os.environ['XDG_RUNTIME_DIR' if name == 'RUNTIME' else f'XDG_{name}_HOME'] = str(directory)
        tempfile.tempdir = str(tmp)
        lib=stage(tmp)
        os.environ['MONET_KDE_PREFIX']=str(lib.parent)
        ctrl=lib/'monet-kde-theme-controller'
        ctl=load('controller',ctrl/'controller.py')
        GUARD=load('writer_guard',ctrl/'writer_guard.py')
        DELIVERY=load('native_delivery',ROOT/CONTROLLER/'native_delivery.py')
        AUTOFOLLOW=load('autofollow',lib/'prism-kde-auto-follow/autofollow.py')
        BRIDGE_CLI=lib/'prism-kde-wallpaper-bridge/bridge.py'
        for name in ('seed','classic_replay','monet_kde_generate'):
            target=build/'bridge'/name
            if not target.is_file() or not WALLPAPER_BIN.is_file():
                sys.exit('Build Bridge and Wallpaper in the supplied directory first.')
            (BRIDGE_CLI.parent/name).symlink_to(target)
        READERS=[runpy.run_path(str(ROOT/READER))['load_generation'], ctl.load_generation,
                 runpy.run_path(str(lib/'monet-kde-wallpaper/orchestrator/controller_contract/controller.py'))['load_generation']]
        suite=unittest.TestSuite(unittest.defaultTestLoader.loadTestsFromTestCase(case)
                                 for case in (ReceiptV2,Authority,Bridge))
        sys.path.insert(0,str(ROOT/CONTROLLER/'tests'))
        archived=runpy.run_path(str(ROOT/CONTROLLER/'tests/test_controller.py'))
        for test in unittest.defaultTestLoader.loadTestsFromTestCase(archived['ControllerTests']):
            if test._testMethodName != 'test_cli_no_apply':
                suite.addTest(test)
        sys.exit(not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful())
