#!/usr/bin/env python3
"""Recovered Java contrast replay. Synthetic numbers, not Android runtime proof."""
import argparse
import hashlib
import itertools
import math
from pathlib import Path
import random
import struct
import subprocess
import sys
import tempfile
sys.dont_write_bytecode = True
from selection_reference import member

FIXTURES = Path(__file__).parent / 'fixtures'
PREFIX = 'com.google.ux.material.libmonet.'
CLOSURE = 'v18.43-spec2025-final-role-closure/classes/'
W1 = 'w1f-corner-closure/SystemUITitan/sources/'


def bits(x): return str(struct.unpack('>Q', struct.pack('>d', x))[0])
def value(x): return struct.unpack('>d', struct.pack('>Q', int(x)))[0]


def primitive_corpus(java):
    rows = []
    def add(op, a, b=0.): rows.append(f'{op} {bits(a)} {bits(b)}')
    tones = [-0., 0., math.nextafter(0., 1.), 1., 8., 49., 50., 57., 59.5, 60., 65., 99., 100.]
    for x in (8., 50., 57., 59.5, 60., 100.):
        tones.extend(t for t in (math.nextafter(x, -math.inf), math.nextafter(x, math.inf)) if 0 <= t <= 100)
    ratios = [math.nextafter(0., 1.), .5, math.nextafter(1., 0.), 1., math.nextafter(1., 2.),
              1.5, 3., 4.5, 7., math.nextafter(21., 0.), 21., math.nextafter(21., math.inf), 22., 1000.]
    for t in tones:
        add(0, t); add(6, t)
        for r in ratios:
            for op in (3, 4, 5): add(op, t, r)
    for a, b in itertools.product(tones, repeat=2):
        add(1, a, b); add(2, a, b)
    for t in (-1., math.nextafter(0., -math.inf), math.nextafter(100., math.inf), 101.):
        for op in (3, 4): add(op, t, 4.5)
    # Compute ratio thresholds with the recovered Java, not a Python approximation.
    threshold_inputs = ''.join(f'2 {bits(a)} {bits(b)}\n' for a, b in itertools.product((0., 49., 50., 60., 100.), repeat=2))
    thresholds = list(map(value, java(threshold_inputs, 'primitive').splitlines()))
    for (a, _), r in zip(itertools.product((0., 49., 50., 60., 100.), repeat=2), thresholds, strict=True):
        for target in (math.nextafter(r, 0.), r, math.nextafter(r, math.inf)):
            for op in (3, 4, 5): add(op, a, target)
    rng = random.Random(0x3E03)
    for _ in range(2048):
        a, b, r = rng.uniform(0, 100), rng.uniform(0, 100), rng.uniform(.1, 25)
        add(0, a); add(1, a, b); add(2, a, b)
        for op in (3, 4, 5): add(op, a, r)
    return '\n'.join(rows) + '\n'


