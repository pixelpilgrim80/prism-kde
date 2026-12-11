"""Isolated file executor. No session discovery, subprocesses or D-Bus calls."""
import base64
import fcntl
import io
import json
import os
from pathlib import Path
import stat
import re
import tempfile
from controller import Invalid, read, document, digest, load_generation, plan, ini

MARKER = b'monet-controller-isolated-v2\n'

def initialize():
    root = Path(tempfile.mkdtemp(prefix='monet-controller-lab-', dir='/tmp'))
    (root / '.monet-lab').write_bytes(MARKER)
    for name in ('config', 'data', 'journal'):
        (root / name).mkdir(mode=0o700)
    (root / 'data/color-schemes').mkdir(mode=0o700)
    return root

class Sandbox:
    def __init__(self, root):
        self.root = Path(os.path.abspath(root))
        if self.root.parent != Path('/tmp') or not self.root.name.startswith('monet-controller-lab-'):
            raise Invalid('explicit /tmp/monet-controller-lab-* root required')
        if read(self.root / '.monet-lab') != MARKER:
            raise Invalid('unverified test root')
        self.fd = os.open(self.root, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
        st = os.fstat(self.fd)
        if st.st_uid != os.getuid() or stat.S_IMODE(st.st_mode) != 0o700:
            os.close(self.fd)
            raise Invalid('test root must be private and owned by caller')
        self.dirs = {}
        try:
            for name in ('config','data','journal'):
                self.dirs[name] = os.open(name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=self.fd)
            self.dirs['schemes'] = os.open('color-schemes', os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=self.dirs['data'])
            self.lock = os.open('lock', os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW | os.O_NONBLOCK, 0o600, dir_fd=self.dirs['journal'])
            if not stat.S_ISREG(os.fstat(self.lock).st_mode):
                raise Invalid('invalid lock')
            fcntl.flock(self.lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BaseException:
            self.close()
            raise

    def close(self):
        if hasattr(self,'lock'):
            os.close(self.lock)
        for fd in self.dirs.values():
            os.close(fd)
        os.close(self.fd)

    def get(self, area, name):
        fd = None
        try:
            fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=self.dirs[area])
            st = os.fstat(fd)
            if not stat.S_ISREG(st.st_mode) or st.st_nlink != 1 or st.st_size > 1048576:
                raise Invalid('unsafe sandbox file')
            data = os.read(fd,1048577)
            if os.fstat(fd) != st:
                # atime changes are irrelevant
                after = os.fstat(fd)
                if (after.st_size,after.st_mtime_ns,after.st_ctime_ns) != (st.st_size,st.st_mtime_ns,st.st_ctime_ns):
                    raise Invalid('concurrent read')
            return {'bytes':base64.b64encode(data).decode(), 'mode':stat.S_IMODE(st.st_mode)}
        except FileNotFoundError:
            return None
        finally:
            if fd is not None: os.close(fd)

    def put(self, area, name, image):
        directory = self.dirs[area]
        if image is None:
            os.unlink(name, dir_fd=directory)
        else:
            temporary = '.stage-' + os.urandom(16).hex()
            fd = os.open(temporary,os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,0o600,dir_fd=directory)
            try:
                data=base64.b64decode(image['bytes'],validate=True)
                with os.fdopen(fd,'wb',closefd=False) as f:
                    f.write(data);f.flush();os.fchmod(fd,image['mode']);os.fsync(fd)
                os.rename(temporary,name,src_dir_fd=directory,dst_dir_fd=directory)
            finally:
                os.close(fd)
                try:os.unlink(temporary,dir_fd=directory)
                except FileNotFoundError:pass
        os.fsync(directory)

    def journal(self,j):
        self.put('journal','transaction.json',image(json.dumps(j,sort_keys=True).encode()))

    def previous(self):
        value=self.get('journal','transaction.json')
        if not value:return None
        j=document(base64.b64decode(value['bytes']))
        if j.get('version') != 2 or not isinstance(j.get('operations'),list) or len(j['operations']) != 3:
            raise Invalid('incomplete or invalid journal')
        for index,op in enumerate(j['operations']):
            if index < 2:
                valid=op['area']=='schemes' and re.fullmatch(r'MonetController-[a-f0-9]{64}-(light|dark)\.colors',op['name'])
            else:valid=op['area']=='config' and op['name']=='kdeglobals'
            if not valid:raise Invalid('invalid journal destination')
            for key in ('before','after'):
                img=op[key]
                if img is not None:
                    if not isinstance(img['mode'],int) or not 0 <= img['mode'] <= 0o777:
                        raise Invalid('invalid journal mode')
                    base64.b64decode(img['bytes'],validate=True)
        return j

    def rollback(self,j,fault=None):
        j['phase']='rolling-back';self.journal(j)
        for op in reversed(j['operations']):
            current=self.get(op['area'],op['name'])
            if current == op['before']:continue
            if current != op['after']:
                j['phase']='conflict';self.journal(j)
                raise Invalid('rollback preserves concurrent modification: '+op['name'])
            self.put(op['area'],op['name'],op['before'])
            if fault == 'during-rollback':raise Invalid('injected during-rollback')
        j['phase']='rolled-back';self.journal(j)
        return j

def image(data):
    return {'bytes':base64.b64encode(data).decode(),'mode':0o600}

def execute(root,generation=None,mode='follow-kde',action='execute',fault=None,_loaded=None):
    box=Sandbox(root)
    try:
        previous=box.previous()
        if previous and previous['phase'] not in ('committed','rolled-back'):
            box.rollback(previous,fault)
            if action != 'recover':raise Invalid('unfinished transaction recovered; retry explicitly')
        if action == 'recover':return box.previous() or {'phase':'clean'}
        if action == 'rollback':
            if not previous:raise Invalid('no transaction')
            return box.rollback(previous,fault)
        if fault == 'before-preparation':raise Invalid('injected before-preparation')
        m,receipt,files=_loaded if _loaded is not None else load_generation(generation)
        state_path=box.root/'config/kdeglobals'
        p=plan(generation,state_path,mode,_loaded=(m,receipt,files))
        state=box.get('config','kdeglobals')
        if state is None or digest(base64.b64decode(state['bytes'])) != p['current']['sha256']:
            raise Invalid('snapshot changed')
        c=ini(base64.b64decode(state['bytes']))
        if any('[$' in line for line in base64.b64decode(state['bytes']).decode().splitlines()) or c.has_option('General','AccentColor'):
            raise Invalid('unsupported KConfig flags/accent override')
        for section,values in p['kconfig']['merge'].items():
            if not c.has_section(section):c.add_section(section)
            for key,value in values.items():c.set(section,key,value)
        stream=io.StringIO();c.write(stream,space_around_delimiters=False)
        operations=[]
        for kind in ('light','dark'):
            name='MonetController-'+m['generation']+'-'+kind+'.colors'
            before=box.get('schemes',name);after=image(files[kind][1])
            if before is not None and before != after:raise Invalid('scheme destination conflict')
            operations.append({'area':'schemes','name':name,'before':before,'after':after})
        operations.append({'area':'config','name':'kdeglobals','before':state,'after':image(stream.getvalue().encode())})
        if all(op['before']==op['after'] for op in operations):return {'phase':'committed','noop':True}
        j={'version':2,'plan_id':p['plan_id'],'phase':'snapshot','operations':operations,'notifications':'none; isolated file simulation'}
        box.journal(j)
        if fault=='after-snapshot':raise Invalid('injected after-snapshot')
        for index,op in enumerate(operations):
            if index==2 and fault=='before-kconfig':raise Invalid('injected before-kconfig')
            if box.get(op['area'],op['name']) != op['before']:raise Invalid('concurrent modification before write')
            j['phase']='writing-'+str(index);box.journal(j)
            box.put(op['area'],op['name'],op['after'])
            if fault == ('after-one-schema','after-both-schemas','after-kconfig')[index]:raise Invalid('injected '+fault)
        j['phase']='committed';box.journal(j)
        return j
    finally:box.close()
