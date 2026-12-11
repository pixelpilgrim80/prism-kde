#!/usr/bin/env python3
"""Exact-bit characterization of whole recovered getTone methods; no pair/second bg.
All cases are synthetic. Numeric differences must pass an explicit pow-chain audit.
"""
import argparse
import hashlib
import itertools
import json
import math
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
sys.dont_write_bytecode = True
from dynamic_contrast_reference import write_host, PREFIX, bits, value
F = Path(__file__).parent / 'fixtures'
FIELDS = ['target','initial_ratio','contrast_tone','band_ratio','tone',
          'insufficient','decreasing','adjusted','band_applied']
for side in ('light','dark'):
    FIELDS += [side+'_'+x for x in ('y','plus5','operation','candidate_y','input','pow','lab','times116','minus16')]
FIELDS += ['lighter','darker','light_ratio','dark_ratio','foreground',
           'light_invalid','dark_invalid','prefer_light','negligible','choose_light','band_upper']
DECISIONS = list(range(5,9)) + list(range(32,38))
JAVA = r'''package com.google.ux.material.libmonet.dynamiccolor;
import java.util.*;
import com.google.ux.material.libmonet.contrast.Contrast;
import com.google.ux.material.libmonet.utils.ColorUtils;
public class BackgroundHost {
static double d(Scanner s){return Double.longBitsToDouble(Long.parseUnsignedLong(s.next()));}
static void emit(StringBuilder o,double d){o.append(Long.toUnsignedString(Double.doubleToRawLongBits(d))).append(' ');}
static void candidate(StringBuilder o,double t,double r,boolean dark){
double y=ColorUtils.yFromLstar(t),plus=y+5.0,op=dark?plus/r:plus*r,c=op-5.0;
for(double v:new double[]{y,plus,op,c})emit(o,v);
if(c>=0.0 && c<=100.0){double x=c/100.0,p=x>0.008856451679035631?Math.pow(x,0.3333333333333333):0.0;
double lab=ColorUtils.labF(x),times=lab*116.0,minus=times-16.0;
for(double v:new double[]{x,p,lab,times,minus})emit(o,v);
}else{for(int i=0;i<5;i++)emit(o,0.0);}}
public static void main(String[] args){Scanner s=new Scanner(System.in);StringBuilder o=new StringBuilder();
while(s.hasNext()){
int spec=s.nextInt(),dark=s.nextInt(),bg=s.nextInt(),fixed=s.nextInt();
double a=d(s),b=d(s),level=d(s),low=d(s),normal=d(s),medium=d(s),high=d(s);
DynamicScheme ds=new DynamicScheme();ds.specVersion=ColorSpec$SpecVersion.values()[spec];ds.contrastLevel=level;ds.isDark=dark!=0;
DynamicColor back=new DynamicColor();back.name="resolved_background";back.tone=z->b;
DynamicColor role=new DynamicColor();role.name=fixed!=0?"synthetic_fixed_dim":"synthetic";
role.tone=z->a;role.background=z->back;role.isBackground=bg!=0;
ContrastCurve curve=new ContrastCurve(low,normal,medium,high);role.contrastCurve=z->curve;
// Both pair and secondBackground remain genuinely null. Use original full methods.
double original=role.getTone(ds),target=curve.get(level),initial=Contrast.ratioOfTones(b,a);
boolean insufficient=initial<target,decreasing=level<0.0,adjusted=insufficient||decreasing,band=false;
double tone=a,bandRatio=-1.0;
if(spec==0){if(insufficient)tone=DynamicColor.foregroundTone(b,target);if(decreasing)tone=DynamicColor.foregroundTone(b,target);}
else if(adjusted)tone=DynamicColor.foregroundTone(b,target);
double beforeBand=tone;
if(spec==0){if(bg!=0 && 50.0<=tone && tone<60.0){band=true;bandRatio=Contrast.ratioOfTones(49.0,b);tone=bandRatio>=target?49.0:60.0;}}
else if(bg!=0 && fixed==0){band=true;double lo=tone>=57.0?65.0:0.0,hi=tone>=57.0?100.0:49.0;tone=tone<lo?lo:tone>hi?hi:tone;}
if(Double.doubleToRawLongBits(tone)!=Double.doubleToRawLongBits(original))throw new AssertionError("diagnostic/original mismatch");
for(double v:new double[]{target,initial,beforeBand,bandRatio,original})emit(o,v);
for(boolean v:new boolean[]{insufficient,decreasing,adjusted,band})o.append(v?1:0).append(' ');
candidate(o,b,target,false);candidate(o,b,target,true);
double light=Contrast.lighter(b,target),dd=Contrast.darker(b,target),lt=light<0?100:light,dt=Math.max(0.0,dd);
double lr=Contrast.ratioOfTones(lt,b),dr=Contrast.ratioOfTones(dt,b);
for(double v:new double[]{light,dd,lr,dr,DynamicColor.foregroundTone(b,target)})emit(o,v);
boolean prefer=DynamicColor.tonePrefersLightForeground(b),negligible=Math.abs(lr-dr)<0.1 && lr<target && dr<target;
boolean choose=prefer?(lr>=target || lr>=dr || negligible):!(dr>=target || dr>=lr);
for(boolean v:new boolean[]{light<0,dd<0,prefer,negligible,choose})o.append(v?1:0).append(' ');
o.append(band && (spec==0?bandRatio<target:beforeBand>=57.0)?1:0);o.append('\n');
}System.out.print(o);}}
'''


