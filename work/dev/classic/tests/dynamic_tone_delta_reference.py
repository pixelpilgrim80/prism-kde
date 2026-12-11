#!/usr/bin/env python3
"""Whole recovered pair getTone methods; two frozen, independent role requests."""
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
from dynamic_background_reference import JAVA as PROBE_JAVA, diagnose as probe_diagnose, FIELDS as PROBE_FIELDS
F=Path(__file__).parent/'fixtures'
CORE=['step','pair_a','pair_b','contrast_a','contrast_b','final_a','final_b','tone','target_a','target_b','ratio_a','ratio_b','nearer_a','contrast_applied','insufficient_a','insufficient_b','forced','adjusted_a','adjusted_b','separated_farther','separated_nearer','band','constraint_branch']
FIELDS=[]
for request in ('a','b'):
    FIELDS += [request+'_'+x for x in CORE]
    for role in ('a','b'):FIELDS += [request+'_probe_'+role+'_'+x for x in PROBE_FIELDS]
JAVA=r'''package com.google.ux.material.libmonet.dynamiccolor;
import java.util.*;import java.util.function.*;
import com.google.ux.material.libmonet.contrast.Contrast;
import com.google.ux.material.libmonet.utils.MathUtils;
public class PairHost {
static double d(Scanner s){return Double.longBitsToDouble(Long.parseUnsignedLong(s.next()));}
static DynamicColor leaf(double tone){DynamicColor c=new DynamicColor();c.name="leaf";c.tone=z->tone;return c;}
static double[] run(int[] f,double[] v,boolean req){
int spec=f[0];boolean dark=f[1]!=0;double level=v[5];
DynamicScheme s=new DynamicScheme();s.specVersion=ColorSpec$SpecVersion.values()[spec];s.isDark=dark;s.contrastLevel=level;
DynamicColor a=leaf(v[1]),b=leaf(v[2]);a.name=(f[5]!=0?"b":"a")+(f[6]!=0?"_fixed_dim":"");b.name=(f[5]!=0?"a":"b")+(f[7]!=0?"_fixed_dim":"");
a.isBackground=f[12]!=0;b.isBackground=f[13]!=0;
ContrastCurve ca=f[10]!=0?new ContrastCurve(v[8],v[9],v[10],v[11]):null,cb=f[11]!=0?new ContrastCurve(v[12],v[13],v[14],v[15]):null;
a.contrastCurve=ca==null?null:z->ca;b.contrastCurve=cb==null?null:z->cb;
DynamicColor ba=leaf(v[6]),bb=leaf(v[7]);a.background=f[8]!=0?z->ba:null;b.background=f[9]!=0?z->bb:null;
ToneDeltaPair p=new ToneDeltaPair();p.roleA=a;p.roleB=b;p.delta=v[0];p.polarity=TonePolarity.values()[f[2]];p.constraint=ToneDeltaPair.DeltaConstraint.values()[f[3]];p.stayTogether=f[4]!=0;
DynamicColor requested=req?a:b,opposite=req?b:a;requested.toneDeltaPair=z->p;
// Already-resolved peer boundary: it is a leaf, not a recursive pair or a base-tone substitution.
if(spec!=0){double anchor=req?v[4]:v[3];opposite.tone=z->anchor;opposite.background=null;opposite.contrastCurve=null;opposite.isBackground=false;}
requested.secondBackground=z->{throw new AssertionError("pair must not consult secondBackground");};
double original=requested.getTone(s),delta=v[0],va=v[1],vb=v[2],step=0,pa=0,pb=0,coa=0,cob=0,fa=0,fb=0;
double ta=-1,tb=-1,ra=-1,rb=-1;boolean nearer=false,applied=false,ia=false,ib=false,forced=false,aa=false,ab=false,sf=false,sn=false;int band=0,branch=-1;
boolean bg=f[req?8:9]!=0;double background=v[req?6:7];
if(spec==0){
 nearer=f[2]==4 || (f[2]==1&&!dark) || (f[2]==0&&!dark);double dir=dark?1.0:-1.0;step=delta*dir;
 if(bg&&ca!=null&&cb!=null){applied=true;forced=level<0;ta=ca.get(level);tb=cb.get(level);ra=Contrast.ratioOfTones(background,va);rb=Contrast.ratioOfTones(background,vb);ia=ra<ta;ib=rb<tb;
 if(nearer){if(ia){va=DynamicColor.foregroundTone(background,ta);aa=true;}if(ib){vb=DynamicColor.foregroundTone(background,tb);ab=true;}}
 else{if(ib){vb=DynamicColor.foregroundTone(background,tb);ab=true;}if(ia){va=DynamicColor.foregroundTone(background,ta);aa=true;}}
 if(forced){if(nearer){va=DynamicColor.foregroundTone(background,ta);vb=DynamicColor.foregroundTone(background,tb);}else{vb=DynamicColor.foregroundTone(background,tb);va=DynamicColor.foregroundTone(background,ta);}aa=ab=true;}}
 coa=va;cob=vb;double n=nearer?va:vb,far=nearer?vb:va;
 if((far-n)*dir<delta){sf=true;far=MathUtils.clampDouble(0,100,n+step);if((far-n)*dir<delta){sn=true;n=MathUtils.clampDouble(0,100,far-step);}}
 pa=nearer?n:far;pb=nearer?far:n;
 if(50<=n&&n<60){band=1;n=dir>0?60:49;far=dir>0?Math.max(far,delta*dir+60):Math.min(far,delta*dir+49);}
 else if(50<=far&&far<60){if(f[4]!=0){band=2;n=dir>0?60:49;far=dir>0?Math.max(far,delta*dir+60):Math.min(far,delta*dir+49);}else{band=3;far=dir>0?60:49;}}
 fa=nearer?n:far;fb=nearer?far:n;
}else{
 if(f[2]==0 || (f[2]==3&&dark) || (f[2]==2&&!dark))delta=-delta;
 step=delta*(req?1.0:-1.0);double other=req?v[4]:v[3],t=req?va:vb;
 if(f[3]==0){branch=0;t=MathUtils.clampDouble(0,100,other+step);}
 else if(f[3]==1){branch=step>0?1:2;t=step>0?MathUtils.clampDouble(0,100,MathUtils.clampDouble(other,other+step,t)):MathUtils.clampDouble(0,100,MathUtils.clampDouble(other+step,other,t));}
 else{branch=step>0?3:4;t=step>0?MathUtils.clampDouble(other+step,100,t):MathUtils.clampDouble(0,other+step,t);}
 pa=req?t:other;pb=req?other:t;ContrastCurve c=req?ca:cb;
 if(bg&&c!=null){applied=true;forced=level<0;double target=c.get(level),ratio=Contrast.ratioOfTones(background,t);
 if(req){ta=target;ra=ratio;ia=ratio<target;}else{tb=target;rb=ratio;ib=ratio<target;}
 if(ratio<target || forced){t=DynamicColor.foregroundTone(background,target);if(req)aa=true;else ab=true;}}
 coa=req?t:other;cob=req?other:t;
 String name=req?a.name:b.name;
 if(f[req?12:13]!=0&&!name.endsWith("_fixed_dim")){band=t>=57?5:4;t=t>=57?MathUtils.clampDouble(65,100,t):MathUtils.clampDouble(0,49,t);}
 fa=req?t:other;fb=req?other:t;
}
double result=req?fa:fb;if(Double.doubleToRawLongBits(original)!=Double.doubleToRawLongBits(result))throw new AssertionError("pair trace/original mismatch");
return new double[]{step,pa,pb,coa,cob,fa,fb,original,ta,tb,ra,rb,nearer?1:0,applied?1:0,ia?1:0,ib?1:0,forced?1:0,aa?1:0,ab?1:0,sf?1:0,sn?1:0,band,branch};
}
public static void main(String[]args){Scanner s=new Scanner(System.in);StringBuilder out=new StringBuilder();while(s.hasNext()){
int[] f=new int[14];for(int i=0;i<14;i++)f[i]=s.nextInt();double[] v=new double[16];for(int i=0;i<16;i++)v[i]=d(s);
for(boolean req:new boolean[]{true,false}){double[] t=run(f,v,req);
for(int i=0;i<23;i++)out.append(i<12?Long.toUnsignedString(Double.doubleToRawLongBits(t[i])):Integer.toString((int)t[i])).append(' ');
for(boolean role:new boolean[]{true,false}){
 boolean adjusted=t[role?17:18]!=0;
 if(adjusted){double before=f[0]==0?v[role?1:2]:t[role?1:2];out.append(PairProbe.probe(f[0],0,before,v[req?6:7],v[5],t[role?8:9]).strip()).append(' ');}
 else for(int i=0;i<38;i++)out.append('0').append(' ');
}}
out.setLength(out.length()-1);out.append('\n');}System.out.print(out);}}
'''


