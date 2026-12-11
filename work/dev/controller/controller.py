#!/usr/bin/env python3
"""Monet theme controller R4. R3 lab commands and explicit native KDE integration."""
import argparse
import configparser
from functools import lru_cache
import hashlib
import json
import os
from pathlib import Path
import re
from runpy import run_path
import stat
import subprocess
import tempfile

class Invalid(ValueError):
    pass

def digest(data):
    return hashlib.sha256(data).hexdigest()

def read(path, limit=1048576):
    path = Path(os.path.abspath(path))
    fd = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
    try:
        for part in path.parts[1:-1]:
            child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            os.close(fd)
            fd = child
        leaf = os.open(path.name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=fd)
        try:
            before = os.fstat(leaf)
            if not stat.S_ISREG(before.st_mode):
                raise Invalid('regular file required')
            data = os.read(leaf, limit + 1)
            after = os.fstat(leaf)
            if len(data) > limit or (before.st_size, before.st_mtime_ns, before.st_ctime_ns) != (after.st_size, after.st_mtime_ns, after.st_ctime_ns):
                raise Invalid('file too large or changed during read')
            return data
        finally:
            os.close(leaf)
    finally:
        os.close(fd)

def document(data):
    def unique(pairs):
        result = {}
        for k, v in pairs:
            if k in result:
                raise Invalid('duplicate JSON key')
            result[k] = v
        return result
    result = json.loads(data, object_pairs_hook=unique, parse_constant=lambda x: (_ for _ in ()).throw(Invalid(x)))
    if not isinstance(result, dict):
        raise Invalid('JSON object required')
    return result

def ini(data):
    c = configparser.ConfigParser(interpolation=None, strict=True)
    c.optionxform = str
    c.read_string(data.decode('utf-8'))
    if c.defaults():
        raise Invalid('INI defaults forbidden')
    return c

SETS = 'View Window Button Selection Tooltip Complementary Header'.split()
ROLES = 'BackgroundNormal BackgroundAlternate ForegroundNormal ForegroundInactive ForegroundActive ForegroundLink ForegroundVisited ForegroundNegative ForegroundNeutral ForegroundPositive DecorationFocus DecorationHover'.split()

def rgb(value):
    if not re.fullmatch(r'\d{1,3},\d{1,3},\d{1,3}', value):
        raise Invalid('RGB syntax')
    v = tuple(map(int, value.split(',')))
    if max(v) > 255:
        raise Invalid('RGB range')
    return v

def schema(data):
    c = ini(data)
    allowed = {'General', 'KDE', 'WM', 'ColorEffects:Disabled', 'ColorEffects:Inactive'}
    allowed.update('Colors:' + s + suffix for s in SETS for suffix in ('', '][Inactive'))
    if set(c.sections()) != allowed:
        raise Invalid('incompatible KDE groups')
    for s in SETS:
        for suffix in ('', '][Inactive'):
            group = c['Colors:' + s + suffix]
            if set(group) != set(ROLES):
                raise Invalid('incompatible KDE roles')
            for value in group.values():
                rgb(value)
    if set(c['General']) != {'Name', 'shadeSortColumn'} or c['General']['shadeSortColumn'] != 'false':
        raise Invalid('unsupported scheme policy')
    if set(c['KDE']) != {'contrast'} or c['KDE']['contrast'] != '7':
        raise Invalid('unsupported contrast')
    if set(c['WM']) != {'activeBackground', 'activeForeground', 'inactiveBackground', 'inactiveForeground'}:
        raise Invalid('WM roles')
    for value in c['WM'].values():
        rgb(value)
    expected = {'ColorEffects:Disabled': {'ColorEffect':'0', 'ContrastAmount':'0.55', 'ContrastEffect':'1', 'Enable':'true', 'IntensityEffect':'0'}, 'ColorEffects:Inactive': {'ChangeSelectionColor':'false', 'Enable':'false'}}
    for key, values in expected.items():
        if dict(c[key]) != values:
            raise Invalid('unsupported effects')
    return c

def polarity(c):
    # Contract rule: encoded RGB weighted brightness ordering, not scheme name.
    def brightness(key):
        r, g, b = rgb(c['Colors:Window'][key])
        return 299*r + 587*g + 114*b
    delta = brightness('BackgroundNormal') - brightness('ForegroundNormal')
    if abs(delta) < 10000:
        raise Invalid('ambiguous Window palette')
    return 'light' if delta > 0 else 'dark'