def corpus():
    rows=[]
    def add(spec,dark,bg,fixed,a,b,c,curve):
        rows.append(' '.join(map(str,(spec,dark,bg,fixed)))+' '+' '.join(bits(x) for x in (a,b,c,*curve)))
    tones=[-0.,0.,49.,50.,57.,60.,65.,100.]
    for t in (49.,50.,57.,60.,65.):
        tones += [math.nextafter(t,-math.inf), math.nextafter(t,math.inf)]
    for spec,dark,bg,a,b,c,r in itertools.product(range(3),range(2),range(2),tones,(0.,50.,100.),(-.5,0.,.5),(1.,4.5,22.)):
        add(spec,dark,bg,0,a,b,c,(r,r,r,r))
    for spec,dark,bg,a in itertools.product(range(3),range(2),range(2),tones):
        add(spec,dark,bg,1,a,0.,0.,(1.,1.,1.,1.))
    for spec,dark,bg in itertools.product(range(3),range(2),range(2)):
        for b,r in ((37.82193045411164,5.708915295636058),(66.4671084474411,2.6398944863847698),(34.58529449760407,6.782349593978319)):
            add(spec,dark,bg,0,b,b,0.,(r,r,r,r))
    rng=random.Random(0x3E03B)
    for _ in range(1024):
        a,b=rng.uniform(0,100),rng.uniform(0,100)
        c=rng.choice([-2.,-1.,math.nextafter(0.,-math.inf),-0.,0.,math.nextafter(0.,math.inf),.5,1.,2.5])
        curve=tuple(rng.uniform(.5,25.) for _ in range(4))
        add(rng.randrange(3),rng.randrange(2),rng.randrange(2),rng.randrange(2),a,b,c,curve)
    # Equal tones and interpolation nodes / their adjacent binary64 values.
    for spec,t,c in itertools.product(range(3),tones,[-1.,math.nextafter(-1.,0.),math.nextafter(0.,-math.inf),0.,math.nextafter(.5,0.),.5,math.nextafter(.5,1.),math.nextafter(1.,0.),1.]):
        add(spec,0,1,0,t,t,c,(1.,3.,7.,4.5))
    # ratioOfTones uses only ordered arithmetic, no pow. Pin comparison boundaries.
    for spec,a,b in itertools.product(range(3),(49.,50.,57.,60.,65.),(0.,49.,50.,60.,100.)):
        threshold=ratio(a,b)
        for r in (math.nextafter(threshold,0.),threshold,math.nextafter(threshold,math.inf)):
            add(spec,0,1,0,a,b,0.,(r,r,r,r))
    return '\n'.join(rows)+'\n'


def y_from_tone(t):
    f=(t+16.)/116.; c=(f*f)*f
    if c<=0.008856451679035631:c=((f*116.)-16.)/903.2962962962963
    return c*100.


def ratio(a,b):
    a,b=y_from_tone(a),y_from_tone(b)
    return (max(a,b)+5.)/(min(a,b)+5.)