def probe_source():
    start=PROBE_JAVA.index('public static void main(')
    body=PROBE_JAVA[PROBE_JAVA.index('DynamicScheme ds=',start):PROBE_JAVA.index('}System.out.print(o);}}',start)]
    return PROBE_JAVA[:start].replace('class BackgroundHost','class PairProbe')+'''static String probe(int spec,int dark,double a,double b,double level,double ratioValue){
StringBuilder o=new StringBuilder();int bg=0,fixed=0;double low=ratioValue,normal=ratioValue,medium=ratioValue,high=ratioValue;
'''+body+'return o.toString();}}'


def corpus():
    rows=[]
    def add(spec,dark,pol,con,stay,delta,a,b,contrast=0.,ra=50.,rb=50.,bga=None,bgb=None,ca=None,cb=None,iba=False,ibb=False,swap=False,fixeda=False,fixedb=False):
        ca=None if ca is None else ((ca,)*4 if isinstance(ca,(int,float)) else ca)
        cb=None if cb is None else ((cb,)*4 if isinstance(cb,(int,float)) else cb)
        flags=[spec,dark,pol,con,int(stay),int(swap),int(fixeda),int(fixedb),int(bga is not None),int(bgb is not None),int(ca is not None),int(cb is not None),int(iba),int(ibb)]
        vals=[delta,a,b,ra,rb,contrast,bga if bga is not None else 0.,bgb if bgb is not None else 0.,*(ca or (1.,)*4),*(cb or (1.,)*4)]
        rows.append(' '.join(map(str,flags))+' '+' '.join(bits(v) for v in vals))
    for n,(spec,dark,pol,con,stay,delta,(a,b)) in enumerate(itertools.product(range(3),range(2),range(6),range(3),range(2),(-10.,0.,10.),[(0.,100.),(100.,0.),(55.,55.),(49.,60.),(60.,49.)])):
        add(spec,dark,pol,con,stay,delta,a,b,contrast=(-.5,0.,.5)[n%3],bga=(0.,50.,100.)[n%3] if n%4<2 else None,bgb=(100.,50.,0.)[n%3] if n%4 in (0,2) else None,ca=None if n%7==0 else (1.,4.5,22.)[n%3],cb=None if n%7==1 else (22.,4.5,1.)[n%3],iba=n%3!=0,ibb=n%3==0,swap=n%2,fixeda=n%5==0,fixedb=n%5==1)
    tones=[-0.,0.,math.nextafter(0.,1.),49.,50.,57.,60.,65.,100.]
    for t in (49.,50.,57.,60.,65.):tones.extend([math.nextafter(t,0.),math.nextafter(t,100.)])
    for n,(spec,dark,pol,con,stay,t) in enumerate(itertools.product(range(3),range(2),range(6),range(3),range(2),tones)):
        add(spec,dark,pol,con,stay,0.,80.,t,iba=True,ibb=True,swap=n%2)
    for spec,dark,pol,con,delta in itertools.product(range(3),range(2),range(6),range(3),(-1000.,-100.,-0.,0.,100.,1000.)):
        add(spec,dark,pol,con,True,delta,55.,55.,iba=True,ibb=True)
    for spec,dark,stay,delta,(t,r) in itertools.product(range(3),range(2),range(2),(0.,10.),[(37.82193045411164,5.708915295636058),(66.4671084474411,2.6398944863847698),(34.58529449760407,6.782349593978319)]):
        add(spec,dark,4,0,stay,delta,t,t,ra=t+delta,rb=t-delta,bga=t,bgb=t,ca=r,cb=r)
    # Explicitly masked numeric differences: neither final tone may conceal a pow mismatch.
    for dark,stay,(t,r) in itertools.product(range(2),range(2),[(37.82193045411164,5.708915295636058),(66.4671084474411,2.6398944863847698),(34.58529449760407,6.782349593978319)]):
        add(0,dark,4,0,stay,1000.,t,t,bga=t,bgb=t,ca=r,cb=r)
    boundaries=[math.nextafter(0.,-math.inf),-0.,0.,math.nextafter(0.,math.inf),math.nextafter(10.,0.),10.,math.nextafter(10.,math.inf),math.nextafter(100.,0.),100.,math.nextafter(100.,math.inf)]
    for n,(spec,dark,pol,con,delta) in enumerate(itertools.product(range(3),range(2),range(6),range(3),boundaries)):
        add(spec,dark,pol,con,n%2,delta,50.,55.,iba=True,ibb=True,swap=n%2)
    rng=random.Random(0x3E03D)
    for n in range(512):
        add(n%3,n%2,rng.randrange(6),rng.randrange(3),n%2,rng.uniform(-10,10),rng.uniform(0,100),rng.uniform(0,100),contrast=rng.choice([-2.,-.5,-0.,0.,.5,2.5]),ra=rng.uniform(20,80),rb=rng.uniform(20,80),bga=rng.uniform(0,100),bgb=rng.uniform(0,100),ca=tuple(rng.uniform(.5,22) for _ in range(4)),cb=tuple(rng.uniform(.5,22) for _ in range(4)),iba=n%2,ibb=n%3==0)
    return '\n'.join(rows)+'\n'


