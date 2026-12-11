#!/usr/bin/env python3
"""Narrow R2 source transcription, emitted C++ definitions, never a runtime graph.
Reads original factory/callback fragments. Unsupported syntax fails generation.
"""
import argparse,json,re
from pathlib import Path
from catalog_sources import Sources

FIELDS={'primaryPalette':'primary','secondaryPalette':'secondary','tertiaryPalette':'tertiary','neutralPalette':'neutral','neutralVariantPalette':'neutral_variant','errorPalette':'error','sourceColorHct':'source'}
PROPS={'palette':('palette','const TonalPalette&'),'tone':('base','double'),'background':('background','RolePtr'),'secondBackground':('second','RolePtr'),'toneDeltaPair':('pair','std::optional<Pair>'),'contrastCurve':('curve','std::optional<ContrastCurve>'),'chromaMultiplier':('chroma_multiplier','double'),'opacity':('opacity','std::optional<double>')}

def strip_box(t):
    while 'Double.valueOf(' in t:
        start=t.index('Double.valueOf(');p=start+len('Double.valueOf(');depth=1;end=p
        while depth:
            depth+=(t[end]=='(')-(t[end]==')');end+=1
        t=t[:start]+'('+t[p:end-1]+')'+t[end:]
    return t

def repairs(cls,case,body):
    # See catalog_dex evidence. Only local definite-assignment joins, not formulas.
    if cls=='ColorSpec2021$$ExternalSyntheticLambda3' and case==26:
        body=body.replace('d2 = 75.0d;','dLerp3 = 75.0d;')
    if cls in ['ColorSpec2021$$ExternalSyntheticLambda3','ColorSpec2021$$ExternalSyntheticLambda1','ColorSpec2021$$ExternalSyntheticLambda13'] and case in ({'ColorSpec2021$$ExternalSyntheticLambda3':[13],'ColorSpec2021$$ExternalSyntheticLambda1':[13,20],'ColorSpec2021$$ExternalSyntheticLambda13':[24]}[cls]):
        if 'dLerp = d;' in body:
            left,right=body.rsplit('dLerp = d;',1);body=left+'dLerp2 = d;'+right
        body=body.replace('dLerp3 = d2;\n                            }\n                        }\n                        dLerp3 = dLerp4;', 'dLerp4 = d2;\n                            }\n                        }\n                        dLerp3 = dLerp4;')
    if cls=='ColorSpec2021$$ExternalSyntheticLambda6' and case==19:
        body=body.replace('d = 0.0d;','dLerp2 = 0.0d;')
    if cls=='ColorSpec2021$$ExternalSyntheticLambda11' and case==13:
        body=body.replace('''} else {
                            d = d4;
                        }''','''} else {
                            d = d4;
                            break;
                        }''')
    if cls=='ColorSpec2025$$ExternalSyntheticLambda2' and case==4:
        body=body.replace('''d = 88.0d;
                    }''','''d = 88.0d;
                    } else { d = d2; }''')
    return body

