#!/usr/bin/env python3
"""R7 integration stage, all effects confined to private XDG and private D-Bus."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile
from unittest.mock import patch
ROOT=Path(__file__).resolve().parents[3]
sys.path.insert(0,str(ROOT/'controllers/theme'))
sys.path.insert(0,str(ROOT/'adapters/wallpaper/tests'))
from private_bus import private_bus
from r7_study import isolated
from r4_integration import png, Lines
from controller import load_generation, read, ini, Invalid
import native

def run(args):
    records=[]
    with tempfile.TemporaryDirectory(prefix='monet-r7-integration-') as tmp,private_bus() as bus:
        root=Path(tmp);env=isolated(root,bus)
        with patch.dict(os.environ,env,clear=True):
            publications={};source_hashes={}
            for name,rgb in [('A',(230,30,20)),('B',(20,60,230)),('C',(20,180,60)),('EquivalentA',(230,30,20))]:
                image=root/(name+'.png');png(image,rgb)
                if name=='EquivalentA':
                    import struct,zlib
                    payload=b'Comment\0equivalent wallpaper';kind=b'tEXt'
                    chunk=struct.pack('>I',len(payload))+kind+payload+struct.pack('>I',zlib.crc32(kind+payload))
                    image.write_bytes(read(image)[:-12]+chunk+read(image)[-12:])
                out=root/name
                subprocess.run([args.publisher,'--image',str(image),'--output',str(out),'--json'],capture_output=True,check=True,timeout=20)
                publications[name]=out/'current.json'
                for mode,(_,data,_) in load_generation(publications[name])[2].items():
                    path=Path(load_generation(publications[name])[0][mode+'_path']);source_hashes[str(path)]=hashlib.sha256(data).hexdigest()
            a=load_generation(publications['A']);equiv=load_generation(publications['EquivalentA'])
            assert a[0]['source_sha256']!=equiv[0]['source_sha256']
            assert all(a[2][mode][1]==equiv[2][mode][1] for mode in ('light','dark'))
            directory=root/'data/color-schemes';directory.mkdir()
            foreign={'UserChoice.colors':a[2]['light'][1], 'MonetKDE-R7-Light-personal.colors':a[2]['dark'][1], 'Monet-historical-light.colors':a[2]['light'][1]}
            for name,data in foreign.items():(directory/name).write_bytes(data)
            def inspect():return native.inspect_kde(args.probe)
            def apply(name,mode='follow-kde'):
                result=native.apply_generation(publications[name],mode,probe=args.probe)
                state=inspect();loaded=load_generation(publications[name]);desired=result['mode']
                for group in state['sets']:
                    colors=loaded[2][desired][2]['Colors:'+group]
                    for key,role in [('background','BackgroundNormal'),('foreground','ForegroundNormal')]:
                        assert state['sets'][group][key]=='#%02x%02x%02x'%tuple(map(int,colors[role].split(',')))
                assert len(list(directory.glob('MonetKDE-R7-*.colors')))<=5 # four managed + similar user name
                records.append(dict(input=name,result=result,state=state,managed_count=len([p for p in directory.glob('*.colors') if read(p).startswith(native.MANAGED_HEADER)])))
                return result
            apply('A','light')
            client=subprocess.Popen([args.palette_client],env=dict(os.environ,QT_QPA_PLATFORMTHEME='kde'),stdout=subprocess.PIPE,text=True)
            try:
                lines=Lines(client);ready=lines.wait(lambda x:x['event']=='ready')
                apply('B');b_event=lines.wait(lambda x:x['event']=='palette-changed' and x['window']==inspect()['sets']['Window']['background'])
                assert ready['window']!=b_event['window']
                apply('C');lines.wait(lambda x:x['event']=='palette-changed' and x['window']==inspect()['sets']['Window']['background'])
                apply('A');lines.wait(lambda x:x['event']=='palette-changed' and x['window']==inspect()['sets']['Window']['background'])
                apply('B');apply('A')
                apply('A','dark');lines.wait(lambda x:x['event']=='palette-changed' and x['window']==inspect()['sets']['Window']['background'])
                apply('A','light');lines.wait(lambda x:x['event']=='palette-changed' and x['window']==inspect()['sets']['Window']['background'])
                client_events=lines.log
            finally:
                client.terminate();client.communicate(timeout=5);lines.thread.join(timeout=2)
            paths=[p for p in directory.glob('*.colors') if read(p).startswith(native.MANAGED_HEADER)]
            stamps={p.name:(p.stat().st_mtime_ns,read(p)) for p in paths}
            repeat=apply('A');assert repeat['already_selected']
            equal=apply('EquivalentA');assert equal['scheme']==repeat['scheme']
            assert stamps=={p.name:(p.stat().st_mtime_ns,read(p)) for p in paths}
            # New process, same bounded catalog, same palette: no new name.
            code='import sys,json;sys.path.insert(0,sys.argv[1]);import native;print(json.dumps(native.apply_generation(sys.argv[2],probe=sys.argv[3])))'
            restarted=json.loads(subprocess.check_output([sys.executable,'-B','-c',code,str(ROOT/'controllers/theme'),str(publications['A']),args.probe],text=True,timeout=20))
            assert restarted['scheme']==repeat['scheme']
            # A duplicate event must not reassert Monet after a manual KDE choice.
            consumer=native.NativeConsumer(publications['A'],apply=lambda *a,**kw:native.apply_generation(*a,probe=args.probe,**kw))
            event={'status':'generated','metadata':load_generation(publications['A'])[0]};consumer.consume(event)
            subprocess.run([native.APPLIER,'UserChoice'],check=True,capture_output=True,timeout=15)
            assert consumer.consume(event)['status']=='unchanged' and inspect()['scheme']=='UserChoice'
            assert apply('B')['mode']=='light'
            apply('C','dark');assert apply('B')['mode']=='dark'
            for i in range(12):apply(['A','B','C'][i%3])
            assert max(x['managed_count'] for x in records)<=4
            for name,data in foreign.items():assert read(directory/name)==data
            for path,h in source_hashes.items():assert hashlib.sha256(read(Path(path))).hexdigest()==h
            # Accent belongs to KDE and is not cleared by Monet.
            state=root/'config/kdeglobals';state.write_bytes(read(state).replace(b'[General]\n',b'[General]\nAccentColor=20,150,80\n'))
            accent=native.apply_generation(publications['A'],'light',probe=args.probe);assert inspect()['accent']=='20,150,80'
            # Exact reserved basename occupied by a user: fail before KDE application.
            occupied=directory/'MonetKDE-R7-Light-2.colors';occupied.write_bytes(b'user reserved basename')
            before=read(state)
            try:native.apply_generation(publications['C'],'light',probe=args.probe)
            except Invalid:pass
            else:raise AssertionError('user file overwritten')
            assert read(occupied)==b'user reserved basename' and read(state)==before
    result=dict(status='PASS',records=records,open_qt_client_events=client_events,restart=restarted,
                equivalent_distinct_wallpapers=True,user_and_historical_schemes_preserved=True,
                producer_files_unchanged=True,manual_choice_respected_on_duplicate=True,user_accent_preserved=True,
                reserved_collision_preserved=True,maximum_managed_schemes=max(x['managed_count'] for x in records),
                graphical_live_validation=False,session='private activation-free D-Bus; Qt offscreen')
    Path(args.output).write_text(json.dumps(result,indent=2)+'\n');print('PASS R7 lifecycle integration, 4 slots maximum, source files immutable, open Qt client updated')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--probe',required=True);p.add_argument('--publisher',required=True);p.add_argument('--palette-client',required=True);p.add_argument('--output',required=True);run(p.parse_args())
