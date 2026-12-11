#!/usr/bin/env python3
"""Opt-in host differential. Reads recovered Java; never edits external sources.
Not an Android runtime: Color/Palette are small shims; ColorSpace connector setup
is a host reconstruction using extracted original numeric methods.
"""
import argparse
import hashlib
from pathlib import Path
import shutil
import subprocess
import tempfile


def method(text, signature):
    start = text.index(signature)
    brace = text.index('{', start)
    depth = 1
    end = brace + 1
    while depth:
        if text[end] == '{':
            depth += 1
        elif text[end] == '}':
            depth -= 1
        end += 1
    return text[start:end]


def run(args):
    base = Path(args.sources)
    paths = {
        'WuQuantizer': base / 'v18.20-exact-seed-engine/sources/WuQuantizer.java',
        'CelebiQuantizer': base / 'v18.20-exact-seed-engine/sources/CelebiQuantizer.java',
        'WSMeansQuantizer': base / 'v18.20a-final-engine-closure/sources/WSMeansQuantizer.java',
        'QuantizerMap': base / 'v18.20a-final-engine-closure/sources/QuantizerMap.java',
        'LABPointProvider': base / 'v18.20a-final-engine-closure/sources/LABPointProvider.java',
        'PointProvider': base / 'v18.20a-final-engine-closure/sources/PointProvider.java',
        'ColorSpace': base / 'v18.22-numeric-primitives/sources/ColorSpace.java',
        'Color': base / 'v18.22-numeric-primitives/sources/Color.java',
    }
    hashes = {str(p): hashlib.sha256(p.read_bytes()).hexdigest() for p in paths.values()}
    with tempfile.TemporaryDirectory(prefix='monet-3b-java-') as temp:
        root = Path(temp)
        def write(name, data):
            p = root / name
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(data)
        palette = 'com/android/internal/graphics/palette/'
        for name in ('WuQuantizer', 'CelebiQuantizer', 'WSMeansQuantizer', 'QuantizerMap', 'LABPointProvider', 'PointProvider'):
            target = root / palette / (name + '.java')
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(paths[name], target)
        write(palette + 'Quantizer.java', '''package com.android.internal.graphics.palette;
import java.util.List;
public interface Quantizer {void quantize(int[] pixels,int max); List<Palette.Swatch> getQuantizedColors();}''')
        write(palette + 'Palette.java', '''package com.android.internal.graphics.palette;
import java.util.List;
public class Palette {
 private final List<Swatch> swatches;
 private Palette(List<Swatch> s){swatches=s;}
 public static Palette from(List<Swatch> s){return new Palette(s);}
 public List<Swatch> getSwatches(){return swatches;}
 public static class Swatch {
 private final int color,population;
 public Swatch(int c,int p){color=c;population=p;}
 public int getInt(){return color;}
 public int getPopulation(){return population;}
 }
}''')
        # Missing synthetic lambda: explicit Integer addition, not a replacement quantizer.
        write('android/app/AppOpsManager$$ExternalSyntheticLambda4.java', '''package android.app;
import java.util.function.BiFunction;
public class AppOpsManager$$ExternalSyntheticLambda4 implements BiFunction<Integer,Integer,Integer> {
 public Integer apply(Integer a,Integer b){return a+b;}
}''')
        color = paths['Color'].read_text()
        color_methods = ['public static int red(int color)', 'public static int green(int color)',
                         'public static int blue(int color)', 'public static int rgb(int red, int green, int blue)',
                         'public static int rgb(float red, float green, float blue)']
        write('android/graphics/Color.java', 'package android.graphics; public class Color {\n' +
              '\n'.join(method(color, s) for s in color_methods) + '\n}')
        cs = paths['ColorSpace'].read_text()
        numeric = ['public static float[] inverse3x3(', 'public static float[] mul3x3(',
                   'public static float[] mul3x3Float3(', 'public static float[] mul3x3Diag(',
                   'public static float[] xyYToXyz(', 'public static float[] chromaticAdaptation(float[]',
                   'public static float clamp(float', 'public static double response(double x, double a, double b, double c, double d, double g)',
                   'public static double rcpResponse(double x, double a, double b, double c, double d, double g)']
        methods = '\n'.join(method(cs, s) for s in numeric)
        compute = method(cs, 'private static float[] computeXYZMatrix(')
        lab = method(cs, 'private static final class Lab extends ColorSpace')
        lab = lab.replace(' extends ColorSpace', '').replace('@Override', '').replace('super(name, Model.LAB, id);', '')
        # Only sRGB <-> CIE_LAB, RELATIVE/default connector. The original numeric
        # methods are extracted above; wiring/transfer wrappers below are shims.
        write('android/graphics/ColorSpace.java', '''package android.graphics;
public class ColorSpace {
 public enum Named {SRGB,CIE_LAB}
 static final float[] ILLUMINANT_D50_XYZ={.964212f,1f,.825188f};
 public static ColorSpace get(Named n){return new ColorSpace();}
 public static Connector connect(ColorSpace a,ColorSpace b){return new Connector();}
 static final double A=.9478672985781991,B=.05213270142180095,C=.07739938080495357,D=.04045,G=2.4;
 static final float[] M=matrix(), INV=inverse3x3(M);
 static float[] matrix(){
  float[] m=computeXYZMatrix(new float[]{.64f,.33f,.3f,.6f,.15f,.06f},new float[]{.31271f,.32902f});
  float[] bradford={.8951f,-.7502f,.0389f,.2664f,1.7135f,-.0685f,-.1614f,.0367f,1.0296f};
  return mul3x3(chromaticAdaptation(bradford,xyYToXyz(new float[]{.31271f,.32902f}),ILLUMINANT_D50_XYZ.clone()),m);
 }
 public static class Connector {
  // Actual source/destination distinguished by construction order in LABPointProvider.
  private static int constructed=0;
  final boolean forward=(constructed++ % 2)==0;
  public float[] transform(float r,float g,float b){return transform(new float[]{r,g,b});}
  public float[] transform(float[] v){
   Lab lab=new Lab("Lab",0);
   if(forward){
    for(int i=0;i<3;i++)v[i]=(float)response(clamp(v[i],0,1),A,B,C,D,G);
    return lab.fromXyz(mul3x3Float3(M,v));
   }
   mul3x3Float3(INV,lab.toXyz(v));
   for(int i=0;i<3;i++){
    double x=rcpResponse(v[i],A,B,C,D,G);
    v[i]=(float)(x<0?0:(x<=1?x:1));
   }
   return v;
  }
 }
''' + methods + '\n' + compute + '\n' + lab + '\n}')
        write('Reference.java', '''import com.android.internal.graphics.palette.*;
import java.util.*;
public class Reference {
 static int[] corpus(int id){
  if(id==0){int[] p=new int[12544];Arrays.fill(p,0xffff0000);return p;}
  if(id==1)return new int[]{0x00112233,0x80112233,0xff112233,0x00112233};
  if(id==2)return new int[]{0xffff0000,0xffff0000,0xff00ff00,0xff0000ff,0xff0000ff,0xff0000ff};
  if(id==30){int[] p=new int[12544];for(int i=0;i<p.length;i++)p[i]=i%3==0?0xffff0000:(i%3==1?0xff00ff00:0xff0000ff);return p;}
  if(id==31){int[] p=new int[256];for(int i=0;i<256;i++)p[i]=0xff000000|i*0x010101;return p;}
  if(id==32){int[] p=new int[2000];for(int i=0;i<p.length;i++)p[i]=i*64;return p;}
  int[] p=new int[30+id*3];int state=id;
  for(int i=0;i<p.length;i++){state=state*1664525+1013904223;p[i]=0xff000000|(state&0xffffff);}
  return p;
 }
 public static void main(String[] argv){
  if(argv[0].equals("random")){
   Random random=new Random(272008);
   for(int bound:new int[]{1,2,3,5,128,1073741825,2147483647}){
    System.out.print(bound);for(int i=0;i<12;i++)System.out.print(" "+random.nextInt(bound));System.out.println();
   }
   return;
  }
  if(argv[0].equals("edges")){
   for(int id=0;id<5;id++){
    Map<Integer,Integer> m=new LinkedHashMap<>();m.put(0xff000000,3);m.put(0xffffffff,7);m.put(0xffff0000,2);
    int[] seeds={0xff000000,0xff000000,0xffffffff};int max=3;
    if(id==0){m.remove(0xffff0000);seeds=new int[]{0xff000000};max=1;}
    if(id==2){m.clear();m.put(0x00112233,2);m.put(0x80112233,1);m.put(0xff112233,1);seeds=new int[]{0x00112233,0x80112233,0xff112233};}
    if(id==3){m.clear();m.put(0xff101010,9);m.put(0xff111111,4);m.put(0xff121212,1);seeds=new int[]{0xff101010,0xff111111,0xff121212};}
    if(id==4)seeds=new int[]{0xff000000,0xff000000,0xff000000};
    WSMeansQuantizer q=new WSMeansQuantizer(seeds,new LABPointProvider(),m);q.quantize(new int[0],max);
    List<Palette.Swatch> s=q.getQuantizedColors();System.out.print(id+" "+s.size());
    for(Palette.Swatch e:s)System.out.print(" "+Integer.toUnsignedString(e.getInt())+":"+e.getPopulation());
    System.out.println();
   }
   return;
  }
  for(int id=0;id<33;id++)for(int k:new int[]{1,2,5,16,128}){
   int[] pixels=corpus(id);
   if(argv[0].equals("wu")){
    WuQuantizer q=new WuQuantizer();q.quantize(pixels,k);int[] c=q.getColors();
    System.out.print(id+" "+k+" "+c.length);
    for(int color:c)System.out.print(" "+Integer.toUnsignedString(color));
   }else{
    // Empty Wu seeds are an intentionally blocked branch in C++.
    WuQuantizer w=new WuQuantizer();w.quantize(pixels,k);
    if(w.getColors().length==0)continue;
    CelebiQuantizer q=new CelebiQuantizer();q.quantize(pixels,k);
    List<Palette.Swatch> s=q.getQuantizedColors();System.out.print(id+" "+k+" "+s.size());
    for(Palette.Swatch e:s)System.out.print(" "+Integer.toUnsignedString(e.getInt())+":"+e.getPopulation());
   }
   System.out.println();
  }
 }
}''')
        java_files = sorted(str(p) for p in root.rglob('*.java'))
        subprocess.run(['javac', '-d', str(root / 'classes'), *java_files], check=True, capture_output=True, text=True)
        for mode in ('wu', 'celebi', 'edges', 'random'):
            expected = subprocess.check_output(['java', '-cp', str(root / 'classes'), 'Reference', mode], text=True)
            actual = subprocess.check_output([args.executable, '--dump-' + mode], text=True)
            if args.fixtures:
                (Path(args.fixtures) / (mode + '-host-java.txt')).write_text(expected)
            if actual != expected:
                a, b = actual.splitlines(), expected.splitlines()
                differences = [(i, x, y) for i, (x, y) in enumerate(zip(a, b)) if x != y]
                raise AssertionError(f'{mode}: line counts {len(a)}/{len(b)}, first differences: {differences[:5]}')
            print(f'PASS {mode}: {len(expected.splitlines())} ordered exact records, Java host with shims')
    for p, before in hashes.items():
        if hashlib.sha256(Path(p).read_bytes()).hexdigest() != before:
            raise AssertionError('external source changed: ' + p)
    print('External source hashes unchanged')


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sources', required=True, help='googlebook-recovery/analysis directory')
    parser.add_argument('--executable', required=True)
    parser.add_argument('--fixtures', help='optional output directory for derived fixture records')
    run(parser.parse_args())
