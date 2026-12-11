"""Bounded native catalog tests. No real session or KDE writes."""
import copy
from pathlib import Path
import unittest
from unittest.mock import patch
import test_transaction as fixtures
from controller import Invalid, load_generation, read
import native

class LifecycleTests(unittest.TestCase):
    metadata = fixtures.TransactionTests.metadata
    setUp = fixtures.TransactionTests.setUp

    def palette(self, tag):
        m, receipt, files = load_generation(self.gen)
        files = {mode:(value[0],value[1]+b'# palette '+tag.encode()+b'\n',value[2]) for mode,value in files.items()}
        return m, receipt, files

    def count(self):
        return len(list((self.lab/'data/color-schemes').glob('MonetKDE-R7-*.colors')))

    def test_cycles_restart_repeat_and_bound(self):
        selected = ''
        for tag in ['A','B','C','A','B','A']*10:
            names = native.prepare(self.palette(tag),str(self.lab/'data'),selected)
            self.assertNotEqual(selected,names['light'])
            selected=names['light']
            self.assertLessEqual(self.count(),4)
        path=self.lab/'data/color-schemes'/(selected+'.colors')
        import hashlib
        stamp=path.stat().st_mtime_ns
        same=native.prepare(self.palette('A'),str(self.lab/'data'),selected,hashlib.sha1(read(path)).hexdigest())
        self.assertEqual(same['light'],selected)
        self.assertEqual(path.stat().st_mtime_ns,stamp)
        # No process state/manifest is required on restart.
        self.assertEqual(same,native.prepare(self.palette('A'),str(self.lab/'data'),selected,hashlib.sha1(read(path)).hexdigest()))

    def test_equivalent_generation_reuses_slots(self):
        a=self.palette('A');b=copy.deepcopy(a);b[0]['generation']='b'*64
        names=native.prepare(a,str(self.lab/'data'))
        self.assertEqual(names,native.prepare(b,str(self.lab/'data')))
        self.assertEqual(self.count(),2)

    def test_foreign_and_similar_names_untouched(self):
        directory=self.lab/'data/color-schemes'
        paths=[directory/'User.colors',directory/'MonetKDE-R7-Light-personal.colors',directory/('Monet-'+'a'*64+'-light.colors')]
        for path in paths:path.write_bytes(b'user bytes')
        native.prepare(self.palette('A'),str(self.lab/'data'))
        for path in paths:self.assertEqual(read(path),b'user bytes')
        occupied=directory/'MonetKDE-R7-Dark-2.colors';occupied.write_bytes(b'user exact basename')
        before={p.name:read(p) for p in directory.iterdir()}
        with self.assertRaisesRegex(Invalid,'conflict'):native.prepare(self.palette('B'),str(self.lab/'data'))
        self.assertEqual(before,{p.name:read(p) for p in directory.iterdir()})

    def test_modified_managed_file_is_preserved(self):
        names=native.prepare(self.palette('A'),str(self.lab/'data'))
        path=self.lab/'data/color-schemes'/(names['light']+'.colors')
        path.write_bytes(read(path)+b'# user change\n')
        with self.assertRaisesRegex(Invalid,'conflict'):native.prepare(self.palette('B'),str(self.lab/'data'))
        self.assertTrue(read(path).endswith(b'# user change\n'))

    def test_write_failure_no_apply_or_partial_stage(self):
        native.prepare(self.palette('A'),str(self.lab/'data'))
        directory=self.lab/'data/color-schemes';before={p.name:read(p) for p in directory.iterdir()}
        real=native.os.fsync;calls=[]
        def fail_second(fd):
            calls.append(fd)
            if len(calls)==2:raise OSError('injected staging failure')
            real(fd)
        info=dict(mode='light',scheme='User',scheme_hash='',scheme_immutable=False,data_home=str(self.lab/'data'))
        with patch.object(native,'inspect_kde',return_value=info),patch.object(native.os,'fsync',side_effect=fail_second),patch.object(native.subprocess,'run') as apply:
            with self.assertRaises(OSError):native.apply_generation(self.gen,loaded=self.palette('B'))
            apply.assert_not_called()
        self.assertEqual(before,{p.name:read(p) for p in directory.iterdir()})
        native.prepare(self.palette('B'),str(self.lab/'data'))

    def test_stale_selected_hash_uses_other_slot(self):
        names=native.prepare(self.palette('A'),str(self.lab/'data'))
        result=native.prepare(self.palette('A'),str(self.lab/'data'),names['light'],'stale')
        self.assertNotEqual(names['light'],result['light'])

    def test_symlink_not_replaced(self):
        path=self.lab/'data/color-schemes/MonetKDE-R7-Light-1.colors'
        target=self.lab/'user';target.write_bytes(b'user');path.symlink_to(target)
        with self.assertRaises(Invalid):native.prepare(self.palette('A'),str(self.lab/'data'))
        self.assertEqual(read(target),b'user')
