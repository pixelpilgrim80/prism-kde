"""One supervisor for the existing extended R7.5 observer, bridge, worker and controller.
Dry-run is the default permitted execution here. No systemd operations or screen capture.
"""
from pathlib import Path
import argparse,json,os,sys,time,select,subprocess,signal,math
from collections import deque
from runtime import Lab,ROOT,BASE,atomic_json,digest
from contracts import require,Rejected,document,ScreenPolicy,VariantPolicy

def main(consumer_factory=None):
 p=argparse.ArgumentParser(description=__doc__);g=p.add_mutually_exclusive_group(required=True);g.add_argument('--observe',action='store_true');g.add_argument('--replay',type=Path)
 m=p.add_mutually_exclusive_group(required=True);m.add_argument('--dry-run',action='store_true');m.add_argument('--apply',action='store_true');p.add_argument('--authorize-desktop-application',action='store_true');p.add_argument('--allow-read-only-live',action='store_true');p.add_argument('--duration',type=int,default=10);p.add_argument('--screen-policy',choices=('blocked','primary','user'),default='blocked');p.add_argument('--display-id');p.add_argument('--variant-policy',type=Path);p.add_argument('--mode',choices=('light','dark','follow-kde'),default='follow-kde');p.add_argument('--topology',type=Path);p.add_argument('--output',type=Path,required=True);a=p.parse_args()
 if a.apply:p.error('SAFE_MANUAL: automatic KDE apply is disabled')
 require(a.duration>=0,'DURATION_NONNEGATIVE');require(a.dry_run or (consumer_factory is not None and a.authorize_desktop_application and a.observe),'APPLICATION_NOT_AUTHORIZED')
 if a.observe:require(a.allow_read_only_live or (a.apply and a.authorize_desktop_application),'LIVE_READ_NOT_AUTHORIZED')
 output=a.output.resolve();require(output.is_relative_to(ROOT.resolve()) and output!=ROOT.resolve(),'OUTPUT_OUTSIDE_RUNTIME_ROOT');output.mkdir(parents=True,exist_ok=True)
 clock=time.monotonic
 if a.replay:
  require(a.topology is not None and a.dry_run,'REPLAY_REQUIRES_TOPOLOGY_AND_DRY_RUN');t=document(a.topology);require(t['scope'] in ('fixture','recorded_replay'),'REPLAY_SCOPE');clock=lambda:t['observed_at'];scope=t['scope'];authorities=(t['authority'],)
 else:scope='live';authorities=('kde-native-observer-v1',)
 factory=None if consumer_factory is None else lambda path,root:consumer_factory(path,root,dry_run=a.dry_run,mode=a.mode,authorized=a.authorize_desktop_application)
 lab=Lab(output,clock,scope,authorities,consumer_factory=factory);lab.policies(ScreenPolicy(a.screen_policy,a.display_id),VariantPolicy.from_document(document(a.variant_policy)) if a.variant_policy else VariantPolicy())
 stopping=False;child=None;accepted=deque(maxlen=128);rejected=deque(maxlen=128);frames=deque(maxlen=128);frame_count=0;seq=0;last={};last_checked={};restarts=0;token=None
 def stop(signum=None,frame=None):
  nonlocal stopping
  stopping=True
  if hasattr(lab.consumer,'disable'):lab.consumer.disable()
 def consume_ready():
  if stopping:return
  if scope=='live' and lab.bridge.top and lab.bridge.records and lab.bridge.top['valid_until']<clock():
   with lab.gate:lab.dispatch(lab.bridge.invalidate('display evidence expired'))
  with lab.o.cv:busy=bool(lab.o.pending or lab.o.active)
  if not busy:lab.idle()
  for sid,s in lab.o.snapshot()['screens'].items():
   if s['phase']!='COMMITTED':continue
   validation_key=(s['generation'],lab.policy_generation,lab.bridge.last_observation.get(sid))
   if last_checked.get(sid)==validation_key:continue
   last_checked[sid]=validation_key
   try:
    result=lab.consume(sid);key=result.get('controller_result_id',result['acceptance_id'])
    if last.get(sid)!=key and (result.get('new_delivery') or result.get('applied')):accepted.append(result);last[sid]=key;print(json.dumps({'type':'controller_delivery','result':result}),flush=True)
   except (Rejected,OSError,ValueError) as ex:
    key=(sid,s['generation'],str(ex))
    if key not in rejected:rejected.append(key)
 handlers={sig:signal.signal(sig,stop) for sig in (signal.SIGINT,signal.SIGTERM)}
 started=time.monotonic()
 try:
  if a.replay:
   lab.set_topology(t);token='replay:'+digest(a.replay);lab.connect(token)
   for line in a.replay.read_text().splitlines():
    if stopping:break
    row=json.loads(line);lab.feed(row,token);lab.idle();consume_ready()
  else:
   prefix=Path(os.environ.get('MONET_KDE_PREFIX',str(BASE.parents[2])));helper=prefix/'lib/monet-kde-wallpaper/monet-kde-native-observer';env=os.environ|{'QT_QPA_PLATFORM':'wayland','QT_QPA_PLATFORMTHEME':'generic'}
   while not stopping and (a.duration==0 or time.monotonic()-started<a.duration):
    remaining=0 if a.duration==0 else max(1,math.ceil(a.duration-(time.monotonic()-started)))
    token='native-observer:'+str(restarts)+':'+str(time.monotonic_ns());lab.connect(token);lab.bridge.top=None
    with (output/'observer.stderr').open('a') as err:
     child=subprocess.Popen([str(helper),'--watch-authorized','--interval-ms','1000','--duration-seconds',str(min(3600,remaining))],stdout=subprocess.PIPE,stderr=err,env=env)
     os.set_blocking(child.stdout.fileno(),False);buffer=b''
     while not stopping and (a.duration==0 or time.monotonic()-started<a.duration):
      ready=select.select([child.stdout],[],[],0.05)[0]
      if ready:
       data=os.read(child.stdout.fileno(),1048576)
       if not data:break
       buffer+=data;require(len(buffer)<=4*1024*1024,'OBSERVER_FRAME_TOO_LARGE')
       while b'\n' in buffer:
        line,buffer=buffer.split(b'\n',1)
        if not line:continue
        observation=json.loads(line);frames.append(observation);frame_count+=1;seq+=1
        if observation.get('type')=='snapshot' and observation.get('coherent'):
         current=observation['topology']
         if lab.bridge.top and current['session_id']!=lab.bridge.top['session_id']:
          lab.disconnect();lab.connect(token);lab.bridge.top=None
         lab.set_topology(current)
        row={'type':'raw_observation','sequence':seq,'monotonic_ns':int(observation.get('capture_started_monotonic_ns',time.monotonic_ns())),'observation':observation}
        lab.feed(row,token)
      consume_ready()
      if child.poll() is not None:break
     # Loss invalidates before any subsequent consumption. A new child gets a new epoch.
     lab.disconnect()
     if child.poll() is None:child.terminate()
     try:child.wait(timeout=5)
     except subprocess.TimeoutExpired:child.kill();child.wait()
     child.stdout.close();child=None
    if stopping or (a.duration and time.monotonic()-started>=a.duration):break
    restarts+=1;require(restarts<=5,'OBSERVER_RESTART_LIMIT');time.sleep(min(5.,0.5*2**min(restarts-1,4)))
 finally:
  stop()
  if lab.bridge.connected:lab.disconnect()
  if child is not None:
   if child.poll() is None:child.terminate()
   try:child.wait(timeout=5)
   except subprocess.TimeoutExpired:child.kill();child.wait()
   child.stdout.close()
  lab.close()
  for sig,handler in handlers.items():signal.signal(sig,handler)
  atomic_json(output/'native-summary.json',{'contract':'monet-kde.native-session','version':1,'scope':scope,'observer_restarts':restarts,'frames':list(frames),'frames_total':frame_count,'accepted':list(accepted),'rejected':list(rejected),'metrics':lab.o.metrics,'compute_calls':lab.backend.compute_calls,'resolve_calls':lab.backend.resolve_calls,'dry_run':a.dry_run,'host_desktop_application_requested':not a.dry_run,'state':lab.o.snapshot()})
 return 0
