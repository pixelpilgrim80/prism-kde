#!/usr/bin/env python3
"""Read-only fixture diagnosis; writes only a NEW requested report and /tmp files.

No fixture generation, epsilon, output correction, or changes to the Java oracle.
"""
import argparse
from decimal import Decimal, localcontext
import hashlib
import json
from pathlib import Path
import re
import struct
import subprocess
import sys
import tempfile
sys.dont_write_bytecode = True
from dynamic_contrast_reference import write_host, primitive_corpus, PREFIX

FIELDS = ['tone', 'ratio', 'plus16', 'f', 'f_squared', 'f_cubed', 'y_formula',
          'y_original', 'y_plus5', 'multiply_or_divide', 'candidate_y', 'actual_ratio',
          'ratio_difference', 'lab_input', 'exponent', 'pow', 'lab_original',
          'times116', 'minus16', 'offset', 'result_formula', 'result_original',
          'lighter_original', 'darker_original', 'light_ratio', 'dark_ratio',
          'foreground_original', 'constant_epsilon', 'constant_kappa',
          'constant_004', 'constant_01', 'constant_16', 'constant_116', 'constant_5']
IDS = [4916, 4918, 8085, 8086, 12992, 12994]

JAVA = r'''package com.google.ux.material.libmonet.dynamiccolor;
import java.util.*;
import com.google.ux.material.libmonet.contrast.Contrast;
import com.google.ux.material.libmonet.utils.ColorUtils;
public class Trace {
static volatile double sink;
static double[] compute(double t,double r,boolean dark) {
double plus16=t+16.0,f=plus16/116.0,f2=f*f,f3=f2*f;
double y=f3*100.0,originalY=ColorUtils.yFromLstar(t),plus5=y+5.0;
double operation=dark?plus5/r:plus5*r,candidate=operation-5.0;
double actual=dark?Contrast.ratioOfYs(y,candidate):Contrast.ratioOfYs(candidate,y);
double difference=Math.abs(actual-r),input=candidate/100.0,exponent=0.3333333333333333;
double power=Math.pow(input,exponent),lab=ColorUtils.labF(input),times116=lab*116.0;
double minus16=times116-16.0,offset=dark?-0.4:0.4,formula=minus16+offset;
double original=dark?Contrast.darker(t,r):Contrast.lighter(t,r);
double lighter=Contrast.lighter(t,r),darker=Contrast.darker(t,r);
double light=lighter<0?100:lighter,darkTone=Math.max(0.0,darker);
return new double[]{t,r,plus16,f,f2,f3,y,originalY,plus5,operation,candidate,actual,
difference,input,exponent,power,lab,times116,minus16,offset,formula,original,lighter,darker,
Contrast.ratioOfTones(light,t),Contrast.ratioOfTones(darkTone,t),DynamicColor.foregroundTone(t,r),
0.008856451679035631,903.2962962962963,0.04,0.1,16.0,116.0,5.0};
}
public static void main(String[] args){Scanner s=new Scanner(System.in);
ArrayList<double[]> cases=new ArrayList<>();
while(s.hasNext()){int id=s.nextInt();double t=Double.longBitsToDouble(Long.parseUnsignedLong(s.next()));
double r=Double.longBitsToDouble(Long.parseUnsignedLong(s.next()));int dark=s.nextInt();cases.add(new double[]{id,t,r,dark});}
for(int i=0;i<20000;i++)for(double[] c:cases)sink=compute(c[1],c[2],c[3]!=0)[26];
for(double[] c:cases){double[] a=compute(c[1],c[2],c[3]!=0);System.out.print((int)c[0]);
for(double v:a)System.out.print(" "+Long.toUnsignedString(Double.doubleToRawLongBits(v)));
System.out.println(" "+Long.toUnsignedString(Double.doubleToRawLongBits(StrictMath.pow(a[13],a[14]))));}
}}
'''

