#!/usr/bin/env python3
"""Original full Java getTone replay: two resolved backgrounds, no pair. All synthetic."""
import argparse
import hashlib
import itertools
import json
import math
from pathlib import Path
import random
import subprocess
import sys
import tempfile
sys.dont_write_bytecode=True
from dynamic_contrast_reference import write_host, PREFIX, bits, value
from dynamic_background_reference import JAVA as SINGLE_JAVA, FIELDS as SINGLE_FIELDS, corpus as single_corpus, diagnose as single_diagnose, ratio
F=Path(__file__).parent/'fixtures'
DUAL_FIELDS=['maximum','minimum','maximum_ratio','minimum_ratio','lighter','darker','tone',
             'corrected','minimum_checked','light_valid','dark_valid','first_prefers_light',
             'second_preference_checked','second_prefers_light','choice']
for side in ('light','dark'):
    DUAL_FIELDS += [side+'_'+x for x in ('y','plus5','operation','candidate_y','input','pow','lab','times116','minus16')]
FIELDS=['first_'+x for x in SINGLE_FIELDS]+['two_'+x for x in DUAL_FIELDS]
DUAL_JAVA=r'''
double maximum=Math.max(b,second),minimum=Math.min(b,second),upper=Contrast.ratioOfTones(maximum,single),lower=-1.0;
boolean corrected=upper<target,minChecked=false;
if(!corrected){minChecked=true;lower=Contrast.ratioOfTones(minimum,single);corrected=lower<target;}
double twoLight=-1.0,twoDark=-1.0,finalTone=single;
boolean lightValid=false,darkValid=false,preferFirst=false,secondChecked=false,preferSecond=false;int choice=0;
if(corrected){
 twoLight=Contrast.lighter(maximum,target);twoDark=Contrast.darker(minimum,target);
 lightValid=twoLight!=-1.0;darkValid=twoDark!=-1.0;
 preferFirst=DynamicColor.tonePrefersLightForeground(b);
 if(!preferFirst){secondChecked=true;preferSecond=DynamicColor.tonePrefersLightForeground(second);}
 if(preferFirst||preferSecond){boolean unavailable=spec==0?twoLight==-1.0:twoLight<0.0;finalTone=unavailable?100.0:twoLight;choice=unavailable?2:1;}
 else if(lightValid!=darkValid){finalTone=lightValid?twoLight:twoDark;choice=lightValid?3:4;}
 else{boolean unavailable=spec==0?twoDark==-1.0:twoDark<0.0;finalTone=unavailable?0.0:twoDark;choice=unavailable?6:5;}
}
if(Double.doubleToRawLongBits(finalTone)!=Double.doubleToRawLongBits(original))throw new AssertionError("dual diagnostic/original mismatch");
for(double v:new double[]{maximum,minimum,upper,lower,twoLight,twoDark,original})emit(o,v);
for(boolean v:new boolean[]{corrected,minChecked,lightValid,darkValid,preferFirst,secondChecked,preferSecond})o.append(v?1:0).append(' ');
o.append(choice).append(' ');
if(corrected){candidate(o,maximum,target,false);candidate(o,minimum,target,true);}
else for(int i=0;i<18;i++)emit(o,0.0);
o.setLength(o.length()-1);o.append('\n');
'''


def java_source():
    s=SINGLE_JAVA.replace('class BackgroundHost','class TwoBackgroundHost')
    s=s.replace('high=d(s);','high=d(s);double second=d(s);')
    s=s.replace('double original=role.getTone(ds),target=', '''double single=role.getTone(ds);
DynamicColor back2=new DynamicColor();back2.name="resolved_second";back2.tone=z->second;
role.secondBackground=z->back2;
double original=role.getTone(ds),target=''')
    s=s.replace('Double.doubleToRawLongBits(original))throw new AssertionError("diagnostic/original mismatch")','Double.doubleToRawLongBits(single))throw new AssertionError("diagnostic/original mismatch")')
    s=s.replace('bandRatio,original}', 'bandRatio,single}')
    old="o.append(band && (spec==0?bandRatio<target:beforeBand>=57.0)?1:0);o.append('\\n');"
    assert old in s
    return s.replace(old,"o.append(band && (spec==0?bandRatio<target:beforeBand>=57.0)?1:0).append(' ');"+DUAL_JAVA)