def translate(cb,prop,methods):
    body=repairs(cb['class'],cb['case'],cb['body'])
    pre=cb['preamble'].split('{',1)[1]
    pre=re.sub(r'int i = this.\$r8\$classId;','',pre)
    # Keep preamble declarations needed by the selected case only.
    decls=re.findall(r'[^;]+;',pre);kept=[]
    for decl in decls:
        names=re.findall(r'\b(\w+)\s*(?:=[^;]+)?;',decl)
        if names and re.search(r'\b'+names[-1]+r'\b',body):kept.append(decl)
    t='\n'.join(kept)+'\n'+body
    t=re.sub(r'ColorSpec\d+ \w+ = this.f\$0;','',t)
    # Palette/base/resolved requests remain distinct.
    for method,name in methods.items():
        t=re.sub(r'\(\(Double\) \w+\.'+method+r'\(\).tone.apply\((\w+)\)\).doubleValue\(\)',lambda m:f'base_tone("{name}", {m[1]})',t)
        t=re.sub(r'\w+\.'+method+r'\(\).getTone\((\w+)\)',lambda m:f'resolved("{name}", {m[1]})',t)
        t=re.sub(r'ColorSpecs.get\((\w+).specVersion\).getTone\(\1, \w+\.'+method+r'\(\)\)',lambda m:f'resolved("{name}", {m[1]})',t)
    # Pair constructors: original legacy delta=10 and constrained stayTogether=true.
    def pair(m):
        args=m[1].split(', ')
        if len(args)==4:args=[*args[:2],'10.0',args[2],args[3],'DeltaConstraint::exact']
        else:args=[*args[:4],'true',args[4]]
        return 'Pair{'+', '.join(args)+'}'
    t=re.sub(r'new ToneDeltaPair\(([^;]+)\)',pair,t)
    t=t.replace('this.f$0.highestSurface((DynamicScheme) obj)','highest(s)')
    t=re.sub(r'\w+.highestSurface\(\(DynamicScheme\) obj\)','highest(s)',t)
    for method,name in methods.items():
        t=re.sub(r'(?:this.f\$0|colorSpec\w*)\.'+method+r'\(\)',f'catalog_role("{name}", s.effective_spec)',t)
    t=t.replace('DynamicScheme.from(', 'from_scheme(')
    t=t.replace('DynamicScheme.Platform','Platform').replace('Variant.','Variant::').replace('Platform.','Platform::')
    t=t.replace('ToneDeltaPair.DeltaConstraint.','DeltaConstraint::').replace('TonePolarity.','TonePolarity::')
    for n in ['MONOCHROME','NEUTRAL','TONAL_SPOT','VIBRANT','EXPRESSIVE','FIDELITY','CONTENT','RAINBOW','FRUIT_SALAD','CMF','PHONE','WATCH','DARKER','LIGHTER','RELATIVE_LIGHTER','RELATIVE_DARKER','NEARER','FARTHER','EXACT']:
        t=t.replace('::'+n,'::'+n.lower())
    t=re.sub(r'(?<![\w])\(\(DynamicScheme\) obj\)', 's',t)
    t=t.replace('(DynamicScheme) obj','s')
    t=re.sub(r'DynamicScheme (\w+) = s;',r'const auto& \1 = s;',t)
    t=re.sub(r'DynamicScheme (\w+) = from_scheme\(',r'auto \1 = from_scheme(',t)
    t=re.sub(r'DynamicColor (\w+);',r'RolePtr \1;',t)
    t=re.sub(r'(\w+).getTone\((\w+)\)',r'resolve_tone(*\1,\2)',t)
    t=re.sub(r'(\d+\.\d+)d\b',r'\1',t)
    t=t.replace('boolean ','bool ').replace('Double.valueOf','Double.valueOf')
    t=strip_box(t)
    for field,new in FIELDS.items():t=t.replace('.'+field,'.'+new)
    t=re.sub(r'(\w+)\.(isDark|contrastLevel|variant|platform|f121platform)',lambda m:m[1]+'.input.'+{'isDark':'dark','contrastLevel':'contrast','variant':'variant','platform':'platform','f121platform':'platform'}[m[2]],t)
    # Properties of palettes have accessors; source HCT retains fields.
    t=re.sub(r'(\b(?:tonalPalette\w*|\w+\.(?:primary|secondary|tertiary|neutral|neutral_variant|error)))\.(hue|chroma)\b',r'\1.\2()',t)
    t=t.replace('.keyColor.tone','.key_color().tone').replace('.getHct(','.get_hct(')
    t=t.replace('TonalPalette tonalPalette','const auto& tonalPalette')
    t=t.replace('Hct.from(', 'hct_at(').replace('Hct.isYellow(', 'detail::is_yellow(').replace('Hct.isCyan(', 'is_cyan(')
    t=t.replace('ColorSpec2021.isMonochrome(', 'is_mono(').replace('ColorSpec2021.isFidelity(', 'is_fidelity(')
    t=t.replace('ColorSpec2025.tMaxC(', 't_max_c(').replace('ColorSpec2025.tMinC(', 't_min_c(').replace('ColorSpec2025.getContrastCurve(', 'curve25(')
    t=t.replace('DynamicColor.foregroundTone(', 'contrast::foreground_tone(').replace('DislikeAnalyzer.fixIfDisliked(', 'detail::fix_disliked(')
    t=t.replace('Math.abs(', 'std::abs(').replace('Math.max(', 'std::max(').replace('MathUtils.lerp(', 'lerp(')
    t=t.replace('new ContrastCurve(', 'ContrastCurve{');t=re.sub(r'(ContrastCurve\{[^;]+)\)',r'\1}',t)
    t=t.replace('return null;', 'return {};' if prop in ['background','secondBackground'] else 'return std::nullopt;')
    # Source preambles can reference obj via a scheme variable implicitly.
    if re.search(r'\bdynamicScheme\b',t) and not re.search(r'(?:auto&|auto) dynamicScheme =',t):t='const auto& dynamicScheme = s;\n'+t
    # Resolve unused declarations after translation conservatively.
    lines=[]
    for line in t.splitlines():
        m=re.fullmatch(r'\s*(?:double|Variant|Platform|const auto&) (\w+)(?: = .*?)?;',line)
        if m and len(re.findall(r'\b'+m[1]+r'\b',t))==1:continue
        line=re.sub(r'^(\s*)(double|Variant|Platform|bool|const auto&|RolePtr) ',r'\1[[maybe_unused]] \2 ',line)
        lines.append(line.strip())
    return '\n'.join(lines)

