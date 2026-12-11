#!/usr/bin/env python3
"""Isolate all KDE/Qt configuration before launching the read-only native probe."""
import argparse,os,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--executable',required=True);p.add_argument('--artifacts',required=True);a=p.parse_args()
with tempfile.TemporaryDirectory(prefix='monet-kde-native-') as tmp:
    root=Path(tmp);env=os.environ.copy()
    for key,sub in [('HOME','home'),('XDG_CONFIG_HOME','config'),('XDG_CACHE_HOME','cache'),('XDG_DATA_HOME','data'),('XDG_CONFIG_DIRS','config-dirs'),('XDG_DATA_DIRS','data-dirs'),('XDG_RUNTIME_DIR','run')]:
        directory=root/sub;directory.mkdir(mode=0o700);env[key]=str(directory)
    env.update(QT_QPA_PLATFORM='offscreen',QT_QPA_PLATFORMTHEME='',DBUS_SESSION_BUS_ADDRESS='unix:path='+str(root/'no-session-bus'))
    result=subprocess.run([a.executable,tmp,a.artifacts],env=env,text=True,capture_output=True)
    print(result.stdout,end='')
    if result.stderr:print(result.stderr,end='')
    if result.returncode:raise SystemExit(result.returncode)