CPP = r'''#include "contrast.h"
#include "hct.h"
#include <bit>
#include <cmath>
#include <cfenv>
#include <cstdint>
#include <iostream>
using namespace monet;
int main(){if(std::fegetround()!=FE_TONEAREST)return 2;
int id,dark;std::uint64_t tb,rb;
while(std::cin>>id>>tb>>rb>>dark){double t=std::bit_cast<double>(tb),r=std::bit_cast<double>(rb);
double plus16=t+16.0,f=plus16/116.0,f2=f*f,f3=f2*f,y=f3*100.0;
double originalY=contrast::y_from_tone(t),plus5=y+5.0;
double operation=dark?plus5/r:plus5*r,candidate=operation-5.0;
double actual=dark?contrast::ratio_of_ys(y,candidate):contrast::ratio_of_ys(candidate,y);
double difference=std::abs(actual-r),input=candidate/100.0,exponent=0.3333333333333333;
double power=std::pow(input,exponent),lab=detail::lab_f(input),times116=lab*116.0;
double minus16=times116-16.0,offset=dark?-0.4:0.4,formula=minus16+offset;
double original=dark?contrast::darker(t,r):contrast::lighter(t,r);
double lighter=contrast::lighter(t,r),darker=contrast::darker(t,r);
double light=lighter<0?100:lighter,darkTone=darker>0?darker:0;
double a[]={t,r,plus16,f,f2,f3,y,originalY,plus5,operation,candidate,actual,difference,
input,exponent,power,lab,times116,minus16,offset,formula,original,lighter,darker,
contrast::ratio_of_tones(light,t),contrast::ratio_of_tones(darkTone,t),contrast::foreground_tone(t,r),
0.008856451679035631,903.2962962962963,0.04,0.1,16.0,116.0,5.0};
std::cout<<id;for(double v:a)std::cout<<' '<<std::bit_cast<std::uint64_t>(v);std::cout<<'\n';}}
'''


def decode(bits): return struct.unpack('>d', struct.pack('>Q', int(bits)))[0]


def parse_trace(text, strict=False):
    result = {}
    for line in text.splitlines():
        parts = line.split(); ident = parts[0]; fields = FIELDS + (['strict_pow'] if strict else [])
        if len(parts) != len(fields)+1: raise RuntimeError('invalid trace width')
        result[ident] = dict(zip(fields, map(int, parts[1:]), strict=True))
    return result


