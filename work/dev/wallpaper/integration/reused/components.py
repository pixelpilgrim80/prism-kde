"""Subprocess boundaries to certified resolver/color pipeline; no color algorithms."""
from pathlib import Path
import json,os,subprocess
from storage import digest,identity
ROOT=Path(__file__).resolve().parent;WS=ROOT.parents[1]
class ComponentError(RuntimeError):
 def __init__(self,stage,message):super().__init__(message);self.stage=stage

def stat_paths(paths):
 result=[]
 for p in paths:
  try:s=Path(p).stat();result.append([p,s.st_dev,s.st_ino,s.st_size,s.st_mtime_ns,s.st_ctime_ns])
  except OSError:result.append([p,None])
 return result

class NativeComponents:
 def __init__(self,mode):
  self.mode=mode;self.build=ROOT/('build-'+mode);self.resolve_calls=0;self.compute_calls=0
  iso=ROOT/'isolated'/mode
  for name in ['config','data','cache','state','runtime']:(iso/name).mkdir(parents=True,exist_ok=True)
  (iso/'runtime').chmod(0o700)
  self.env=os.environ|{'QT_QPA_PLATFORM':'offscreen','QT_QPA_PLATFORMTHEME':'generic','DBUS_SESSION_BUS_ADDRESS':'unix:path=/nonexistent-r77-bus','XDG_CONFIG_HOME':str(iso/'config'),'XDG_DATA_HOME':str(iso/'data'),'XDG_CACHE_HOME':str(iso/'cache'),'XDG_STATE_HOME':str(iso/'state'),'XDG_RUNTIME_DIR':str(iso/'runtime'),'ASAN_OPTIONS':'detect_leaks=1:halt_on_error=1','UBSAN_OPTIONS':'halt_on_error=1:print_stacktrace=1'}
  self.pipeline_version={'worker_sha256':digest(self.build/'r77-color-worker'),'pipeline_source_sha256':digest(WS/'adapters/wallpaper/pipeline.cpp'),'engine_tree_sha256':identity({str(p.relative_to(WS)):digest(p) for folder in ['src','include'] for p in (WS/folder).rglob('*') if p.is_file()}),'package_set_sha256':digest(ROOT/'evidence/packages-before.txt')}
  self.versions={'resolver':{'phase':'R7.6','binary_sha256':digest(self.build/'wallpaper-path-resolver')},'color_pipeline':{'phase':'R7.7',**self.pipeline_version},'observer':{'phase':'R7.5','source_sha256':digest(WS/'dist/monet-kde-r7.5/observer.py')},'orchestrator':{'phase':'R7.8','source_sha256':digest(ROOT/'orchestrator.py')}}
  self.hanabi={r['file']:r['sha256'] for r in json.loads((WS/'dist/monet-kde-r7.7/evidence/hanabi.json').read_text())}
 def invoke(self,name,args=(),data=None):
  q=subprocess.run([str(self.build/name),*args],input=json.dumps(data) if data is not None else None,capture_output=True,text=True,env=self.env,timeout=180)
  if any(x in q.stderr for x in ['AddressSanitizer','LeakSanitizer','runtime error:']):raise ComponentError('sanitizer',q.stderr[-3000:])
  try:value=json.loads(q.stdout)
  except ValueError:raise ComponentError('worker' if 'worker' in name else 'resolver',f'{name} exit {q.returncode}: {q.stderr[-1000:]}')
  return q.returncode,value,q.stderr
 def resolve(self,event):
  self.resolve_calls+=1
  if event['plugin'] not in ['org.kde.image','org.kde.slideshow']:raise ComponentError('resolver','wallpaper plugin unsupported')
  request={'uri':event['uri']}
  if event['physical_target']:request['target']=event['physical_target']['size']
  if event['palette_context']:request['palette']=event['palette_context']
  code,rows,err=self.invoke('wallpaper-path-resolver',['--batch-json'],[request]);r=rows[0]
  if code or r['path_status']!='SOURCE_RESOLVED' or r['source_status']=='SOURCE_UNSUPPORTED':raise ComponentError('resolver','SOURCE_UNSUPPORTED: '+str(r.get('errors')))
  if r['source_type']=='wallpaper-package' and event['physical_target'] is None:raise ComponentError('resolver','TARGET_UNVERIFIED: logical geometry is not a physical target')
  if r['selection_kind'] in ['day-night-endpoints','palette-unknown-alternatives']:pairs=[('wallpaper_light',r['light']),('wallpaper_dark',r['effective_dark'])]
  elif r['source_type']=='local-file':pairs=[('explicit_file',r['file'])]
  else:pairs=[('wallpaper_dark' if r['selection_kind']=='dark-or-fallback' else 'wallpaper_light',r['effective_dark'] if r['selection_kind']=='dark-or-fallback' else r['light'])]
  endpoints=[]
  for role,f in pairs:
   p=f['canonical_path'];h=digest(p)
   if h!=f['sha256']:raise ComponentError('resolver','source bytes changed during resolution')
   if p in self.hanabi and h!=self.hanabi[p]:raise ComponentError('resolver','pinned Hanabi identity changed')
   endpoints.append({'path':p,'sha256':h,'variant_id':role,'source_id':identity({'uri':event['uri'],'path':p,'variant_id':role}),'dimensions':[f['width'],f['height']]})
  paths=[x['path'] for x in endpoints]
  if r.get('package_path'):paths += [str(Path(r['package_path'])/p) for p in ['metadata.json','contents/images','contents/images_dark']]
  return {'source_status':r['source_status'],'endpoints':endpoints,'watch_paths':paths,'raw':r,'stderr':err,'active_variant':None,'displayed_status':'DISPLAYED_UNKNOWN'}
 def key_inputs(self,endpoint,params):return {'content_sha256':endpoint['sha256'],'canonical_path':endpoint['path'],'variant_id':endpoint['variant_id'],'parameters':params,'pipeline_version':self.pipeline_version}
 def compute(self,endpoint,params,output):
  self.compute_calls+=1
  code,w,stderr=self.invoke('r77-color-worker',['--image',endpoint['path'],'--expected-sha256',endpoint['sha256'],'--output',str(output),'--variant',params['variant'],'--spec',str(params['spec']),'--contrast',str(params['contrast'])])
  if code or w.get('status')!='GENERATED_LAB_ONLY':raise ComponentError('worker',str(w))
  if w['metadata']['source_sha256']!=endpoint['sha256']:raise ComponentError('worker','producer snapshot SHA mismatch')
  m=w['metadata'];generation=Path(m['light_path']).parent
  paths=[generation/n for n in ['MonetKDELight.colors','MonetKDEDark.colors','metadata.json','receipt.json']]+[Path(output)/n for n in ['sampled-pixels.json','tonal-palettes.json','worker-result.json','current.json']]
  return {'worker':w,'files':{str(p):digest(p) for p in paths},'stderr':stderr}
 @staticmethod
 def validate_input(endpoint):
  try:
   if digest(endpoint['path'])!=endpoint['sha256']:raise ComponentError('input','source bytes changed before commit')
  except OSError as e:raise ComponentError('input',str(e))

 def validate_artifact(self,endpoint,params,artifact):
  from controller_contract.controller import load_generation
  w=artifact['worker'];m=w['metadata'];load_generation(Path(m['light_path']).parent.parent/'current.json')
  if m['source_sha256']!=endpoint['sha256'] or str(Path(m['source']).resolve())!=endpoint['path'] or m['variant']!=params['variant'] or m['requested_spec']!=params['spec'] or m['contrast']!=params['contrast']:raise ComponentError('worker','artifact metadata does not match file/parameters')
