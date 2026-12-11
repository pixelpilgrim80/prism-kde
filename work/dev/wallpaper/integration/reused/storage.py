"""Atomic metadata/immutable-reference cache. No image or chromatic algorithms."""
from pathlib import Path
import json,hashlib,os,tempfile,fcntl,threading
ROOT=Path(os.environ.get('MONET_KDE_RUNTIME_ROOT',str(Path(os.environ.get('XDG_STATE_HOME',str(Path.home()/'.local/state')))/'monet-kde/native')))

def digest(path):
 h=hashlib.sha256()
 with Path(path).open('rb') as f:
  for b in iter(lambda:f.read(1024*1024),b''):h.update(b)
 return h.hexdigest()
def identity(value):return hashlib.sha256(json.dumps(value,sort_keys=True,separators=(',',':'),ensure_ascii=False).encode()).hexdigest()
def confined(path):
 p=Path(path).resolve()
 if p==ROOT or not p.is_relative_to(ROOT):raise ValueError('output must be strictly below R7.8')
 return p

def atomic_json(path,value,before_replace=None):
 path=Path(path);path.parent.mkdir(parents=True,exist_ok=True);temporary=None
 try:
  fd,temporary=tempfile.mkstemp(prefix='.'+path.name+'-',dir=path.parent)
  with os.fdopen(fd,'w') as f:
   json.dump(value,f,indent=2,ensure_ascii=False,allow_nan=False);f.write('\n');f.flush();os.fsync(f.fileno())
  if before_replace:before_replace()
  os.replace(temporary,path);temporary=None
  directory=os.open(path.parent,os.O_RDONLY|os.O_DIRECTORY)
  try:os.fsync(directory)
  finally:os.close(directory)
 finally:
  if temporary:
   try:os.unlink(temporary)
   except FileNotFoundError:pass

class Store:
 def __init__(self,root):
  self.root=confined(root);self.root.mkdir(parents=True,exist_ok=True)
  self.lock=(self.root/'.instance.lock').open('a+')
  try:fcntl.flock(self.lock,fcntl.LOCK_EX|fcntl.LOCK_NB)
  except BlockingIOError:self.lock.close();raise RuntimeError('another orchestrator owns this store')
  self.journal=(self.root/'events.jsonl').open('a',buffering=1);self.log_lock=threading.Lock()
 def log(self,kind,**data):
  import time,datetime
  row={'type':kind,'utc':datetime.datetime.now(datetime.timezone.utc).isoformat(),'monotonic_ns':time.monotonic_ns(),**data}
  with self.log_lock:self.journal.write(json.dumps(row,ensure_ascii=False,allow_nan=False)+'\n');self.journal.flush()
 def state(self):
  p=self.root/'state.json'
  if not p.exists():return {'version':1,'screens':{},'sequences':{}}
  data=json.loads(p.read_text())
  if data.get('version')!=1:raise ValueError('unsupported state version')
  return data
 def save_state(self,state):atomic_json(self.root/'state.json',state)
 def cache_get(self,key,key_inputs):
  p=self.root/'cache'/key/'entry.json'
  if not p.exists():return None
  value=json.loads(p.read_text())
  if value.get('version')!=1 or value.get('key')!=key or value.get('key_inputs')!=key_inputs:raise ValueError('CACHE_MANIFEST_MISMATCH')
  if not self.valid_artifact(value['artifact']):raise ValueError('CACHE_ARTIFACT_CORRUPT')
  return value['artifact']
 def cache_put(self,key,key_inputs,artifact,before_replace=None):
  if not self.valid_artifact(artifact):raise ValueError('cannot commit incomplete cache artifact')
  atomic_json(self.root/'cache'/key/'entry.json',{'version':1,'key':key,'key_inputs':key_inputs,'artifact':artifact},before_replace)
 @staticmethod
 def valid_artifact(artifact):
  try:return bool(artifact['files']) and all(digest(p)==h for p,h in artifact['files'].items())
  except (OSError,ValueError,KeyError):return False
 def close(self):
  self.journal.close();fcntl.flock(self.lock,fcntl.LOCK_UN);self.lock.close()
