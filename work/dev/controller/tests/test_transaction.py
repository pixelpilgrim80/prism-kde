import base64
import json
import os
from pathlib import Path
import subprocess
import sys
import shutil
import unittest
import test_controller as baseline
FIX=baseline.FIX
from controller import *
from transaction import initialize, execute, Sandbox

class TransactionTests(unittest.TestCase):
    metadata = baseline.ControllerTests.metadata
    def setUp(self):
        baseline.ControllerTests.setUp(self)
        self.lab=initialize()
        self.addCleanup(shutil.rmtree,self.lab)
        (self.lab/'config/kdeglobals').write_bytes(read(self.state))
        self.original=read(self.lab/'config/kdeglobals')
        r=document(read(self.gen/'controller-input.json'));r.update(version=2,complete=True,source_status=self.m.get('source_status','snapshot_verified'),generation_event=self.m['generation_event'])
        for key in ('seed','variant','requested_spec','effective_spec','screen','activity','containment'):r[key]=self.m.get(key)
        for kind in ('light','dark'):r[kind+'_file']='MonetKDE'+kind.title()+'.colors'
        (self.gen/'receipt.json').write_text(json.dumps(r))

    def test_r2_manifest(self):
        self.assertEqual(plan(self.gen,self.state,'light'),plan(self.root/'current.json',self.state,'light'))

    def test_execute_rollback_idempotent(self):
        self.assertEqual(execute(self.lab,self.gen,'dark')['phase'],'committed')
        self.assertTrue(execute(self.lab,self.gen,'dark')['noop'])
        self.assertEqual(execute(self.lab,action='rollback')['phase'],'rolled-back')
        self.assertEqual(read(self.lab/'config/kdeglobals'),self.original)
        self.assertEqual(list((self.lab/'data/color-schemes').iterdir()),[])
        execute(self.lab,action='rollback')

    def test_all_faults_restart(self):
        for fault in ('before-preparation','after-snapshot','after-one-schema','after-both-schemas','before-kconfig','after-kconfig'):
            command=[sys.executable,str(Path(__file__).resolve().parents[1]/'controller.py'),'--execute','--test-root',str(self.lab),'--generation',str(self.gen),'--mode','dark','--fault',fault]
            result=subprocess.run(command,capture_output=True)
            self.assertEqual(result.returncode,2,result.stdout)
            execute(self.lab,action='recover')
            self.assertEqual(read(self.lab/'config/kdeglobals'),self.original)
            self.assertEqual(list((self.lab/'data/color-schemes').glob('*.colors')),[])

    def test_rollback_interrupt(self):
        execute(self.lab,self.gen,'dark')
        with self.assertRaises(Invalid):execute(self.lab,action='rollback',fault='during-rollback')
        execute(self.lab,action='recover')
        self.assertEqual(read(self.lab/'config/kdeglobals'),self.original)

    def test_concurrent_rollback_preserves(self):
        execute(self.lab,self.gen,'dark')
        (self.lab/'config/kdeglobals').write_bytes(b'external change')
        with self.assertRaises(Invalid):execute(self.lab,action='rollback')
        self.assertEqual(read(self.lab/'config/kdeglobals'),b'external change')

    def test_lock_stale_and_busy(self):
        box=Sandbox(self.lab)
        with self.assertRaises(BlockingIOError):execute(self.lab,self.gen,'dark')
        box.close()
        execute(self.lab,self.gen,'dark')

    def test_forbidden_roots(self):
        for root in ('/',str(Path.home()),str(Path.home()/'.config'),'/usr/share/color-schemes'):
            with self.assertRaises(Invalid):execute(root,self.gen,'dark')

    def test_symlink_destination(self):
        (self.lab/'config/kdeglobals').unlink()
        (self.lab/'config/kdeglobals').symlink_to(self.state)
        with self.assertRaises(OSError):execute(self.lab,self.gen,'dark')

    def test_abrupt_process_exit(self):
        code = """
import sys,os
sys.path.insert(0,sys.argv[1])
import transaction
original=transaction.Sandbox.put
def put(self,area,name,img):
    original(self,area,name,img)
    if area=='schemes':os._exit(77)
transaction.Sandbox.put=put
transaction.execute(sys.argv[2],sys.argv[3],'dark')
"""
        result=subprocess.run([sys.executable,'-c',code,str(Path(__file__).resolve().parents[1]),str(self.lab),str(self.gen)])
        self.assertEqual(result.returncode,77)
        execute(self.lab,action='recover')
        self.assertEqual(read(self.lab/'config/kdeglobals'),self.original)
        self.assertEqual(list((self.lab/'data/color-schemes').glob('*.colors')),[])

    def test_invalid_journal_preserves_state(self):
        (self.lab/'journal/transaction.json').write_text('{')
        with self.assertRaises(ValueError):execute(self.lab,action='recover')
        self.assertEqual(read(self.lab/'config/kdeglobals'),self.original)

    def test_receipt_tampering(self):
        path=self.gen/'receipt.json'
        original=path.read_bytes()
        for key,value in [('complete',False),('source_status','UNSUPPORTED'),('light_file','../escape'),('seed','#00000000'),('light_sha256','0'*64),('generation_event',{'origin':'forged'})]:
            r=document(original);r[key]=value;path.write_text(json.dumps(r))
            with self.assertRaises(Invalid):plan(self.gen,self.state,'light')
        path.write_bytes(original)

    def test_pointer_is_captured_once(self):
        import controller
        from unittest.mock import patch
        original=controller.read
        def capture(path,*args,**kwargs):
            data=original(path,*args,**kwargs)
            if Path(path).name=='current.json':
                (self.root/'current.json').write_text('{}')
            return data
        with patch.object(controller,'read',capture):
            result=controller.load_generation(self.root/'current.json')
        self.assertEqual(result[0]['generation'],self.m['generation'])
        with self.assertRaises(Invalid):controller.load_generation(self.gen)

    def test_path_traversal_journal_rejected(self):
        execute(self.lab,self.gen,'dark')
        path=self.lab/'journal/transaction.json';j=document(read(path))
        j['operations'][0]['name']='../../outside'
        path.write_text(json.dumps(j))
        with self.assertRaises(Invalid):execute(self.lab,action='rollback')
