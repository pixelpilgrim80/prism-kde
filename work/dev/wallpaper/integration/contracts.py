"""R8-A2 contracts: data validation only. No KDE observer or application API."""
from pathlib import Path
import copy,json,math,os,stat
from support import identity,atomic_json,digest

class Rejected(ValueError):pass

def require(ok,why):
 if not ok:raise Rejected(why)
def integer(v):return type(v) is int

def document(path,limit=4*1024*1024):
 p=Path(path);require(p.is_file() and not p.is_symlink(),'NOT_REGULAR_JSON')
 def unique(items):
  result={}
  for k,v in items:
   require(k not in result,'DUPLICATE_JSON_KEY');result[k]=v
  return result
 raw=p.read_bytes();require(len(raw)<=limit,'JSON_TOO_LARGE')
 return json.loads(raw,object_pairs_hook=unique,parse_constant=lambda x:(_ for _ in ()).throw(Rejected('NON_FINITE_JSON')))

def file_identity(path):
 p=Path(path);require(p.is_absolute() and str(p.resolve())==str(p),'NON_CANONICAL_SOURCE')
 fd=os.open(p,os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK)
 try:
  s=os.fstat(fd);require(stat.S_ISREG(s.st_mode),'NOT_REGULAR_SOURCE')
  import hashlib
  h=hashlib.sha256()
  while b:=os.read(fd,1048576):h.update(b)
  z=os.fstat(fd);require((s.st_ino,s.st_size,s.st_mtime_ns,s.st_ctime_ns)==(z.st_ino,z.st_size,z.st_mtime_ns,z.st_ctime_ns),'SOURCE_CHANGED_DURING_READ')
  return h.hexdigest()
 finally:os.close(fd)

def topology(value,now,authorities,scope):
 t=copy.deepcopy(value)
 require(t.get('contract')=='monet-kde.display-evidence' and type(t.get('version')) is int and t['version']==2,'TOPOLOGY_VERSION')
 require(t.get('authority') in authorities and t.get('scope')==scope,'UNTRUSTED_TOPOLOGY_AUTHORITY_OR_SCOPE')
 require(integer(t.get('revision')) and t['revision']>=1 and isinstance(t.get('session_id'),str) and t['session_id'],'TOPOLOGY_IDENTITY')
 for k in ('observed_at','valid_until'):require(type(t.get(k)) in (int,float) and math.isfinite(t[k]),'INVALID_CLOCK')
 # Compare deadlines using the producer's addition; subtraction can round above 5.
 if scope=='live':require(t['valid_until']<=t['observed_at']+5.0,'LIVE_TOPOLOGY_TTL_TOO_LONG')
 require(t['observed_at']<=now<=t['valid_until'] and t['valid_until']>t['observed_at'],'TOPOLOGY_EXPIRED_OR_FUTURE')
 require(isinstance(t.get('evidence_refs'),list) and t['evidence_refs'],'MISSING_TOPOLOGY_EVIDENCE')
 require(isinstance(t.get('screens'),list),'INVALID_TOPOLOGY_SCREENS')
 indices=set();ids=set();screens=[]
 for s in t['screens']:
  require(integer(s.get('plasma_index')) and s['plasma_index']>=0 and s['plasma_index'] not in indices,'DUPLICATE_OR_INVALID_PLASMA_INDEX');indices.add(s['plasma_index'])
  require(isinstance(s.get('connector'),str) and s['connector'] and isinstance(s.get('binding_evidence'),str) and s['binding_evidence'],'UNATTESTED_INDEX_BINDING')
  require(type(s.get('primary')) is bool,'PRIMARY_NOT_ATTESTED')
  edid=s.get('edid_sha256')
  if edid is not None:require(isinstance(edid,str) and len(edid)==64 and all(c in '0123456789abcdef' for c in edid),'INVALID_EDID')
  s['identity_scope']='hardware_connector' if edid else 'session_connector'
  s['display_id']='display:'+identity({'backend':t.get('backend'),'connector':s['connector'],'edid':edid,'session_id':None if edid else t['session_id']})
  require(s['display_id'] not in ids,'DUPLICATE_DISPLAY_IDENTITY');ids.add(s['display_id'])
  g=s.get('logical_geometry',{});size=s.get('physical_size');qt=s.get('qt_pixel_extent');dpr=s.get('dpr')
  require(all(integer(g.get(k)) for k in ('x','y','width','height')) and g['width']>0 and g['height']>0,'INVALID_LOGICAL_GEOMETRY')
  require(type(dpr) in (int,float) and math.isfinite(dpr) and dpr>0,'INVALID_DPR')
  require(isinstance(size,list) and len(size)==2 and all(integer(n) and n>0 for n in size),'INVALID_PHYSICAL_SIZE')
  require(isinstance(qt,list) and len(qt)==2 and all(integer(n) for n in qt),'INVALID_QT_EXTENT')
  require(qt==size and all(abs(x-y*dpr)<1e-6 for x,y in zip(size,(g['width'],g['height']))) and s.get('kscreen_scale')==dpr,'PHYSICAL_EVIDENCE_DISAGREEMENT')
  require(s.get('physical_evidence') in ('kscreen_mode_and_qt_screen','fixture_mode_and_qt_screen'),'MISSING_PHYSICAL_EVIDENCE')
  if scope=='live':require(s['physical_evidence']=='kscreen_mode_and_qt_screen','FIXTURE_AS_LIVE')
  screens.append(s)
 t['screens']=screens;t['proof_id']=identity({k:v for k,v in t.items() if k not in ('proof_id','observed_at','valid_until')});return t

