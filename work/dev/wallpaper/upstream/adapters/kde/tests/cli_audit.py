#!/usr/bin/env python3
import argparse,configparser,csv,hashlib,json,math,re,subprocess,tempfile
from pathlib import Path
p=argparse.ArgumentParser();p.add_argument('--generator',required=True);p.add_argument('--artifacts',required=True);a=p.parse_args()
def ratio(x,y):
    def lum(rgb):
        def f(v):
            v/=255
            return v/12.92 if v<=.04045 else math.pow((v+.055)/1.055,2.4)
        return .2126*f(rgb[0])+.7152*f(rgb[1])+.0722*f(rgb[2])
    x,y=lum(x),lum(y)
    return (max(x,y)+.05)/(min(x,y)+.05)
with tempfile.TemporaryDirectory(prefix='monet-kde-cli-') as tmp:
    root=Path(tmp);first=root/'one';second=root/'two'
    for out in [first,second]:subprocess.run([a.generator,'--output',str(out)],check=True,capture_output=True,text=True)
    names=sorted(p.name for p in first.iterdir());assert len(names)==6
    for name in names:
        assert (first/name).read_bytes()==(second/name).read_bytes(),name
        assert (first/name).read_bytes()==(Path(a.artifacts)/name).read_bytes(),name
    metadata=json.loads((first/'metadata.json').read_text());assert metadata['variant']=='tonal_spot' and metadata['contrast']==0 and metadata['requested_spec']==metadata['effective_spec']==2025
    lookup={};hashes={};sets=['Window','View','Button','Selection','Tooltip','Complementary','Header']
    for mode in ['Light','Dark']:
        path=first/f'MonetKDE{mode}.colors';c=configparser.ConfigParser(strict=True,interpolation=None);c.optionxform=str;c.read(path)
        groups={f'Colors:{s}{suffix}' for s in sets for suffix in ['','][Inactive']};assert set(c.sections())==groups|{'WM','General','KDE','ColorEffects:Disabled','ColorEffects:Inactive'}
        for group in groups|{'WM'}:
            assert len(c[group])==(4 if group=='WM' else 12)
            for key,value in c[group].items():
                assert re.fullmatch(r'\d{1,3},\d{1,3},\d{1,3}',value)
                rgb=tuple(map(int,value.split(',')));assert all(0<=v<=255 for v in rgb);lookup[mode,group,key]=rgb
        rows=list(csv.DictReader((first/f'mapping-{mode.lower()}.tsv').open(),delimiter='\t'));assert len(rows)==172
        for row in rows:
            assert row['category'] in ['DIRECT','POLICY'] and row['context'] in ['main','opposite']
            assert row['RGB']==','.join(map(str,lookup[mode,row['group'],row['key']]))
        hashes[mode]=hashlib.sha256(path.read_bytes()).hexdigest()
    assert hashes['Light']!=hashes['Dark']
    checks=0
    for row in csv.DictReader((first/'contrast.tsv').open(),delimiter='\t'):
        value=ratio(lookup[row['mode'],row['group'],row['foreground']],lookup[row['mode'],row['group'],row['background']])
        assert value==float(row['ratio']),row
        assert row['result']!='INSUFFICIENT',row
        checks+=1
    for options in [['--spec','2026'],['--variant','cmf'],['--variant','content'],['--seed','fff'],['--seed','100000000'],['--contrast','nan']]:
        bad=root/'bad';result=subprocess.run([a.generator,'--output',str(bad),*options],capture_output=True,text=True)
        assert result.returncode!=0 and not bad.exists(),options
    print(json.dumps({'artifact_hashes':hashes,'RGB_entries':344,'contrast_checks':checks,'determinism':'BYTE_MATCH','unsupported_cli_cases':6}))
