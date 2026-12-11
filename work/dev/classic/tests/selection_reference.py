#!/usr/bin/env python3
"""Local-only recovered-Java differential; no Android runtime claim."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tempfile


def member(text, signature):
    start = text.index(signature)
    brace = text.index('{', start)
    depth, end = 1, brace + 1
    while depth:
        depth += (text[end] == '{') - (text[end] == '}')
        end += 1
    return text[start:end]


def run(a):
    base = Path(a.sources)
    used = {}
    def read(path):
        p = base / path
        data = p.read_bytes()
        used[p] = hashlib.sha256(data).hexdigest()
        return data.decode()
    with tempfile.TemporaryDirectory(prefix='monet-3c-java-') as temp:
        root = Path(temp)
        def write(name, text):
            p = root / (name.replace('.', '/') + '.java')
            p.parent.mkdir(parents=True, exist_ok=True)
            p.write_text(text)
        numeric = 'v18.22-numeric-primitives/sources/'
        fw = 'com.android.internal.graphics.cam.'
        monet = 'com.google.ux.material.libmonet.'
        color = read(numeric + 'Color.java')
        write('android.graphics.Color', 'package android.graphics; public class Color {private int value; public static Color valueOf(int v){Color c=new Color();c.value=v;return c;} public int toArgb(){return value;}\n' + '\n'.join(member(color, s) for s in ['public static int red(int color)', 'public static int green(int color)', 'public static int blue(int color)']) + '}')
        write('android.util.MathUtils', 'package android.util; public class MathUtils {public static float lerp(float a,float b,float t){return a+(b-a)*t;}}')
        frame = read('v18.23-cam-neutral500-closure/sources/Framework-Frame.java')
        write(fw + 'Frame', frame)
        utils = read('v18.23-cam-neutral500-closure/sources/Framework-CamUtils.java')
        constants = '\n'.join(line for line in utils.splitlines() if 'static final' in line)
        methods = '\n'.join(member(utils, s) for s in ['static float[] xyzFromInt(', 'static float linearized(', 'public static double yFromLstar('])
        write(fw + 'CamUtils', 'package com.android.internal.graphics.cam; import android.graphics.Color; public class CamUtils {\n' + constants + methods + '}')
        cam = read(numeric + 'Framework-Cam.java')
        fields = '\n'.join(line for line in cam.splitlines() if 'private final float' in line)
        methods = '\n'.join(member(cam, s) for s in ['Cam(float hue,', 'public float getHue()', 'public float getChroma()', 'public static Cam fromInt(int argb)', 'public static Cam fromIntInFrame('])
        write(fw + 'Cam', 'package com.android.internal.graphics.cam; public class Cam {\n' + fields + methods + '}')
        for name in ['MathUtils', 'ColorUtils']:
            write(monet + 'utils.' + name, read(numeric + 'Monet-' + name + '.java'))
        for name in ['Cam16', 'ViewingConditions']:
            write(monet + 'hct.' + name, read(numeric + 'Monet-' + name + '.java'))
        hct = read(numeric + 'Monet-Hct.java')
        write(monet + 'hct.Hct', '''package com.google.ux.material.libmonet.hct;
import com.google.ux.material.libmonet.utils.*;
import com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0;
import androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0;
public class Hct {public final int argb;public final double hue,chroma,tone;
''' + member(hct, 'public Hct(int i)') + '}')
        w1 = 'w1f-corner-closure/SystemUITitan/sources/'
        for name in ['com.android.systemui.monet.ColorScheme$$ExternalSyntheticOutline0', 'androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0']:
            write(name, read(w1 + name.replace('.', '/') + '.java'))
        wallpaper = read('v18.19-framework-extraction/sources/WallpaperColors.java')
        methods = '\n'.join(member(wallpaper, s) for s in ['public WallpaperColors(Map<Integer, Integer> colorToPopulation, int colorHints)', 'private static double hueDiff(', 'private static double score(', 'private static Map<Integer, Double> colorToHueProportion(', 'private static int wrapDegrees(', 'private static double[] hueProportions('])
        write('android.app.WallpaperColors', '''package android.app;
import java.util.*;import android.graphics.Color;import com.android.internal.graphics.cam.Cam;
public class WallpaperColors {
 private Map<Integer,Integer> mAllColors;private List<Color> mMainColors;private int mColorHints;
 public Map<Integer,Integer> getAllColors(){return mAllColors;}
 public List<Color> getMainColors(){return mMainColors;}
 public WallpaperColors(Map<Integer,Integer> p,List<Color> main){mAllColors=p;mMainColors=main;}
''' + methods + '}')
        scheme = read('v18.15-palette-runtime/sources/ColorScheme.java')
        read('v18.23-cam-neutral500-closure/sources/ColorScheme-Lambda4.java')
        write('com.android.systemui.monet.ColorScheme', '''package com.android.systemui.monet;
import java.util.*;import java.util.stream.*;import java.lang.invoke.VarHandle;
import android.app.WallpaperColors;import com.google.ux.material.libmonet.hct.Hct;
public class ColorScheme {
public List mSeeds;
public ColorScheme(List list,boolean dark,int style,double contrast){mSeeds=list;}
''' + member(scheme, 'public static List getSeedColors(').replace('Map map2 =', 'Map<Integer,Object> map2 =') + member(scheme, 'public ColorScheme(WallpaperColors wallpaperColors, boolean z, int i)') + '}')
        lambdas = 'v18.20-exact-seed-engine/sources/ColorScheme-Lambda'
        for n in [5,8,9,11,12,14,15]:
            write('com.android.systemui.monet.ColorScheme$$ExternalSyntheticLambda' + str(n), read(lambdas + str(n) + '.java'))
        # Only the branches called by getSeedColors. Formatting/debug branch 0
        # and constructors that generate palettes are deliberately not compiled.
        read(lambdas + '2.java')
        write('com.android.systemui.monet.ColorScheme$$ExternalSyntheticLambda2', '''package com.android.systemui.monet;
import java.util.*;import java.util.function.Function;import android.graphics.Color;
import com.google.ux.material.libmonet.hct.Hct;
public class ColorScheme$$ExternalSyntheticLambda2 implements Function {
 private int id;public ColorScheme$$ExternalSyntheticLambda2(int i){id=i;}
 public Object apply(Object o){switch(id){case 1:return ((Color)o).toArgb();case 2:return new Hct((Integer)((Map.Entry)o).getKey());case 4:return ((Map.Entry)o).getKey();case 5:return ((Map.Entry)o).getValue();default:throw new AssertionError();}}
}''')
        write('Reference', '''import java.util.*;import java.nio.file.*;import android.app.WallpaperColors;import android.graphics.Color;
import com.android.systemui.monet.ColorScheme;
import com.android.internal.graphics.cam.Cam;import com.google.ux.material.libmonet.hct.Hct;
public class Reference {
 public static void main(String[] args)throws Exception {
  Scanner s=new Scanner(Files.readString(Path.of(args[0])));
  while(s.hasNext()){
   int id=s.nextInt(),n=s.nextInt(),m=s.nextInt(),filter=s.nextInt();
   Map<Integer,Integer> p=new LinkedHashMap<>();
   for(int j=0;j<n;j++){int c=(int)s.nextLong();p.put(c,s.nextInt());}
   List<Color> main=new ArrayList<>();for(int j=0;j<m;j++)main.add(Color.valueOf((int)s.nextLong()));
   if(args[1].equals("cam")){
    for(int c:p.keySet()){
     Cam f=Cam.fromInt(c);Hct h=new Hct(c);
     System.out.println(id+" "+Integer.toUnsignedString(c)+" "+Integer.toUnsignedString(Float.floatToRawIntBits(f.getHue()))+" "+Integer.toUnsignedString(Float.floatToRawIntBits(f.getChroma()))+" "+Long.toUnsignedString(Double.doubleToRawLongBits(h.hue))+" "+Long.toUnsignedString(Double.doubleToRawLongBits(h.chroma)));
    }
    continue;
   }
   WallpaperColors ranked=new WallpaperColors(p,0);
   WallpaperColors input=new WallpaperColors(p,main);
   List seeds=filter==0 ? new ColorScheme(input,false,6).mSeeds : ColorScheme.getSeedColors(input,true);
   System.out.print(id+" "+ranked.getMainColors().size());
   for(Color c:ranked.getMainColors())System.out.print(" "+Integer.toUnsignedString(c.toArgb()));
   System.out.print(" "+seeds.size());for(Object c:seeds)System.out.print(" "+Integer.toUnsignedString((Integer)c));System.out.println();
  }
 }
}''')
        compiled = subprocess.run(['javac', '-d', str(root/'classes'), *map(str,root.rglob('*.java'))], text=True, capture_output=True)
        if compiled.returncode:
            raise RuntimeError(compiled.stderr)
        for mode in ['selection','cam']:
            expected = subprocess.check_output(['java','-cp',str(root/'classes'),'Reference',a.inputs,mode],text=True)
            actual = subprocess.check_output([a.executable,'--dump-'+mode],text=True)
            if mode == 'selection':
                if a.fixtures: (Path(a.fixtures)/'selection-host-java.txt').write_text(expected)
                if actual != expected:
                    diff=[(i,x,y) for i,(x,y) in enumerate(zip(actual.splitlines(),expected.splitlines())) if x!=y]
                    raise AssertionError(f'ordered selection mismatch: {diff[:8]}')
                print('HOST_MATCH:',len(expected.splitlines()),'complete ordered mainColors + seed lists')
            else:
                exp,act=expected.splitlines(),actual.splitlines()
                if len(exp)!=len(act):raise AssertionError('CAM record count')
                diffs=[(i,x,y) for i,(x,y) in enumerate(zip(act,exp)) if x!=y]
                print('CAM raw-bit audit:',len(exp),'records;',len(diffs),'different records (OPEN if nonzero; no tolerance applied)')
                if a.fixtures:
                    (Path(a.fixtures)/'cam-host-java.txt').write_text(expected)
                    (Path(a.fixtures)/'cam-differences.txt').write_text('\n'.join(f'{i}\nC++ {x}\nJava {y}' for i,x,y in diffs)+'\n')
                for d in diffs[:3]:print(d)
    for p,digest in used.items():
        if hashlib.sha256(p.read_bytes()).hexdigest()!=digest:raise AssertionError('external source changed')
    if a.fixtures:
        (Path(a.fixtures)/'selection-sources.sha256').write_text(''.join(f'{h}  {p.relative_to(base)}\n' for p,h in used.items()))
    print('PASS: external source integrity')

if __name__=='__main__':
    p=argparse.ArgumentParser()
    p.add_argument('--sources',required=True)
    p.add_argument('--executable',required=True)
    p.add_argument('--inputs',required=True)
    p.add_argument('--fixtures')
    run(p.parse_args())