def corpus():
    rows=[]
    base=single_corpus().splitlines()
    for i,row in enumerate(base):
        first=value(row.split()[5])
        second=[first,0.,10.,49.,59.5,90.,100.][i%7]
        rows.append(row+' '+bits(second))
    def add(spec,dark,bg,fixed,t,a,b,c,r):
        rows.append(' '.join(map(str,(spec,dark,bg,fixed)))+' '+' '.join(bits(x) for x in (t,a,c,r,r,r,r,b)))
    tones=[-0.,0.,math.nextafter(0.,1.),1.,49.,50.,57.,59.5,60.,65.,99.,math.nextafter(100.,0.),100.]
    for x in (49.,50.,57.,59.5,60.,65.):tones += [math.nextafter(x,0.),math.nextafter(x,100.)]
    pairs=[(0.,100.),(100.,0.),(10.,20.),(90.,80.),(49.,65.),(65.,49.),(-0.,0.),(0.,-0.),(59.5,59.5),
           (math.nextafter(59.5,0.),60.),(60.,math.nextafter(59.5,0.)),(math.nextafter(59.5,100.),60.)]
    for spec,dark,t,(a,b),c,r in itertools.product(range(3),range(2),tones,pairs,(-.5,0.,.5),(1.,4.5,22.)):
        add(spec,dark,0,0,t,a,b,c,r)
    for spec,dark,bg,(a,r,darker) in itertools.product(range(3),range(2),range(2),[(37.82193045411164,5.708915295636058,False),(66.4671084474411,2.6398944863847698,True),(34.58529449760407,6.782349593978319,False)]):
        first=100. if darker else 0.
        add(spec,dark,bg,0,first,first,a,0.,r)
    # Exact comparisons and their neighbors, derived without pow.
    for spec,t,a,b in itertools.product(range(3),(0.,49.,57.,65.,100.),(0.,50.,100.),(0.,50.,100.)):
        r=min(ratio(t,a),ratio(t,b))
        for q in (math.nextafter(r,0.),r,math.nextafter(r,math.inf)):add(spec,0,1,0,t,a,b,0.,q)
    # Ordered backgrounds are not interchangeable: forced contrast against the first.
    for spec,dark,(a,b) in itertools.product(range(3),range(2),[(90.,80.),(80.,90.)]):
        add(spec,dark,0,0,20.,a,b,-.5,1.)
    rng=random.Random(0x3E03C)
    for _ in range(512):
        add(rng.randrange(3),rng.randrange(2),rng.randrange(2),rng.randrange(2),rng.uniform(0,100),rng.uniform(0,100),rng.uniform(0,100),rng.choice([-2.,-.5,-0.,0.,.5,2.5]),rng.uniform(.5,25.))
    return '\n'.join(rows)+'\n'


def raw(values):return ' '.join(map(str,values))


def primitive_replay(trace,start,out,target):
    v=lambda i:value(str(trace[i]))
    yc=v(start+3)
    if 0.<=yc<=100.:
        x=v(start+4);lab=v(start+5) if x>0.008856451679035631 else ((x*903.2962962962963)+16.)/116.
        for index,number in ((start+6,lab),(start+7,lab*116.),(start+8,(lab*116.)-16.)):
            if int(bits(number))!=trace[index]:raise RuntimeError('OPEN candidate downstream replay')
        actual=(max(v(start),yc)+5.)/(min(v(start),yc)+5.)
        result=v(start+8)+(0.4 if out==4 else -0.4)
        if (actual<target and abs(actual-target)>.04) or result<0 or result>100:result=-1.
    else:result=-1.
    if int(bits(result))!=trace[out]:raise RuntimeError('OPEN candidate result replay')


