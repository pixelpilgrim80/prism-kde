#!/usr/bin/env python3
"""Documentary E1 probes. Compile original methods in /tmp; never edit the engine.
HCT/palette and catalog leaves are instrumented stubs, not numerical oracles.
"""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import sys
import tempfile
sys.dont_write_bytecode=True
HERE=Path(__file__).resolve().parent
TESTS=HERE.parent.parent
sys.path.insert(0,str(TESTS))
from dynamic_contrast_reference import write_host, PREFIX, CLOSURE, W1
from selection_reference import member
SOURCES={
'S01':CLOSURE+'DynamicColor.java',
'S02':CLOSURE+'DynamicScheme.java',
'S03':CLOSURE+'ColorSpec2021.java',
'S04':CLOSURE+'ColorSpec2025.java',
'S05':'v18.42-exact-role-tone-closure/main/ColorSpec2026.java',
'S06':W1+PREFIX.replace('.','/')+'dynamiccolor/ToneDeltaPair.java',
'S07':CLOSURE+'ContrastCurve.java',
'S08':W1+PREFIX.replace('.','/')+'dynamiccolor/DynamicColor$Builder$$ExternalSyntheticLambda0.java',
'S09':W1+PREFIX.replace('.','/')+'dynamiccolor/DynamicColor$$ExternalSyntheticLambda1.java',
'S10':'v18.43-spec2025-final-role-closure/lambdas/ColorSpec2021$$ExternalSyntheticLambda2.java',
'S11':'v18.43-spec2025-final-role-closure/lambdas/ColorSpec2021$$ExternalSyntheticLambda11.java',
'S12':'v18.43-spec2025-final-role-closure/lambdas/ColorSpec2025$$ExternalSyntheticLambda1.java',
'S13':W1+PREFIX.replace('.','/')+'dynamiccolor/ColorSpec2025$$ExternalSyntheticLambda51.java',
'S14':'v18.43-spec2025-final-role-closure/lambdas/ColorSpec2025$$ExternalSyntheticLambda9.java',
'S15':'v18.42-exact-role-tone-closure/lambdas/ColorSpec2026$$ExternalSyntheticLambda2.java',
'S16':'v18.42-exact-role-tone-closure/lambdas/ColorSpec2026$$ExternalSyntheticLambda61.java',
'S17':W1+PREFIX.replace('.','/')+'dynamiccolor/MaterialDynamicColors.java',
'S18':W1+PREFIX.replace('.','/')+'dynamiccolor/MaterialDynamicColors$$ExternalSyntheticLambda0.java',
'S19':'v18.42-exact-role-tone-closure/main/ColorSpecs.java',
'S20':W1+PREFIX.replace('.','/')+'contrast/Contrast.java',
'S21':'v18.22-numeric-primitives/sources/Monet-ColorUtils.java',
'S22':W1+PREFIX.replace('.','/')+'dynamiccolor/TonePolarity.java',
'S23':'v18.41a-spec2026-lambda-direct/classes3.dex',
'S24':W1+'okio/Buffer$$ExternalSyntheticBUOutline0.java',
}


