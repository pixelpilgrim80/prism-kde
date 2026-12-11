#!/usr/bin/env python3
"""Single R7 integration battery; no installation, real session or reference writes."""
import gzip
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tarfile
import tempfile
ROOT=Path(__file__).resolve().parents[3]
OUT=ROOT/'dist/monet-kde-r7'
EVIDENCE=OUT/'evidence'
sys.path.insert(0,str(ROOT/'adapters/wallpaper/tests'))
sys.path.insert(0,str(ROOT/'controllers/theme/tests'))
from private_bus import private_bus
from r7_study import isolated
from r4_integration import png

def sha(path):return hashlib.sha256(path.read_bytes()).hexdigest()
def command(name,args,**kw):
    with (EVIDENCE/(name+'.log')).open('w') as log:
        result=subprocess.run(list(map(str,args)),stdout=log,stderr=subprocess.STDOUT,**kw)
    if result.returncode:raise RuntimeError(name+' failed; see '+str(EVIDENCE/(name+'.log')))

def package():
    directory=OUT/'controller';directory.mkdir(exist_ok=True)
    prefix='monet-kde-theme-controller-0.4.0';archive=directory/(prefix+'.tar.gz')
    source=ROOT/'controllers/theme'
    with tarfile.open(archive,'w:gz') as tar:
        for path in sorted(source.rglob('*')):
            if path.is_file() and '__pycache__' not in path.parts:
                tar.add(path,arcname=str(Path(prefix)/path.relative_to(source)),recursive=False)
    (directory/'PKGBUILD').write_text((source/'packaging/PKGBUILD').read_text().replace("sha256sums=('SKIP')", "sha256sums=('"+sha(archive)+"')"))
    dependencies=['python','qt6-base','kconfig','kcolorscheme','plasma-workspace','cmake','gcc','monet-kde-core=0.1.0-1','monet-kde-colors=0.1.0-1']
    command('dependencies',['pacman','-T',*dependencies])
    wallpaper=next((ROOT/'dist/monet-kde-r6.1/wallpaper').glob('*.pkg.tar.zst'))
    assert subprocess.check_output(['pacman','-Qp',str(wallpaper)],text=True).strip()=='monet-kde-wallpaper 0.1.0-6'
    # The required wallpaper archive is tested extracted, never installed.
    # All other dependencies are checked explicitly above; no -s or -i.
    command('makepkg',['makepkg','--force','--nodeps','--config',ROOT/'packaging/arch/makepkg-local.conf'],cwd=directory)
    pkg=next(directory.glob('*.pkg.tar.zst'))
    return pkg,wallpaper

