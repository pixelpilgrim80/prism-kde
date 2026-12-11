#!/usr/bin/env python3
"""Offline R4 source archives and makepkg, no dependency installs or activation."""
import argparse
import hashlib
from pathlib import Path
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT/'dist/monet-kde-r4'


def archive(destination, prefix, entries):
    with tarfile.open(destination, 'w:gz') as tar:
        for source, target in entries:
            paths = sorted(source.rglob('*')) if source.is_dir() else [source]
            for path in paths:
                if not path.is_file() or '__pycache__' in path.parts:
                    continue
                relative = path.relative_to(source) if source.is_dir() else Path()
                tar.add(path, arcname=str(Path(prefix)/target/relative), recursive=False)


def build(component):
    output = OUT/component
    output.mkdir(parents=True, exist_ok=True)
    if component == 'controller':
        prefix = 'monet-kde-theme-controller-0.4.0'
        source = ROOT/'controllers/theme'
        entries = [(source, Path())]
        template = source/'packaging/PKGBUILD'
    else:
        prefix = 'monet-kde-wallpaper-0.1.0-5'
        entries = [(ROOT/'adapters/wallpaper', Path('adapters/wallpaper')),
                   (ROOT/'adapters/kde/tests/native_runner.py', Path('adapters/kde/tests/native_runner.py')),
                   (ROOT/'controllers/theme/packaging/LICENSE-STATUS.txt', Path('LICENSE-STATUS.txt'))]
        # Headers only, required by the standalone adapter's installed core ABI.
        entries += [(p, Path('src')/p.name) for p in sorted((ROOT/'src').glob('*.h'))]
        template = ROOT/'adapters/wallpaper/PKGBUILD'
    path = output/(prefix+'.tar.gz')
    archive(path, prefix, entries)
    checksum = hashlib.sha256(path.read_bytes()).hexdigest()
    pkgbuild = template.read_text().replace("sha256sums=('SKIP')", "sha256sums=('"+checksum+"')")
    assert "'SKIP'" not in pkgbuild
    # The only dependency not installed on the host must be the new wallpaper
    # revision, which is checked from its local archive instead of installed.
    dependencies = ['python', 'qt6-base', 'kconfig', 'kcolorscheme', 'cmake', 'gcc',
                    'libplasma', 'kpackage', 'monet-kde-core', 'monet-kde-colors', 'dbus']
    subprocess.run(['pacman', '-T', *dependencies], check=True)
    options = []
    if component == 'controller':
        subprocess.run(['pacman', '-T', 'plasma-workspace'], check=True)
        wallpaper = next((OUT/'wallpaper').glob('*.pkg.tar.zst'))
        identity = subprocess.check_output(['pacman', '-Qp', str(wallpaper)], text=True).strip()
        if identity != 'monet-kde-wallpaper 0.1.0-5':
            raise RuntimeError('required R4 wallpaper archive not available')
        options = ['--nodeps']
    (output/'PKGBUILD').write_text(pkgbuild)
    with (OUT/'evidence'/('makepkg-'+component+'.log')).open('w') as log:
        subprocess.run(['makepkg', '--force', '--noconfirm', *options], cwd=output,
                       stdout=log, stderr=subprocess.STDOUT, check=True)
    package = next(output.glob('*.pkg.tar.zst'))
    for name, command in [('PKGINFO', ['pacman', '-Qip', str(package)]),
                          ('payload', ['bsdtar', '-tf', str(package)])]:
        (OUT/'evidence'/(component+'-'+name+'.txt')).write_bytes(subprocess.check_output(command))
    print(package)


if __name__ == '__main__':
    parser = argparse.ArgumentParser()
    parser.add_argument('component', choices=['controller', 'wallpaper'])
    build(parser.parse_args().component)