def diagnose(row,a,e):
    a=list(map(int,a.split()));e=list(map(int,e.split()))
    if len(a)!=71 or len(e)!=71:raise RuntimeError('trace width')
    if a==e:return None
    prefix=' '.join(row.split()[:-1])
    prefix_diagnosis=single_diagnose(prefix,raw(a[:38]),raw(e[:38]))
    da,de=a[38:],e[38:]
    if da[:2]!=de[:2]:raise RuntimeError('OPEN ordering divergence')
    roots=[]
    for start in (15,24):
        dif=[i for i in range(start,start+9) if da[i]!=de[i]]
        if dif:
            if dif[0]!=start+5 or value(str(da[start+4]))<=0.008856451679035631:
                raise RuntimeError('OPEN first dual candidate divergence')
            roots.append({'side':'light' if start==15 else 'dark','input_bits':da[start+4],
                          'exponent_bits':int(bits(0.3333333333333333)),
                          'cpp_pow_bits':da[start+5],'java_pow_bits':de[start+5]})
    if not roots and not prefix_diagnosis:raise RuntimeError('OPEN difference without numeric cause')
    for whole in (a,e):
        p,t=whole[:38],whole[38:];v=lambda i:value(str(t[i]));target=value(str(p[0]));prior=value(str(p[4]))
        upper=ratio(v(0),prior);checked=not(upper<target);lower=ratio(v(1),prior) if checked else -1.
        correction=upper<target or lower<target if checked else True
        if int(bits(upper))!=t[2] or int(bits(lower))!=t[3] or int(checked)!=t[8] or int(correction)!=t[7]:raise RuntimeError('OPEN dual ratio/branch replay')
        choice=0;final=prior;lv=dv=pf=sc=ps=False
        if correction:
            primitive_replay(t,15,4,target);primitive_replay(t,24,5,target)
            # Check pre-pow inputs against the actual selected max/min backgrounds.
            for start,bg,dark in ((15,v(0),False),(24,v(1),True)):
                from dynamic_background_reference import y_from_tone
                y=y_from_tone(bg);plus=y+5.;op=plus/target if dark else plus*target;yc=op-5.
                pre=[y,plus,op,yc]+([yc/100.] if 0.<=yc<=100. else [0.])
                if [int(bits(x)) for x in pre]!=t[start:start+5]:raise RuntimeError('OPEN dual pre-pow replay')
            lv=v(4)!=-1.;dv=v(5)!=-1.
            first=value(row.split()[5]);second=value(row.split()[-1]);pf=first<59.5;sc=not pf;ps=second<59.5 if sc else False
            if pf or ps:final=100. if v(4)<0. else v(4);choice=2 if v(4)<0. else 1
            elif lv!=dv:final=v(4) if lv else v(5);choice=3 if lv else 4
            else:final=0. if v(5)<0. else v(5);choice=6 if v(5)<0. else 5
        if [int(x) for x in (lv,dv,pf,sc,ps)]+[choice]!=t[9:15] or int(bits(final))!=t[6]:raise RuntimeError('OPEN dual selection replay')
    decisions=[FIELDS[i] for i in list(range(5,9))+list(range(32,38))+list(range(45,53)) if a[i]!=e[i]]
    known={int(x,16) for x in ('3fe9c82cde40cbe6','3fbae46597d0c5e6','3feb3ffd3808a75d')}
    return {'classification':'documented_numeric_mismatch','first_stage_diagnosis':prefix_diagnosis,
            'dual_pow_origins':roots,'dual_origins_historical':all(x['input_bits'] in known for x in roots),
            'different_fields':[FIELDS[i] for i in range(71) if a[i]!=e[i]],'decision_changes':decisions,
            'final_tone_changed':a[44]!=e[44],'cpp_final_bits':a[44],'java_final_bits':e[44],
            'first_divergence':prefix_diagnosis['first_divergent_stage'] if prefix_diagnosis else 'two_'+roots[0]['side']+'_pow',
            'downstream_replay':'PASS'}


def run(args):
    inputs=corpus();paths=[F/('dynamic-two-background-'+s) for s in ('input.txt','java.txt','mismatches.json')];inp,fixture,ledger=paths
    if args.generate and any(p.exists() for p in paths):raise RuntimeError('refusing fixture overwrite')
    if args.sources:
        base=Path(args.sources);hashes={p:h for h,p in (s.split('  ',1) for s in (F/'dynamic-two-background-sources.sha256').read_text().splitlines())}
        def verify():
            for p,h in hashes.items():
                if hashlib.sha256((base/p).read_bytes()).hexdigest()!=h:raise RuntimeError('external source changed '+p)
        def read(p):
            if p not in hashes:raise RuntimeError('unmanifested source '+p)
            return (base/p).read_text()
        verify()
        with tempfile.TemporaryDirectory(prefix='monet-r3c-java-') as temp:
            root=Path(temp);write_host(root,read)
            (root/(PREFIX.replace('.','/')+'dynamiccolor/TwoBackgroundHost.java')).write_text(java_source())
            result=subprocess.run(['javac','-d',str(root),*map(str,root.rglob('*.java'))],capture_output=True,text=True)
            if result.returncode:raise RuntimeError(result.stderr)
            expected=subprocess.check_output(['java','-cp',str(root),PREFIX+'dynamiccolor.TwoBackgroundHost'],input=inputs,text=True)
        verify()
    else:
        if args.generate:raise RuntimeError('generation requires Java')
        expected=fixture.read_text()
    actual=subprocess.check_output([args.executable,'dump'],input=inputs,text=True)
    mismatches={}
    for i,(row,a,e) in enumerate(zip(inputs.splitlines(),actual.splitlines(),expected.splitlines(),strict=True)):
        d=diagnose(row,a,e)
        if d:mismatches[str(i)]=d
    report={'records':len(inputs.splitlines()),'exact_trace_matches':len(inputs.splitlines())-len(mismatches),
            'documented_numeric_mismatches':len(mismatches),'final_tone_mismatches':sum(x['final_tone_changed'] for x in mismatches.values()),
            'decision_divergences':sum(bool(x['decision_changes']) for x in mismatches.values()),'mismatches':mismatches}
    if args.generate:
        inp.write_text(inputs);fixture.write_text(expected);ledger.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    elif inp.read_text()!=inputs or fixture.read_text()!=expected or json.loads(ledger.read_text())!=report:
        raise RuntimeError('characterization changed; investigate without rewriting expected values')
    print(json.dumps({k:v for k,v in report.items() if k!='mismatches'}));print('Synthetic only; exact HOST_MATCH distinguished from individually replayed numeric differences; ART OPEN')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources');p.add_argument('--executable',required=True);p.add_argument('--generate',action='store_true');run(p.parse_args())
