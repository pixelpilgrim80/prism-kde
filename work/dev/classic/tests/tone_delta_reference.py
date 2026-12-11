#!/usr/bin/env python3
"""Synthetic pair characterization against recovered Java; never Android parity.

The original getTone methods are compiled whole. Throwing stubs make any accidental
background use fail. No original file or historical manifest is written.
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
from selection_reference import member
from tone_delta_dex import evidence

FIXTURES = Path(__file__).parent / 'fixtures'
PREFIX = 'com.google.ux.material.libmonet.'
CLOSURE = 'v18.43-spec2025-final-role-closure/classes/'
W1 = 'w1f-corner-closure/SystemUITitan/sources/' + PREFIX.replace('.', '/')


def bits(value):
    return str(struct.unpack('>Q', struct.pack('>d', value))[0])


def corpus():
    """All cases synthetic. Configuration reachability is documented separately."""
    records = []
    tones = [(0., 0.), (100., 100.), (50., 50.), (49., 60.), (60., 49.), (55., 55.)]
    def add(spec, dark, pol, con, delta, a, b, other, request, bg, fixed, stay, contrast):
        records.append(' '.join(map(str, (spec, dark, pol, con, int(stay), bits(delta), bits(a),
                        bits(b), bits(other), bits(contrast), request, int(bg), int(fixed)))))
    for n, (spec, dark, pol, con, delta, request, (a, b)) in enumerate(itertools.product(
            range(3), range(2), range(6), range(3), (-10., -0., 0., 5., 10.), range(2), tones)):
        add(spec, dark, pol, con, delta, a, b, b if request else a, request,
            n % 3 != 0, n % 5 == 0, n % 2, (-1., 0., 1.)[n % 3])
    boundary = [0., math.nextafter(0., 1.), 49., 50., 57., 60., 65., 100.]
    for x in (50., 57., 60.):
        boundary.extend((math.nextafter(x, -math.inf), math.nextafter(x, math.inf)))
    for n, (spec, dark, request, con, t) in enumerate(itertools.product(
            range(3), range(2), range(2), range(3), boundary)):
        add(spec, dark, n % 6, con, 0., t, t, t, request, True, n % 2, n % 2,
            (-1., 0., 1.)[n % 3])
    rng = random.Random(0x3E02)
    for n in range(2048):
        add(n % 3, n % 2, rng.randrange(6), rng.randrange(3),
            rng.choice((-1000., -100., -10., -0., 0., 5., 10., 100., 1000.)),
            rng.uniform(0, 100), rng.uniform(0, 100), rng.uniform(0, 100), n % 2,
            n % 3 != 0, n % 7 == 0, n % 2, (-1., 0., 1.)[n % 3])
    # Explicit contrast invariance and unbounded post-band results.
    for spec, dark, contrast in itertools.product(range(3), range(2), (-1., 0., 1.)):
        add(spec, dark, 4, 0, 1000., 55., 55., 55., 1, True, False, True, contrast)
    return '\n'.join(records) + '\n'


def run(args):
    base = Path(args.sources)
    manifest = FIXTURES / 'tone-delta-sources.sha256'
    hashes = dict((p, h) for h, p in (row.split('  ', 1) for row in manifest.read_text().splitlines()))
    def verify():
        for p, h in hashes.items():
            if hashlib.sha256((base/p).read_bytes()).hexdigest() != h:
                raise RuntimeError('external hash mismatch: ' + p)
    def read(p):
        if p not in hashes: raise RuntimeError('unmanifested read: ' + p)
        return (base/p).read_text()
    verify()
    dex_path = 'v18.41a-spec2026-lambda-direct/classes3.dex'
    if dex_path not in hashes: raise RuntimeError('unmanifested DEX')
    actual_evidence = evidence((base/dex_path).read_bytes())
    if args.generate and not (FIXTURES/'tone-delta-dex.json').exists():
        dest = FIXTURES/'tone-delta-dex.json'
        dest.write_text(json.dumps(actual_evidence, indent=2) + '\n')
    elif actual_evidence != json.loads((FIXTURES/'tone-delta-dex.json').read_text()):
        raise RuntimeError('DEX evidence changed')
    package = 'package ' + PREFIX + 'dynamiccolor;\n'
    imports = ('import java.util.*;import java.util.function.*;'
               'import com.google.ux.material.libmonet.utils.MathUtils;'
               'import com.google.ux.material.libmonet.contrast.Contrast;\n')
    with tempfile.TemporaryDirectory(prefix='monet-3er2-java-') as temp:
        root = Path(temp)
        def write(name, text):
            p = root/(name.replace('.', '/') + '.java')
            p.parent.mkdir(parents=True, exist_ok=True); p.write_text(text)
        write(PREFIX+'utils.MathUtils', read('v18.22-numeric-primitives/sources/Monet-MathUtils.java'))
        write(PREFIX+'dynamiccolor.ContrastCurve', read(CLOSURE+'ContrastCurve.java'))
        write(PREFIX+'dynamiccolor.ColorSpec$SpecVersion', package +
              'public enum ColorSpec$SpecVersion {SPEC_2021,SPEC_2025,SPEC_2026}')
        write(PREFIX+'dynamiccolor.TonePolarity', package +
              'public enum TonePolarity {DARKER,LIGHTER,RELATIVE_DARKER,RELATIVE_LIGHTER,NEARER,FARTHER}')
        pair = read(W1+'dynamiccolor/ToneDeltaPair.java')
        constructors = (member(pair, 'public ToneDeltaPair(DynamicColor dynamicColor, DynamicColor dynamicColor2, TonePolarity') +
                        member(pair, 'public ToneDeltaPair(DynamicColor dynamicColor, DynamicColor dynamicColor2, double'))
        write(PREFIX+'dynamiccolor.ToneDeltaPair', package + '''public class ToneDeltaPair {
public enum DeltaConstraint {EXACT,NEARER,FARTHER}
public final DynamicColor roleA,roleB;public final double delta;public final TonePolarity polarity;
public final boolean stayTogether;public final DeltaConstraint constraint;
''' + constructors + '''
// Harness data constructor for synthetic combinations; no resolution algorithm.
public ToneDeltaPair(DynamicColor a,DynamicColor b,double d,TonePolarity p,DeltaConstraint c,boolean stay){
roleA=a;roleB=b;delta=d;polarity=p;constraint=c;stayTogether=stay;}
}''')
        write(PREFIX+'dynamiccolor.DynamicScheme', package + '''public class DynamicScheme {
public double contrastLevel;public boolean isDark;public ColorSpec$SpecVersion specVersion; }''')
        dynamic = read(CLOSURE+'DynamicColor.java')
        write(PREFIX+'dynamiccolor.DynamicColor', package + imports + '''public class DynamicColor {
public String name;public boolean isBackground;public Function tone,toneDeltaPair,background,contrastCurve,secondBackground;
''' + member(dynamic, 'public final double getTone(') + '''
public static double foregroundTone(double a,double b){throw new AssertionError("background excluded");}
public static boolean tonePrefersLightForeground(double t){throw new AssertionError("background excluded");}}
''')
        write(PREFIX+'contrast.Contrast', 'package '+PREFIX+'''contrast; public class Contrast {
public static double ratioOfTones(double a,double b){throw new AssertionError("background excluded");}
public static double lighter(double a,double b){throw new AssertionError("background excluded");}
public static double darker(double a,double b){throw new AssertionError("background excluded");}}''')
        for version in ('2021', '2025'):
            source = read(CLOSURE+'ColorSpec'+version+'.java')
            signature = 'public ' + ('final ' if version == '2025' else '') + 'double getTone('
            write(PREFIX+'dynamiccolor.ColorSpec'+version, package + imports + 'public class ColorSpec'+version +
                  (' extends ColorSpec2021' if version == '2025' else '') + '{' + member(source, signature) + '}')
        spec26 = read('v18.42-exact-role-tone-closure/main/ColorSpec2026.java')
        if 'double getTone(' in spec26 or 'extends ColorSpec2025' not in spec26:
            raise RuntimeError('2026 resolver inheritance changed')
        write(PREFIX+'dynamiccolor.ColorSpec2026', package+'public class ColorSpec2026 extends ColorSpec2025 {}')
        write(PREFIX+'dynamiccolor.ColorSpecs', read('v18.42-exact-role-tone-closure/main/ColorSpecs.java'))
        write(PREFIX+'dynamiccolor.Host', package+imports+'''public class Host {
static double d(Scanner s){return Double.longBitsToDouble(Long.parseUnsignedLong(s.next()));}
public static void main(String[] args){Scanner in=new Scanner(System.in);StringBuilder out=new StringBuilder();
while(in.hasNext()){
int spec=in.nextInt();boolean dark=in.nextInt()!=0;int pol=in.nextInt(),con=in.nextInt();boolean stay=in.nextInt()!=0;
double delta=d(in),a=d(in),b=d(in),other=d(in),contrast=d(in);
boolean requestA=in.nextInt()!=0,bg=in.nextInt()!=0,fixed=in.nextInt()!=0;
DynamicScheme s=new DynamicScheme();s.specVersion=ColorSpec$SpecVersion.values()[spec];s.isDark=dark;s.contrastLevel=contrast;
DynamicColor ra=new DynamicColor(),rb=new DynamicColor();ra.name=fixed&&requestA?"a_fixed_dim":"a";rb.name=fixed&&!requestA?"b_fixed_dim":"b";
ra.tone=(Function<DynamicScheme,Double>)(x)->a;rb.tone=(Function<DynamicScheme,Double>)(x)->b;
DynamicColor requested=requestA?ra:rb,opposite=requestA?rb:ra;
if(spec!=0)opposite.tone=(Function<DynamicScheme,Double>)(x)->other;
// Both original constructors are exercised; a full data container below permits
// synthetic stayTogether/constraint combinations not produced by constructors.
ToneDeltaPair legacy=new ToneDeltaPair(ra,rb,TonePolarity.values()[pol],stay);
if(legacy.delta!=10||legacy.constraint!=ToneDeltaPair.DeltaConstraint.EXACT||legacy.stayTogether!=stay)throw new AssertionError();
ToneDeltaPair explicitPair=new ToneDeltaPair(ra,rb,delta,TonePolarity.values()[pol],ToneDeltaPair.DeltaConstraint.values()[con]);
if(!explicitPair.stayTogether||explicitPair.delta!=delta||explicitPair.polarity!=TonePolarity.values()[pol]||explicitPair.constraint!=ToneDeltaPair.DeltaConstraint.values()[con])throw new AssertionError();
ToneDeltaPair p=new ToneDeltaPair(ra,rb,delta,TonePolarity.values()[pol],ToneDeltaPair.DeltaConstraint.values()[con],stay);
requested.isBackground=bg;requested.toneDeltaPair=(Function<DynamicScheme,ToneDeltaPair>)(x)->p;
out.append(Long.toUnsignedString(Double.doubleToRawLongBits(requested.getTone(s)))).append('\\n');
}System.out.print(out);}}
''')
        result = subprocess.run(['javac', '-d', str(root), *map(str, root.rglob('*.java'))], text=True, capture_output=True)
        if result.returncode: raise RuntimeError(result.stderr)
        if args.generate:
            inputs = corpus()
        else:
            rows = (FIXTURES/'tone-delta-host-java.txt').read_text().splitlines()
            inputs = ''.join(row.rsplit(' ', 1)[0]+'\n' for row in rows)
            if inputs != corpus(): raise RuntimeError('non-deterministic corpus')
        java = subprocess.check_output(['java', '-cp', str(root), PREFIX+'dynamiccolor.Host'], input=inputs, text=True)
        if args.generate:
            dest = FIXTURES/'tone-delta-host-java.txt'
            if dest.exists(): raise RuntimeError('refusing to overwrite pair fixture')
            dest.write_text(''.join(row+' '+expected+'\n' for row, expected in zip(inputs.splitlines(), java.splitlines(), strict=True)))
        else:
            expected = ''.join(row.rsplit(' ', 1)[1]+'\n' for row in rows)
            if java != expected: raise RuntimeError('Java characterization fixture mismatch')
        if args.executable:
            cpp = subprocess.check_output([args.executable, 'dump'], input=inputs, text=True)
            if cpp != java:
                for n, (c, j) in enumerate(zip(cpp.splitlines(), java.splitlines(), strict=True)):
                    if c != j: raise RuntimeError(f'pair mismatch record {n}: C++ {c}, Java {j}; {inputs.splitlines()[n]}')
        label = 'HOST_MATCH' if args.executable else 'JAVA_CHARACTERIZED'
        print(f'{label} {len(inputs.splitlines())} synthetic pair results, exact bits; recovered full getTone methods; no backgrounds')
        print('PASS DEX 2021 polarity evidence and constructor characterization; NOT Android runtime equivalence')
    verify()


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('--sources', required=True)
    parser.add_argument('--executable')
    parser.add_argument('--generate', action='store_true')
    run(parser.parse_args())
