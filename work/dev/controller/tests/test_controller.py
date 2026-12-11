import copy
import json
from pathlib import Path
import subprocess
import sys
import tempfile
import unittest
sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from controller import *
from prepare_input import seal
from simulation import Lab

FIX = Path(__file__).parent / 'fixtures'
class ControllerTests(unittest.TestCase):
    def setUp(self):
        self.t = tempfile.TemporaryDirectory()
        self.root = Path(self.t.name)
        self.gen = self.root / ('a'*64)
        self.gen.mkdir()
        self.m = document(read(FIX / 'wallpaper-metadata.json'))
        self.m['generation'] = 'a'*64
        for mode in ('light','dark'):
            name = 'MonetKDE' + mode.title() + '.colors'
            (self.gen / name).write_bytes(read(FIX / name))
            self.m[mode + '_path'] = str(self.gen / name)
        self.metadata()
        seal(self.gen)
        self.state = self.root / 'state'
        self.state.write_bytes(read(FIX / 'MonetKDELight.colors') + b'')
        self.addCleanup(self.t.cleanup)

    def metadata(self):
        data = json.dumps(self.m).encode()
        (self.gen / 'metadata.json').write_bytes(data)
        (self.root / 'current.json').write_bytes(data)

    def reseal(self):
        (self.gen / 'controller-input.json').unlink()
        self.metadata()
        seal(self.gen)

    def reject(self):
        with self.assertRaises((Invalid, OSError, KeyError, ValueError)):
            plan(self.gen, self.state, 'light')

    def test_valid_modes_and_idempotence(self):
        for mode in ('light','dark','follow-kde'):
            p = plan(self.gen,self.state,mode)
            self.assertFalse(p['executable'])
            self.assertEqual(p,plan(self.gen,self.state,mode))
            out = self.root/'output'
            publish(out,p)
            f = out/('plan-'+p['plan_id']+'.json')
            before = f.stat().st_mtime_ns
            publish(out,p)
            self.assertEqual(before,f.stat().st_mtime_ns)

    def test_follow_kde_ignores_name(self):
        self.state.write_bytes(read(FIX/'MonetKDEDark.colors').replace(b'Monet KDE Dark',b'LIGHT MISLEADING'))
        self.assertEqual(plan(self.gen,self.state,'follow-kde')['desired_mode'],'dark')
        self.state.write_text('[General]\nColorScheme=Dark\n')
        self.reject()

    def test_missing_metadata(self):
        (self.gen/'metadata.json').unlink()
        self.reject()

    def test_missing_receipt(self):
        (self.gen/'controller-input.json').unlink()
        self.reject()

    def test_hash_error(self):
        with (self.gen/'MonetKDELight.colors').open('ab') as f: f.write(b'\n')
        self.reject()

    def test_metadata_hash(self):
        self.m['source_sha256']='0'*64
        self.metadata()
        self.reject()

    def test_source_hash(self):
        r=document(read(self.gen/'controller-input.json'))
        r['source_sha256']='0'*64
        (self.gen/'controller-input.json').write_text(json.dumps(r))
        self.reject()

    def test_incomplete(self):
        (self.gen/'MonetKDEDark.colors').unlink()
        self.reject()

    def test_external_path(self):
        self.m['light_path']='/usr/share/color-schemes/MonetKDELight.colors'
        self.reseal()
        self.reject()

    def test_symlink(self):
        f=self.gen/'MonetKDELight.colors'
        f.unlink()
        f.symlink_to(FIX.resolve()/'MonetKDELight.colors')
        self.reject()

    def test_obsolete(self):
        (self.root/'current.json').write_text('{}')
        self.reject()

    def test_roles_even_with_new_receipt(self):
        f=self.gen/'MonetKDELight.colors'
        f.write_bytes(read(f).replace(b'ForegroundLink=',b'EvilRole='))
        with self.assertRaises(Invalid): self.reseal()

    def test_conflicts_change_plan(self):
        before=plan(self.gen,self.state,'light')
        with self.state.open('ab') as f:f.write(b'\n# concurrent edit\n')
        self.assertNotEqual(before['plan_id'],plan(self.gen,self.state,'light')['plan_id'])

    def test_simulated_rollback_crash_and_conflicts(self):
        for phase in ('prepared','written'):
            lab=Lab()
            lab.run(digest(b'previous'),phase)
            lab.recover()
            self.assertEqual(lab.file.read_bytes(),b'previous')
            lab.temp.cleanup()
        lab=Lab()
        with self.assertRaises(Invalid): lab.run('wrong')
        lab.run(digest(b'previous'),'written')
        lab.file.write_bytes(b'external edit')
        with self.assertRaises(Invalid):lab.recover()
        self.assertEqual(lab.file.read_bytes(),b'external edit')
        lab.temp.cleanup()

    def test_cli_no_apply(self):
        run=subprocess.run([sys.executable,str(Path(__file__).resolve().parents[1]/'controller.py'),'--apply'],capture_output=True)
        self.assertNotEqual(run.returncode,0)

    def test_color_adapter_contract(self):
        adapter=document(read(FIX/'color-adapter-metadata.json'))
        self.m['adapter_metadata']=adapter
        self.m['generation_event']={'origin':'explicit_color_adapter_export'}
        for mode in ('light','dark'):
            name='MonetKDE'+mode.title()+'.colors'
            (self.gen/name).write_bytes(read(FIX/'color-adapter'/name))
        self.reseal()
        for mode in ('light','dark'):
            self.assertEqual(plan(self.gen,self.state,mode)['desired_mode'],mode)

    def test_malformed_json(self):
        (self.gen/'metadata.json').write_text('[]')
        self.reject()

    def test_live_output_rejected(self):
        with self.assertRaises(Invalid):publish(Path.home()/'.config'/'monet-test',plan(self.gen,self.state,'light'))

if __name__=='__main__':unittest.main()