def write_host(root, read):
    package = 'package '+PREFIX+'dynamiccolor;\n'
    imports = ('import java.util.*;import java.util.function.*;'
               'import com.google.ux.material.libmonet.contrast.Contrast;'
               'import com.google.ux.material.libmonet.utils.MathUtils;\n')
    def write(name, text):
        p = root/(name.replace('.', '/')+'.java')
        p.parent.mkdir(parents=True, exist_ok=True); p.write_text(text)
    write(PREFIX+'utils.MathUtils', read('v18.22-numeric-primitives/sources/Monet-MathUtils.java'))
    color = read('v18.22-numeric-primitives/sources/Monet-ColorUtils.java')
    write(PREFIX+'utils.ColorUtils', 'package '+PREFIX+'''utils;
import androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0;
public class ColorUtils {'''+member(color, 'public static double labF(')+member(color, 'public static double yFromLstar(')+'}')
    outline = 'androidx.compose.animation.core.TransitionKt$$ExternalSyntheticOutline0'
    write(outline, read(W1+outline.replace('.', '/')+'.java'))
    write(PREFIX+'contrast.Contrast', read(W1+PREFIX.replace('.', '/')+'contrast/Contrast.java'))
    write(PREFIX+'dynamiccolor.ContrastCurve', read(CLOSURE+'ContrastCurve.java'))
    dynamic = read(CLOSURE+'DynamicColor.java')
    write(PREFIX+'dynamiccolor.DynamicColor', package+imports+'''public class DynamicColor {
public String name;public boolean isBackground;
public Function tone,toneDeltaPair,background,secondBackground,contrastCurve;
'''+member(dynamic, 'public static double foregroundTone(')+
          member(dynamic, 'public static boolean tonePrefersLightForeground(')+
          member(dynamic, 'public final double getTone(')+'}')
    write(PREFIX+'dynamiccolor.ColorSpec$SpecVersion', package+'public enum ColorSpec$SpecVersion {SPEC_2021,SPEC_2025,SPEC_2026}')
    write(PREFIX+'dynamiccolor.TonePolarity', package+'public enum TonePolarity {DARKER,LIGHTER,RELATIVE_DARKER,RELATIVE_LIGHTER,NEARER,FARTHER}')
    # Data-only container needed to compile the whole original getTone methods.
    # This increment never supplies a pair or a second background.
    write(PREFIX+'dynamiccolor.ToneDeltaPair', package+'''public class ToneDeltaPair {
public enum DeltaConstraint {EXACT,NEARER,FARTHER}
public DynamicColor roleA,roleB;public double delta;public TonePolarity polarity;
public boolean stayTogether;public DeltaConstraint constraint;}''')
    write(PREFIX+'dynamiccolor.DynamicScheme', package+'''public class DynamicScheme {
public double contrastLevel;public boolean isDark;public ColorSpec$SpecVersion specVersion;}''')
    for version in ('2021', '2025'):
        source = read(CLOSURE+'ColorSpec'+version+'.java')
        signature = 'public '+('final ' if version == '2025' else '')+'double getTone('
        write(PREFIX+'dynamiccolor.ColorSpec'+version, package+imports+'public class ColorSpec'+version+
              (' extends ColorSpec2021' if version == '2025' else '')+'{'+member(source, signature)+'}')
    spec26 = read('v18.42-exact-role-tone-closure/main/ColorSpec2026.java')
    if 'extends ColorSpec2025' not in spec26 or 'double getTone(' in spec26:
        raise RuntimeError('2026 resolver inheritance changed')
    write(PREFIX+'dynamiccolor.ColorSpec2026', package+'public class ColorSpec2026 extends ColorSpec2025 {}')
    write(PREFIX+'dynamiccolor.ColorSpecs', read('v18.42-exact-role-tone-closure/main/ColorSpecs.java'))
    write(PREFIX+'dynamiccolor.Host', package+imports+'''public class Host {
static double d(Scanner s){return Double.longBitsToDouble(Long.parseUnsignedLong(s.next()));}
public static void main(String[] args){Scanner in=new Scanner(System.in);StringBuilder out=new StringBuilder();
while(in.hasNext()){
int op=in.nextInt();double a=d(in),b=d(in),result;
switch(op){
case 0:result=com.google.ux.material.libmonet.utils.ColorUtils.yFromLstar(a);break;
case 1:result=Contrast.ratioOfYs(a,b);break;
case 2:result=Contrast.ratioOfTones(a,b);break;
case 3:result=Contrast.lighter(a,b);break;
case 4:result=Contrast.darker(a,b);break;
case 5:result=DynamicColor.foregroundTone(a,b);break;
case 6:result=DynamicColor.tonePrefersLightForeground(a)?1.:0.;break;
default:throw new AssertionError("unknown primitive");}
out.append(Long.toUnsignedString(Double.doubleToRawLongBits(result))).append('\\n');
}System.out.print(out);}}
''')


def run(args):
    base = Path(args.sources)
    hashes = {p: h for h, p in (r.split('  ', 1) for r in (FIXTURES/'dynamic-contrast-sources.sha256').read_text().splitlines())}
    def verify():
        for p, h in hashes.items():
            if hashlib.sha256((base/p).read_bytes()).hexdigest() != h: raise RuntimeError('external hash mismatch: '+p)
    def read(p):
        if p not in hashes: raise RuntimeError('unmanifested source: '+p)
        return (base/p).read_text()
    verify()
    with tempfile.TemporaryDirectory(prefix='monet-3er3-java-') as temp:
        root = Path(temp); write_host(root, read)
        result = subprocess.run(['javac', '-d', str(root), *map(str, root.rglob('*.java'))], text=True, capture_output=True)
        if result.returncode: raise RuntimeError(result.stderr)
        def java(inputs, mode):
            return subprocess.check_output(['java', '-cp', str(root), PREFIX+'dynamiccolor.Host', mode], input=inputs, text=True)
        inputs = primitive_corpus(java)
        expected = java(inputs, 'primitive')
        path = FIXTURES/'dynamic-contrast-primitives-java.txt'
        rows = ''.join(row+' '+out+'\n' for row, out in zip(inputs.splitlines(), expected.splitlines(), strict=True))
        if args.generate:
            if path.exists(): raise RuntimeError('refusing to overwrite fixture: '+str(path))
            path.write_text(rows)
        elif path.read_text() != rows: raise RuntimeError('Java primitive characterization fixture changed')
        if args.executable:
            actual = subprocess.check_output([args.executable, 'primitive_dump'], input=inputs, text=True)
            differences = [(n, a, b) for n, (a, b) in enumerate(zip(actual.splitlines(), expected.splitlines(), strict=True)) if a != b]
            if differences:
                for n, a, b in differences[:20]: print(f'OPEN primitive {n}: C++={a} Java={b}; {inputs.splitlines()[n]}')
                raise RuntimeError(f'{len(differences)} exact-bit primitive mismatches; no epsilon applied')
        print(('HOST_MATCH' if args.executable else 'JAVA_CHARACTERIZED')+f' {len(inputs.splitlines())} primitive doubles; exact bits')
        print('No Android runtime equivalence; no HCT inverse solver in this comparison')
    verify()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sources', required=True)
    parser.add_argument('--executable')
    parser.add_argument('--stage', choices=['primitives'], default='primitives')
    parser.add_argument('--generate', action='store_true')
    run(parser.parse_args())
