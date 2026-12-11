#!/usr/bin/env python3
"""Restricted DynamicColor host replay; never Android runtime equivalence.
Original no-pair/no-background branch only. Identical palette inputs isolate 3E.
"""
import argparse
import hashlib
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
sys.dont_write_bytecode = True
from selection_reference import member


def run(a):
    base=Path(a.sources)
    manifest=Path(__file__).parent/'fixtures/dynamic-color-sources.sha256'
    hashes={}
    for line in manifest.read_text().splitlines():
        digest,path=line.split('  ',1)
        data=(base/path).read_bytes()
        if hashlib.sha256(data).hexdigest()!=digest:
            raise RuntimeError('source hash mismatch: '+path)
        hashes[path]=digest
    def read(path):
        if path not in hashes: raise RuntimeError('unmanifested source: '+path)
        return (base/path).read_text()
    prefix='com.google.ux.material.libmonet.'
    closure='v18.43-spec2025-final-role-closure/classes/'
    w1='w1f-corner-closure/SystemUITitan/sources/'
    numeric='v18.22-numeric-primitives/sources/'
    with tempfile.TemporaryDirectory(prefix='monet-3e-java-') as temp:
        root=Path(temp)
        def write(name,source):
            p=root/(name.replace('.','/')+'.java');p.parent.mkdir(parents=True,exist_ok=True);p.write_text(source)
        for name in ['com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0','androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0']:
            write(name,read(w1+name.replace('.','/')+'.java'))
        write('com.android.systemui.plugins.DarkIconDispatcher','package com.android.systemui.plugins; public class DarkIconDispatcher {public static final int DEFAULT_INVERSE_ICON_TINT=0xff000000;}')
        for name in ['MathUtils','ColorUtils']:
            write(prefix+'utils.'+name,read(numeric+'Monet-'+name+'.java'))
        for name in ['Cam16','ViewingConditions']:
            write(prefix+'hct.'+name,read(numeric+'Monet-'+name+'.java'))
        hct=read(numeric+'Monet-Hct.java')
        write(prefix+'hct.HctSolver',read('v18.26-neutral500-taskbar/src/com/google/ux/material/libmonet/hct/HctSolver.java'))
        write(prefix+'hct.Hct','''package com.google.ux.material.libmonet.hct;
import com.google.ux.material.libmonet.utils.*;import com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0;
import androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0;
public final class Hct {public int argb;public double hue,chroma,tone;
'''+member(hct,'public Hct(int i)')+member(hct,'public static boolean isYellow(')+'''
public static Hct from(double h,double c,double t){return new Hct(HctSolver.solveToInt(h,c,t));}}
''')
        write(prefix+'palettes.TonalPalette',read(numeric+'Monet-TonalPalette.java').replace('public final class KeyColor','public static final class KeyColor'))
        package='package '+prefix+'dynamiccolor;\n'
        imports='import java.util.*;import java.util.function.*;import com.google.ux.material.libmonet.hct.Hct;import com.google.ux.material.libmonet.palettes.TonalPalette;\n'
        write(prefix+'dynamiccolor.ColorSpec$SpecVersion',package+'public enum ColorSpec$SpecVersion {SPEC_2021,SPEC_2025,SPEC_2026}')
        write(prefix+'dynamiccolor.DynamicScheme',package+imports+'''public class DynamicScheme {public double contrastLevel;public boolean isDark;public ColorSpec$SpecVersion specVersion;public TonalPalette primaryPalette;}''')
        dynamic=read(closure+'DynamicColor.java')
        write(prefix+'dynamiccolor.DynamicColor',package+imports+'''public class DynamicColor {
public final HashMap hctCache=new HashMap();public String name;public boolean isBackground;public Function palette,tone,background,secondBackground,contrastCurve,toneDeltaPair,chromaMultiplier,opacity;
'''+member(dynamic,'public DynamicColor(String str,')+member(dynamic,'public final double getTone(')+member(dynamic,'public final int getArgb(')+'}')
        # Preserve exactly the original early-return branch. Exclude every
        # background/pair path explicitly, rather than supply replacement math.
        for version in ['2021','2025']:
            spec=read(closure+'ColorSpec'+version+'.java')
            if version=='2021':
                tone=member(spec,'public double getTone(')
                start=tone.index('            double dDoubleValue =')
                end=tone.index('            DynamicColor dynamicColor2 =')
                body=tone[start:end]
            else:
                tone=member(spec,'public final double getTone(')
                start=tone.index('        double dDoubleValue2 =')
                end=tone.index('        double tone3 =')
                body=tone[start:end]
            gettone='public '+('final ' if version=='2025' else '')+'double getTone(DynamicScheme dynamicScheme, DynamicColor dynamicColor) {Function function; if(dynamicColor.toneDeltaPair!=null) throw new UnsupportedOperationException("pair excluded");\n'+body+'throw new UnsupportedOperationException("background excluded");}'
            gethct=member(spec,'public '+('final ' if version=='2025' else '')+'Hct getHct(')
            write(prefix+'dynamiccolor.ColorSpec'+version,package+imports+'public class ColorSpec'+version+(' extends ColorSpec2021' if version=='2025' else '')+' {'+gettone+gethct+'}')
        write(prefix+'dynamiccolor.ColorSpec2026',package+'public class ColorSpec2026 extends ColorSpec2025 {}')
        write(prefix+'dynamiccolor.ColorSpecs',read('v18.42-exact-role-tone-closure/main/ColorSpecs.java'))
        write(prefix+'dynamiccolor.ContrastCurve',read(closure+'ContrastCurve.java'))
        # Lambda cases 13/14 are copied verbatim; unrelated switch cases omitted.
        lam=read(w1+prefix.replace('.','/')+'dynamiccolor/ColorSpec2021$$ExternalSyntheticLambda0.java')
        palette=lam.split('case 13:')[1].split('case 14:')[0].strip()
        tone=lam.split('case 14:')[1].split('case 15:')[0].strip()
        write(prefix+'dynamiccolor.Host',package+imports+'''public class Host {
static double d(String s){return Double.longBitsToDouble(Long.parseUnsignedLong(s));}
public static void main(String[] args){Scanner in=new Scanner(System.in);
if(args[0].equals("curve")){while(in.hasNext()){double a=d(in.next()),b=d(in.next()),c=d(in.next()),e=d(in.next()),x=d(in.next());System.out.println(Long.toUnsignedString(Double.doubleToRawLongBits(new ContrastCurve(a,b,c,e).get(x))));}return;}
while(in.hasNext()){int id=in.nextInt(),spec=in.nextInt();boolean dark=in.nextInt()!=0;double contrast=d(in.next()),h=d(in.next()),c=d(in.next()),t=d(in.next());long expected=Long.parseUnsignedLong(in.next());
DynamicScheme s=new DynamicScheme();s.specVersion=ColorSpec$SpecVersion.values()[spec];s.isDark=dark;s.contrastLevel=contrast;s.primaryPalette=TonalPalette.fromHueAndChroma(h,c);s.primaryPalette.keyColor.tone=t;
DynamicColor role=new DynamicColor("primary_palette_key_color",(Function<DynamicScheme,TonalPalette>)(dynamicScheme)->{'''+palette+'''},(Function<DynamicScheme,Double>)(dynamicScheme)->{'''+tone+'''},false,null,null,null,null,null,null);
long actual=Integer.toUnsignedLong(role.getArgb(s));if(actual!=expected || Double.doubleToRawLongBits(role.getTone(s))!=Double.doubleToRawLongBits(t))throw new AssertionError("role mismatch "+id+" "+actual+" "+expected);
}System.out.println("HOST_MATCH restricted role; shared palette parameters/key tone; reconstructed host HCT inverse");}}
''')
        subprocess.run(['javac','-d',str(root),*[str(p) for p in root.rglob('*.java')]],check=True,capture_output=True)
        rng=random.Random(3)
        def bits(x):return str(struct.unpack('>Q',struct.pack('>d',x))[0])
        levels=[-2.,-1.,-.5,-0.,0.,.25,.5,.75,1.,2.5]
        import math
        for x in [-1.,0.,.5,1.]:levels.extend([math.nextafter(x,-math.inf),math.nextafter(x,math.inf)])
        levels.extend(rng.uniform(-2,2) for _ in range(200))
        curves=[(1.,3.,7.,21.),(21.,7.,3.,1.),(1.5,1.5,3.,5.5),(0.1,2.3,4.7,9.9)]
        corpus=''.join(' '.join(bits(x) for x in (*c,level))+'\n' for c in curves for level in levels)
        cpp=subprocess.check_output([a.executable,'curve_dump'],input=corpus,text=True)
        java=subprocess.check_output(['java','-cp',str(root),prefix+'dynamiccolor.Host','curve'],input=corpus,text=True)
        if cpp!=java:raise RuntimeError('ContrastCurve bit mismatch')
        records=subprocess.check_output([a.executable,'dump'],text=True)
        result=subprocess.check_output(['java','-cp',str(root),prefix+'dynamiccolor.Host','role'],input=records,text=True)
        print(f'HOST_MATCH {len(corpus.splitlines())} ContrastCurve doubles, {len(records.splitlines())} role records; zero mismatches')
        print(result.strip())
    for path,digest in hashes.items():
        if hashlib.sha256((base/path).read_bytes()).hexdigest()!=digest:raise RuntimeError('source changed: '+path)

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources',required=True);p.add_argument('--executable',required=True)
    run(p.parse_args())
