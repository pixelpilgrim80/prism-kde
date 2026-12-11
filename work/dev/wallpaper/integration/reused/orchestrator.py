"""Single-worker, latest-per-screen orchestration. Data delivery is dry-run only."""
from pathlib import Path
from collections import OrderedDict
import copy,json,threading,time
from storage import Store,atomic_json,identity,digest
from events import normalize,classify
from components import ComponentError,stat_paths
from controller_dry_run import make_envelope,DryRunSink

class Orchestrator:
 def __init__(self,output,backend,sink=None,hooks=None):
  self.store=Store(output);self.backend=backend;self.sink=sink or DryRunSink();self.hooks=hooks or {};self.cv=threading.Condition(threading.RLock());self.pending=OrderedDict();self.active=None;self.accepting=True;self.stopping=False;self.state=self.store.state();self.metrics={'admitted':0,'duplicates':0,'older_events':0,'coalesced':0,'obsolete_results':0,'cache_hits':0,'cache_misses':0,'max_active_workers':0,'deliveries':0,'errors':0}
  # Restart never delivers. Versions and every persisted palette are revalidated.
  for screen,s in self.state['screens'].items():
   if s.get('phase') in ('QUEUED','RESOLVING','COMPUTING'):
    s.update(phase='INTERRUPTED_RESTART',palette_state='PALETTE_UNAVAILABLE',delivery_state='DELIVERY_BLOCKED',delivery_ref=None,error='interrupted previous process; fresh event required')
   else:
    try:
     if s.get('component_token')!=self._version_token():raise ValueError('component version changed; fresh reconciliation required')
     for item in s.get('palettes',[]):
      self.backend.validate_input(item['endpoint'])
      if not self.store.valid_artifact(item['artifact']):raise ValueError('persisted palette corrupt')
      if hasattr(self.backend,'validate_artifact'):self.backend.validate_artifact(item['endpoint'],s['desired']['parameters'],item['artifact'])
     if s.get('delivery_state')=='DELIVERY_READY':
      ref=s['delivery_ref'];env=json.loads(Path(ref['path']).read_text())
      if digest(ref['path'])!=ref['sha256']:raise ValueError('outbox digest changed')
      self.sink.validate(env,screen,s['generation'])
    except Exception as e:s.update(phase='INVALID_AFTER_RESTART',palette_state='PALETTE_UNAVAILABLE',delivery_state='DELIVERY_BLOCKED',delivery_ref=None,error=str(e))
  self.store.save_state(self.state);self.worker=threading.Thread(target=self._loop,name='r78-single-worker');self.worker.start()
 def _version_token(self):return identity({'pipeline':self.backend.pipeline_version,'components':self.backend.versions})
 def _hook(self,name,*args):
  if name in self.hooks:self.hooks[name](*args)
 def _current(self,screen,generation):return self.state['screens'].get(screen,{}).get('generation')==generation
 def snapshot(self):
  with self.cv:return copy.deepcopy(self.state)
 def submit(self,raw):
  event=normalize(raw);screen=event['screen_id']
  with self.cv:
   if not self.accepting:raise RuntimeError('orchestrator is closing')
   seqkey=identity([event['stream_id'],screen]);lastseq=self.state['sequences'].get(seqkey,-1)
   if event['sequence']<=lastseq:
    self.metrics['older_events']+=1;self.store.log('OLD_OR_DUPLICATE_SEQUENCE_DROPPED',screen=screen,sequence=event['sequence']);return None
   self.state['sequences'][seqkey]=event['sequence'];previous=self.state['screens'].get(screen);changed=False
   if previous:
    changed=stat_paths(previous.get('watch_paths',[]))!=previous.get('watch_stats',[])
    stablephase=previous['phase'] in ('QUEUED','RESOLVING','COMPUTING','COMMITTED')
    if stablephase and previous.get('component_token')==self._version_token() and previous.get('desired',{}).get('fingerprint')==event['fingerprint'] and not changed and event['kind'] not in ('invalidate','file_content_changed'):
     self.metrics['duplicates']+=1;previous['last_seen_event']={'stream_id':event['stream_id'],'sequence':event['sequence'],'event_id':event['event_id']};self.store.save_state(self.state);self.store.log('DUPLICATE_INPUT_NO_WORK',screen=screen,generation=previous['generation']);return previous['generation']
   generation=1 if not previous else previous['generation']+1;causes=classify(previous.get('desired') if previous else None,event,changed)
   s={'generation':generation,'component_token':self._version_token(),'desired':event,'phase':'QUEUED','source_status':'SOURCE_UNSUPPORTED','source_reason':'PENDING_RECONCILIATION','palette_state':'PALETTE_UNAVAILABLE','delivery_state':'DELIVERY_BLOCKED','delivery_ref':None,'palettes':[],'watch_paths':previous.get('watch_paths',[]) if previous else [],'watch_stats':previous.get('watch_stats',[]) if previous else [],'last_resolved_hashes':previous.get('last_resolved_hashes',{}) if previous else {},'causes':causes,'error':None}
   self.state['screens'][screen]=s;self.metrics['admitted']+=1
   if screen in self.pending:self.metrics['coalesced']+=1
   if event['kind']=='invalidate':
    self.pending.pop(screen,None);s.update(phase='INVALIDATED',source_reason='context invalidated by observer')
   else:self.pending[screen]=(generation,event)
   self.store.save_state(self.state);self.store.log('EVENT_ADMITTED',screen=screen,generation=generation,causes=causes,event_kind=event['kind']);self.cv.notify_all();return generation
 def _obsolete(self,screen,generation):
  self.metrics['obsolete_results']+=1;self.store.log('OBSOLETE_RESULT_DISCARDED',screen=screen,generation=generation,current=self.state['screens'].get(screen,{}).get('generation'))
 def _loop(self):
  while True:
   with self.cv:
    while not self.pending and not self.stopping:self.cv.wait()
    if self.stopping and not self.pending:return
    screen,(generation,event)=self.pending.popitem(last=False);self.active=(screen,generation);self.metrics['max_active_workers']=max(1,self.metrics['max_active_workers']);self.state['screens'][screen]['phase']='RESOLVING';self.store.save_state(self.state)
   try:self._process(screen,generation,event)
   except Exception as e:
    with self.cv:
     if self._current(screen,generation):
      s=self.state['screens'][screen];stage=getattr(e,'stage','orchestration');s.update(phase='FAILED',palette_state=s['palette_state'] if s.get('palette_state')=='PALETTE_READY' else 'PALETTE_UNAVAILABLE',delivery_state='DELIVERY_BLOCKED',delivery_ref=None,error=str(e));
      if stage=='resolver':s['source_status']='SOURCE_UNSUPPORTED'
      self.metrics['errors']+=1;self.store.save_state(self.state);self.store.log('REQUEST_FAILED',screen=screen,generation=generation,stage=stage,error=str(e))
     else:self._obsolete(screen,generation)
   finally:
    with self.cv:self.active=None;self.cv.notify_all()
 def _process(self,screen,generation,event):
  self._hook('before_resolve',event,generation)
  bundle=self.backend.resolve(event)
  with self.cv:
   if not self._current(screen,generation):self._obsolete(screen,generation);return
   s=self.state['screens'][screen];hashes={e['path']:e['sha256'] for e in bundle['endpoints']}
   if any(p in s['last_resolved_hashes'] and s['last_resolved_hashes'][p]!=h for p,h in hashes.items()):s['causes'].append('file_content_changed_SHA_CONFIRMED')
   s.update(source_status=bundle['source_status'],source_reason='resolver verified paths; displayed unknown',phase='COMPUTING',watch_paths=bundle['watch_paths'],watch_stats=stat_paths(bundle['watch_paths']),last_resolved_hashes=hashes);self.store.save_state(self.state)
  results=[]
  for endpoint in bundle['endpoints']:
   with self.cv:
    if not self._current(screen,generation):self._obsolete(screen,generation);return
   self.backend.validate_input(endpoint);inputs=self.backend.key_inputs(endpoint,event['parameters']);key=identity(inputs)
   artifact=self.store.cache_get(key,inputs)
   if artifact is not None:
    self.metrics['cache_hits']+=1
   else:
    self.metrics['cache_misses']+=1;self._hook('before_compute',event,endpoint,generation)
    artifact=self.backend.compute(endpoint,event['parameters'],self.store.root/'cache'/key/'work')
    self.backend.validate_input(endpoint)
    self._hook('before_cache_commit',event,endpoint,generation)
    if hasattr(self.backend,'validate_artifact'):self.backend.validate_artifact(endpoint,event['parameters'],artifact)
    self.store.cache_put(key,inputs,artifact,self.hooks.get('cache_before_replace'))
   if hasattr(self.backend,'validate_artifact'):self.backend.validate_artifact(endpoint,event['parameters'],artifact)
   results.append((endpoint,artifact))
  self._hook('before_delivery',event,generation)
  with self.cv:
   if not self._current(screen,generation):self._obsolete(screen,generation);return
   for ep,_ in results:self.backend.validate_input(ep)
   envelope=make_envelope(event,generation,bundle,results,self.backend.versions)
   s=self.state['screens'][screen];s.update(palette_state='PALETTE_READY',palettes=[{'endpoint':ep,'artifact':a} for ep,a in results],phase='COMMITTED',error=None)
   path=self.store.root/'results'/identity(screen)/f'{generation}.json';atomic_json(path,envelope);s['result_ref']={'path':str(path),'sha256':digest(path)}
   if envelope['delivery_state']=='DELIVERY_READY':
    self.sink.validate(envelope,screen,generation)
    destination=self.store.root/'dry-run-outbox'/(envelope['delivery_id']+'.json');atomic_json(destination,envelope)
    s.update(delivery_state='DELIVERY_READY',delivery_ref={'path':str(destination),'sha256':digest(destination),'delivery_id':envelope['delivery_id']})
    self.store.save_state(self.state);self.sink.commit_notice(envelope);self.metrics['deliveries']+=1;self.store.log('DRY_RUN_DELIVERY_COMMITTED',screen=screen,generation=generation,delivery_id=envelope['delivery_id'])
   else:
    s.update(delivery_state='DELIVERY_BLOCKED',delivery_ref=None,delivery_reason='ACTIVE_VARIANT_UNKNOWN');self.store.save_state(self.state);self.store.log('PALETTES_READY_DELIVERY_BLOCKED',screen=screen,generation=generation,reason='SOURCE_AMBIGUOUS')
 def wait_idle(self,timeout=180):
  end=time.monotonic()+timeout
  with self.cv:
   while self.pending or self.active:
    remaining=end-time.monotonic()
    if remaining<=0:raise TimeoutError('worker did not become idle')
    self.cv.wait(remaining)
 def close(self,drain=True):
  with self.cv:self.accepting=False
  if drain:self.wait_idle()
  else:
   with self.cv:
    self.pending.clear()
    for s in self.state['screens'].values():s.update(generation=s['generation']+1,phase='STOPPED',palette_state='PALETTE_UNAVAILABLE',delivery_state='DELIVERY_BLOCKED',delivery_ref=None)
    self.store.save_state(self.state)
   self.wait_idle()
  with self.cv:self.stopping=True;self.cv.notify_all()
  self.worker.join();self.store.log('ORCHESTRATOR_CLOSED',metrics=self.metrics,dry_run=True);self.store.close()
