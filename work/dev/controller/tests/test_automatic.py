import json
import shutil
import unittest
from pathlib import Path

import test_transaction as fixtures
from automatic import watch
from controller import Invalid, digest, read
from transaction import execute


class AutomaticTests(unittest.TestCase):
    metadata = fixtures.TransactionTests.metadata
    setUp = fixtures.TransactionTests.setUp

    def run_watch(self, **kwargs):
        return watch(self.lab, self.root/'current.json', 'dark', iterations=2,
                     **kwargs)

    def publish_second(self, interval):
        old = self.gen
        self.gen = self.root/('b'*64)
        shutil.copytree(old, self.gen)
        self.m['generation'] = 'b'*64
        for kind in ('light', 'dark'):
            self.m[kind+'_path'] = str(self.gen/('MonetKDE'+kind.title()+'.colors'))
        self.metadata()
        receipt = json.loads((self.gen/'receipt.json').read_text())
        receipt.update(generation='b'*64,
                       metadata_sha256=digest(read(self.gen/'metadata.json')))
        (self.gen/'receipt.json').write_text(json.dumps(receipt))

    def test_publication_change_and_rollback(self):
        events = []
        self.run_watch(emit=events.append, sleep=self.publish_second)
        self.assertEqual([e['generation'] for e in events], ['a'*64, 'b'*64])
        execute(self.lab, action='rollback')
        self.assertIn(b'MonetController-'+b'a'*64+b'-dark',
                      read(self.lab/'config/kdeglobals'))

    def test_duplicate_and_restart(self):
        events = []
        self.run_watch(emit=events.append, sleep=lambda _: None)
        self.assertEqual(len(events), 1)
        events.clear()
        self.run_watch(emit=events.append, sleep=lambda _: None)
        self.assertTrue(events[0]['noop'])

    def test_tampered_update_stops_without_mutation(self):
        def corrupt(_):
            self.before = read(self.lab/'config/kdeglobals')
            (self.gen/'MonetKDEDark.colors').write_bytes(b'corrupt')
        with self.assertRaises(Invalid):
            self.run_watch(sleep=corrupt)
        self.assertEqual(self.before, read(self.lab/'config/kdeglobals'))

    def test_legacy_not_automatically_applied(self):
        (self.gen/'receipt.json').unlink()
        with self.assertRaises(Invalid):
            self.run_watch()
        self.assertEqual(self.original, read(self.lab/'config/kdeglobals'))

    def test_watcher_exclusivity_and_release(self):
        def competing(_):
            with self.assertRaises(BlockingIOError):
                self.run_watch()
        self.run_watch(sleep=competing)
        self.run_watch(sleep=lambda _: None)

    def test_invalid_policy(self):
        for interval in (float('nan'), float('inf'), 0, -1):
            with self.assertRaises(Invalid):
                watch(self.lab, self.root/'current.json', interval=interval)
        with self.assertRaises(Invalid):
            watch(self.lab, self.gen)

    def test_forbidden_destination(self):
        with self.assertRaises(Invalid):
            watch(Path.home(), self.root/'current.json', iterations=1)

    def test_failed_update_releases_watcher(self):
        original = read(self.gen/'receipt.json')
        (self.gen/'receipt.json').write_text('{}')
        with self.assertRaises((Invalid, KeyError)):
            self.run_watch()
        (self.gen/'receipt.json').write_bytes(original)
        self.run_watch(sleep=lambda _: None)

    def test_context_change_rejected(self):
        def change(interval):
            self.publish_second(interval)
            self.m['screen'] = 'different-screen'
            self.metadata()
            path = self.gen/'receipt.json'
            receipt = json.loads(path.read_text())
            receipt.update(screen='different-screen',
                           metadata_sha256=digest(read(self.gen/'metadata.json')))
            path.write_text(json.dumps(receipt))
            self.before = read(self.lab/'config/kdeglobals')
        with self.assertRaises(Invalid):
            self.run_watch(sleep=change)
        self.assertEqual(self.before, read(self.lab/'config/kdeglobals'))

    def test_replay_rejected(self):
        original = read(self.root/'current.json')
        def change(interval):
            if self.gen.name == 'a'*64:
                self.publish_second(interval)
            else:
                (self.root/'current.json').write_bytes(original)
        with self.assertRaisesRegex(Invalid, 'replay'):
            watch(self.lab, self.root/'current.json', 'dark', iterations=3, sleep=change)
