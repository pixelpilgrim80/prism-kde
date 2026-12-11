"""Independent R7.8 envelope consumer. The only delivery is a durable dry-run receipt."""
from pathlib import Path
import copy,re
from support import identity,digest,atomic_json,Store
from controller_contract.controller import load_generation
from contracts import require,Rejected,file_identity,document,target_record

class DeliveryConsumer:
 def __init__(self,path,artifact_root):
  self.path=Path(path);self.artifact_root=Path(artifact_root).resolve()
  self.state=document(self.path) if self.path.exists() else {'contract':'monet-kde.consumer-state','version':1,'accepted':{}}
  require(self.state.get('contract')=='monet-kde.consumer-state' and type(self.state.get('version')) is int and self.state['version']==1 and isinstance(self.state.get('accepted'),dict),'CONSUMER_STATE_VERSION')
  for key,row in self.state['accepted'].items():
   require(row.get('acceptance_id')==key and identity({k:v for k,v in row.items() if k!='acceptance_id'})==key,'CORRUPT_CONSUMER_LEDGER')
 def local_artifact(self,path):
  p=Path(path);require(p.is_absolute() and str(p.resolve())==str(p) and p.is_relative_to(self.artifact_root),'ARTIFACT_OUTSIDE_TRUSTED_STORE_OR_SYMLINK')
  for parent in [p,*p.parents]:
   if parent==self.artifact_root.parent:break
   require(not parent.is_symlink(),'ARTIFACT_SYMLINK')
  return p
 def consume(self,e,request,state,backend,t,screen_policy,variant_policy,policy_generation):
  try:return self._consume(e,request,state,backend,t,screen_policy,variant_policy,policy_generation)
  except Rejected:raise
  except (KeyError,TypeError,ValueError,OSError,IndexError,RuntimeError) as ex:raise Rejected('MALFORMED_OR_INVALID_DELIVERY: '+str(ex)) from ex
 def _consume(self,e,request,state,backend,t,screen_policy,variant_policy,policy_generation):
  require(isinstance(e,dict) and e.get('contract')=='monet-kde-orchestrator.controller-delivery' and type(e.get('version')) is int and e['version']==1,'DELIVERY_CONTRACT_VERSION')
  require(e.get('delivery_mode')=='dry-run' and e.get('applied') is False and e['application_policy']=={'may_apply':False,'ui_mode_selected':None},'DRY_RUN_ONLY')
  require(identity({k:v for k,v in e.items() if k!='delivery_id'})==e.get('delivery_id'),'DELIVERY_HASH_MISMATCH')
  ev=request['event'];sid=ev['screen_id'];generation=request['generation']
  require(type(e['event']['generation']) is int and identity(e['event'])==identity({'generation':generation,'stream_id':ev['stream_id'],'sequence':ev['sequence'],'event_id':ev['event_id']}),'STALE_OR_WRONG_REQUEST')
  require(state['generation']==generation and state['desired']==ev and state['phase']=='COMMITTED','STATE_NOT_CURRENT')
  require(e['screen']=={'id':sid,'containment_id':ev['containment_id'],'activity_id':ev['activity_id']},'WRONG_SCREEN_OR_ACTIVITY')
  require(screen_policy.select(t)==sid,'NON_AUTHORITATIVE_SCREEN')
  mapping=[s for s in t['screens'] if s['display_id']==sid];require(len(mapping)==1,'SCREEN_DISCONNECTED')
  require(identity(ev['physical_target'])==identity(target_record(t,mapping[0])),'STALE_TOPOLOGY_BINDING')
  require(e['source_uri']==ev['configured_uri'] and e['resolution_uri']==ev['uri'],'SOURCE_URI_PROVENANCE_MISMATCH')
  expected_provenance={'origin':ev['origin'],'observer_capabilities':ev['observer_capabilities'],'physical_target':ev['physical_target'],'logical_geometry':ev['geometry']}
  require(identity(e['provenance'])==identity(expected_provenance) and identity(e['component_versions'])==identity(backend.versions),'PROVENANCE_OR_VERSION_MISMATCH')
  require(e['palette_state']=='PALETTE_READY' and isinstance(e['sources'],list),'PALETTE_NOT_READY')
  require(e['ambiguity']['displayed_status']=='DISPLAYED_UNKNOWN' and e['ambiguity']['active_variant'] is None,'UNVERIFIED_DISPLAYED_CLAIM')
  # Reinvoke the same certified resolver to check current package grammar/selection.
  bundle=backend.resolve(ev);require(e['resolution_status']==bundle['source_status'],'RESOLUTION_STATUS_MISMATCH')
  expected_ambiguity={'active_variant':None,'displayed_status':'DISPLAYED_UNKNOWN','reason':None if bundle['source_status']=='SOURCE_RESOLVED' and len(bundle['endpoints'])==1 else 'multiple verified sources, no active-variant receipt'}
  require(e['ambiguity']==expected_ambiguity,'AMBIGUITY_PROVENANCE_MISMATCH')
  expected=bundle['endpoints'];require(len(expected)==len(e['sources'])==len(state['palettes']) and bool(expected),'MISSING_OR_EXTRA_SOURCES')
  if e['resolution_status']=='SOURCE_RESOLVED':require(len(expected)==1 and e['delivery_state']=='DELIVERY_READY','INCONSISTENT_RESOLVED_STATE')
  else:require(e['resolution_status']=='SOURCE_AMBIGUOUS' and len(expected)>1 and e['delivery_state']=='DELIVERY_BLOCKED','INCONSISTENT_AMBIGUITY')
  identities=set()
  for s,ep,record in zip(e['sources'],expected,state['palettes']):
   require(record['endpoint']==ep,'RESOLVER_STATE_DIVERGENCE')
   require(s['source_id']==ep['source_id'] and s['variant_id']==ep['variant_id'] and s['canonical_path']==ep['path'] and s['file_sha256']==ep['sha256'],'SOURCE_ENDPOINT_MISMATCH')
   key=(s['source_id'],s['variant_id']);require(key not in identities,'DUPLICATE_SOURCE');identities.add(key)
   require(file_identity(s['canonical_path'])==s['file_sha256'],'SOURCE_HASH_MISMATCH')
   require(isinstance(s['seed'],str) and re.fullmatch(r'#[0-9a-fA-F]{8}',s['seed']),'INVALID_SEED')
   artifact=record['artifact'];require(Store.valid_artifact(artifact),'ARTIFACT_CORRUPT')
   backend.validate_artifact(ep,ev['parameters'],artifact)
   w=artifact['worker'];m=w['metadata'];producer=self.local_artifact(s['producer_current_json']);actual,receipt,files=load_generation(producer)
   require(actual==m and actual['source_sha256']==s['file_sha256'] and actual['seed']==s['seed'] and actual['generation']==s['producer_generation'],'PRODUCER_IDENTITY_MISMATCH')
   require(str(Path(actual['source']).resolve())==s['canonical_path'],'PRODUCER_SOURCE_PATH_MISMATCH')
   pal=self.local_artifact(s['palette_file']);require(str(pal)==w['tonal_palettes_path'] and digest(pal)==s['palette_sha256'],'PALETTE_HASH_OR_PATH_MISMATCH')
   require(s.get('sampled_pixels_file')==w.get('sampled_pixels_path'),'PIXEL_PROVENANCE_MISMATCH')
   require(set(s['schemes'])=={'light','dark'},'INCOMPLETE_SCHEMES')
   for ui,a in s['schemes'].items():
    p=self.local_artifact(a['path']);require(str(p)==m[ui+'_path'] and digest(p)==a['sha256'],'SCHEME_HASH_OR_PATH_MISMATCH')
  chosen,decision=variant_policy.select(e,identity(request))
  # Recheck input hashes after all receipt/artifact reads. No renderer lock is implied.
  for s in e['sources']:require(file_identity(s['canonical_path'])==s['file_sha256'],'SOURCE_CHANGED_BEFORE_ACCEPT')
  record={'contract':'monet-kde.controller-dry-run-receipt','version':1,'delivery_id':e['delivery_id'],'request_id':identity(request),'screen_id':sid,'event_generation':generation,'policy_generation':policy_generation,'screen_policy':screen_policy.value,'variant_policy':variant_policy.value,'selection':decision,'selected_source_id':chosen['source_id'],'selected_variant_id':chosen['variant_id'],'selected_file_sha256':chosen['file_sha256'],'seed':chosen['seed'],'schemes':chosen['schemes'],'parent_resolution_status':e['resolution_status'],'all_source_ids':[s['source_id'] for s in e['sources']],'topology_proof':t['proof_id'],'applied':False,'delivery_mode':'dry-run'}
  acceptance_id=identity(record)
  if acceptance_id in self.state['accepted']:return {**self.state['accepted'][acceptance_id],'status':'DUPLICATE_ACK_ONLY','new_delivery':False}
  new=copy.deepcopy(self.state);new['accepted'][acceptance_id]={**record,'acceptance_id':acceptance_id}
  # Only the current authoritative request can pass freshness/policy checks.
  # Retaining old generations is unnecessary for rejecting obsolete envelopes.
  if len(new['accepted'])>256:new['accepted']=dict(list(new['accepted'].items())[-256:])
  atomic_json(self.path,new);self.state=new
  return {**record,'acceptance_id':acceptance_id,'status':'ACCEPTED_DRY_RUN','new_delivery':True}
