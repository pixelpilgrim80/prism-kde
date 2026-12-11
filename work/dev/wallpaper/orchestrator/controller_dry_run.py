"""Version-1 delivery validator. No installed controller execution or apply API."""
from pathlib import Path
import json,re
from storage import identity,digest
from controller_contract.controller import load_generation
CONTRACT='monet-kde-orchestrator.controller-delivery'

def source_record(endpoint,artifact):
 w=artifact['worker'];m=w['metadata']
 return {'source_id':endpoint['source_id'],'variant_id':endpoint['variant_id'],'canonical_path':endpoint['path'],'file_sha256':endpoint['sha256'],'seed':m['seed'],'producer_generation':m['generation'],'palette_file':w['tonal_palettes_path'],'palette_sha256':digest(w['tonal_palettes_path']),'sampled_pixels_file':w.get('sampled_pixels_path'),'schemes':{ui:{'path':m[ui+'_path'],'sha256':digest(m[ui+'_path'])} for ui in ['light','dark']},'producer_current_json':str(Path(m['light_path']).parent.parent/'current.json')}

def make_envelope(event,generation,bundle,results,versions):
 value={'contract':CONTRACT,'version':1,'delivery_mode':'dry-run','applied':False,
 'screen':{'id':event['screen_id'],'containment_id':event['containment_id'],'activity_id':event['activity_id']},
 'event':{'generation':generation,'stream_id':event['stream_id'],'sequence':event['sequence'],'event_id':event['event_id']},
 'source_uri':event['configured_uri'],'resolution_uri':event['uri'],'sources':[source_record(ep,a) for ep,a in results],
 'resolution_status':bundle['source_status'],'palette_state':'PALETTE_READY','delivery_state':'DELIVERY_READY' if bundle['source_status']=='SOURCE_RESOLVED' and len(results)==1 else 'DELIVERY_BLOCKED',
 'ambiguity':{'active_variant':None,'displayed_status':'DISPLAYED_UNKNOWN','reason':None if len(results)==1 and bundle['source_status']=='SOURCE_RESOLVED' else 'multiple verified sources, no active-variant receipt'},
 'provenance':{'origin':event['origin'],'observer_capabilities':event['observer_capabilities'],'physical_target':event['physical_target'],'logical_geometry':event['geometry']},
 'component_versions':versions,'application_policy':{'may_apply':False,'ui_mode_selected':None}}
 value['delivery_id']=identity(value);return value

class DryRunSink:
 def __init__(self):self.committed=[]
 def validate(self,envelope,screen,generation):
  if envelope.get('contract')!=CONTRACT or type(envelope.get('version')) is not int or envelope['version']!=1:raise ValueError('unsupported delivery contract')
  if envelope.get('delivery_mode')!='dry-run' or envelope.get('applied') is not False or envelope['application_policy']['may_apply'] is not False:raise ValueError('only dry-run delivery is implemented')
  if envelope['screen']['id']!=screen or envelope['event']['generation']!=generation:raise ValueError('STALE_OR_WRONG_SCREEN')
  if envelope['resolution_status']!='SOURCE_RESOLVED' or envelope['palette_state']!='PALETTE_READY' or envelope['delivery_state']!='DELIVERY_READY' or len(envelope['sources'])!=1:raise ValueError('AMBIGUOUS_OR_UNAVAILABLE_DELIVERY')
  payload={k:v for k,v in envelope.items() if k!='delivery_id'}
  if identity(payload)!=envelope['delivery_id']:raise ValueError('delivery digest mismatch')
  for s in envelope['sources']:
   if not re.fullmatch(r'#[0-9a-fA-F]{8}',s['seed']):raise ValueError('invalid seed')
   if digest(s['canonical_path'])!=s['file_sha256']:raise ValueError('source no longer matches delivery')
   m,_,_=load_generation(s['producer_current_json'])
   if m['source_sha256']!=s['file_sha256'] or m['seed']!=s['seed'] or m['generation']!=s['producer_generation']:raise ValueError('producer/source mismatch')
   if digest(s['palette_file'])!=s['palette_sha256']:raise ValueError('palette digest mismatch')
   for ui,a in s['schemes'].items():
    if Path(m[ui+'_path'])!=Path(a['path']) or digest(a['path'])!=a['sha256']:raise ValueError('schema/source mismatch')
  return {'accepted_for_dry_run':True,'applied':False,'version':1}
 def commit_notice(self,envelope):self.committed.append({'screen':envelope['screen']['id'],'generation':envelope['event']['generation'],'delivery_id':envelope['delivery_id']})