def parse(row):
    r=row.split();return list(map(int,r[:14])),list(map(value,r[14:]))


def replay(row,req,probes):
    f,v=parse(row);spec,dark,pol,con,stay=f[:5];delta,a,b,ra0,rb0,level,bga,bgb=v[:8]
    clamp=lambda lo,hi,t:lo if t<lo else hi if t>hi else t
    ta=tb=ra=rb=-1.;near=applied=ia=ib=forced=aa=ab=sf=sn=False;band=0;branch=-1
    bg=f[8 if req else 9];bgv=bga if req else bgb
    fg=lambda i:value(probes[i].split()[4])
    # The curve and pre-pow arithmetic are independently checked by each adjusted probe.
    def curve(vals):
        lo,no,me,hi=vals
        lerp=lambda a,b,x:(x*b)+((1.-x)*a)
        if level<=-1:return lo
        if level<0:return lerp(lo,no,(level-(-1.))/1.)
        if level<.5:return lerp(no,me,(level-0.)/.5)
        if level>=1:return hi
        return lerp(me,hi,(level-.5)/.5)
    from dynamic_background_reference import ratio
    if spec==0:
        near=pol==4 or (pol in (0,1) and not dark);direction=1. if dark else -1.;step=delta*direction
        if bg and f[10] and f[11]:
            applied=True;forced=level<0;ta=curve(v[8:12]);tb=curve(v[12:16]);ra=ratio(bgv,a);rb=ratio(bgv,b);ia=ra<ta;ib=rb<tb;aa=ia or forced;ab=ib or forced
            if aa:a=fg(0)
            if ab:b=fg(1)
        coa,cob=a,b;n,far=(a,b) if near else (b,a)
        if (far-n)*direction<delta:
            sf=True;far=clamp(0.,100.,n+step)
            if (far-n)*direction<delta:sn=True;n=clamp(0.,100.,far-step)
        pa,pb=(n,far) if near else (far,n)
        if 50<=n<60:band=1;n=60. if direction>0 else 49.;far=max(far,delta*direction+60.) if direction>0 else min(far,delta*direction+49.)
        elif 50<=far<60:
            if stay:band=2;n=60. if direction>0 else 49.;far=max(far,delta*direction+60.) if direction>0 else min(far,delta*direction+49.)
            else:band=3;far=60. if direction>0 else 49.
        fa,fb=(n,far) if near else (far,n)
    else:
        if pol==0 or (pol==3 and dark) or (pol==2 and not dark):delta=-delta
        step=delta*(1. if req else -1.);other=rb0 if req else ra0;t=a if req else b
        if con==0:branch=0;t=clamp(0.,100.,other+step)
        elif con==1:branch=1 if step>0 else 2;t=clamp(0.,100.,clamp(other,other+step,t)) if step>0 else clamp(0.,100.,clamp(other+step,other,t))
        else:branch=3 if step>0 else 4;t=clamp(other+step,100.,t) if step>0 else clamp(0.,other+step,t)
        pa,pb=(t,other) if req else (other,t)
        if bg and f[10 if req else 11]:
            applied=True;forced=level<0;target=curve(v[8:12] if req else v[12:16]);rr=ratio(bgv,t);insufficient=rr<target
            if req:ta=target;ra=rr;ia=insufficient;aa=insufficient or forced
            else:tb=target;rb=rr;ib=insufficient;ab=insufficient or forced
            if insufficient or forced:t=fg(0 if req else 1)
        coa,cob=(t,other) if req else (other,t)
        if f[12 if req else 13] and not f[6 if req else 7]:band=5 if t>=57 else 4;t=clamp(65.,100.,t) if t>=57 else clamp(0.,49.,t)
        fa,fb=(t,other) if req else (other,t)
    nums=[step,pa,pb,coa,cob,fa,fb,fa if req else fb,ta,tb,ra,rb]
    return [int(bits(x)) for x in nums]+list(map(int,[near,applied,ia,ib,forced,aa,ab,sf,sn,band,branch]))


