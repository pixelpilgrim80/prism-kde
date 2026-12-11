"""One input adapter for existing R7.5 records; no polling loop or new observer."""
import copy,time
from pathlib import Path
from urllib.parse import urlsplit,unquote
from contracts import require,Rejected,topology,target_record,file_identity
from support import atomic_json,identity

def semantic(fields):
 x=copy.deepcopy(fields);x['origin'].pop('observation_ref',None);return identity(x)

class EventBridge:
 def __init__(self,path,clock=time.monotonic,scope='fixture',authorities=('fixture-provider',)):
  self.path=Path(path);self.clock=clock;self.scope=scope;self.authorities=authorities
  old=__import__('json').loads(self.path.read_text()) if self.path.exists() else {'contract':'monet-kde.bridge-state','version':1,'epoch':0,'sequence':0}
  require(old.get('contract')=='monet-kde.bridge-state' and type(old.get('version')) is int and old['version']==1,'BRIDGE_STATE_VERSION')
  require(type(old.get('epoch')) is int and old['epoch']>=0 and type(old.get('sequence')) is int and old['sequence']>=0,'BRIDGE_STATE_GENERATIONS')
  self.observer_owner=None
  self.parameters={'variant':'tonal_spot','spec':2025,'contrast':0.0};self.epoch=old['epoch']+1;self.seq=old['sequence'];self.top=None;self.last_observation={};self.records={};self.last={};self.tracked={};self.connected=False;self.connection=None;self.upstream_sequence=-1;self.persist()
 def persist(self):atomic_json(self.path,{'contract':'monet-kde.bridge-state','version':1,'epoch':self.epoch,'sequence':self.seq})
 def set_topology(self,t):
  new=topology(t,self.clock(),self.authorities,self.scope)
  if self.top:
   require(new['session_id']==self.top['session_id'],'SESSION_REQUIRES_RECONNECT')
   if new['revision']==self.top['revision']:
    require(new['proof_id']==self.top['proof_id'],'SAME_REVISION_DIFFERENT_TOPOLOGY');self.top=new;return []
   require(new['revision']>self.top['revision'],'OLD_TOPOLOGY_REVISION')
  invalidations=self.invalidate('topology_changed');self.top=new;self.last.clear();return invalidations
 def fresh_topology(self):
  require(self.top is not None,'SCREEN_MAPPING_UNKNOWN');return topology({k:v for k,v in self.top.items() if k!='proof_id'},self.clock(),self.authorities,self.scope)
 def connect(self,token):
  require(isinstance(token,str) and token,'OBSERVER_CONNECTION_ID')
  invalidations=self.disconnect('observer_reconnected') if self.connected else []
  self.connection=token;self.connected=True;self.upstream_sequence=-1;self.last.clear();return invalidations
 def invalidate(self,reason):
  result=[]
  for sid,old in self.records.items():
   result.append(self.event(sid,{'kind':'invalidate','uri':None,'origin':{'kind':'R8A2_invalidation','reason':reason}}))
  self.records.clear();self.last.clear();self.tracked.clear();self.last_observation.clear();return result
 def disconnect(self,reason='observer_disconnected'):
  result=self.invalidate(reason);self.connected=False;self.connection=None;self.epoch+=1;self.persist();return result
 def event(self,sid,fields):
  self.seq+=1;self.persist()
  return {'version':1,'sequence':self.seq,'stream_id':f'bridge-v1:{self.epoch}','screen_id':sid,'event_id':f'bridge-v1:{self.epoch}:{self.seq}',**fields}
 def track(self,sid,paths):
  self.tracked[sid]=list(paths)
  if sid not in self.records:return
  hashes=[{'bridge_epoch':self.epoch,'observer_connection':self.connection}]
  for path in paths:
   p=Path(path)
   if p.is_dir():hashes.append({'path':path,'children':sorted(x.name for x in p.iterdir())});continue
   try:hashes.append({'path':path,'sha256':file_identity(path)})
   except (OSError,Rejected):hashes.append({'path':path,'sha256':None})
  self.records[sid]['content_hint']=hashes
  canonical={**self.records[sid],'kind':'source'};self.last[sid]=semantic(canonical)
 def feed(self,row,connection):
  require(self.connected and connection==self.connection,'OBSERVER_DISCONNECTED_OR_OLD_CONNECTION')
  seq=row.get('sequence');require(type(seq) is int and seq>=0,'OBSERVER_SEQUENCE')
  if seq<=self.upstream_sequence:return []
  self.upstream_sequence=seq;typ=row.get('type')
  if typ in ('observer_stopped','observer_disconnected','snapshot_rejected'):return self.disconnect(typ) if typ!='snapshot_rejected' else self.invalidate(typ)
  if typ=='context_invalidated':return self.invalidate('context_invalidated')
  if self.scope=='live' and typ in ('raw_observation','source_identified'):
   require(typ=='raw_observation','LIVE_REQUIRES_RAW_OBSERVER_CAPTURE')
   captured=row.get('monotonic_ns');require(type(captured) is int and 0<=self.clock()-captured/1e9<=5.0,'LIVE_OBSERVATION_STALE_OR_CLOCK_UNKNOWN')
  if typ=='raw_observation':
   raw=row.get('observation',{})
   if raw.get('type')=='signal':
    if raw.get('signal') in ('NameOwnerChanged','CurrentActivityChanged','wallpaperChanged'):
     self.epoch+=1;self.persist();return self.invalidate('configuration_notification_awaiting_coherent_snapshot')
    return []
   if raw.get('type')!='snapshot':return []
   if raw.get('coherent') is not True:return self.invalidate('incoherent_snapshot')
   records=[r for r in raw.get('records',[]) if r.get('kind')=='desktop' and r.get('active') is True]
  elif typ=='source_identified':
   r=row['result'];ctx=r['identity'];capture=ctx.get('context_scope',{})
   require(capture.get('coherent_at_capture') is True,'UNTRUSTED_OBSERVER_CAPTURE')
   records=[{'kind':'desktop','active':True,'screen':ctx['screen']['plasma_screen_num'],'geometry':ctx['screen']['logical_geometry'],'activity':ctx['activity_id'],'containment':ctx['containment_id'],'plugin':ctx['plugin'],'parameters':r['configured']['properties']}]
  else:return []
  try:t=self.fresh_topology()
  except Rejected:
   invalidations=self.invalidate('topology_unknown_or_expired');return invalidations
  output=[];seen=set()
  if typ=='raw_observation' and raw.get('owner'):
   if self.observer_owner is not None and self.observer_owner!=raw['owner']:
    self.epoch+=1;self.persist();output+=self.invalidate('Plasma_owner_changed')
   self.observer_owner=raw['owner']
  for r in records:
   mapping=[s for s in t['screens'] if s['plasma_index']==r.get('screen')]
   if len(mapping)!=1:output+=self.invalidate('unbound_screen');continue
   screen=mapping[0];sid=screen['display_id'];seen.add(sid)
   if r.get('geometry')!=screen['logical_geometry']:output+=self.invalidate('geometry_mapping_mismatch');continue
   self.last_observation[sid]=row['monotonic_ns']/1e9 if self.scope=='live' else self.clock()
   cfg=copy.deepcopy(r.get('parameters',{}));plugin=r.get('plugin');require(cfg.get('wallpaperPlugin')==plugin,'OBSERVER_PLUGIN_MISMATCH')
   uri=cfg.get('Image');preview=cfg.get('PreviewImage')
   if plugin=='org.kde.slideshow' and isinstance(preview,str) and preview not in ('','null'):uri=preview
   require(isinstance(uri,str) and uri,'NO_CONFIGURED_IMAGE')
   hashes=[{'bridge_epoch':self.epoch,'observer_connection':self.connection}]
   for path in self.tracked.get(sid,[]):
    p=Path(path)
    if p.is_dir():hashes.append({'path':path,'children':sorted(x.name for x in p.iterdir())});continue
    try:hashes.append({'path':path,'sha256':file_identity(path)})
    except (OSError,Rejected):hashes.append({'path':path,'sha256':None})
   fields={'kind':'source','containment_id':str(r['containment']),'activity_id':r['activity'],'plugin':plugin,'uri':uri,'configured_uri':cfg['Image'],'configuration':cfg,'geometry':r['geometry'],'physical_target':target_record(t,screen),'palette_context':None,'parameters':copy.deepcopy(self.parameters),'content_hint':hashes,'origin':{'kind':'R8A2_'+self.scope,'observer':'R7.5','bridge_contract':'monet-kde.event-bridge','bridge_version':2,'observer_connection':connection,'bridge_epoch':self.epoch,'topology_proof':t['proof_id'],'renderer_event_status':'EVENT_NOT_OBSERVABLE','observation_ref':{'sequence':seq,'sha256':identity(row)}}}
   fingerprint=semantic(fields)
   if self.last.get(sid)==fingerprint:continue
   old=self.records.get(sid)
   if old and old['content_hint']!=hashes and old['configured_uri']==fields['configured_uri']:fields['kind']='file_content_changed'
   self.last[sid]=fingerprint;self.records[sid]=fields;output.append(self.event(sid,fields))
  if typ=='raw_observation':
   for sid in set(self.records)-seen:
    output.append(self.event(sid,{'kind':'invalidate','origin':{'kind':'R8A2_invalidation','reason':'desktop_disconnected_or_inactive'}}));self.records.pop(sid,None);self.last.pop(sid,None);self.tracked.pop(sid,None);self.last_observation.pop(sid,None)
  return output
