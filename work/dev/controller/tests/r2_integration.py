#!/usr/bin/env python3
"""Explicit Ruby regression against installed R1 publisher; isolated KF6 readback."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
sys.path.insert(0,str(Path(__file__).resolve().parents[1]))
from controller import read,document,load_generation,plan,digest
from transaction import initialize,execute
p=argparse.ArgumentParser();p.add_argument('--publisher',required=True);p.add_argument('--native',required=True);p.add_argument('--output',required=True);a=p.parse_args()
out=Path(a.output).absolute();out.mkdir(parents=True,exist_ok=True)
lab=initialize();(lab/'home').mkdir();(lab/'empty').mkdir()
env=dict(os.environ,HOME=str(lab/'home'),XDG_CONFIG_HOME=str(lab/'config'),XDG_DATA_HOME=str(lab/'data'),XDG_CONFIG_DIRS=str(lab/'empty'),XDG_DATA_DIRS=str(lab/'empty'),DBUS_SESSION_BUS_ADDRESS='unix:path='+str(lab/'absent-bus'),QT_QPA_PLATFORMTHEME='generic',QT_QPA_PLATFORM='offscreen',KDE_SKIP_KDERC='1')
image='/usr/share/wallpapers/GooglebookRuby/contents/images/2560x1600.png'
for name,binary in [('old','/usr/bin/monet-kde-wallpaper'),('r2',a.publisher)]:
    subprocess.run([binary,'--image',image,'--output',str(out/name),'--json'],env=env,check=True,stdout=subprocess.DEVNULL)
old=document(read(out/'old/current.json'));new=document(read(out/'r2/current.json'))
assert old['seed']==new['seed']
for kind in ('light','dark'):assert read(old[kind+'_path'])==read(new[kind+'_path'])
m,r,f=load_generation(out/'r2/current.json')
state=lab/'config/kdeglobals';state.write_bytes(f['light'][1]);before=state.read_bytes()
p1=plan(out/'r2/current.json',state,'dark');assert p1==plan(out/'r2/current.json',state,'dark')
execute(lab,out/'r2/current.json','dark')
subprocess.run([a.native,str(f['light'][0]),str(state)],env=env,check=True)
execute(lab,action='rollback');assert state.read_bytes()==before
result={'status':'PASS','seed':new['seed'],'light_sha256':digest(f['light'][1]),'dark_sha256':digest(f['dark'][1]),'byte_identical_to_installed_r1':True,'native_kconfig_readback':True,'rollback_exact_bytes':True,'session_propagation_certified':False,'test_root':str(lab)}
(out/'result.json').write_text(json.dumps(result,indent=2)+'\n');print(json.dumps(result))
shutil.rmtree(lab)