def diagnose(row,actual,expected):
    """Independently replay downstream arithmetic with each observed pow result.
    Never changes the oracle, fixture or production result.
    """
    a=list(map(int,actual.split()));e=list(map(int,expected.split()))
    if len(a)!=38 or len(e)!=38:raise RuntimeError('trace width')
    differing=[i for i in range(38) if a[i]!=e[i]]
    if not differing:return None
    decisions=[FIELDS[i] for i in DECISIONS if a[i]!=e[i]]
    if decisions:raise RuntimeError('OPEN decision divergence: '+repr(decisions)+' '+row)
    # These stages cannot be affected by either pow call.
    independent=[0,1,3,*range(9,14),*range(18,23)]
    if any(a[i]!=e[i] for i in independent):raise RuntimeError('OPEN divergence before pow: '+row)
    roots=[]
    for start in (9,18):
        indices=[i for i in differing if start<=i<start+9]
        if indices:
            if indices[0]!=start+5 or value(str(a[start+4]))<=0.008856451679035631:
                raise RuntimeError('OPEN primitive origin: '+row)
            roots.append({'side':'light' if start==9 else 'dark','input_bits':a[start+4],
                          'exponent_bits':int(bits(0.3333333333333333)),
                          'cpp_pow_bits':a[start+5],'java_pow_bits':e[start+5]})
    if not roots:raise RuntimeError('OPEN mismatch without pow origin: '+row)
    spec,dark,bg,fixed,*raw=row.split();t,b,c,*curve=map(value,raw)
    for trace in (a,e):
        v=lambda i:value(str(trace[i]))
        target=v(0)
        for start,out,sign in ((9,27,1.),(18,28,-1.)):
            yc=v(start+3)
            if 0.<=yc<=100.:
                x=v(start+4)
                lab=v(start+5) if x>0.008856451679035631 else ((x*903.2962962962963)+16.)/116.
                for index,number in ((start+6,lab),(start+7,lab*116.),(start+8,(lab*116.)-16.)):
                    if int(bits(number))!=trace[index]:raise RuntimeError('OPEN lab replay')
                actual_ratio=(max(v(start),yc)+5.)/(min(v(start),yc)+5.)
                result=v(start+8)+sign*.4
                if (actual_ratio<target and abs(actual_ratio-target)>.04) or result<0 or result>100:result=-1.
            else:result=-1.
            if int(bits(result))!=trace[out]:raise RuntimeError('OPEN primitive replay')
        lt=100. if v(27)<0 else v(27);dt=max(0.,v(28));lr=ratio(lt,b);dr=ratio(dt,b)
        if bits(lr)!=str(trace[29]) or bits(dr)!=str(trace[30]):raise RuntimeError('OPEN ratio replay')
        prefer=b<59.5; negligible=abs(lr-dr)<.1 and lr<target and dr<target
        choose=(lr>=target or lr>=dr or negligible) if prefer else not(dr>=target or dr>=lr)
        fg=lt if choose else dt
        if bits(fg)!=str(trace[31]):raise RuntimeError('OPEN foreground replay')
        tone=fg if trace[7] else t
        if bits(tone)!=str(trace[2]):raise RuntimeError('OPEN adjustment replay')
        if trace[8]:
            if spec=='0':tone=49. if v(3)>=target else 60.
            else:
                lo,hi=(65.,100.) if tone>=57. else (0.,49.)
                tone=lo if tone<lo else hi if tone>hi else tone
        if bits(tone)!=str(trace[4]):raise RuntimeError('OPEN band replay')
    known={int('3fe9c82cde40cbe6',16),int('3fbae46597d0c5e6',16),int('3feb3ffd3808a75d',16)}
    return {'classification':'documented_numeric_mismatch','different_fields':[FIELDS[i] for i in differing],
            'pow_origins':roots,'all_origins_in_historical_three':all(x['input_bits'] in known for x in roots),
            'decision_changes':decisions,'final_tone_changed':a[4]!=e[4],
            'cpp_final_bits':a[4],'java_final_bits':e[4],
            'first_divergent_stage':roots[0]['side']+'_pow','downstream_replay':'PASS'}


def run(args):
    inputs=corpus();inp=F/'dynamic-background-input.txt';fixture=F/'dynamic-background-java.txt';ledger=F/'dynamic-background-mismatches.json'
    if args.sources:
        base=Path(args.sources)
        manifest=F/'dynamic-background-sources.sha256'
        hashes={p:h for h,p in (line.split('  ',1) for line in manifest.read_text().splitlines())}
        def verify():
            for p,h in hashes.items():
                if hashlib.sha256((base/p).read_bytes()).hexdigest()!=h:raise RuntimeError('source changed: '+p)
        def read(p):
            if p not in hashes:raise RuntimeError('unmanifested source '+p)
            return (base/p).read_text()
        verify()
        with tempfile.TemporaryDirectory(prefix='monet-r3b-java-') as tmp:
            root=Path(tmp);write_host(root,read)
            p=root/(PREFIX.replace('.','/')+'dynamiccolor/BackgroundHost.java');p.write_text(JAVA)
            subprocess.run(['javac','-d',str(root),*map(str,root.rglob('*.java'))],check=True,capture_output=True)
            expected=subprocess.check_output(['java','-cp',str(root),PREFIX+'dynamiccolor.BackgroundHost'],input=inputs,text=True)
        verify()
    else:expected=fixture.read_text()
    if args.generate:
        if not args.sources:raise RuntimeError('generation requires original Java')
        for p in (inp,fixture,ledger):
            if p.exists():raise RuntimeError('refusing overwrite '+str(p))
        inp.write_text(inputs);fixture.write_text(expected)
    elif inp.read_text()!=inputs or fixture.read_text()!=expected:raise RuntimeError('fixture characterization changed')
    actual=subprocess.check_output([args.executable,'dump'],input=inputs,text=True)
    records={}
    for i,(row,a,e) in enumerate(zip(inputs.splitlines(),actual.splitlines(),expected.splitlines(),strict=True)):
        diagnosis=diagnose(row,a,e)
        if diagnosis:records[str(i)]=diagnosis
    report={'records':len(inputs.splitlines()),'exact_trace_matches':len(inputs.splitlines())-len(records),
            'documented_numeric_mismatches':len(records),'final_tone_mismatches':sum(v['final_tone_changed'] for v in records.values()),
            'decision_divergences':0,'mismatches':records}
    if args.generate:ledger.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    elif json.loads(ledger.read_text())!=report:raise RuntimeError('mismatch audit changed; investigate new host/results')
    print(json.dumps({k:v for k,v in report.items() if k!='mismatches'}))
    print('Exact-bit HOST_MATCH and explicitly diagnosed numeric differences; no epsilon; all cases synthetic; ART OPEN')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources');p.add_argument('--executable',required=True);p.add_argument('--generate',action='store_true');run(p.parse_args())