def target_record(t,s):
 return {'size':s['physical_size'],'dpr':s['dpr'],'basis':'R8A3_display_evidence_v2','proof':t['proof_id'],'evidence_contract':'monet-kde.display-evidence','version':2,'display_id':s['display_id'],'session_id':t['session_id'],'topology_revision':t['revision'],'authority':t['authority'],'scope':t['scope'],'displayed_status':'DISPLAYED_UNKNOWN'}

class ScreenPolicy:
 def __init__(self,mode='blocked',display_id=None):
  require(mode in ('blocked','primary','user'),'SCREEN_POLICY_MODE');self.value={'contract':'monet-kde.screen-policy','version':1,'mode':mode,'display_id':display_id};self.policy_id=identity(self.value)
 @classmethod
 def from_document(cls,value):
  require(isinstance(value,dict) and value.get('contract')=='monet-kde.screen-policy' and type(value.get('version')) is int and value['version']==1,'SCREEN_POLICY_VERSION');return cls(value['mode'],value.get('display_id'))
 def select(self,t):
  require(self.value.get('contract')=='monet-kde.screen-policy' and type(self.value.get('version')) is int and self.value['version']==1,'SCREEN_POLICY_VERSION')
  require(self.value['mode']!='blocked','SCREEN_POLICY_BLOCKED')
  candidates=t['screens']
  if self.value['mode']=='primary':candidates=[s for s in candidates if s['primary']]
  else:candidates=[s for s in candidates if s['display_id']==self.value['display_id']]
  require(len(candidates)==1,'SCREEN_IDENTITY_NOT_UNIQUE_OR_DISCONNECTED')
  return candidates[0]['display_id']

class VariantPolicy:
 def __init__(self,preference=None):
  self.value={'contract':'monet-kde.variant-policy','version':1,'preference':copy.deepcopy(preference)};self.policy_id=identity(self.value)
 @classmethod
 def from_document(cls,value):
  require(isinstance(value,dict) and value.get('contract')=='monet-kde.variant-policy' and type(value.get('version')) is int and value['version']==1,'VARIANT_POLICY_VERSION');return cls(value.get('preference'))
 def select(self,envelope,request_id):
  require(self.value.get('contract')=='monet-kde.variant-policy' and type(self.value.get('version')) is int and self.value['version']==1,'VARIANT_POLICY_VERSION')
  sources=envelope['sources'];pref=self.value['preference']
  if envelope['resolution_status']=='SOURCE_RESOLVED':
   require(len(sources)==1,'RESOLVED_WITH_MULTIPLE_SOURCES');return sources[0],{'basis':'single_resolved_source','displayed_status':'DISPLAYED_UNKNOWN','active_variant':None}
  require(envelope['resolution_status']=='SOURCE_AMBIGUOUS' and len(sources)>1,'UNSUPPORTED_RESOLUTION')
  require(isinstance(pref,dict),'VARIANT_UNKNOWN_DELIVERY_BLOCKED')
  require(pref.get('basis')=='USER_PREFERENCE' and pref.get('intent')=='color_source_only','UNVERIFIED_RENDERER_VARIANT')
  require(pref.get('source_uri')==envelope['source_uri'] and pref.get('screen_id')==envelope['screen']['id'],'PREFERENCE_CONTEXT_MISMATCH')
  matches=[s for s in sources if s['variant_id']==pref.get('variant_id') and s['file_sha256']==pref.get('file_sha256')]
  require(len(matches)==1 and isinstance(pref.get('decision_ref'),str) and pref['decision_ref'],'PREFERENCE_NOT_EXACT')
  # Both original sources remain in the parent envelope; this is not active wallpaper evidence.
  return matches[0],{'basis':'USER_PREFERENCE','decision_ref':pref['decision_ref'],'displayed_status':'DISPLAYED_UNKNOWN','active_variant':None,'request_id':request_id}
