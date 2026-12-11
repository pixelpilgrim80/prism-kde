#!/usr/bin/env python3
"""Verifica in modo riproducibile gli output del core C++ contro HTML v0.9.
   Richiede Node.js, Python stdlib e il CLI compilato. Non modifica il sistema.
"""
import subprocess,sys,pathlib
ROOT=pathlib.Path(__file__).resolve().parents[1]
if len(sys.argv)!=3:
    raise SystemExit('Usage: python tests/crosscheck.py /path/lab-v0.9.html /path/monet-kde-lab')
html,exe=sys.argv[1:]
seeds=['#4285F4','#EA4335','#34A853','#FBBC05','#A142F4','#000000','#FFFFFF',
       '#808080','#FF0000','#00FF00','#0000FF','#F0F0F0','#F9AB00','#1565C0',
       '#2196F3','#03A9F4','#ABCDEF','#123456','#DEADBE','#FFFF00','#00FFFF',
       '#FF00FF','#222222','#777777','#123ABC']
def rows(command,header=False):
    data=subprocess.check_output(command,text=True)
    lines=data.strip().splitlines()
    return [line.split('\t') for line in (lines[1:] if header else lines)]
pal_ref={tuple(r[:4]):r[4] for r in rows(['node',str(ROOT/'tests/reference_from_html.js'),html,*seeds])}
role_ref={tuple(r[:4]):(r[4],r[5]) for r in rows(['node',str(ROOT/'tests/reference_roles_from_html.js'),html,*seeds])}
pal_test={};role_test={}
for seed in seeds:
    for r in rows([exe,seed,'--format','palettes'],header=True):pal_test[tuple(r[:4])]=r[4]
    for r in rows([exe,seed,'--format','roles'],header=True):role_test[tuple(r[:4])]=(r[9],r[8])
def verify(name,ref,result):
    assert ref.keys()==result.keys(),f'{name}: differiscono le chiavi'
    differences=[(k,v,result[k]) for k,v in ref.items() if v!=result[k]]
    print(f'{name}: {len(ref)-len(differences)}/{len(ref)} match esatti in output')
    if differences:
        for diff in differences[:10]:print(diff)
        raise AssertionError(f'{name}: {len(differences)} mismatch(es)')
verify('Palette RGB',pal_ref,pal_test)
verify('Ruoli KDE HEX/Tone',role_ref,role_test)
