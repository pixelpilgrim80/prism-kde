import unittest
from unittest.mock import patch

import test_transaction as fixtures
import native
from controller import Invalid, read, load_generation


class NativeTests(unittest.TestCase):
    metadata = fixtures.TransactionTests.metadata
    setUp = fixtures.TransactionTests.setUp

    def test_prepare_both_roles_and_no_overwrite(self):
        loaded = load_generation(self.gen)
        names = native.prepare(loaded, str(self.lab/'data'))
        for mode in ('light', 'dark'):
            original = loaded[2][mode][2]
            prepared = native.ini(read(self.lab/'data/color-schemes'/(names[mode]+'.colors')))
            for group in original.sections():
                if group != 'General':
                    self.assertEqual(dict(original[group]), dict(prepared[group]))
        self.assertEqual(names, native.prepare(loaded, str(self.lab/'data')))
        path = self.lab/'data/color-schemes'/(names['dark']+'.colors')
        path.write_bytes(b'user modified')
        with self.assertRaises(Invalid):
            native.prepare(loaded, str(self.lab/'data'))
        self.assertEqual(read(path), b'user modified')

    def test_disable_prevents_apply_even_with_valid_generation(self):
        def forbidden(*args, **kwargs):
            self.fail('disabled consumer requested an application')
        consumer = native.NativeConsumer(self.root/'current.json', apply=forbidden)
        consumer.disable()
        self.assertEqual(consumer.consume({'status': 'generated'})['status'], 'disabled')

    def test_source_duplicate_does_not_reassert_manual_selection(self):
        calls = []
        def apply(*args, **kwargs):
            calls.append(args)
            return {'status': 'applied'}
        consumer = native.NativeConsumer(self.root/'current.json', apply=apply)
        event = {'status': 'generated', 'metadata': self.m}
        consumer.consume(event)
        consumer.consume(event)
        consumer.consume({'status': 'unchanged'})
        self.assertEqual(len(calls), 1)

    def test_superseded_publication_not_applied(self):
        consumer = native.NativeConsumer(self.root/'current.json',
                                        apply=lambda *a, **kw: self.fail('stale apply'))
        self.assertEqual(consumer.consume({'status': 'generated', 'metadata': {
            'generation': 'b'*64}})['status'], 'superseded')

    def test_native_follow_immutable_and_disable_before_request(self):
        info = {'mode': 'dark', 'scheme_immutable': False, 'data_home': str(self.lab/'data')}
        with patch.object(native, 'inspect_kde', return_value=info):
            result = native.apply_generation(self.gen, stopped=lambda: True)
            self.assertEqual(result['status'], 'disabled')
            info['scheme_immutable'] = True
            with self.assertRaisesRegex(Invalid, 'immutable'):
                native.apply_generation(self.gen)
            info.update(scheme_immutable=False, mode='ambiguous')
            with self.assertRaisesRegex(Invalid, 'ambiguous'):
                native.apply_generation(self.gen)

    def test_invalid_generation_never_calls_kde(self):
        (self.gen/'MonetKDELight.colors').write_bytes(b'invalid')
        with patch.object(native, 'inspect_kde', side_effect=AssertionError('must not invoke KDE')):
            with self.assertRaises(Invalid):
                native.apply_generation(self.gen)
