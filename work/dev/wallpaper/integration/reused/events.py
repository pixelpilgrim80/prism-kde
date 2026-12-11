"""R8-A2 ingress facade around unmodified R7.8 event grammar.
Only the new verified target boundary is added. Scheduling and resolver untouched.
Authority/freshness are checked independently by Bridge and Consumer, not by SHA.
"""
import copy
from legacy_events import normalize as legacy_normalize,classify,observer_events,CAPABILITIES
from storage import identity

def normalize(raw,stream='fixture'):
 e=copy.deepcopy(raw);target=e.get('physical_target')
 if target is None or target.get('basis')!='R8A3_display_evidence_v2':return legacy_normalize(e,stream)
 if target.get('version')!=2 or target.get('evidence_contract')!='monet-kde.display-evidence' or target.get('display_id')!=e.get('screen_id') or not target.get('proof'):raise ValueError('invalid R8-A2 target binding')
 size=target.get('size',[])
 if len(size)!=2 or any(type(n) is not int or n<=0 for n in size):raise ValueError('invalid physical size')
 e['physical_target']=None;result=legacy_normalize(e,stream);result['physical_target']=target
 semantic={k:result[k] for k in ('containment_id','activity_id','plugin','uri','configured_uri','configuration','geometry','physical_target','palette_context','parameters','content_hint')}
 result['fingerprint']=identity(semantic);return result
