#!/usr/bin/env python3
"""R7 first stage: real Plasma CLI, KF6 readback, private bus and XDG only."""
import argparse
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch
ROOT = Path(__file__).resolve().parents[3]
sys.path.insert(0, str(ROOT/'controllers/theme'))
sys.path.insert(0, str(ROOT/'adapters/wallpaper/tests'))
from private_bus import private_bus
import native

def isolated(root, bus):
    env = dict(bus)
    for key, name in [('HOME','home'),('XDG_CONFIG_HOME','config'),('XDG_DATA_HOME','data'),
                      ('XDG_CACHE_HOME','cache'),('XDG_CONFIG_DIRS','empty-config'),('XDG_DATA_DIRS','empty-data')]:
        (root/name).mkdir(mode=0o700)
        env[key] = str(root/name)
    for key in ('KDE_COLOR_SCHEME_PATH','QT_STYLE_OVERRIDE'):
        env.pop(key, None)
    env.update(KDE_SKIP_KDERC='1', LC_ALL='C.UTF-8', PYTHONDONTWRITEBYTECODE='1')
    return env

def study(probe, output):
    events=[]
    with tempfile.TemporaryDirectory(prefix='monet-r7-study-') as tmp, private_bus() as bus:
        root=Path(tmp);env=isolated(root,bus)
        with patch.dict(os.environ,env,clear=True):
            directory=root/'data/color-schemes';directory.mkdir()
            a=(ROOT/'controllers/theme/tests/fixtures/MonetKDELight.colors').read_bytes()
            b=(ROOT/'controllers/theme/tests/fixtures/color-adapter/MonetKDELight.colors').read_bytes()
            dark=(ROOT/'controllers/theme/tests/fixtures/MonetKDEDark.colors').read_bytes()
            assert a != b
            def put(name,data): (directory/(name+'.colors')).write_bytes(data)
            def apply(name):
                t=subprocess.run([native.APPLIER,name],capture_output=True,text=True,timeout=15)
                assert t.returncode==0,t.stderr
                state=native.inspect_kde(probe);events.append(dict(name=name,stdout=t.stdout,state=state));return state
            put('R7StudyLight',a);first=apply('R7StudyLight')
            put('R7StudyLight',b);same=apply('R7StudyLight')
            assert same['scheme_hash']==first['scheme_hash'] and same['sets']==first['sets']
            put('R7StudyAlternateLight',b);updated=apply('R7StudyAlternateLight')
            assert updated['sets']!=first['sets'] and updated['mode']=='light'
            put('R7StudyDark',dark);assert apply('R7StudyDark')['mode']=='dark'
            assert apply('R7StudyAlternateLight')['mode']=='light'
            put('R7StudyLight',a);back=apply('R7StudyLight');assert back['sets']==first['sets']
            repeat=apply('R7StudyLight');assert repeat['sets']==first['sets']
    result=dict(status='PASS',in_place_selected_update='NOT_APPLIED_BY_CLI',
                bounded_alternate_identity='PASS',graphical_live_validation=False,events=events)
    Path(output).write_text(json.dumps(result,indent=2)+'\n');print('PASS KF6 study: selected name skips changed contents; alternate identity updates palette')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--probe',required=True);p.add_argument('--output',required=True);a=p.parse_args();study(a.probe,a.output)