@lru_cache(maxsize=1)
def _receipt_reader(prefix):
    reader = prefix / 'lib/monet-kde-wallpaper/integration/reused/controller_contract/controller.py'
    return run_path(str(reader))


def load_generation(directory):
    prefix = Path(os.environ.get('MONET_KDE_PREFIX') or Path(__file__).resolve().parents[2])
    reader = _receipt_reader(prefix)
    try:
        return reader['load_generation'](directory)
    except reader['Invalid'] as error:
        raise Invalid(str(error)) from error


# OUTPUT R2 — existing writer receives the exact .colors bytes from the R1
# Google-role -> KDE translator. No KDE configuration or session is touched.
GOOGLE_ROLES = frozenset((
    'error on_error_container on_primary on_secondary_container on_surface '
    'on_surface_variant primary secondary secondary_container surface '
    'surface_container surface_container_high surface_container_low '
    'surface_container_lowest tertiary').split())


def adapter_output(directory):
    """Validate one complete R1 adapter publication before private writing.

    This is the single boundary between the existing C++ translator and the
    existing guarded writer. It intentionally does NOT calculate or alter RGB.
    """
    root = Path(os.path.abspath(directory))
    if not root.is_dir():
        raise Invalid('OUTPUT R2: adapter directory missing')
    metadata = document(read(root / 'metadata.json'))
    if (metadata.get('adapter') != 'monet-kde-color-adapter-r1'
            or metadata.get('catalog') != 'ruby'
            or type(metadata.get('requested_spec')) is not int
            or metadata['requested_spec'] not in (2021, 2025)
            or type(metadata.get('effective_spec')) is not int
            or metadata['effective_spec'] not in (2021, 2025)):
        raise Invalid('OUTPUT R2: incompatible adapter metadata')
    if not isinstance(metadata.get('seed_argb'), int) or isinstance(metadata['seed_argb'], bool):
        raise Invalid('OUTPUT R2: missing seed provenance')
    if not (0xff000000 <= metadata['seed_argb'] <= 0xffffffff):
        raise Invalid('OUTPUT R2: invalid seed provenance')
    audit = read(root / 'contrast.tsv')
    if not audit.startswith(b'mode\tgroup\tforeground\tbackground\tratio\trequirement\tresult\n'):
        raise Invalid('OUTPUT R2: missing contrast audit')
    results = {}
    for mode in ('light', 'dark'):
        label = mode.title()
        data = read(root / ('MonetKDE' + label + '.colors'))
        parsed = schema(data)
        if parsed['General']['Name'] != 'Monet KDE ' + label or polarity(parsed) != mode:
            raise Invalid('OUTPUT R2: wrong Light/Dark scheme')
        mapping = read(root / ('mapping-' + mode + '.tsv')).decode('utf-8').splitlines()
        if not mapping or mapping[0] != 'group\tkey\tRuby_role\tcontext\tcategory\tRGB':
            raise Invalid('OUTPUT R2: mapping provenance header')
        seen = set()
        for line in mapping[1:]:
            parts = line.split('\t')
            if len(parts) != 6:
                raise Invalid('OUTPUT R2: malformed mapping provenance')
            group, key, role, context, category, value = parts
            if ((group, key) in seen or role not in GOOGLE_ROLES
                    or context not in ('main', 'opposite')
                    or category not in ('DIRECT', 'POLICY')
                    or context != ('opposite' if group.startswith(('Colors:Tooltip', 'Colors:Complementary')) else 'main')
                    or group not in parsed or key not in parsed[group]
                    or parsed[group][key] != value):
                raise Invalid('OUTPUT R2: inconsistent role -> KDE provenance')
            seen.add((group, key))
        expected = {(group, key) for group in parsed.sections()
                    if group.startswith('Colors:') or group == 'WM'
                    for key in parsed[group]}
        if len(seen) != 172 or seen != expected:
            raise Invalid('OUTPUT R2: incomplete 172-role mapping')
        results[mode] = data
    return results


def inspect(path):
    data = read(path)
    c = ini(data)
    return {'path': str(Path(path).absolute()), 'sha256': digest(data),
            'scheme': c.get('General', 'ColorScheme', fallback=None),
            'mode': polarity(c), 'origin': 'explicit_kdeglobals_snapshot',
            'accent': c.get('General', 'AccentColor', fallback=None)}, c

