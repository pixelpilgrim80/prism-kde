#!/usr/bin/env python3
"""R1 composition: recovered whole getTone + selected source callback bodies.
ARGB uses shared palette parameters and the explicitly reconstructed host HCT
inverse already used by 3D. This is not a full independent seed/ART oracle.
"""
import argparse
import json
from pathlib import Path
import re
import subprocess
import tempfile
import sys
sys.dont_write_bytecode = True
from dynamic_contrast_reference import write_host, PREFIX, W1
from selection_reference import member
from engine_dex import evidence


def run(a):
    base=Path(a.sources)
    def read(p): return (base/p).read_text()
    with tempfile.TemporaryDirectory(prefix='monet-r1-java-') as tmp:
        root=Path(tmp)
        def write(name,t):
            p=root/(name.replace('.','/')+'.java');p.parent.mkdir(parents=True,exist_ok=True);p.write_text(t)
        write_host(root,read)
        numeric='v18.22-numeric-primitives/sources/'
        for name in ['MathUtils','ColorUtils']:
            write(PREFIX+'utils.'+name,read(numeric+'Monet-'+name+'.java'))
        for name in ['Cam16','ViewingConditions']:
            write(PREFIX+'hct.'+name,read(numeric+'Monet-'+name+'.java'))
        write('com.android.systemui.plugins.DarkIconDispatcher','package com.android.systemui.plugins;public class DarkIconDispatcher{public static final int DEFAULT_INVERSE_ICON_TINT=0xff000000;}')
        outline='com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0'
        write(outline,read(W1+outline.replace('.','/')+'.java'))
        h=read(numeric+'Monet-Hct.java')
        write(PREFIX+'hct.HctSolver',read('v18.26-neutral500-taskbar/src/com/google/ux/material/libmonet/hct/HctSolver.java'))
        write(PREFIX+'hct.Hct','package '+PREFIX+'''hct;
import com.google.ux.material.libmonet.utils.*;import com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0;
import androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0;
public final class Hct {public int argb;public double hue,chroma,tone;
'''+member(h,'public Hct(int i)')+member(h,'public static boolean isYellow(')+'''
public static Hct from(double h,double c,double t){return new Hct(HctSolver.solveToInt(h,c,t));}}''')
        write(PREFIX+'palettes.TonalPalette',read(numeric+'Monet-TonalPalette.java').replace('public final class KeyColor','public static final class KeyColor'))
        pkg='package '+PREFIX+'dynamiccolor;'
        imports='import java.util.*;import com.google.ux.material.libmonet.hct.Hct;import com.google.ux.material.libmonet.palettes.TonalPalette;'
        write(PREFIX+'dynamiccolor.Variant',pkg+'public enum Variant{MONOCHROME,NEUTRAL,TONAL_SPOT,VIBRANT,EXPRESSIVE,FIDELITY,CONTENT,RAINBOW,FRUIT_SALAD,CMF}')
        write(PREFIX+'dynamiccolor.DynamicScheme',pkg+imports+'''public class DynamicScheme {
public enum Platform{PHONE,WATCH} public Platform platform=Platform.PHONE;
public double contrastLevel;public boolean isDark;public ColorSpec$SpecVersion specVersion;
public Variant variant;public TonalPalette primaryPalette,neutralPalette;public double keyTone;}''')
        # Extract actual selected lambda case bodies, without translating formulas.
        lambdas='v18.43-spec2025-final-role-closure/lambdas/'
        fallback=W1+PREFIX.replace('.','/')+'dynamiccolor/'
        def body(v,n,c):
            path=f'ColorSpec{v}$$ExternalSyntheticLambda{n}.java'
            text=read((lambdas if (base/(lambdas+path)).exists() else fallback)+path)
            start=text.index(f'            case {c}:')+len(f'            case {c}:')
            end=re.search(r'            (?:case |default:)',text[start:])
            return text[start:start+end.start()]
        fragments={
            'surface21':body(2021,13,20),'bright':body(2021,6,15),'dim':body(2021,3,26),
            'on_surface':body(2021,1,0),'fixed':body(2021,9,0),'fixed_dim':body(2021,3,2),
            'on_fixed':body(2021,13,0),'surface25':body(2025,14,19)}
        # Original helpers referenced by selected callbacks.
        spec=root/(PREFIX+'dynamiccolor.ColorSpec2021').replace('.','/')
        spec=spec.with_suffix('.java');text=spec.read_text();pos=text.rfind('}')
        text=text[:pos]+'public static boolean isMonochrome(DynamicScheme s){return s.variant==Variant.MONOCHROME;}'+text[pos:];spec.write_text(text)
        dex_evidence=evidence((base/'v18.41a-spec2026-lambda-direct/classes3.dex').read_bytes())
        # Definite-assignment defect in JADX, justified by the DEX branch above.
        # Temporary harness only; recovered files are never changed.
        assert fragments['dim'].count('d2 = 75.0d;')==1
        fragments['dim']=fragments['dim'].replace('d2 = 75.0d;','dLerp3 = 75.0d;')
        methods=''
        for n,b in fragments.items():
            methods+='static double '+n+'(DynamicScheme s){Object obj=s;DynamicScheme dynamicScheme=s;double dLerp,dLerp3;'+('double d2=6;' if n=='dim' else '')+'DynamicScheme.Platform platform2=DynamicScheme.Platform.PHONE;Variant variant4=Variant.VIBRANT;'+b+'}\n'
        def curve(n,c):return body(2021,n,c)
        methods+='static ContrastCurve fg(DynamicScheme s){'+curve(3,0)+'}\n'
        methods+='static ContrastCurve bg(DynamicScheme s){'+curve(0,9)+'}\n'
        java=pkg+imports+'''import com.google.ux.material.libmonet.utils.MathUtils;
public class IntegrationHost {
'''+methods+'''
static DynamicColor role(String name,DynamicScheme s){
DynamicColor r=new DynamicColor();r.name=name;
r.isBackground=name.equals("surface")||name.equals("surface_dim")||name.equals("surface_bright")||name.equals("primary_fixed")||name.equals("primary_fixed_dim");
r.tone=z->{DynamicScheme q=(DynamicScheme)z;switch(name){
case "primary_palette_key_color":return q.keyTone;
case "surface":return q.specVersion==ColorSpec$SpecVersion.SPEC_2021?surface21(q):surface25(q);
case "surface_dim":return dim(q);case "surface_bright":return bright(q);
case "on_surface":return on_surface(q);case "primary_fixed":return fixed(q);
case "primary_fixed_dim":return fixed_dim(q);case "on_primary_fixed":return on_fixed(q);
default:throw new AssertionError(name);}};
if(name.equals("on_surface")||name.equals("primary_fixed")||name.equals("primary_fixed_dim")){
r.background=z->role(((DynamicScheme)z).isDark?"surface_bright":"surface_dim",(DynamicScheme)z);
r.contrastCurve=z->name.equals("on_surface")?fg((DynamicScheme)z):bg((DynamicScheme)z);}
if(name.equals("primary_fixed")||name.equals("primary_fixed_dim"))r.toneDeltaPair=z->{
ToneDeltaPair p=new ToneDeltaPair();p.roleA=role("primary_fixed",s);p.roleB=role("primary_fixed_dim",s);
p.delta=10;p.polarity=TonePolarity.LIGHTER;p.stayTogether=true;p.constraint=ToneDeltaPair.DeltaConstraint.EXACT;return p;};
if(name.equals("on_primary_fixed")){
r.background=z->role("primary_fixed_dim",s);r.secondBackground=z->role("primary_fixed",s);r.contrastCurve=z->fg(s);}
return r;}
static double d(Scanner in){return Double.longBitsToDouble(Long.parseUnsignedLong(in.next()));}
public static void main(String[]args){Scanner in=new Scanner(System.in);while(in.hasNext()){
long seed=in.nextLong();int variant=in.nextInt(),requested=in.nextInt();boolean dark=in.nextInt()!=0;double contrast=d(in);String name=in.next();int effective=in.nextInt();double expectedTone=d(in),h=d(in),c=d(in),key=d(in);long expectedArgb=in.nextLong();
DynamicScheme s=new DynamicScheme();s.variant=Variant.values()[variant];s.specVersion=ColorSpec$SpecVersion.values()[effective];s.isDark=dark;s.contrastLevel=contrast;s.keyTone=key;
s.neutralPalette=TonalPalette.fromHueAndChroma(h,c);
double tone=role(name,s).getTone(s);long argb=Integer.toUnsignedLong(s.neutralPalette.getHct(tone).argb);
System.out.println(Long.toUnsignedString(Double.doubleToRawLongBits(tone))+" "+argb);
}}}'''
        write(PREFIX+'dynamiccolor.IntegrationHost',java)
        write(PREFIX+'dynamiccolor.ResolverHost',pkg+imports+'''public class ResolverHost {
static StringBuilder log;
static DynamicColor leaf(String name,double t){DynamicColor r=new DynamicColor();r.name=name;r.tone=z->{log.append(name+",");return t;};return r;}
public static void main(String[]args){Scanner in=new Scanner(System.in);while(in.hasNext()){
int version=in.nextInt(),dark=in.nextInt();double level=in.nextDouble();int kind=in.nextInt();log=new StringBuilder();
DynamicScheme s=new DynamicScheme();s.specVersion=ColorSpec$SpecVersion.values()[version];s.isDark=dark!=0;s.contrastLevel=level;
DynamicColor r=leaf("r",20),b=leaf("b",kind==4?70:90),c=leaf("c",80);
r.toneDeltaPair=z->{log.append("pair,");return null;};
if(kind>0&&kind<4){r.background=z->{log.append("bg,");return b;};r.contrastCurve=z->{log.append("curve,");return kind==3?null:new ContrastCurve(1,1,1,1);};
if(kind==2)r.secondBackground=z->{log.append("second,");return c;};}
if(kind==4){DynamicColor a=leaf("a",30);r.name="a";
b.background=z->{log.append("peerBG,");return c;};b.contrastCurve=z->{log.append("peerCurve,");return new ContrastCurve(7,7,7,7);};
r.toneDeltaPair=z->{log.append("pair,");ToneDeltaPair p=new ToneDeltaPair();p.roleA=a;p.roleB=b;p.delta=10;p.polarity=TonePolarity.LIGHTER;p.stayTogether=true;p.constraint=ToneDeltaPair.DeltaConstraint.EXACT;return p;};
r.secondBackground=z->{throw new AssertionError("unexpected second");};}
double tone=r.getTone(s);System.out.println(Long.toUnsignedString(Double.doubleToRawLongBits(tone))+" "+log);
}}}''')
        result=subprocess.run(['javac','-d',tmp,*map(str,root.rglob('*.java'))],capture_output=True,text=True)
        if result.returncode: raise RuntimeError(result.stderr)
        probes=''.join(f'{v} {d} {c} {k}\n' for v in range(3) for d in range(2) for c in [-1.,-.5,0.,.5,1.] for k in range(5))
        native=subprocess.run([a.executable,'probe'],input=probes,capture_output=True,text=True,check=True).stdout.splitlines()
        host=subprocess.run(['java','-cp',tmp,PREFIX+'dynamiccolor.ResolverHost'],input=probes,capture_output=True,text=True,check=True).stdout.splitlines()
        if native!=host:
            raise RuntimeError('resolver tone/decision/callback mismatch: '+str([(i,x,y) for i,(x,y) in enumerate(zip(native,host)) if x!=y][:8]))
        rows=[]
        for seed in [0xff4285f4,0xff000000,0xffffffff,0xffffcc00,0xff123456]:
            for v in [0,1,2,3,4,5,7,8]:
                for spec in range(3):
                    for dark in range(2):
                        for contrast in [-1.,-.5,0.,.5,1.]:rows.append(f'{seed} {v} {spec} {dark} {contrast}')
        data=subprocess.run([a.executable,'dump'],input='\n'.join(rows)+'\n',capture_output=True,text=True,check=True).stdout
        actual=subprocess.run(['java','-cp',tmp,PREFIX+'dynamiccolor.IntegrationHost'],input=data,capture_output=True,text=True,check=True).stdout.splitlines()
        records=data.splitlines();assert len(records)==len(actual)
        differences=[]
        for i,(record,out) in enumerate(zip(records,actual)):
            fields=record.split();tone,argb=out.split()
            if [tone,argb]!=[fields[7],fields[11]]:differences.append({'index':i,'input':record,'java':out})
        summary={'resolver_tone_and_callback_HOST_MATCH':len(native),'decision_divergences':0,'known_numeric_differences_in_new_corpus':0,'surface_dim_DEX_evidence':dex_evidence,'cases':len(records),'HOST_MATCH':len(records)-len(differences),'new_numeric_differences':differences,
                 'scope':'whole recovered getTone; selected source callback bodies; shared palette parameters; reconstructed Java host HCT inverse; not ART',
                 'unsupported':['CMF effective 2026','2025 foreground/chromaMultiplier roles','Content','independent full Java seed-to-ARGB']}
        print(json.dumps(summary))
        if differences:raise SystemExit(1)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources',required=True);p.add_argument('--executable',required=True);run(p.parse_args())
