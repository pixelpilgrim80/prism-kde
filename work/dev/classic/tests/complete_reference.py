#!/usr/bin/env python3
"""R2 Java host: independent seed recipes + recovered catalog/getTone/getHct.
HCT inverse is the explicitly identified prior host reconstruction, never ART.
"""
import argparse,hashlib,json,re,subprocess,tempfile,sys
from pathlib import Path
sys.dont_write_bytecode=True
from selection_reference import member
from catalog_sources import Sources, W, PROPS
from generate_catalog import repairs
from catalog_dex import method_code, surface_tone, SURFACES, verify_repairs
P='com.google.ux.material.libmonet.'
def build_host(root,source):
    read=source.read
    prefix=P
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
    inv=source.inventory()
    # Extend already compiled palette scaffolding with original role methods.
    closure43='v18.43-spec2025-final-role-closure/classes/'
    imports='import java.util.*;import java.util.function.*;import java.lang.invoke.VarHandle;import com.google.ux.material.libmonet.hct.Hct;import com.google.ux.material.libmonet.palettes.TonalPalette;import com.google.ux.material.libmonet.contrast.Contrast;import com.google.ux.material.libmonet.utils.MathUtils;import com.google.ux.material.libmonet.dislike.DislikeAnalyzer;'
    for version in [2021,2025]:
        path=root/((P+'dynamiccolor.ColorSpec'+str(version)).replace('.','/')+'.java')
        text=path.read_text();point=text.rfind('}')
        extra=''
        original=source.read('v18.23-cam-neutral500-closure/sources/Monet-ColorSpec'+str(version)+'.java')
        for r in inv[str(version)].values():
            if r['defined_in']!=version:continue
            extra+=r['factory_body']+'\n'
        if version==2021:
            extra+=member(original,'public static boolean isFidelity(')+member(original,'public static boolean isMonochrome(')+member(original,'public final DynamicColor highestSurface(')
        else:
            for sig in ['public static double findBestToneForChroma(','public static ContrastCurve getContrastCurve(','public static double tMaxC(TonalPalette tonalPalette,','public static double tMaxC(TonalPalette tonalPalette)','public static double tMinC(']:extra+=member(original,sig)
        for result in ['double','Hct']:
            sig='public '+('final ' if version==2025 else '')+result+' '+('getTone(' if result=='double' else 'getHct(')
            extra+=member(source.read(closure43+f'ColorSpec{version}.java'),sig)
        path.write_text(text[:point]+extra+text[point:])
        text=path.read_text().replace('import java.util.*;','import java.util.*;'+imports)
        path.write_text(text)
    scheme_path=root/((P+'dynamiccolor.DynamicScheme').replace('.','/')+'.java')
    text=scheme_path.read_text();scheme_path.write_text(text[:-1]+member(source.read('v18.18-monet-framework-closure/sources/DynamicScheme.java'),'public static DynamicScheme from(')+text[-1:])
    # Full selected callback bodies, kept separate from C++ transcription.
    used={}
    for version in ['2021','2025']:
        for r in inv[version].values():
            for prop in PROPS:
                cb=r[prop]
                if cb:used.setdefault(cb['class'],{})[cb['case']]=cb
    for cls,cases in used.items():
        first=next(iter(cases.values()));original=source.read(first['path'])
        fields=''
        match=re.search(r'public /\* synthetic \*/ (ColorSpec\d+) f\$0;',original)
        if match:fields='public '+match[1]+' f$0;'
        pre=first['preamble'].split('{',1)[1]
        cases_body=''.join('case '+str(index)+':\n'+repairs(cls,index,cb['body'])+'\n' for index,cb in cases.items())
        text='package '+P+'dynamiccolor;'+imports+'public class '+cls+' implements Function {public int $r8$classId;'+fields+'public '+cls+'(int i){$r8$classId=i;} public Object apply(Object obj){'+pre+'switch($r8$classId){'+cases_body+'default:throw new AssertionError("unused callback");}}}'
        write(P+'dynamiccolor.'+cls,text)
    # Scheme field name differs across decompiler views, same original field.
    for path in root.rglob('*.java'):
        text=path.read_text().replace('.platform','.f121platform');path.write_text(text)
    hpath=root/((P+'hct.Hct').replace('.','/')+'.java');text=hpath.read_text();hsource=source.read(numeric+'Monet-Hct.java');hpath.write_text(text[:-2]+member(hsource,'public static boolean isCyan(')+text[-2:])
    write(P+'contrast.Contrast',source.read(w1+P.replace('.','/')+'contrast/Contrast.java'))
    write(P+'dynamiccolor.ContrastCurve',source.read(closure43+'ContrastCurve.java'))
    write(P+'dynamiccolor.TonePolarity','package '+P+'dynamiccolor;public enum TonePolarity{DARKER,LIGHTER,RELATIVE_DARKER,RELATIVE_LIGHTER,NEARER,FARTHER}')
    original=source.read(W+'ToneDeltaPair.java')
    write(P+'dynamiccolor.ToneDeltaPair','package '+P+'''dynamiccolor;public class ToneDeltaPair{
public enum DeltaConstraint{EXACT,NEARER,FARTHER}public DynamicColor roleA,roleB;public double delta;public TonePolarity polarity;public boolean stayTogether;public DeltaConstraint constraint;
'''+member(original,'public ToneDeltaPair(DynamicColor dynamicColor, DynamicColor dynamicColor2, TonePolarity')+member(original,'public ToneDeltaPair(DynamicColor dynamicColor, DynamicColor dynamicColor2, double')+'}')
    original=source.read(closure43+'DynamicColor.java')
    extend=member(original,'public final Builder extendSpecVersion(')
    # Unreachable error-formatting outlines are not part of the color oracle.
    begin=extend.index('            Builder builder = new Builder();')
    extend=extend[:extend.index('{')+1]+'String str3=this.name;boolean z2=this.isBackground;'+extend[begin:]
    java='package '+P+'dynamiccolor;'+imports+'''public class DynamicColor {
public Function palette,tone,chromaMultiplier,background,secondBackground,contrastCurve,toneDeltaPair,opacity;
public String name;public boolean isBackground;public HashMap hctCache=new HashMap();
public static class Builder{
public Function palette,tone,chromaMultiplier,background,secondBackground,contrastCurve,toneDeltaPair,opacity;
public String name;public boolean isBackground;
public DynamicColor build(){Function base=tone;
if(base==null){if(background==null)base=z->50.0;else{Function bg=background;base=z->bg.apply(z)!=null?((DynamicColor)bg.apply(z)).getTone((DynamicScheme)z):50.0;}}
return new DynamicColor(name,palette,base,isBackground,chromaMultiplier,background,secondBackground,contrastCurve,toneDeltaPair,opacity);}
'''+extend+'}'+member(original,'public DynamicColor(String str,')+member(original,'public final Builder toBuilder(')+member(original,'public static double foregroundTone(')+member(original,'public static boolean tonePrefersLightForeground(')+member(original,'public final double getTone(')+member(original,'public final int getArgb(')+'}'
    write(P+'dynamiccolor.DynamicColor',java)
    write(P+'dynamiccolor.DynamicColor$Builder$$ExternalSyntheticLambda0',source.read(W+'DynamicColor$Builder$$ExternalSyntheticLambda0.java'))
    # Supplier roles not declared on ColorSpec; original lambda references.
    extras={n:r for n,r in inv['2021'].items() if r['defined_in']=='supplier'}
    suppliers='public static DynamicColor extra(String name){switch(name){'
    for name,r in extras.items():suppliers+='case "'+name+'":{'+r['factory_body']+'}'
    suppliers+='default:throw new AssertionError(name);}}'
    dispatch='public static DynamicColor role(String n){switch(n){'
    for name,r in inv['2025'].items():
        if r['method']:dispatch+='case "'+name+'":return factory.'+r['method']+'();'
        else:dispatch+='case "'+name+'":return extra(n);'
    dispatch+='default:throw new AssertionError(n);}}'
    names={v:list(r) for v,r in inv.items()}
    arrays='static String[] names(int version){return version==0?new String[]{'+','.join('"'+n+'"' for n in names['2021'])+'}:new String[]{'+','.join('"'+n+'"' for n in names['2025'])+'};}'
    write('CompleteHost',imports+'import '+P+'''dynamiccolor.*;
public class CompleteHost {
static ColorSpec2026 factory=new ColorSpec2026();
'''+suppliers+dispatch+arrays+'''
public static void main(String[]args){Scanner in=new Scanner(System.in);while(in.hasNext()){
long argb=in.nextLong();int variant=in.nextInt(),requested=in.nextInt(),dark=in.nextInt();double contrast=in.nextDouble();
Variant v=Variant.values()[variant];Hct seed=new Hct((int)argb);ColorSpec$SpecVersion req=ColorSpec$SpecVersion.values()[requested];ColorSpec2021 spec=ColorSpecs.get(req);
DynamicScheme s=new DynamicScheme(List.of(seed),v,dark!=0,contrast,DynamicScheme.Platform.PHONE,req,spec.getPrimaryPalette(v,seed,dark!=0,contrast),spec.getSecondaryPalette(v,seed,dark!=0,contrast),spec.getTertiaryPalette(v,seed,dark!=0,contrast),spec.getNeutralPalette(v,seed,dark!=0,contrast),spec.getNeutralVariantPalette(v,seed,dark!=0,contrast),spec.getErrorPalette(v,seed,dark!=0,contrast));
for(String name:names(s.specVersion.ordinal())){
DynamicColor r=role(name);double tone=r.getTone(s);int color=r.getArgb(s);
System.out.println(argb+" "+variant+" "+requested+" "+dark+" "+Long.toUnsignedString(Double.doubleToRawLongBits(contrast))+" "+name+" "+s.specVersion.ordinal()+" "+Long.toUnsignedString(Double.doubleToRawLongBits(tone))+" "+Integer.toUnsignedString(color));
}}}}''')
    write('ArgbProbe',imports+'import '+P+'''dynamiccolor.*;public class ArgbProbe {
public static void main(String[]args){for(int version=0;version<3;version++)for(int kind=0;kind<3;kind++){
Hct seed=new Hct(0xffb8ff00);ColorSpec2021 spec=new ColorSpec2021();Variant v=Variant.TONAL_SPOT;
DynamicScheme s=new DynamicScheme(List.of(seed),v,false,0,DynamicScheme.Platform.PHONE,ColorSpec$SpecVersion.SPEC_2021,spec.getPrimaryPalette(v,seed,false,0),spec.getSecondaryPalette(v,seed,false,0),spec.getTertiaryPalette(v,seed,false,0),spec.getNeutralPalette(v,seed,false,0),spec.getNeutralVariantPalette(v,seed,false,0),spec.getErrorPalette(v,seed,false,0));
s.specVersion=ColorSpec$SpecVersion.values()[version];StringBuilder log=new StringBuilder();final int k=kind;
DynamicColor r=new DynamicColor("probe",z->{log.append("palette,");return s.neutralPalette;},z->{log.append("base,");return 99.;},false,z->{log.append("multiplier,");return k==1?1.:1.5;},null,null,null,z->{log.append("pair,");return null;},z->{log.append("opacity,");return k==2?null:.2;});
int color=r.getArgb(s);System.out.println(version+" "+kind+" "+Integer.toUnsignedString(color)+" "+log);
}}}''')
    return inv