def plan(directory, state_path, mode, _loaded=None):
    m, receipt, files = _loaded if _loaded is not None else load_generation(directory)
    state, current = inspect(state_path)
    selected = state['mode'] if mode == 'follow-kde' else mode
    path, data, c = files[selected]
    name = 'MonetController-' + m['generation'] + '-' + selected
    changes = {s: dict(c[s]) for s in c.sections() if s != 'General'}
    changes['General'] = {'ColorScheme': name, 'ColorSchemeHash': hashlib.sha1(data).hexdigest()}
    result = {'version': 1, 'laboratory_only': True, 'executable': False,
              'generation': m['generation'], 'event': m['generation_event'],
              'identity': {k: m.get(k) for k in ('screen','activity','containment')},
              'source_sha256': m['source_sha256'], 'receipt': receipt,
              'current': state, 'requested_mode': mode, 'desired_mode': selected,
              'install': [{'source': str(files[kind][0]), 'sha256': digest(files[kind][1]),
                           'destination': '${XDG_DATA_HOME}/color-schemes/MonetController-' + m['generation'] + '-' + kind + '.colors',
                           'policy': 'private test root only; create or reuse identical bytes'} for kind in ('light','dark')],
              'conflicts': [], 'execution_scope': 'explicit verified private test root; no session notifications',
              'kconfig': {'target': '${XDG_CONFIG_HOME}/kdeglobals', 'merge': changes,
                          'accent_policy': 'executor rejects AccentColor and KConfig flags',
                          'semantics': 'controller exact palette intent; not plasma applyScheme emulation'},
              'notifications': [{'interface': 'org.kde.KGlobalSettings', 'path': '/KGlobalSettings',
                                 'signal': 'notifyChange', 'arguments': [0, 0], 'stability': 'implementation detail'}],
              'preconditions': ['revalidate generation/current receipt and hashes', 'compare snapshot hashes under exclusive lock',
                                'reject immutable KConfig keys and unmanaged overrides', 'verify pacman ownership of every destination',
                                'resolve effective KConfig using KF6; reject changed session/identity', 'resolve accent policy before execution'],
              'rollback': ['durable snapshot bytes/modes/existence and manifest before mutations',
                           'fsync staged files; atomic rename per file; fsync parent',
                           'persist journal before and after each mutation',
                           'restore only if current hash equals recorded transaction postimage',
                           'on concurrent change stop for reconciliation; never overwrite it',
                           'recover unfinished journal before new transaction; notify palette after restoration']}
    result['plan_id'] = digest(json.dumps(result, sort_keys=True).encode())
    return result

def publish(output, result):
    # Output is an explicit laboratory root, marked once. Refuse conventional live locations.
    root = Path(output).absolute()
    home = Path.home()
    forbidden = [Path('/usr'), Path('/etc'), home / '.config', home / '.local/share']
    forbidden += [Path(os.environ[k]).absolute() for k in ('XDG_CONFIG_HOME','XDG_DATA_HOME') if os.environ.get(k)]
    if any(root == p or p in root.parents for p in forbidden) or any(p.is_symlink() for p in [root, *root.parents]):
        raise Invalid('output must be a laboratory directory')
    root.mkdir(parents=True, exist_ok=True)
    target = root / ('plan-' + result['plan_id'] + '.json')
    data = (json.dumps(result, indent=2, sort_keys=True) + '\n').encode()
    if target.exists():
        if read(target) != data:
            raise Invalid('output conflict')
        return
    fd, temp = tempfile.mkstemp(prefix='.plan-', dir=root)
    try:
        with os.fdopen(fd, 'wb') as f:
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        os.link(temp, target)  # create-only publication, concurrent writers cannot overwrite
    finally:
        os.unlink(temp)