def construct(root,read):
    write_host(root,read)
    def write(name,text):
        p=root/(name.replace('.','/')+'.java');p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text)
    dyn=root/((PREFIX+'dynamiccolor.DynamicColor').replace('.','/')+'.java')
    s=dyn.read_text().replace('import java.util.*;', 'import java.util.*;import com.google.ux.material.libmonet.hct.Hct;')
    s=s[:-1]+'''public Function palette,opacity,chromaMultiplier;
public final HashMap hctCache=new HashMap();
public static class Builder {public Function palette,tone,chromaMultiplier,background,secondBackground,contrastCurve,toneDeltaPair,opacity;}
'''+member(read(SOURCES['S01']),'public final int getArgb(')+'}'
    dyn.write_text(s)
    for version,key in [('2021','S03'),('2025','S04')]:
        p=root/((PREFIX+'dynamiccolor.ColorSpec'+version).replace('.','/')+'.java')
        signature='public '+('final ' if version=='2025' else '')+'Hct getHct('
        s=p.read_text();s=s.replace('import java.util.*;','import java.util.*;import com.google.ux.material.libmonet.hct.Hct;import com.google.ux.material.libmonet.palettes.TonalPalette;')
        p.write_text(s[:-1]+member(read(SOURCES[key]),signature)+'}')
    # Ordinary getHct branch only; stub values are never presented as color parity.
    write(PREFIX+'hct.Hct','package '+PREFIX+'''hct;
import com.google.ux.material.libmonet.dynamiccolor.OrderHarness;
public class Hct {public int argb=0xff123456;public double hue=30,chroma=20,tone=40;
public static boolean isYellow(double h){return false;}
public static Hct from(double h,double c,double t){OrderHarness.emit("hct.from");return new Hct();}}
''')
    write(PREFIX+'palettes.TonalPalette','package '+PREFIX+'''palettes;
import com.google.ux.material.libmonet.hct.Hct;
import com.google.ux.material.libmonet.dynamiccolor.OrderHarness;
public class TonalPalette {public double hue=30,chroma=20;
public Hct getHct(double tone){OrderHarness.emit("palette.sample");return new Hct();}
public static TonalPalette fromHueAndChroma(double h,double c){OrderHarness.emit("palette.new");return new TonalPalette();}}
''')
    p=root/((PREFIX+'dynamiccolor.DynamicScheme').replace('.','/')+'.java')
    s=p.read_text();p.write_text(s[:-1]+'''public enum Platform {PHONE,WATCH}
public Platform platform=Platform.PHONE;
// Only compile support; no test executes DynamicScheme.from in these probes.
public static DynamicScheme from(DynamicScheme s){throw new AssertionError("from excluded from dynamic probe");}
}''')
    write(PREFIX+'dynamiccolor.DynamicColor$Builder$$ExternalSyntheticLambda0',read(SOURCES['S08']))
    write(PREFIX+'dynamiccolor.DynamicColor$$ExternalSyntheticLambda1',read(SOURCES['S09']))
    p=root/((PREFIX+'dynamiccolor.ToneDeltaPair').replace('.','/')+'.java');s=p.read_text();original=read(SOURCES['S06'])
    p.write_text(s[:-1]+'public ToneDeltaPair(){}'+member(original,'public ToneDeltaPair(DynamicColor dynamicColor, DynamicColor dynamicColor2, TonePolarity')+member(original,'public ToneDeltaPair(DynamicColor dynamicColor, DynamicColor dynamicColor2, double')+'}')
    callback=read(SOURCES['S15']);body=member(callback,'public final Object apply(')
    write(PREFIX+'dynamiccolor.ColorSpec2026$$ExternalSyntheticLambda2','package '+PREFIX+'''dynamiccolor;
import java.util.function.Function;
import com.android.wm.shell.desktopmode.education.data.WindowingEducationProto;
public class ColorSpec2026$$ExternalSyntheticLambda2 implements Function {
public final int $r8$classId;public ColorSpec2026 f$0;
public ColorSpec2026$$ExternalSyntheticLambda2(int i){$r8$classId=i;}
'''+body+'}')
    write('com.android.wm.shell.desktopmode.education.data.WindowingEducationProto','''package com.android.wm.shell.desktopmode.education.data;
public class WindowingEducationProto {public static final int ENTER_DESKTOP_MODE_HINT_VIEWED_TIMESTAMP_MILLIS_FIELD_NUMBER=7,EXIT_DESKTOP_MODE_HINT_VIEWED_TIMESTAMP_MILLIS_FIELD_NUMBER=8;}
''')
    methods=sorted(set(re.findall(r'colorSpec2026\.(\w+)\(',body)))
    declaration='package '+PREFIX+'''dynamiccolor;import java.util.*;
public class ColorSpec2026 extends ColorSpec2025 {
public final Map<String,DynamicColor> roles=new HashMap<>();
'''
    for name in methods:
        args='DynamicScheme s' if name=='highestSurface' else ''
        declaration+='public DynamicColor '+name+'('+args+'){OrderHarness.emit("factory.'+name+'");return roles.get("'+name+'");}\n'
    write(PREFIX+'dynamiccolor.ColorSpec2026',declaration+'}')
    write(PREFIX+'dynamiccolor.OrderHarness',(HERE/'OrderHarness.java').read_text())


def check(rows):
    by={x['id']:x for x in rows}
    def count(label,event):return by[label]['events'].count(event)
    for v in range(3):
        suf='_'+str(v)
        assert count('single'+suf,'r.background->b')==2
        assert count('single'+suf,'r.curve')==2
        assert count('two'+suf,'r.background->b')==3
        assert count('two'+suf,'r.second->c')==2
        assert count('two'+suf,'b.tone')==2
        assert count('two'+suf,'c.tone')==1
        assert count('leaf_repeat'+suf,'r.tone')==2
        assert count('default_tone'+suf,'r.background->b')==4
        assert count('default_tone_null_background'+suf,'r.background:null')==2
        assert by['self_tone_bounded_cycle'+suf]['status']=='HARNESS_LIMIT'
        assert len(by['self_tone_bounded_cycle'+suf]['events'])==24
        assert by['missing_tone'+suf]['status']=='NULL_POINTER'
        assert count('argb_cache_hit'+suf,'palette.sample')==1
        assert count('argb_cache_hit'+suf,'r.opacity')==4
        assert count('argb_cache_hit'+suf,'r.tone')==2
        assert count('argb_cache_identity'+suf,'palette.sample')==2
        assert count('argb_distinct_role_objects'+suf,'palette.sample')==2
        threshold=by['argb_cache_threshold'+suf]['events']
        assert [x for x in threshold if x.startswith('cache.')]==['cache.size:1','cache.size:2','cache.size:3','cache.size:4','cache.size:5','cache.hit_at_five:5','cache.size:1']
        assert count('base_tone_alias'+suf,'b.pair:null')==0
        assert count('resolved_tone_alias'+suf,'b.pair:null')==1
        assert [x for x in by['changing_selector'+suf]['events'] if x.startswith('r.background')]==['r.background->a','r.background->b','r.background->c']
        if v==0:
            assert count('pair'+suf,'b.pair:null')==0
            assert by['mutual_pair_bounded_cycle'+suf]['status']=='OK'
            assert count('pair_background_null'+suf,'b.curve')==1
            assert count('argb_chroma_multiplier'+suf,'r.chromaMultiplier')==0
            assert count('version_null_pair'+suf,'legacy.pair')==1
        else:
            assert count('pair'+suf,'b.pair:null')==1
            assert by['mutual_pair_bounded_cycle'+suf]['status']=='HARNESS_LIMIT'
            events=by['pair'+suf]['events'];assert events.index('b.tone')<events.index('a.background->bg')
            assert count('argb_chroma_multiplier'+suf,'hct.from')==1
            assert count('version_null_pair'+suf,'legacy.pair')==0
    selectors=[x for x in rows if x['id'].startswith('original_selector26_')]
    assert [x['result'] for x in selectors]==['fixed','dim']
    assert by['original_pair26_PHONE']['result']=='FARTHER:5.0'
    assert by['original_pair26_WATCH']['result']=='null'