def run(a):
    source=Sources(a.sources)
    with tempfile.TemporaryDirectory(prefix='monet-r2-java-') as tmp:
        root=Path(tmp);inv=build_host(root,source)
        result=subprocess.run(['javac','-d',str(root/'classes'),*map(str,root.rglob('*.java'))],capture_output=True,text=True)
        if result.returncode:raise RuntimeError(result.stderr)
        probe_native=subprocess.check_output([a.executable,'argb_probe'],text=True).splitlines()
        probe_java=subprocess.check_output(['java','-cp',str(root/'classes'),'ArgbProbe'],text=True).splitlines()
        if probe_native!=probe_java:raise RuntimeError('ARGB callback/order mismatch '+str(list(zip(probe_native,probe_java))))
        rows=[]
        for seed in [0xff4285f4,0xff000000,0xffffffff,0xffffcc00,0xff123456,0xffff0000,0xff00ffff,0xff00ff00]:
            for v in [0,1,2,3,4,5,7,8]:
                for version in range(3):
                    for dark in range(2):
                        for c in [-1.,-.5,0.,.25,.5,1.]:rows.append(f'{seed} {v} {version} {dark} {c}')
        dex_path='v18.41a-spec2026-lambda-direct/classes3.dex'
        dex=(source.base/dex_path).read_bytes();source.hashes[dex_path]=hashlib.sha256(dex).hexdigest()
        dex_repairs=verify_repairs(dex)
        methods={n:method_code(dex,f'ColorSpec2021$$ExternalSyntheticLambda{n}') for n,_ in SURFACES.values()}
        inputs='\n'.join(rows)+'\n'
        if a.small:inputs='4282549748 2 0 0 0\n4282549748 2 1 0 0\n'
        native=subprocess.run([a.executable,'dump'],input=inputs,capture_output=True,text=True,check=True,timeout=300).stdout.splitlines()
        host=subprocess.run(['java','-cp',str(root/'classes'),'CompleteHost'],input=inputs,capture_output=True,text=True,timeout=300)
        if host.returncode:raise RuntimeError(host.stderr)
        expected=host.stdout.splitlines()
        if len(native)!=len(expected):raise RuntimeError(f'count: {len(native)} != {len(expected)}')
        import struct
        dex_checks=0
        for row in native:
            fields=row.split();name=fields[5]
            if fields[6]=='0' and name in SURFACES:
                n,case=SURFACES[name];level=struct.unpack('>d',struct.pack('>Q',int(fields[4])))[0]
                tone=surface_tone(methods[n],case,fields[3]=='1',level)
                bits=str(struct.unpack('>Q',struct.pack('>d',tone))[0])
                if fields[7]!=bits:raise RuntimeError('DEX surface mismatch '+row+' DEX='+bits)
                dex_checks+=1
        differences=[{'index':i,'native':x,'host':y} for i,(x,y) in enumerate(zip(native,expected)) if x!=y]
        result={'ARGB_callback_HOST_MATCH':len(probe_native),'decision_divergences_in_ARGB_callback_probes':0,'catalog_branch_trace_coverage':'not exhaustive; numeric equality alone is not branch parity','DEX_surface_checks':dex_checks,'DEX_repairs':dex_repairs,'records':len(native),'HOST_MATCH':len(native)-len(differences),'differences':differences,'excluded':['Content','CMF/effective 2026','WATCH','Android ART'],'scope':'independent seed/palette recipes + recovered role callbacks/getTone/getHct; reconstructed host HCT inverse; not ART'}
        if a.output:
            Path(str(a.output)+'.sources.sha256').write_text(''.join(f'{h}  {p}\n' for p,h in sorted(source.hashes.items())))
            Path(a.output).write_text(json.dumps(result,indent=2))
        print(json.dumps(dict(result,differences=differences[:10])))
        if differences:raise SystemExit(1)
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources',required=True);p.add_argument('--executable',required=True);p.add_argument('--small',action='store_true');p.add_argument('--output');run(p.parse_args())