def verify_package(pkg,wallpaper):
    with tempfile.TemporaryDirectory(prefix='monet-r7-package-') as tmp,private_bus() as bus:
        root=Path(tmp);stage=root/'stage';stage.mkdir();env=isolated(root,bus)
        members=subprocess.check_output(['bsdtar','-tf',str(pkg)],text=True).splitlines()
        info=subprocess.check_output(['bsdtar','-xOf',str(pkg),'.PKGINFO'],text=True)
        assert 'pkgver = 0.4.0-2\n' in info and 'depend = monet-kde-wallpaper>=0.1.0-6\n' in info
        assert all(not Path(x).is_absolute() and '..' not in Path(x).parts for x in members)
        assert not any('libalpm/hooks/' in x or 'autostart/' in x or x=='.INSTALL' for x in members)
        subprocess.run(['bsdtar','-xf',str(pkg),'-C',str(stage)],check=True)
        subprocess.run(['bsdtar','-xf',str(wallpaper),'-C',str(stage)],check=True)
        mtree=gzip.decompress(subprocess.check_output(['bsdtar','-xOf',str(pkg),'.MTREE'])).decode();verified=[]
        for line in mtree.splitlines():
            if not line.startswith('./usr/'):continue
            fields=line.split();values=dict(x.split('=',1) for x in fields[1:] if '=' in x)
            if 'sha256digest' in values:
                p=stage/fields[0];assert sha(p)==values['sha256digest'];verified.append(fields[0])
        module=stage/'usr/lib/monet-kde-theme-controller'
        for name in ['controller.py','native.py','automatic.py','transaction.py']:
            assert (module/name).read_bytes()==(ROOT/'controllers/theme'/name).read_bytes()
        assert (stage/'usr/share/doc/monet-kde-theme-controller/README.md').read_bytes()==(ROOT/'controllers/theme/README.md').read_bytes()
        assert (stage/'usr/lib/systemd/user/monet-kde@.service').read_bytes()==(ROOT/'controllers/theme/packaging/monet-kde@.service').read_bytes()
        binary=module/'monet-kde-session-probe'
        link=subprocess.run(['ldd','-r',str(binary)],capture_output=True,text=True)
        assert link.returncode==0 and 'not found' not in link.stdout+link.stderr and 'undefined symbol' not in link.stdout+link.stderr
        (EVIDENCE/'package-linkage.txt').write_text(link.stdout+link.stderr)
        elf=subprocess.check_output(['readelf','-d',str(binary)],text=True);assert 'RPATH' not in elf and 'RUNPATH' not in elf
        (EVIDENCE/'package-readelf.txt').write_text(elf)
        cli=stage/'usr/bin/monet-kde-theme-controller';publisher=stage/'usr/bin/monet-kde-wallpaper'
        paths={}
        for name,rgb in [('A',(230,30,20)),('B',(20,60,230))]:
            image=root/(name+'.png');png(image,rgb);out=root/name
            subprocess.run([str(publisher),'--image',str(image),'--output',str(out),'--json'],env=env,capture_output=True,check=True)
            paths[name]=out/'current.json'
        records=[]
        for name,mode in [('A','light'),('B','follow-kde'),('A','follow-kde'),('A','dark'),('B','follow-kde'),('A','light')]:
            t=subprocess.run([str(cli),'--kde-apply','--generation',str(paths[name]),'--mode',mode],env=env,capture_output=True,text=True,check=True,timeout=20)
            j=json.loads(t.stdout);assert j['status']=='applied';records.append(j)
        count=len(list((root/'data/color-schemes').glob('*.colors')));assert count<=4
        listing=subprocess.check_output(['/usr/bin/plasma-apply-colorscheme','--list-schemes'],env=env,text=True)
        for p in (root/'data/color-schemes').glob('*.colors'):assert p.stem in listing
        (EVIDENCE/'package-PKGINFO.txt').write_text(info);(EVIDENCE/'package-files.txt').write_text('\n'.join(members)+'\n');(EVIDENCE/'package-MTREE.txt').write_text(mtree)
        (EVIDENCE/'package-verification.json').write_text(json.dumps(dict(status='PASS',package=str(pkg.relative_to(ROOT)),sha256=sha(pkg),mtree_verified=verified,module_bytes_match=True,service_unit_unchanged=True,cli_results=records,managed_count=count,kde_catalog_verified=True,wallpaper_archive_sha256=sha(wallpaper),installed=False,session='private'),indent=2)+'\n')

def main():
    EVIDENCE.mkdir(parents=True,exist_ok=True)
    # The one-time study was completed before choosing the implementation.
    study=json.loads((EVIDENCE/'kf6-study.json').read_text());assert study['status']=='PASS'
    env=dict(os.environ,PYTHONDONTWRITEBYTECODE='1',QT_QPA_PLATFORM='offscreen',QT_QPA_PLATFORMTHEME='generic',DBUS_SESSION_BUS_ADDRESS='unix:path=/nonexistent-r7-bus')
    with tempfile.TemporaryDirectory(prefix='monet-r7-contract-') as tmp:
        env.update(HOME=tmp,XDG_CONFIG_HOME=tmp+'/config',XDG_DATA_HOME=tmp+'/data',XDG_CACHE_HOME=tmp+'/cache')
        command('controller-tests',['ctest','--test-dir',OUT/'build-controller','--output-on-failure'],env=env)
    command('lifecycle-integration',[sys.executable,'-B',ROOT/'controllers/theme/tests/r7_integration.py','--probe',OUT/'build-controller/monet-kde-session-probe','--publisher',ROOT/'dist/monet-kde-r6.1/package-stage/usr/bin/monet-kde-wallpaper','--palette-client',OUT/'build-controller/theme-palette-client','--output',EVIDENCE/'lifecycle-integration.json'],env=env)
    pkg,wallpaper=package();verify_package(pkg,wallpaper)
    (EVIDENCE/'battery-result.json').write_text(json.dumps(dict(status=['IMPLEMENTED','TESTED','PACKAGED','PENDING_LIVE_VALIDATION'],study='PASS',contract='PASS',integration='PASS',package='PASS',package_sha256=sha(pkg),live_session_used=False),indent=2)+'\n')
    print('PASS R7 integrated battery: controller regressions, real KF6, isolated Qt client, makepkg, extracted package')

if __name__=='__main__':main()
