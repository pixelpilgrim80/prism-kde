#!/usr/bin/env python3
"""Reuse repository detached namespace bootstrap; never runs host-root pacman."""
import importlib.util
from pathlib import Path
import shutil
import subprocess
import json
import tempfile
import re
ROOT=Path(__file__).resolve().parents[3]
OUT=ROOT/'dist/theme-controller-r2'
spec=importlib.util.spec_from_file_location('isolation',ROOT/'packaging/arch/isolated_pacman.py')
iso=importlib.util.module_from_spec(spec);spec.loader.exec_module(iso)
Path('/tmp/monet-arch-packaging-r1').mkdir(mode=0o700,exist_ok=True)
work=Path(tempfile.mkdtemp(prefix='theme-controller-r2-',dir='/tmp/monet-arch-packaging-r1'))
work.mkdir(parents=True,exist_ok=True)
launcher=work/'isolate-root'
subprocess.run(['cc','-O2','-Wall','-Wextra',str(ROOT/'packaging/arch/isolate-root.c'),'-o',str(launcher)],check=True)
root=work/'root'
iso.build_root(root)
(root/'dev/null').touch()
new_packages=[next((OUT/'controller').glob('*.pkg.tar.zst')),next((OUT/'wallpaper').glob('*.pkg.tar.zst'))]
old_packages=[next((ROOT/'dist/theme-controller-r1').glob('*.pkg.tar.zst')),next((ROOT/'dist/plasma-runtime-r1').glob('*.pkg.tar.zst'))]
# Runtime packages from local cache, without downloads or changes to host DB.
packages={};providers={}
for desc in Path('/var/lib/pacman/local').glob('*/desc'):
 parts=desc.read_text().split('\n\n')
 fields={x.splitlines()[0].strip('%'):x.splitlines()[1:] for x in parts if x.startswith('%')}
 name=fields['NAME'][0];packages[name]=fields;providers[name]=name
for name,fields in packages.items():
 for provide in fields.get('PROVIDES',[]):providers.setdefault(re.split('[<>=]',provide)[0],name)
needed=set()
def add(name):
 name=providers[re.split('[<>=]',name)[0]]
 if name in needed:return
 needed.add(name)
 for dep in packages[name].get('DEPENDS',[]):add(dep)
for name in ['python','libplasma','kpackage','kconfig','qt6-base','filesystem','iana-etc','linux-api-headers','tzdata']:add(name)
archives=[]
for name in sorted(needed):
 version=packages[name]['VERSION'][0]
 matches=list(Path('/var/cache/pacman/pkg').glob(f'{name}-{version}-*.pkg.tar.zst'))
 if len(matches)!=1:raise RuntimeError(('missing offline archive',name,version))
 archives.extend(matches)
runtime=list(archives)
archives.extend(old_packages+new_packages)
for archive in archives:
 shutil.copy2(archive,root/'packages'/archive.name)
 for member in subprocess.check_output(['bsdtar','-tf',archive],text=True).splitlines():
  if member.startswith('usr/share/libalpm/hooks/') and member.endswith('.hook'):
   override=root/'etc/pacman.d/hooks'/Path(member).name
   if not override.exists() and not override.is_symlink():override.symlink_to('/dev/null')
log=[]
def command(*args):
 try:
  result=iso.command(launcher,root,*args,stdout=subprocess.PIPE,stderr=subprocess.STDOUT)
 except subprocess.CalledProcessError as e:
  (OUT/'evidence/isolated-failure.log').write_text(e.stdout or '')
  print(e.stdout)
  raise
 log.append('$ '+' '.join(map(str,args))+'\n'+result.stdout)
 (OUT/'evidence/isolated-pacman.log').write_text('\n'.join(log))
 return result.stdout
base=('/bootstrap/bin/pacman','--config','/etc/pacman.conf','--noconfirm')
command(*base,'-U','--noscriptlet',*[str(Path('/packages')/a.name) for a in runtime])
command(*base,'-U','--noscriptlet',*[str(Path('/packages')/a.name) for a in old_packages])
command(*base,'-U','--noscriptlet',*[str(Path('/packages')/a.name) for a in new_packages])
command(*base,'-Qkk','monet-kde-theme-controller','monet-kde-wallpaper')
command(*base,'-Q','monet-kde-theme-controller')
# Desktop files must not exist at any stage.
assert not (root/'root/.config/kdeglobals').exists()
state=root/'tmp/state'
state.write_bytes((ROOT/'controllers/theme/tests/fixtures/MonetKDELight.colors').read_bytes())
command('/usr/bin/python','/usr/bin/monet-kde-theme-controller','--inspect','--state','/tmp/state','--json')
# Execute installed publisher and controller entirely inside detached root.
shutil.copy2('/usr/share/wallpapers/GooglebookRuby/contents/images/2560x1600.png',root/'tmp/ruby.png')
command('/usr/bin/monet-kde-wallpaper','--image','/tmp/ruby.png','--output','/tmp/generated','--json')
lab_result=json.loads(command('/usr/bin/python','/usr/bin/monet-kde-theme-controller','--init-test-root'))
lab=lab_result['test_root']
(root/lab.lstrip('/')/'config/kdeglobals').write_bytes(state.read_bytes())
command('/usr/bin/python','/usr/bin/monet-kde-theme-controller','--execute','--test-root',lab,'--generation','/tmp/generated/current.json','--mode','dark')
command('/usr/bin/python','/usr/bin/monet-kde-theme-controller','--rollback','--test-root',lab)
command(*base,'-R','--noscriptlet','monet-kde-theme-controller','monet-kde-wallpaper')
assert not (root/'usr/bin/monet-kde-theme-controller').exists()
assert not (root/'usr/share/doc/monet-kde-theme-controller').exists()
(OUT/'evidence/isolated-result.json').write_text(json.dumps({'status':'PASS','install_upgrade_remove':'real pacman in detached user/mount/PID/network namespaces','installed_cli':'PASS','host_install':False},indent=2)+'\n')