def generate(base):
    sources=Sources(base);inv=sources.inventory();methods={r['method']:n for n,r in inv['2025'].items() if r['method']}
    parts=['// R2: source-transcribed definitions; see tests/generate_catalog.py and inventory.json.\n#include "semantic_catalog.h"\n#include "catalog_helpers.h"\nnamespace monet::integration {\nnamespace {\nusing namespace catalog_helpers;']
    for version in ['2021','2025']:
        for name,r in inv[version].items():
            ident=version+'_'+name
            parts.append(f'RolePtr role_{ident}() {{')
            if r['alias']:
                parts.append(f'auto r=std::make_shared<Role>(*catalog_role("{methods[r["alias"]]}", SpecVersion::spec_{version})); r->name="{name}"; return r; }}');continue
            parts.append(f'auto r=std::make_shared<Role>(); r->name="{name}";r->is_background={str(r["isBackground"]).lower()};')
            for prop,(field,ret) in PROPS.items():
                cb=r[prop]
                if not cb:continue
                parts.append(f'// {cb["class"]} case {cb["case"]}: {prop}\nr->{field}=[]([[maybe_unused]] const PaletteSet& s)->{ret} {{\n'+translate(cb,prop,methods)+'\n};')
            if not r['tone']:
                parts.append('r->base=[](const PaletteSet& s) {auto r=catalog_role("'+name+'",s.effective_spec);if(r->background && r->background(s))return resolve_tone(*r->background(s),s);return 50.;};')
            parts.append('return r;\n}')
    parts.append('}\nRolePtr catalog_role(std::string_view n,SpecVersion v) {')
    for version in ['2021','2025']:
        parts.append(f'if(v==SpecVersion::spec_{version}) {{')
        for n in inv[version]:parts.append(f'if(n=="{n}")return role_{version}_{n}();')
        parts.append('}')
    parts.append('throw engine::Unsupported("role unavailable for effective spec");}\nstd::vector<std::string_view> catalog_names(SpecVersion v) {')
    for version in ['2021','2025','2026']:
        parts.append(f'if(v==SpecVersion::spec_{version}) return {{'+','.join('"'+n+'"' for n in inv[version])+'};')
    parts.append('return {};\n}\n}')
    Path('src/semantic_catalog.cpp').write_text('\n'.join(parts)+'\n')
    return sources,inv
if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources',required=True);p.add_argument('--inventory');a=p.parse_args();sources,inv=generate(a.sources)
    if a.inventory:Path(a.inventory).write_text(json.dumps(inv,indent=2))
