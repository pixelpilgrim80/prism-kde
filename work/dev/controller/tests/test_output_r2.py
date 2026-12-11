"""OUTPUT R2: the Classic adapter hands its exact RGB bytes to one guarded writer."""
import contextlib
import io
import os
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
from unittest.mock import patch

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import controller
import writer_guard


class OutputR2Tests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.generator = os.environ.get('PRISM_OUTPUT_R2_GENERATOR')

    def setUp(self):
        if not self.generator:
            self.skipTest('set PRISM_OUTPUT_R2_GENERATOR to the compiled R1 adapter executable')
        self.temp = tempfile.TemporaryDirectory()
        self.addCleanup(self.temp.cleanup)
        self.root = Path(self.temp.name)
        self.schemes = self.root / 'adapter'
        self.schemes.mkdir()
        subprocess.run([self.generator, '--seed', '4285F4', '--output', str(self.schemes)],
                       check=True, capture_output=True, timeout=30)

    def test_exact_engine_output_accepted(self):
        result = controller.adapter_output(self.schemes)
        for mode in ('light', 'dark'):
            self.assertEqual(result[mode], (self.schemes/('MonetKDE'+mode.title()+'.colors')).read_bytes())

    def test_mapping_tampering_rejected(self):
        name = self.schemes / 'mapping-light.tsv'
        name.write_bytes(name.read_bytes().replace(b'\tsurface\t', b'\tnot_google\t', 1))
        with self.assertRaisesRegex(controller.Invalid, 'provenance'):
            controller.adapter_output(self.schemes)

    def test_scheme_tampering_rejected(self):
        name = self.schemes / 'MonetKDEDark.colors'
        name.write_bytes(name.read_bytes().replace(b'BackgroundNormal=', b'WrongRole=', 1))
        with self.assertRaises(controller.Invalid):
            controller.adapter_output(self.schemes)

    def test_missing_mode_rejected(self):
        (self.schemes / 'MonetKDEDark.colors').unlink()
        with self.assertRaises(OSError):
            controller.adapter_output(self.schemes)

    def test_wrong_mode_rejected(self):
        name = self.schemes / 'MonetKDEDark.colors'
        name.write_bytes((self.schemes / 'MonetKDELight.colors').read_bytes())
        with self.assertRaisesRegex(controller.Invalid, 'Light/Dark'):
            controller.adapter_output(self.schemes)

    def test_partial_mapping_rejected(self):
        name = self.schemes / 'mapping-light.tsv'
        lines = name.read_text().splitlines(keepends=True)
        name.write_text(''.join(lines[:-1]))
        with self.assertRaisesRegex(controller.Invalid, 'incomplete'):
            controller.adapter_output(self.schemes)

    def test_writer_guard_exports_exact_bytes_in_isolated_state(self):
        state = self.root / 'state'
        runtime = self.root / 'runtime'
        state.mkdir(mode=0o700)
        runtime.mkdir(mode=0o700)
        with patch.dict(os.environ, {'XDG_STATE_HOME':str(state), 'XDG_RUNTIME_DIR':str(runtime)}):
            payload = controller.adapter_output(self.schemes)
            result = writer_guard.export_schemes(payload, 'controller')
            for mode in ('light', 'dark'):
                self.assertEqual((result/('PRISM-Classic-'+mode.title()+'.colors')).read_bytes(),payload[mode])
            self.assertFalse((self.root / 'config/kdeglobals').exists())

    def test_cli_validates_before_writer(self):
        (self.schemes/'mapping-light.tsv').write_bytes(b'bad\n')
        argv = ['controller.py', '--output-r2-export', '--adapter-dir', str(self.schemes)]
        with patch.object(sys, 'argv', argv), \
             patch.object(writer_guard, 'export_schemes', side_effect=AssertionError('writer invoked')), \
             contextlib.redirect_stdout(io.StringIO()) as out:
            result = controller.main()
        self.assertEqual(result,2)
        self.assertIn('mapping provenance',out.getvalue())


if __name__ == '__main__':
    unittest.main()
