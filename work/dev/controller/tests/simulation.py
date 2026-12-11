"""Test-only crash/recovery model. No API to supply filesystem destinations."""
import json
import os
from pathlib import Path
import tempfile
from controller import digest, Invalid

class Lab:
    def __init__(self):
        self.temp = tempfile.TemporaryDirectory(prefix='monet-theme-transaction-')
        self.root = Path(self.temp.name)
        self.file = self.root / 'simulated-kdeglobals'
        self.file.write_bytes(b'previous')
        self.journal = self.root / 'journal.json'

    def atomic(self, path, data):
        staging = self.root / 'staged'
        with staging.open('wb') as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.replace(staging, path)
        fd = os.open(self.root, os.O_DIRECTORY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)

    def run(self, expected, interrupt=None):
        old = self.file.read_bytes()
        if digest(old) != expected:
            raise Invalid('concurrent configuration change')
        journal = {'before': old.hex(), 'after': b'desired'.hex(), 'phase': 'prepared'}
        self.atomic(self.journal, json.dumps(journal).encode())
        if interrupt == 'prepared':
            return
        self.atomic(self.file, b'desired')
        if interrupt == 'written':
            return
        journal['phase'] = 'committed'
        self.atomic(self.journal, json.dumps(journal).encode())

    def recover(self):
        j = json.loads(self.journal.read_bytes())
        if j['phase'] == 'committed':
            return
        current = self.file.read_bytes()
        if current not in (bytes.fromhex(j['before']), bytes.fromhex(j['after'])):
            raise Invalid('rollback conflict')
        self.atomic(self.file, bytes.fromhex(j['before']))
        self.journal.unlink()