def run(args):
    base=Path(args.sources);manifest=HERE/'sources.sha256';traces=HERE/'traces.json';index=HERE/'source-index.json'
    if args.capture and any(p.exists() for p in [manifest,traces,index]):raise RuntimeError('refusing overwrite of E1 evidence')
    expected={}
    if manifest.exists():expected={p:h for h,p in (line.split('  ',1) for line in manifest.read_text().splitlines())}
    used={}
    def read(p):
        data=(base/p).read_bytes();digest=hashlib.sha256(data).hexdigest()
        if expected and expected.get(p)!=digest:raise RuntimeError('source mismatch '+p)
        used[p]=digest;return data.decode()
    for key,p in SOURCES.items():
        if p.endswith('.dex'):
            digest=hashlib.sha256((base/p).read_bytes()).hexdigest()
            if expected and expected.get(p)!=digest:raise RuntimeError('DEX mismatch')
            used[p]=digest
        else:read(p)
    with tempfile.TemporaryDirectory(prefix='monet-e1-java-') as temp:
        root=Path(temp);construct(root,read)
        c=subprocess.run(['javac','-d',str(root),*map(str,root.rglob('*.java'))],capture_output=True,text=True)
        if c.returncode:raise RuntimeError(c.stderr)
        outputs=[]
        for flags in ([],[],['-Xint']):
            outputs.append(subprocess.check_output(['java',*flags,'-cp',str(root),PREFIX+'dynamiccolor.OrderHarness'],text=True,timeout=30))
        if not outputs[0]==outputs[1]==outputs[2]:raise RuntimeError('order differed between runs/modes')
    rows=[]
    for line in outputs[0].splitlines():
        name,status,result,events=line.split('\t');rows.append({'id':name,'status':status,'result':result,'events':events.split(',') if events else []})
    check(rows)
    source_index={key:{'path':p,'sha256':used[p]} for key,p in SOURCES.items()}
    signatures={'S01':['public final int getArgb(','public final double getTone(','public final DynamicColor build(','public final Builder extendSpecVersion('],
                'S02':['public DynamicScheme(List','public static DynamicScheme from('],
                'S03':['public Hct getHct(','public double getTone(','public DynamicColor primary(','public DynamicColor primaryContainer('],
                'S04':['public final Hct getHct(','public final double getTone(','public DynamicColor primary(','public DynamicColor primaryContainer('],
                'S05':['public final DynamicColor primary(','public final DynamicColor primaryContainer(']}
    for key,sigs in signatures.items():
        text=read(SOURCES[key]);source_index[key]['members']={}
        for signature in sigs:
            body=member(text,signature);start=text.index(signature);line=text[:start].count('\n')+1
            source_index[key]['members'][signature]={'line':line,'end_line':line+body.count('\n'),'sha256':hashlib.sha256(body.encode()).hexdigest()}
    for p,h in used.items():
        if hashlib.sha256((base/p).read_bytes()).hexdigest()!=h:raise RuntimeError('original changed during experiment')
    record={'scope':'original getTone/getArgb/getHct and selected callbacks, instrumented properties; HCT and catalog leaves are stubs',
            'runs':['default_1','default_2','-Xint'],'runs_identical':True,'event_budget':160,'cycle_event_budget':24,'cases':rows}
    if args.capture:
        manifest.write_text(''.join(h+'  '+p+'\n' for p,h in sorted(used.items())))
        traces.write_text(json.dumps(record,indent=2,sort_keys=True)+'\n');index.write_text(json.dumps(source_index,indent=2,sort_keys=True)+'\n')
    elif record!=json.loads(traces.read_text()) or source_index!=json.loads(index.read_text()) or used!=expected:
        raise RuntimeError('E1 evidence changed; investigate without overwriting')
    print(json.dumps({'cases':len(rows),'sources':len(used),'runs':3,'identical_runs':True,'bounded_stops':sum(x['status']=='HARNESS_LIMIT' for x in rows),'null_pointer_cases':sum(x['status']=='NULL_POINTER' for x in rows)}))

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources',required=True);p.add_argument('--capture',action='store_true');run(p.parse_args())
