#!/usr/bin/env python3
"""Structural comparison only. C++ never executes a tone/background callback."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess
import sys
import tempfile
sys.dont_write_bytecode=True
from dynamic_contrast_reference import write_host, PREFIX
F=Path(__file__).parent/'fixtures'/'dynamic-role-identity-r3e2a'
W='w1f-corner-closure/SystemUITitan/sources/com/google/ux/material/libmonet/dynamiccolor/'
DESIGN={
 'registry_scoped_integer_tokens':'Tokens are process-local and never persist memory addresses.',
 'caller_assigned_keys':'Instance keys are explicit; registry insertion order has no role semantics.',
 'duplicate_unknown_foreign_errors':'C++ validation protocol; Java has no corresponding RoleRegistry.',
 'immutable_definition_snapshot':'Registration copies metadata; no definition replacement or removal.',
 'immutable_context_snapshot':'Context creation copies SchemeData; aliases retain the same context identity.',
 'request_values':'Independent requests own diagnostics and share immutable context data, without execution.',
 'metadata_binding_keys':'Opaque closure identities carry no executable body.',
 'sorted_override_thresholds':'Greatest applicable threshold wins, regardless of metadata construction order.',
 'standalone_scheme_subset':'Source ARGB, mode, contrast, variant, platform, palette revision; no PaletteSet adapter.'}
UNVERIFIED={
 'callback_results':'C++ has no callback evaluator or getTone; Java numeric observations are not C++ parity.',
 'whole_scheme':'Full DynamicScheme construction/downgrade, HCT and palette references are outside this module.',
 'global_catalog':'Logical catalog keys, graph resolution, cycles and production callback bindings are not instantiated.',
 'cross_process_identity':'Tokens are not persistent IDs or serialized identity claims.',
 'concurrent_registry_access':'Atomic token issuance does not qualify concurrent registry mutation.'}

def run(args):
    record_path=F/'comparison.json'
    if args.capture and record_path.exists():raise RuntimeError('refusing to overwrite structural evidence')
    if args.sources:
        base=Path(args.sources);hashes={p:h for h,p in (s.split('  ',1) for s in (F/'sources.sha256').read_text().splitlines())}
        def verify():
            for p,h in hashes.items():
                if hashlib.sha256((base/p).read_bytes()).hexdigest()!=h:raise RuntimeError('source changed '+p)
        def read(p):
            if p not in hashes:raise RuntimeError('unmanifested source '+p)
            return (base/p).read_text()
        verify()
        # Source-level check of the identity semantics not replaced by a schema stub.
        dynamic=read('v18.43-spec2025-final-role-closure/classes/DynamicColor.java')
        scheme=read('v18.43-spec2025-final-role-closure/classes/DynamicScheme.java')
        for text in (dynamic,scheme):
            if 'boolean equals(' in text or 'int hashCode(' in text:raise RuntimeError('identity override requires renewed audit')
        with tempfile.TemporaryDirectory(prefix='monet-e2a-java-') as temp:
            root=Path(temp);write_host(root,read)
            p=root/(PREFIX.replace('.','/')+'dynamiccolor/DynamicColor.java');s=p.read_text()
            p.write_text(s[:-1]+'''public Function palette,opacity,chromaMultiplier;
public static class Builder {public Function palette,tone,chromaMultiplier,background,secondBackground,contrastCurve,toneDeltaPair,opacity;}
}''')
            p=root/(PREFIX.replace('.','/')+'palettes/TonalPalette.java');p.parent.mkdir(parents=True,exist_ok=True);p.write_text('package '+PREFIX+'palettes;public class TonalPalette {}')
            p=root/(PREFIX.replace('.','/')+'dynamiccolor/DynamicColor$Builder$$ExternalSyntheticLambda0.java');p.write_text(read(W+'DynamicColor$Builder$$ExternalSyntheticLambda0.java'))
            (p.parent/'IdentityProbe.java').write_text((F/'IdentityProbe.java').read_text())
            c=subprocess.run(['javac','-d',str(root),*map(str,root.rglob('*.java'))],capture_output=True,text=True)
            if c.returncode:raise RuntimeError(c.stderr)
            runs=[subprocess.check_output(['java',*flags,'-cp',str(root),PREFIX+'dynamiccolor.IdentityProbe'],text=True,timeout=30) for flags in ([],['-Xint'])]
            if runs[0]!=runs[1]:raise RuntimeError('structural observation changed across Java modes')
        verify()
        java=dict(line.split(' ',1) for line in runs[0].splitlines())
    else:
        if args.capture:raise RuntimeError('capture requires original Java')
        java=json.loads(record_path.read_text())['java_observations']
    cpp=dict(line.split(' ',1) for line in subprocess.check_output([args.executable,'comparable'],text=True).splitlines())
    reference={k:v for k,v in java.items() if not k.startswith('OBS_')}
    if set(cpp)!=set(reference):raise RuntimeError('structural case set changed')
    matches={k:{'classification':'REFERENCE_MATCH' if cpp[k]==reference[k] else 'MISMATCH','cpp':cpp[k],'java':reference[k]} for k in sorted(reference)}
    record={'scope':'observable structural distinctions, no numeric callback evaluation in C++',
            'java_observations':java,'reference_comparisons':matches,'design_choices':{k:{'classification':'DESIGN_CHOICE','description':v} for k,v in DESIGN.items()},
            'unverified':{k:{'classification':'UNVERIFIED','description':v} for k,v in UNVERIFIED.items()}}
    if any(v['classification']=='MISMATCH' for v in matches.values()):raise RuntimeError('MISMATCH '+json.dumps(matches))
    if args.capture:record_path.write_text(json.dumps(record,indent=2,sort_keys=True)+'\n')
    elif json.loads(record_path.read_text())!=record:raise RuntimeError('structural characterization changed; investigate without overwriting')
    print(json.dumps({'REFERENCE_MATCH':len(matches),'DESIGN_CHOICE':len(DESIGN),'UNVERIFIED':len(UNVERIFIED),'MISMATCH':0}))
    print('Structural properties only; no chromatic equivalence or callback-result claim.')

if __name__=='__main__':
    p=argparse.ArgumentParser();p.add_argument('--sources');p.add_argument('--executable',required=True);p.add_argument('--capture',action='store_true');run(p.parse_args())
