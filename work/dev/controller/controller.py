#!/usr/bin/env python3
"""Monet theme controller R4. R3 lab commands and explicit native KDE integration."""
import argparse
import configparser
import hashlib
import json
import os
from pathlib import Path
import re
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

def load_generation(directory):
    root = Path(directory).absolute()
    pointer = root if root.name == 'current.json' else root.parent / 'current.json'
    current = document(read(pointer))
    if root.name == 'current.json':
        ident = current.get('generation', '')
        if not re.fullmatch('[a-f0-9]{64}', ident):
            raise Invalid('invalid manifest generation')
        root = root.parent / ident
    fd = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
    try:
        for part in root.parts[1:]:
            child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            os.close(fd)
            fd = child
        return _generation(root, current, fd)
    finally:
        os.close(fd)

def _generation(root, current, directory_fd):
    def local(name):
        fd = os.open(name, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=directory_fd)
        try:
            before = os.fstat(fd)
            if not stat.S_ISREG(before.st_mode) or before.st_size > 1048576:
                raise Invalid('unsafe generation member')
            data = os.read(fd, 1048577)
            after = os.fstat(fd)
            if len(data) != before.st_size or (before.st_mtime_ns,before.st_ctime_ns) != (after.st_mtime_ns,after.st_ctime_ns):
                raise Invalid('generation member changed during read')
            return data
        finally:
            os.close(fd)
    meta_bytes = local('metadata.json')
    m = document(meta_bytes)
    try:
        receipt_bytes = local('receipt.json')
        r2 = True
    except FileNotFoundError:
        receipt_bytes = local('controller-input.json')
        r2 = False
    receipt = document(receipt_bytes)
    if receipt['version'] != (2 if r2 else 1) or receipt['metadata_sha256'] != digest(meta_bytes):
        raise Invalid('metadata hash mismatch')
    ident = m['generation']
    if not re.fullmatch('[a-f0-9]{64}', ident) or receipt['generation'] != ident:
        raise Invalid('generation identity mismatch')
    if receipt['source_sha256'] != m['source_sha256'] or not re.fullmatch('[a-f0-9]{64}', m['source_sha256']):
        raise Invalid('source hash mismatch')
    if r2:
        if not re.fullmatch(r'#[a-fA-F0-9]{8}', str(m.get('seed',''))) or m.get('requested_spec') not in (2021,2025) or m.get('effective_spec') not in (2021,2025):
            raise Invalid('unsupported Monet metadata')
        if m.get('variant') not in ('monochrome','neutral','tonal_spot','vibrant','expressive','fidelity','rainbow','fruit_salad'):
            raise Invalid('unsupported Monet variant')
        if receipt.get('complete') is not True or receipt.get('source_status') not in ('snapshot_verified', 'EXPLICIT_LOCAL', 'CONFIGURED_CANDIDATE'):
            raise Invalid('incomplete or unsupported source status')
        if receipt['source_status'] != m.get('source_status', 'snapshot_verified'):
            raise Invalid('source status mismatch')
        for key in ('seed','variant','requested_spec','effective_spec','screen','activity','containment'):
            if receipt.get(key) != m.get(key):
                raise Invalid('incompatible receipt metadata: ' + key)
        for mode in ('light','dark'):
            if receipt.get(mode + '_file') != 'MonetKDE' + mode.title() + '.colors':
                raise Invalid('invalid receipt filename')
        event = m.get('generation_event', {'origin':'explicit_image'})
        if receipt.get('generation_event') != event:
            raise Invalid('event mismatch')
        m.setdefault('generation_event', event)
    if not isinstance(m['generation_event']['origin'], str) or not m['generation_event']['origin']:
        raise Invalid('event origin missing')
    files = {}
    for mode in ('light', 'dark'):
        path = root / ('MonetKDE' + mode.title() + '.colors')
        if Path(m[mode + '_path']) != path:
            raise Invalid('external or relocated scheme path')
        data = local(path.name)
        if receipt[mode + '_sha256'] != digest(data):
            raise Invalid('scheme hash mismatch')
        c = schema(data)
        if polarity(c) != mode:
            raise Invalid('Light/Dark mismatch')
        files[mode] = (path, data, c)
    # A current publication pointer is required: age alone cannot order immutable generations.
    comparison = dict(m)
    if 'generation_event' not in current and comparison.get('generation_event') == {'origin':'explicit_image'}:
        comparison.pop('generation_event', None)
    if current != comparison:
        raise Invalid('obsolete or conflicting publication')
    return m, receipt, files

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
    for name in ('init-test-root','execute','recover','rollback','watch','kde-inspect','kde-apply','kde-observe','export-private','revoke-export'):
        action.add_argument('--'+name, action='store_true')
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
