#!/usr/bin/env python3
"""Build the local R3 pacman archive without installation or downloads."""
import hashlib
from pathlib import Path
import re
import subprocess
import tarfile

ROOT = Path(__file__).resolve().parents[3]
SOURCE = ROOT/'controllers/theme'
OUT = ROOT/'dist/theme-controller-r3/controller'
OUT.mkdir(parents=True, exist_ok=True)
archive = OUT/'monet-kde-theme-controller-0.3.0.tar.gz'
with tarfile.open(archive, 'w:gz') as tar:
    for path in sorted(SOURCE.rglob('*')):
        if not path.is_file() or '__pycache__' in path.parts:
            continue
        tar.add(path, arcname=str(Path('monet-kde-theme-controller-0.3.0')/
                                 path.relative_to(SOURCE)), recursive=False)
checksum = hashlib.sha256(archive.read_bytes()).hexdigest()
pkgbuild = (SOURCE/'packaging/PKGBUILD').read_text()
pkgbuild = re.sub(r"sha256sums=\('SKIP'\)", "sha256sums=('"+checksum+"')", pkgbuild)
(OUT/'PKGBUILD').write_text(pkgbuild)
with (OUT.parent/'evidence/makepkg-controller.log').open('w') as log:
    subprocess.run(['makepkg', '--force', '--noconfirm'], cwd=OUT,
                   stdout=log, stderr=subprocess.STDOUT, check=True)
package = next(OUT.glob('*.pkg.tar.zst'))
for name, command in (
        ('controller-PKGINFO.txt', ['pacman', '-Qip', str(package)]),
        ('controller-payload.txt', ['bsdtar', '-tf', str(package)])):
    (OUT.parent/'evidence'/name).write_bytes(subprocess.check_output(command))
print(package)