def diagnose(row,actual,expected):
    a=actual.split();e=expected.split()
    if len(a)!=198 or len(e)!=198:raise RuntimeError('pair trace width')
    if a==e:return None
    f,v=parse(row);causes=[]
    for request in (0,1):
        offset=request*99
        for member in (0,1):
            start=offset+23+member*38;ap=a[start:start+38];ep=e[start:start+38]
            if ap!=ep:
                bg=v[6+request];target=value(e[offset+8+member]);before=v[1+member] if f[0]==0 else value(e[offset+1+member])
                probe_row=' '.join(map(str,[f[0],0,0,0]))+' '+' '.join(bits(x) for x in (before,bg,v[5],target,target,target,target))
                d=probe_diagnose(probe_row,' '.join(ap),' '.join(ep))
                if not d:raise RuntimeError('OPEN unclassified probe')
                causes.append({'request':request,'member':member,'diagnosis':d})
        for trace in (a,e):
            probes=[' '.join(trace[offset+23+i*38:offset+23+(i+1)*38]) for i in (0,1)]
            if replay(row,request==0,probes)!=list(map(int,trace[offset:offset+23])):raise RuntimeError('OPEN pair downstream replay')
    if not causes:raise RuntimeError('OPEN pair mismatch without pow origin')
    decision_ids=[]
    for off in (0,99):
        decision_ids+=list(range(off+12,off+23))
        for i in (0,1):decision_ids += [off+23+i*38+j for j in [5,6,7,8,32,33,34,35,36,37]]
    return {'classification':'documented_numeric_mismatch','causes':causes,'first_divergence':causes[0]['diagnosis']['first_divergent_stage'],
            'different_fields':[FIELDS[i] for i in range(198) if a[i]!=e[i]],'decision_changes':[FIELDS[i] for i in decision_ids if a[i]!=e[i]],
            'tone_a_changed':a[7]!=e[7],'tone_b_changed':a[106]!=e[106],
            'cpp_tones':[int(a[7]),int(a[106])],'java_tones':[int(e[7]),int(e[106])],'downstream_replay':'PASS'}


