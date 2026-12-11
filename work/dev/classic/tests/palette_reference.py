#!/usr/bin/env python3
"""Recovered palette recipes + explicit local host reconstruction of HCT inverse.
This runner is NOT the original Ruby runtime and does not execute raw Hct.from.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys
import tempfile
sys.dont_write_bytecode = True
from selection_reference import member


def run(a):
    base=Path(a.sources)
    hashes={}
    def read(p):
        data=(base/p).read_bytes();hashes[p]=hashlib.sha256(data).hexdigest();return data.decode()
    with tempfile.TemporaryDirectory(prefix='monet-3d-java-') as temp:
        root=Path(temp)
        def write(name,text):
            p=root/(name.replace('.','/')+'.java');p.parent.mkdir(parents=True,exist_ok=True);p.write_text(text)
        numeric='v18.22-numeric-primitives/sources/'
        closure='v18.23-cam-neutral500-closure/sources/'
        prefix='com.google.ux.material.libmonet.'
        write('com.android.systemui.plugins.DarkIconDispatcher','package com.android.systemui.plugins; public class DarkIconDispatcher {public static final int DEFAULT_INVERSE_ICON_TINT=0xff000000;}')
        w1='w1f-corner-closure/SystemUITitan/sources/'
        for name in ['com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0','androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0']:
            write(name,read(w1+name.replace('.','/')+'.java'))
        for name in ['MathUtils','ColorUtils']:
            write(prefix+'utils.'+name,read(numeric+'Monet-'+name+'.java'))
        for name in ['Cam16','ViewingConditions']:
            write(prefix+'hct.'+name,read(numeric+'Monet-'+name+'.java'))
        hct=read(numeric+'Monet-Hct.java')
        # Full raw Hct.from has unrecoverable Java control-flow/definite-assignment
        # defects. Use the separately identified local host reconstruction.
        solver=read('v18.26-neutral500-taskbar/src/com/google/ux/material/libmonet/hct/HctSolver.java')
        read(numeric+'Monet-HctSolver.java')
        read(closure+'Framework-HctSolver.java')
        write(prefix+'hct.HctSolver',solver)
        write(prefix+'hct.Hct', '''package com.google.ux.material.libmonet.hct;
import com.google.ux.material.libmonet.utils.*;import com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0;
import androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0;
public final class Hct {public final int argb;public final double hue,chroma,tone;
''' +member(hct,'public Hct(int i)')+member(hct,'public static boolean isYellow(')+member(hct,'public static boolean isBlue(')+'''
public static Hct from(double h,double c,double t){return new Hct(HctSolver.solveToInt(h,c,t));}}
''')
        palette=read(numeric+'Monet-TonalPalette.java').replace('public final class KeyColor','public static final class KeyColor')
        write(prefix+'palettes.TonalPalette',palette)
        write(prefix+'dynamiccolor.Variant','package com.google.ux.material.libmonet.dynamiccolor; public enum Variant {MONOCHROME,NEUTRAL,TONAL_SPOT,VIBRANT,EXPRESSIVE,FIDELITY,CONTENT,RAINBOW,FRUIT_SALAD,CMF}')
        read('v18.18-monet-framework-closure/sources/Variant.java')
        write(prefix+'dynamiccolor.ColorSpec$SpecVersion','package com.google.ux.material.libmonet.dynamiccolor; public enum ColorSpec$SpecVersion {SPEC_2021,SPEC_2025,SPEC_2026}')
        dynamic=read('v18.18-monet-framework-closure/sources/DynamicScheme.java')
        constructor=member(dynamic,'public DynamicScheme(List list, Variant variant,')
        write(prefix+'dynamiccolor.DynamicScheme','''package com.google.ux.material.libmonet.dynamiccolor;
import java.util.*;import com.google.ux.material.libmonet.hct.Hct;import com.google.ux.material.libmonet.palettes.TonalPalette;import com.google.ux.material.libmonet.utils.MathUtils;
public class DynamicScheme {public enum Platform{PHONE,WATCH}
public double contrastLevel;public boolean isDark;public Platform f121platform;public Variant variant;public Hct sourceColorHct;public List sourceColorHctList;public ColorSpec$SpecVersion specVersion;
public TonalPalette primaryPalette,secondaryPalette,tertiaryPalette,neutralPalette,neutralVariantPalette,errorPalette;
''' +constructor+member(dynamic,'public static double getPiecewiseValue(')+member(dynamic,'public static double getRotatedHue(')+'}')
        write('okio.Buffer$$ExternalSyntheticBUOutline0','package okio; public class Buffer$$ExternalSyntheticBUOutline0 {public static void m(String s){throw new IllegalArgumentException(s);}}')
        # Constructor has an imported outline; qualify only its temporary occurrence.
        path=root/'com/google/ux/material/libmonet/dynamiccolor/DynamicScheme.java'
        path.write_text(path.read_text().replace('Buffer$$ExternalSyntheticBUOutline0.m','okio.Buffer$$ExternalSyntheticBUOutline0.m'))
        for name in ['TemperatureCache','TemperatureCache$$ExternalSyntheticLambda0','TemperatureCache$$ExternalSyntheticLambda1']:
            write(prefix+'temperature.'+name,read(w1+(prefix+'temperature.'+name).replace('.','/')+'.java'))
        write(prefix+'dislike.DislikeAnalyzer',read(w1+(prefix+'dislike.DislikeAnalyzer').replace('.','/')+'.java'))
        c21=read(closure+'Monet-ColorSpec2021.java')
        c25=read(closure+'Monet-ColorSpec2025.java')
        read(closure+'Monet-ColorSpec2026.java')
        signatures=['public Optional getErrorPalette(','public TonalPalette getNeutralPalette(','public TonalPalette getNeutralVariantPalette(','public TonalPalette getPrimaryPalette(','public TonalPalette getSecondaryPalette(','public TonalPalette getTertiaryPalette(']
        methods=[member(c21,s) for s in signatures]
        # Content's decompiled branch includes uninitialized loop indices. It is
        # explicitly unsupported in BOTH native and Java harness, never repaired.
        tertiary=methods[-1]
        tertiary=tertiary[:tertiary.index('            case 6:')]+'''            case 6:throw new UnsupportedOperationException("Content");
            case 8:return TonalPalette.fromHueAndChroma(hct.hue,36.0d);
            default:throw new UnsupportedOperationException("CMF");
        }
    }'''
        methods[-1]=tertiary
        common='''import java.util.*;import com.google.ux.material.libmonet.hct.Hct;import com.google.ux.material.libmonet.palettes.TonalPalette;
import com.google.ux.material.libmonet.utils.MathUtils;import com.google.ux.material.libmonet.temperature.TemperatureCache;import com.google.ux.material.libmonet.dislike.DislikeAnalyzer;
'''
        write(prefix+'dynamiccolor.ColorSpec2021','package com.google.ux.material.libmonet.dynamiccolor;'+common+'public class ColorSpec2021 {'+'\n'.join(methods)+'}')
        write(prefix+'dynamiccolor.Lifecycling$$ExternalSyntheticBUOutline0','package com.google.ux.material.libmonet.dynamiccolor; public class Lifecycling$$ExternalSyntheticBUOutline0 {public static void m(Object o,String s){throw new UnsupportedOperationException(s);}}')
        signatures25=[s.replace('public ','public final ',1) for s in signatures]
        helpers=[member(c25,s) for s in ['public static double getExpressiveNeutralHue(','public static double getVibrantNeutralHue(']]
        write(prefix+'dynamiccolor.ColorSpec2025','package com.google.ux.material.libmonet.dynamiccolor;'+common+'public class ColorSpec2025 extends ColorSpec2021 {'+'\n'.join(helpers+[member(c25,s) for s in signatures25])+'}')
        # Recovered ColorSpec2026 has no palette recipe overrides.
        write(prefix+'dynamiccolor.ColorSpec2026','package com.google.ux.material.libmonet.dynamiccolor;public class ColorSpec2026 extends ColorSpec2025 {}')
        write(prefix+'dynamiccolor.ColorSpecs',read(closure+'Monet-ColorSpecs.java'))
        read('v18.15-palette-runtime/sources/ColorScheme.java')
        read('v18.23-cam-neutral500-closure/sources/ColorScheme-Lambda4.java')
        read('v18.15-palette-runtime/sources/TonalPalette.java')
        read(closure+'SystemUI-TonalPalette-Lambda0.java')
        write('Reference','''import java.util.*;import java.nio.file.*;
import com.google.ux.material.libmonet.hct.*;import com.google.ux.material.libmonet.palettes.*;import com.google.ux.material.libmonet.dynamiccolor.*;
public class Reference {
static int[] tones={0,1,10,20,30,40,50,60,70,80,90,95,98,99,100};
static void palette(TonalPalette p){System.out.print(" "+Long.toUnsignedString(Double.doubleToRawLongBits(p.hue))+" "+Long.toUnsignedString(Double.doubleToRawLongBits(p.chroma))+" "+Integer.toUnsignedString(p.keyColor.argb));for(int t:tones)System.out.print(" "+Integer.toUnsignedString(p.tone(t)));}
public static void main(String[] argv)throws Exception {
Scanner in=new Scanner(Files.readString(Path.of(argv[0])));
while(in.hasNext()){
String kind=in.next();int id=in.nextInt();
if(kind.equals("H")){
 double h=in.nextDouble(),c=in.nextDouble(),t=in.nextDouble();Hct result=Hct.from(h,c,t);
 System.out.println("H "+id+" "+Integer.toUnsignedString(result.argb)+" "+Long.toUnsignedString(Double.doubleToRawLongBits(result.hue))+" "+Long.toUnsignedString(Double.doubleToRawLongBits(result.chroma))+" "+Long.toUnsignedString(Double.doubleToRawLongBits(result.tone)));
}else if(kind.equals("T")){
 double h=in.nextDouble(),c=in.nextDouble();System.out.print("T "+id);palette(TonalPalette.fromHueAndChroma(h,c));System.out.println();
}else{
 int argb=(int)in.nextLong();Variant v=Variant.values()[in.nextInt()];ColorSpec$SpecVersion requested=ColorSpec$SpecVersion.values()[in.nextInt()];DynamicScheme.Platform platform=DynamicScheme.Platform.values()[in.nextInt()];boolean dark=in.nextInt()!=0;double contrast=in.nextDouble();int policy=in.nextInt();
 Hct seed=new Hct(argb);if(policy==1&&(argb==0||(v!=Variant.CONTENT&&seed.chroma<5)))seed=new Hct(0xff1b6ef3);
 ColorSpec2021 spec=ColorSpecs.get(requested);
 TonalPalette primary=spec.getPrimaryPalette(v,seed,dark,contrast),secondary=spec.getSecondaryPalette(v,seed,dark,contrast),tertiary=spec.getTertiaryPalette(v,seed,dark,contrast),neutral=spec.getNeutralPalette(v,seed,dark,contrast),nv=spec.getNeutralVariantPalette(v,seed,dark,contrast);
 DynamicScheme scheme=new DynamicScheme(List.of(seed),v,dark,contrast,platform,requested,primary,secondary,tertiary,neutral,nv,spec.getErrorPalette(v,seed,dark,contrast));
 System.out.print("P "+id+" "+scheme.specVersion.ordinal()+" "+Integer.toUnsignedString(seed.argb));
 for(TonalPalette p:new TonalPalette[]{primary,secondary,tertiary,neutral,nv,scheme.errorPalette})palette(p);System.out.println();
}
}
}}
''')
        compiled=subprocess.run(['javac','-d',str(root/'classes'),*map(str,root.rglob('*.java'))],text=True,capture_output=True)
        if compiled.returncode:raise RuntimeError(compiled.stderr)
        expected=subprocess.check_output(['java','-cp',str(root/'classes'),'Reference',a.inputs],text=True)
        actual=subprocess.check_output([a.executable,'--dump'],text=True)
        exp,act=expected.splitlines(),actual.splitlines()
        if len(exp)!=len(act):raise AssertionError('record count differs')
        argb_diffs=[];numeric_diffs=[];counts={'H':0,'T':0,'P':0}
        for i,(x,y) in enumerate(zip(act,exp)):
            xx,yy=x.split(),y.split();kind=xx[0];counts[kind]+=1
            if kind=='H':color_indices=[2];numeric_indices=[3,4,5]
            else:
                start=2 if kind=='T' else 4
                color_indices=([2,3] if kind=='P' else [])+[j for begin in range(start,len(xx),18) for j in range(begin+2,begin+18)]
                numeric_indices=[j for begin in range(start,len(xx),18) for j in [begin,begin+1]]
            for j in color_indices:
                if xx[j]!=yy[j]:argb_diffs.append((i,j,xx[j],yy[j]))
            for j in numeric_indices:
                if xx[j]!=yy[j]:numeric_diffs.append((i,j,xx[j],yy[j]))
        if a.fixtures:
            dest=Path(a.fixtures)
            (dest/'palettes-host-java.txt').write_text(expected)
            (dest/'palettes-numeric-differences.txt').write_text(''.join(f'{d}\n' for d in numeric_diffs))
            (dest/'palettes-argb-differences.txt').write_text(''.join(f'{d}\n' for d in argb_diffs))
            (dest/'palettes-sources.sha256').write_text(''.join(f'{h}  {p}\n' for p,h in hashes.items()))
        print('Records:',counts,'ARGB/key/spec differences:',len(argb_diffs),'intermediate bit differences (OPEN):',len(numeric_diffs))
        if argb_diffs:raise AssertionError(f'ARGB differences {argb_diffs[:8]}')
        print('HOST_MATCH: exact ARGB/key/spec against recovered recipes with local reconstructed HCT solver')
    for p,h in hashes.items():
        if hashlib.sha256((base/p).read_bytes()).hexdigest()!=h:raise AssertionError('external source changed')
    print('PASS external source integrity')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources',required=True);p.add_argument('--executable',required=True);p.add_argument('--inputs',required=True);p.add_argument('--fixtures');run(p.parse_args())
