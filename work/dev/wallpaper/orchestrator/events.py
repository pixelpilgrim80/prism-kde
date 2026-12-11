"""Versioned events and a read-only adapter for recorded R7.5 observer output."""
from pathlib import Path
import json,math
from storage import identity
ROOT=Path(__file__).resolve().parent
CAPABILITIES={'configured_uri':'R7.5 live property-map polling; configuration signal recorded separately','settings':'configuration diff, source-verified mechanism; no renderer receipt','geometry':'logical screenGeometry in identity polling; no DPR notification contract','configured_light_dark_mode':'URI fragment/DynamicMode config only','rendered_light_dark_mode':'EVENT_NOT_OBSERVABLE','file_bytes':'stat reconciliation then resolver SHA; no assertion of watching every write','displayed':'DISPLAYED_UNKNOWN'}

def normalize(event,stream='fixture'):
 event=json.loads(json.dumps(event,allow_nan=False))
 if type(event.get('version')) is not int or event.get('version')!=1:raise ValueError('event version must be 1')
 if event.get('kind') not in ('source','reconcile','invalidate','file_content_changed'):raise ValueError('unsupported event kind')
 screen=str(event['screen_id']);sequence=event['sequence']
 if not screen or isinstance(sequence,bool) or not isinstance(sequence,int) or sequence<0:raise ValueError('invalid screen/sequence')
 params=event.get('parameters',{})
 params={'variant':params.get('variant','tonal_spot'),'spec':params.get('spec',2025),'contrast':float(params.get('contrast',0))}
 if type(params['spec']) is not int or not isinstance(params['variant'],str) or params['spec'] not in (2021,2025) or not math.isfinite(params['contrast']) or not -1<=params['contrast']<=1:raise ValueError('invalid generation parameters')
 if params['contrast']==0:params['contrast']=0.0
 target=event.get('physical_target')
 if target is not None:
  size=target.get('size',[])
  if len(size)!=2 or any(type(x) is not int or x<=0 for x in size):raise ValueError('invalid physical target size')
  if not target.get('proof') or target.get('basis') not in ('laboratory_fixture','recorded_R76_measurement'):raise ValueError('target requires explicit evidence')
  if target['basis']=='laboratory_fixture' and event.get('origin',{}).get('kind')!='fixture':raise ValueError('synthetic target is only valid in fixture scope')
  if target['basis']=='recorded_R76_measurement':
   from storage import digest
   proof=ROOT.parents[3]/'share/monet-kde-wallpaper/physical-target.json'
   records=json.loads(proof.read_text())
   if target['proof']!=digest(proof) or not any(r['verified_agreement'] and r['kscreen_mode_size']==size and r['qt_pixel_extent']==size and target.get('dpr',r['qt_dpr'])==r['qt_dpr'] for r in records):raise ValueError('recorded target does not match R7.6 evidence')
 result={'version':1,'kind':event['kind'],'screen_id':screen,'stream_id':str(event.get('stream_id',stream)),'sequence':sequence,'event_id':str(event.get('event_id',identity(event))),
 'containment_id':str(event.get('containment_id','UNKNOWN')),'activity_id':str(event.get('activity_id','UNKNOWN')),'plugin':event.get('plugin','org.kde.image'),'uri':event.get('uri'),'configured_uri':event.get('configured_uri',event.get('uri')),'configuration':event.get('configuration',{}),'geometry':event.get('geometry'),'physical_target':target,'palette_context':event.get('palette_context'),'parameters':params,'content_hint':event.get('content_hint'), 'origin':event.get('origin',{'kind':'fixture'}),'observer_capabilities':CAPABILITIES}
 if result['kind']!='invalidate' and not isinstance(result['uri'],str):raise ValueError('source URI required')
 if result['palette_context'] not in (None,'light','dark'):raise ValueError('palette context must be explicit light/dark or absent')
 # Timestamps/sequences/stream identity do not change source/color semantics.
 semantic={k:result[k] for k in ('containment_id','activity_id','plugin','uri','configured_uri','configuration','geometry','physical_target','palette_context','parameters','content_hint')}
 result['fingerprint']=identity(semantic);return result

def classify(previous,current,resource_changed=False):
 if not previous:return ['initial_source']
 changes=[]
 if (previous['uri'],previous['plugin'])!=(current['uri'],current['plugin']):changes.append('wallpaper_changed')
 if previous['configuration']!=current['configuration']:changes.append('wallpaper_settings_changed')
 if previous['geometry']!=current['geometry']:changes.append('display_geometry_changed_LOGICAL_ONLY')
 frag=lambda u:u.split('#',1)[1] if u and '#' in u else ''
 if frag(previous['uri'])!=frag(current['uri']) or previous['palette_context']!=current['palette_context'] or previous['configuration'].get('DynamicMode')!=current['configuration'].get('DynamicMode'):changes.append('configured_light_dark_mode_changed_NOT_RENDERER')
 if previous['parameters']!=current['parameters']:changes.append('generation_parameters_changed')
 if previous['content_hint']!=current['content_hint']:changes.append('content_hint_changed_REQUIRES_REHASH')
 if resource_changed:changes.append('tracked_resource_stat_changed_REQUIRES_REHASH')
 if current['kind']=='file_content_changed':changes.append('explicit_file_reconciliation')
 return changes or ['reconciliation']

def observer_events(rows,stream_id,target_record=None):
 """Adapt recorded source_identified rows only, never start the observer."""
 known_screens=set()
 for row in rows:
  if row.get('type')=='source_identified':
   r=row['result'];screen=r['identity'].get('screen') or {};n=screen.get('plasma_screen_num')
   if n is None:continue
   known_screens.add(str(n))
   cfg=r['configured']['properties'];uri=r['configured'].get('preview_uri') or r['configured']['uri'];geometry=screen.get('logical_geometry')
   target=None
   # The archived R7.6 proof covers these dimensions/DPR, not arbitrary new geometries.
   if target_record and geometry and [geometry.get('width'),geometry.get('height')]==target_record['size']:target=target_record
   yield {'version':1,'kind':'source','event_id':f'{stream_id}:{row["sequence"]}','sequence':row['sequence'],'stream_id':stream_id,'screen_id':str(n),'containment_id':r['identity']['containment_id'],'activity_id':r['identity']['activity_id'],'plugin':r['identity']['plugin'],'uri':uri,'configured_uri':r['configured']['uri'],'configuration':cfg,'geometry':geometry,'physical_target':target,'content_hint':[{k:f['metadata'].get(k) for k in ['canonical_path','sha256']} for f in r['resolution']['files']],'origin':{'kind':'R75_recorded_replay','original_scope':row.get('scope'),'original_utc':row.get('recorded_at_utc'),'raw_sequence':row.get('raw_sequence'),'renderer_event_status':'EVENT_NOT_OBSERVABLE'}}
  elif row.get('type')=='context_invalidated':
   screen=row['context'].rsplit(':',1)[-1]
   yield {'version':1,'kind':'invalidate','sequence':row['sequence'],'screen_id':screen,'stream_id':stream_id,'event_id':f'{stream_id}:{row["sequence"]}','origin':{'kind':'R75_recorded_replay','reason':'context_invalidated'}}

  elif row.get('type')=='snapshot_rejected':
   for screen in sorted(known_screens):
    yield {'version':1,'kind':'invalidate','sequence':row['sequence'],'screen_id':screen,'stream_id':stream_id,'event_id':f'{stream_id}:{row["sequence"]}:{screen}','origin':{'kind':'R75_recorded_replay','reason':'snapshot_rejected; global reconciliation untrusted'}}