def run(args):
    inputs=corpus();inp,fixture,ledger=[F/('dynamic-tone-delta-'+x) for x in ('input.txt','java.txt','mismatches.json')]
    if args.generate and any(p.exists() for p in (inp,fixture,ledger)):raise RuntimeError('refusing overwrite')
    if args.sources:
        base=Path(args.sources);hashes={p:h for h,p in (s.split('  ',1) for s in (F/'dynamic-tone-delta-sources.sha256').read_text().splitlines())}
        def verify():
            for p,h in hashes.items():
                if hashlib.sha256((base/p).read_bytes()).hexdigest()!=h:raise RuntimeError('source changed '+p)
        def read(p):
            if p not in hashes:raise RuntimeError('unmanifested source '+p)
            return (base/p).read_text()
        verify()
        with tempfile.TemporaryDirectory(prefix='monet-r3d-java-') as temp:
            root=Path(temp);write_host(root,read);package=root/(PREFIX.replace('.','/')+'dynamiccolor')
            (package/'PairProbe.java').write_text(probe_source());(package/'PairHost.java').write_text(JAVA)
            c=subprocess.run(['javac','-d',str(root),*map(str,root.rglob('*.java'))],capture_output=True,text=True)
            if c.returncode:raise RuntimeError(c.stderr)
            expected=subprocess.check_output(['java','-cp',str(root),PREFIX+'dynamiccolor.PairHost'],input=inputs,text=True)
        verify()
    else:
        if args.generate:raise RuntimeError('Java required for generation')
        expected=fixture.read_text()
    actual=subprocess.check_output([args.executable,'dump'],input=inputs,text=True)
    mismatches={}
    for i,(row,a,e) in enumerate(zip(inputs.splitlines(),actual.splitlines(),expected.splitlines(),strict=True)):
        d=diagnose(row,a,e)
        if d:mismatches[str(i)]=d
    report={'records':len(inputs.splitlines()),'exact_trace_matches':len(inputs.splitlines())-len(mismatches),'numeric_mismatches':len(mismatches),
            'final_a_mismatches':sum(x['tone_a_changed'] for x in mismatches.values()),'final_b_mismatches':sum(x['tone_b_changed'] for x in mismatches.values()),
            'decision_divergences':sum(bool(x['decision_changes']) for x in mismatches.values()),'mismatches':mismatches}
    if args.generate:inp.write_text(inputs);fixture.write_text(expected);ledger.write_text(json.dumps(report,indent=2,sort_keys=True)+'\n')
    elif inp.read_text()!=inputs or fixture.read_text()!=expected or json.loads(ledger.read_text())!=report:raise RuntimeError('characterization changed; investigate')
    print(json.dumps({k:v for k,v in report.items() if k!='mismatches'}));print('Synthetic frozen-peer requests; numeric differences never labelled HOST_MATCH; no ART equivalence')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources');p.add_argument('--executable',required=True);p.add_argument('--generate',action='store_true');run(p.parse_args())