def run(args):
    output = Path(args.output)
    if output.exists(): raise RuntimeError('refusing to overwrite diagnosis report')
    fixture = Path(__file__).parent/'fixtures/dynamic-contrast-primitives-java.txt'
    initial_hash = hashlib.sha256(fixture.read_bytes()).hexdigest()
    rows = fixture.read_text().splitlines()
    inputs = ''.join(row.rsplit(' ', 1)[0]+'\n' for row in rows)
    trace_inputs = ''
    for ident in IDS[::2]:
        op, t, r, _ = rows[ident].split()
        trace_inputs += f'{ident} {t} {r} {int(op)==4:d}\n'
    manifest = Path(__file__).parent/'fixtures/dynamic-contrast-sources.sha256'
    hashes = {p:h for h,p in (r.split('  ',1) for r in manifest.read_text().splitlines())}
    base = Path(args.sources)
    def verify():
        for p,h in hashes.items():
            if hashlib.sha256((base/p).read_bytes()).hexdigest()!=h: raise RuntimeError('source changed: '+p)
    def read(p):
        if p not in hashes: raise RuntimeError('unmanifested read: '+p)
        return (base/p).read_text()
    verify()
    with tempfile.TemporaryDirectory(prefix='monet-r3a-trace-') as temp:
        root=Path(temp); write_host(root,read)
        p=root/(PREFIX.replace('.','/')+'dynamiccolor/Trace.java');p.write_text(JAVA)
        subprocess.run(['javac','-d',str(root),*map(str,root.rglob('*.java'))],check=True,capture_output=True)
        def java(mode, cls, text):
            return subprocess.check_output(['java',*mode,'-cp',str(root),PREFIX+'dynamiccolor.'+cls],input=text,text=True)
        if primitive_corpus(lambda text,mode:java([], 'Host', text)) != inputs:
            raise RuntimeError('existing fixture input differs from deterministic corpus')
        cpp_input=root/'trace.cpp';cpp_input.write_text(CPP)
        build=Path(args.build)
        libs=['monet_dynamic_color','monet_palettes','monet_color_selection','monet_quantizer','monet_wallpaper_colors']
        subprocess.run(['c++','-std=c++20','-O0','-ffp-contract=off','-I',str(Path(__file__).resolve().parent.parent/'src'),
                        str(cpp_input),*[str(build/('lib'+lib+'.a')) for lib in libs],'-o',str(root/'trace')],check=True)
        cpp=parse_trace(subprocess.check_output([str(root/'trace')],input=trace_inputs,text=True))
        modes={'default':[], 'interpreted':['-Xint'],
               'no_pow_intrinsic':['-XX:+UnlockDiagnosticVMOptions','-XX:DisableIntrinsic=_dpow']}
        actual=subprocess.check_output([str(build/'dynamic_contrast_tests'),'primitive_dump'],input=inputs,text=True).splitlines()
        expected=[r.rsplit(' ',1)[1] for r in rows]
        report={'fixture_sha256':initial_hash,'source_manifest_sha256':hashlib.sha256(manifest.read_bytes()).hexdigest(),
                'indexing':'zero based','rounding_cpp':'FE_TONEAREST verified','cpp':cpp,'java':{},'corpus_runs':{},'first_difference':{},'high_precision_pow':{}}
        for name, flags in modes.items():
            trace=parse_trace(java([*flags,'-Xbatch'],'Trace',trace_inputs),strict=True)
            report['java'][name]=trace
            out=java(flags,'Host',inputs).splitlines()
            report['corpus_runs'][name]={'cpp_differences':[i for i,(a,b) in enumerate(zip(actual,out,strict=True)) if a!=b],
                                        'fixture_differences':[i for i,(a,b) in enumerate(zip(expected,out,strict=True)) if a!=b]}
        for ident,c in cpp.items():
            j=report['java']['default'][ident]
            report['first_difference'][ident]=next((name for name in FIELDS if c[name]!=j[name]),None)
            if report['first_difference'][ident]!='pow': raise RuntimeError('first divergence is not pow')
            if c['lab_original']!=c['pow'] or j['lab_original']!=j['pow']:
                raise RuntimeError('original labF does not reproduce isolated pow')
            if c['result_original']!=c['result_formula'] or j['result_original']!=j['result_formula']:
                raise RuntimeError('original contrast method differs from traced operation order')
            if any(c[name]!=j[name] for name in FIELDS if name.startswith('constant_')):
                raise RuntimeError('constant bit patterns differ')
            with localcontext() as ctx:
                ctx.prec=180
                x=Decimal.from_float(decode(c['lab_input']))
                exponent=Decimal.from_float(decode(c['exponent']))
                power=(x.ln()*exponent).exp()
                rounded=struct.unpack('>Q',struct.pack('>d',float(power)))[0]
                report['high_precision_pow'][ident]={'decimal_180_digits':str(power), 'rounded_double_bits':rounded}
            # Diagnostic only: propagate the observed Java pow through unchanged
            # downstream arithmetic. No substitution enters the library/tests.
            pow_j=decode(j['pow'])
            replay=((pow_j*116.0)-16.0)+decode(c['offset'])
            report.setdefault('java_pow_downstream_replay',{})[ident]=struct.unpack('>Q',struct.pack('>d',replay))[0]
            if report['java_pow_downstream_replay'][ident]!=j['result_original']:
                raise RuntimeError('Java pow alone does not explain the final result')
        report['decoded_records']={str(i):{'op':int(rows[i].split()[0]),'tone':decode(rows[i].split()[1]),
                                         'ratio':decode(rows[i].split()[2]),'cpp_bits':int(actual[i]),
                                         'java_bits':int(expected[i]),'cpp_value':decode(actual[i]),
                                         'java_value':decode(expected[i])} for i in IDS}
        report['environment']={'java':subprocess.run(['java','-version'],capture_output=True,text=True).stderr,
                               'compiler':subprocess.check_output(['c++','--version'],text=True),
                               'libc':subprocess.check_output(['getconf','GNU_LIBC_VERSION'],text=True)}
        report['cpp_flags']={name:(build/'CMakeFiles'/name/'flags.make').read_text() for name in
                             ('monet_dynamic_color.dir','monet_palettes.dir')}
        objects=[build/'CMakeFiles/monet_palettes.dir/src/hct.cpp.o',
                 build/'CMakeFiles/monet_dynamic_color.dir/src/contrast.cpp.o']
        disassembly=subprocess.check_output(['objdump','-dr','-C',*map(str,objects)],text=True)
        fused=[line for line in disassembly.splitlines() if re.search(r'\bv?fn?m(?:add|sub)',line)]
        if fused: raise RuntimeError('unexpected fused multiply/add instruction')
        begin=disassembly.index('<monet::detail::lab_f(double)>:')
        end=disassembly.index('<monet::detail::y_from_tone(double)>:',begin)
        report['assembly_audit']={'fused_instructions':fused,'lab_f':disassembly[begin:end]}
        for cls in ('java.lang.Math','java.lang.StrictMath'):
            bytecode=subprocess.check_output(['javap','-c',cls],text=True)
            begin=bytecode.index('  public static double pow(double, double);')
            report.setdefault('java_pow_bytecode',{})[cls]=bytecode[begin:bytecode.index('\n\n',begin)]
    verify()
    if hashlib.sha256(fixture.read_bytes()).hexdigest()!=initial_hash: raise RuntimeError('fixture changed')
    output.write_text(json.dumps(report,indent=2)+'\n')
    print(json.dumps({'first_difference':report['first_difference'],'corpus_runs':report['corpus_runs'],
                      'report':str(output)},indent=2))


if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources',required=True);p.add_argument('--build',required=True)
    p.add_argument('--output',required=True);run(p.parse_args())
