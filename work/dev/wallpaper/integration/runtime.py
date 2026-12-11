"""Native composition, same R7.8 scheduler and R7.6/R7.7 process contracts."""
from pathlib import Path
import os,sys,json,threading,copy,time,subprocess
sys.dont_write_bytecode=True
BASE=Path(__file__).resolve().parent;sys.path.insert(0,str(BASE/'reused'))
from storage import ROOT,digest,identity,atomic_json
from components import NativeComponents,ComponentError
from orchestrator import Orchestrator
from contracts import require,Rejected,ScreenPolicy,VariantPolicy,document
from bridge import EventBridge

class Backend(NativeComponents):
 def __init__(self,mode='release'):
  self.mode=mode;prefix=Path(os.environ.get('MONET_KDE_PREFIX',str(BASE.parents[2])));self.build=prefix/'lib/monet-kde-wallpaper';self.worker=prefix/'bin/monet-kde-wallpaper';self.resolve_calls=0;self.compute_calls=0
  iso=ROOT/'isolated'/mode
  for n in ('config','data','cache','state','runtime','home'):(iso/n).mkdir(parents=True,exist_ok=True)
  (iso/'runtime').chmod(0o700)
  self.env=os.environ|{'HOME':str(iso/'home'),'QT_QPA_PLATFORM':'offscreen','QT_QPA_PLATFORMTHEME':'generic','DBUS_SESSION_BUS_ADDRESS':'unix:path=/nonexistent-r77-bus','MONET_KDE_LAB_ROOT':str(ROOT),'XDG_CONFIG_HOME':str(iso/'config'),'XDG_DATA_HOME':str(iso/'data'),'XDG_CACHE_HOME':str(iso/'cache'),'XDG_STATE_HOME':str(iso/'state'),'XDG_RUNTIME_DIR':str(iso/'runtime'),'ASAN_OPTIONS':'detect_leaks=1:halt_on_error=1','UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'}
  data=prefix/'share/monet-kde-wallpaper';manifest=document(data/'components.json')
  self.pipeline_version=manifest['pipeline_version']|{'worker_sha256':digest(self.worker)}
  self.versions=manifest['component_versions']|{'color_pipeline':self.pipeline_version,'resolver_binary_sha256':digest(self.build/'wallpaper-path-resolver'),'orchestrator_sha256':digest(BASE/'reused/orchestrator.py')}
  self.hanabi={r['file']:r['sha256'] for r in document(data/'hanabi.json')}
 def invoke(self,name,args=(),data=None):
  command=[str(self.worker),'--lab-color-worker'] if name=='r77-color-worker' else [str(self.build/name)]
  q=subprocess.run([*command,*args],input=json.dumps(data) if data is not None else None,capture_output=True,text=True,env=self.env,timeout=180)
  if any(x in q.stderr for x in ('AddressSanitizer','LeakSanitizer','runtime error:')):raise ComponentError('sanitizer',q.stderr[-3000:])
  try:value=json.loads(q.stdout)
  except ValueError:raise ComponentError('worker' if 'worker' in name else 'resolver',f'{name} exit{q.returncode}: '+q.stderr[-2000:])
  return q.returncode,value,q.stderr

class Lab:
 def __init__(self,path,clock=time.monotonic,scope='fixture',authorities=('fixture-provider',),mode='release',consumer_factory=None):
  from consumer import DeliveryConsumer
  self.path=Path(path);self.path.mkdir(parents=True,exist_ok=True);self.gate=threading.RLock();self.clock=clock
  self.backend=Backend(mode);self.o=Orchestrator(self.path/'orchestrator',self.backend)
  try:
   self.bridge=EventBridge(self.path/'bridge-state.json',clock,scope,authorities)
   self.consumer=(consumer_factory or DeliveryConsumer)(self.path/'consumer.json',self.path/'orchestrator')
  except Exception:self.o.close(drain=False);raise
  self.screen_policy=ScreenPolicy();self.variant_policy=VariantPolicy();self.policy_generation=0;self.requests={};self.events=[]
 def policies(self,screen=None,variant=None):
  with self.gate:
   if screen is not None:self.screen_policy=screen
   if variant is not None:self.variant_policy=variant
   self.policy_generation+=1
 def generation_parameters(self,parameters):
  from events import normalize
  validated=normalize({'version':1,'kind':'source','screen_id':'validation-only','sequence':0,'uri':'/not-read','parameters':parameters})['parameters']
  with self.gate:
   events=self.bridge.invalidate('generation_parameters_changed');self.bridge.parameters=validated;return self.dispatch(events)
 def dispatch(self,events):
  for e in events:
   generation=self.o.submit(e);self.events.append(copy.deepcopy(e));self.events=self.events[-256:];s=self.o.snapshot()['screens'].get(e['screen_id'])
   if s and generation is not None:self.requests[e['screen_id']]={'generation':generation,'event':copy.deepcopy(s['desired']),'bridge_epoch':self.bridge.epoch,'connection':self.bridge.connection}
  return events
 def set_topology(self,t):
  with self.gate:return self.dispatch(self.bridge.set_topology(t))
 def connect(self,token):
  with self.gate:return self.dispatch(self.bridge.connect(token))
 def disconnect(self):
  with self.gate:return self.dispatch(self.bridge.disconnect())
 def feed(self,row,token):
  with self.gate:
   try:return self.dispatch(self.bridge.feed(row,token))
   except Exception:self.dispatch(self.bridge.invalidate('invalid_input_fail_closed'));raise
 def idle(self):
  self.o.wait_idle()
  with self.gate:
   for sid,s in self.o.snapshot()['screens'].items():
    if s.get('phase')=='COMMITTED' and sid in self.bridge.records:self.bridge.track(sid,s['watch_paths'])
    elif s.get('phase')=='FAILED':self.bridge.last.pop(sid,None)
 def consume(self,sid,envelope=None):
  with self.gate:
   require(self.bridge.connected,'OBSERVER_DISCONNECTED');t=self.bridge.fresh_topology()
   if self.bridge.scope=='live':require(sid in self.bridge.last_observation and 0<=self.clock()-self.bridge.last_observation[sid]<=5.,'LIVE_OBSERVATION_STALE_OR_CLOCK_UNKNOWN')
   with self.o.cv:
    state=self.o.snapshot()['screens'].get(sid);request=self.requests.get(sid)
    require(request is not None and request['bridge_epoch']==self.bridge.epoch and request['connection']==self.bridge.connection,'FRESH_OBSERVATION_REQUIRED')
    require(state is not None and state['phase']=='COMMITTED' and request['generation']==state['generation'],'REQUEST_NOT_CURRENT_OR_READY')
    if envelope is None:
     ref=state['result_ref'];require(digest(ref['path'])==ref['sha256'],'RESULT_REFERENCE_TAMPERED');envelope=document(ref['path'])
    return self.consumer.consume(envelope,request,state,self.backend,t,self.screen_policy,self.variant_policy,self.policy_generation)
 def close(self):
  self.o.close()
  if hasattr(self.consumer,'close'):self.consumer.close()