def main():
    p = argparse.ArgumentParser(description=__doc__)
    action = p.add_mutually_exclusive_group(required=True)
    action.add_argument('--inspect', action='store_true')
    action.add_argument('--plan', action='store_true')
    for name in ('output-r2-export','init-test-root','execute','recover','rollback','watch','kde-inspect','kde-apply','kde-observe','export-private','revoke-export'):
        action.add_argument('--'+name, action='store_true')
    p.add_argument('--adapter-dir', help='complete private R1 output directory, never a KDE directory')
    p.add_argument('--test-root')
    p.add_argument('--screen', type=int)
    p.add_argument('--activity')
    p.add_argument('--containment', type=int)
    p.add_argument('--interval', type=float, default=1.0)
    p.add_argument('--iterations', type=int, default=0, help='watch polls; zero runs until interrupted')
    p.add_argument('--fault', choices=['before-preparation','after-snapshot','after-one-schema','after-both-schemas','before-kconfig','after-kconfig','during-rollback'])
    p.add_argument('--mode', choices=['light','dark','follow-kde'], default='follow-kde')
    p.add_argument('--generation')
    p.add_argument('--output')
    p.add_argument('--state', help='explicit read-only kdeglobals snapshot; never auto-discovers live config')
    p.add_argument('--json', action='store_true')
    a = p.parse_args()
    try:
        if a.output_r2_export:
            if not a.adapter_dir:
                raise Invalid('--output-r2-export requires --adapter-dir')
            from writer_guard import export_schemes
            schemes = adapter_output(a.adapter_dir)
            destination = export_schemes(schemes, 'controller')
            print(json.dumps({'status': 'OUTPUT_R2_EXPORTED_PRIVATE', 'applied': False,
                              'destination': str(destination), 'engine': 'Classic',
                              'google_roles': 15, 'kde_assignments_per_mode': 172,
                              'sha256': {mode: digest(data) for mode, data in schemes.items()}},
                             sort_keys=True))
            return 0
        if a.export_private or a.revoke_export:
            from writer_guard import export_schemes, revoke
            if a.revoke_export:
                revoke('controller')
                return 0
            if not a.generation:
                raise Invalid('--export-private requires --generation')
            _, _, schemes = load_generation(a.generation)
            print(export_schemes({mode: entry[1] for mode, entry in schemes.items()}, 'controller'))
            return 0
        if a.kde_inspect or a.kde_apply or a.kde_observe:
            import native
            if a.kde_inspect:
                result = native.inspect_kde()
            elif a.kde_apply:
                if not a.generation:
                    raise Invalid('--kde-apply requires --generation')
                result = native.apply_generation(a.generation, a.mode)
            else:
                if not a.output:
                    raise Invalid('--kde-observe requires --output')
                selectors = []
                for key in ('screen', 'activity', 'containment'):
                    value = getattr(a, key)
                    if value is not None:
                        if key != 'activity' and value < 0:
                            raise Invalid('source ID must be nonnegative')
                        selectors.extend(['--'+key, str(value)])
                result = native.observe(a.output, selectors, a.mode)
            print(json.dumps(result, sort_keys=True))
            return 0
        if a.watch:
            from automatic import watch
            if not a.test_root or not a.generation:
                raise Invalid('--watch requires --test-root and --generation current.json')
            result = watch(a.test_root, a.generation, a.mode, a.interval, a.iterations,
                           emit=lambda event: print(json.dumps(event, sort_keys=True), flush=True))
            print(json.dumps(result, sort_keys=True))
            return 0
        if a.init_test_root or a.execute or a.recover or a.rollback:
            from transaction import initialize, execute
            if a.init_test_root:
                result = {'test_root':str(initialize())}
            else:
                if not a.test_root or (a.execute and not a.generation):
                    raise Invalid('--test-root and generation for execute required')
                result = execute(a.test_root,a.generation,a.mode,'execute' if a.execute else 'recover' if a.recover else 'rollback',a.fault)
            print(json.dumps(result,sort_keys=True))
            return 0
        if not a.state:
            raise Invalid('--state required for inspect/plan')
        if a.plan and not a.generation:
            raise Invalid('--generation required')
        result = plan(a.generation, a.state, a.mode) if a.plan else inspect(a.state)[0]
        if a.output:
            if not a.plan:
                raise Invalid('--output requires --plan')
            publish(a.output, result)
        print(json.dumps(result, sort_keys=True, indent=None if a.json else 2))
        return 0
    except KeyboardInterrupt:
        return 130
    except (ValueError, OSError, KeyError, TypeError, configparser.Error, subprocess.SubprocessError) as e:
        print(json.dumps({'error': str(e), 'laboratory_only': not (a.kde_apply or a.kde_observe)}))
        return 2

if __name__ == '__main__':
    raise SystemExit(main())
