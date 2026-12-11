#!/usr/bin/env python3
"""Check mtree/content and execute extracted R4 packages on a private bus."""
import gzip
import hashlib
import json
import os
from pathlib import Path
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[3]
OUT = ROOT/'dist/monet-kde-r4'
sys.path.insert(0, str(ROOT/'adapters/wallpaper/tests'))
from private_bus import private_bus


def main():
    records = []
    with tempfile.TemporaryDirectory(prefix='monet-r4-package-') as tmp, private_bus() as bus:
        root = Path(tmp)
        stage = root/'stage'
        stage.mkdir()
        for component in ('wallpaper', 'controller'):
            package = next((OUT/component).glob('*.pkg.tar.zst'))
            members = subprocess.check_output(['bsdtar', '-tf', str(package)], text=True).splitlines()
            assert all(not Path(name).is_absolute() and '..' not in Path(name).parts for name in members)
            assert not any('libalpm/hooks/' in name or 'autostart/' in name for name in members)
            subprocess.run(['bsdtar', '-xf', str(package), '-C', str(stage)], check=True)
            mtree = gzip.decompress(subprocess.check_output(['bsdtar', '-xOf', str(package), '.MTREE'])).decode()
            verified = 0
            for line in mtree.splitlines():
                if not line.startswith('./usr/'):
                    continue
                fields = line.split()
                values = dict(item.split('=', 1) for item in fields[1:] if '=' in item)
                if 'sha256digest' in values:
                    assert hashlib.sha256((stage/fields[0]).read_bytes()).hexdigest() == values['sha256digest']
                    verified += 1
            assert verified > 0
            records.append({'component': component, 'package': package.name,
                            'sha256': hashlib.sha256(package.read_bytes()).hexdigest(),
                            'mtree_files_verified': verified})
            (OUT/'evidence'/(component+'-archive-files.txt')).write_bytes(
                subprocess.check_output(['pacman', '-Qlp', str(package)]))
        for name in ('native.py', 'automatic.py', 'controller.py', 'transaction.py'):
            assert (stage/'usr/lib/monet-kde-theme-controller'/name).read_bytes() == \
                (ROOT/'controllers/theme'/name).read_bytes()
        assert (stage/'usr/lib/systemd/user/monet-kde@.service').read_bytes() == \
            (ROOT/'controllers/theme/packaging/monet-kde@.service').read_bytes()
        env = dict(bus)
        for key, folder in [('HOME', 'home'), ('XDG_CONFIG_HOME', 'config'),
                            ('XDG_DATA_HOME', 'data'), ('XDG_CACHE_HOME', 'cache'),
                            ('XDG_CONFIG_DIRS', 'empty-config'), ('XDG_DATA_DIRS', 'empty-data')]:
            (root/folder).mkdir(mode=0o700)
            env[key] = str(root/folder)
        env.pop('KDE_COLOR_SCHEME_PATH', None)
        publisher = stage/'usr/bin/monet-kde-wallpaper'
        cli = stage/'usr/bin/monet-kde-theme-controller'
        publication = root/'publication'
        subprocess.run([str(publisher), '--image',
                        '/usr/share/wallpapers/GooglebookRuby/contents/images/2560x1600.png',
                        '--output', str(publication), '--json'], env=env,
                       stdout=subprocess.DEVNULL, check=True)
        metadata = json.loads((publication/'current.json').read_text())
        ruby = {mode: hashlib.sha256(Path(metadata[mode+'_path']).read_bytes()).hexdigest()
                for mode in ('light', 'dark')}
        assert metadata['seed'] == '#ff9876ba'
        assert ruby == {'light': '1ac5aba3f79c59f1f91eda3147436a17e22b0b1c9dccbcbe1c805be96eba6994',
                        'dark': 'd9b736db38e476141135becfa3928250ea5fbc6bc188dd1d7e42e604b2a83594'}
        results = []
        for mode in ('light', 'dark'):
            result = json.loads(subprocess.check_output([str(cli), '--kde-apply',
                '--generation', str(publication/'current.json'), '--mode', mode], env=env, text=True))
            assert result['status'] == 'applied' and result['mode'] == mode
            results.append(result)
        inspection = json.loads(subprocess.check_output([str(cli), '--kde-inspect'], env=env, text=True))
        assert inspection['scheme'] == results[-1]['scheme']
        schemas = subprocess.check_output(['/usr/bin/plasma-apply-colorscheme', '--list-schemes'],
                                         env=env, text=True)
        assert all(result['scheme'] in schemas for result in results)
        result = {'status': 'PASS', 'packages': records, 'module_bytes_match': True,
                  'ruby_palette_hashes_match_r2_r3': ruby,
                  'extracted_wallpaper_generation': True, 'extracted_cli_native_apply': results,
                  'kde_list_schemes_contains_both': True, 'packages_installed': False,
                  'services_started_or_enabled': False, 'session_bus': 'private, no activation'}
        (OUT/'evidence/package-check.json').write_text(json.dumps(result, indent=2)+'\n')
        print(json.dumps(result))


if __name__ == '__main__':
    main()
