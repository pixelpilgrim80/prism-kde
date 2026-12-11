import fcntl
import hashlib
import json
import os
from pathlib import Path
import re
import stat
import subprocess
import sys
import time
from urllib.parse import unquote, urlsplit

ROOT = Path(__file__).resolve().parent
if __name__ == "__main__":
    sys.path.insert(0, str(ROOT))
from authority_location import deny_kde_write, export_schemes, revoke
DATA = 'prism-kde-wallpaper-bridge'

def xdg(name, fallback=None):
    value = os.environ.get(name) or fallback
    if not value:
        raise RuntimeError(f'{name} is required')
    path = Path(value)
    if not path.is_absolute() or path.resolve()!=path:
        raise RuntimeError(f'Unexpected {name} path')
    return path

def owned_directory(path):
    meta = path.stat()
    if path.resolve()!=path or not stat.S_ISDIR(meta.st_mode) or meta.st_uid!=os.getuid() or meta.st_mode & 0o022:
        raise RuntimeError(f'Unsafe state or runtime directory: {path}')

PRISM = ROOT.parent/'libmonet_engine.a'
PIN = PRISM.with_name('monet-engine.sha256').read_text().strip()
STATIC = 'PRISM-51-RC-Classic-Light-4285F4-Trial'
IMAGES = [Path('/usr/share/wallpapers/cachyos-wallpapers') / f'{color}Feathers.png'
          for color in ('Orange', 'Blue')]
UNITS = ('monet-kde@0.service', 'monet-kde-static-follow.service')
PROBE = str(ROOT.parent/'monet-kde-theme-controller/monet-kde-session-probe')
RUN = None
SERIAL = 0


def sha(data):
    return hashlib.sha256(data).hexdigest()


def write(path, data):
    with path.open('xb') as f:
        f.write(data)
        f.flush()
        os.fsync(f.fileno())


def record(path, value):
    write(path, (json.dumps(value, indent=2) + '\n').encode())


def event(**fields):
    with (RUN/'events.jsonl').open('a') as f:
        f.write(json.dumps(dict(wall=time.time(), monotonic=time.monotonic(), **fields))+'\n')
        f.flush()
        os.fsync(f.fileno())


def command(name, argv, *, timeout=20, private=False, data=None, check=True):
    global SERIAL
    SERIAL += 1
    stem = RUN/'raw'/f'{SERIAL:04d}-{name}'
    argv = list(map(str, argv))
    record(Path(str(stem)+'.argv.json'),argv)
    env = None
    if private:
        env = dict(PATH='/usr/bin', LANG='C', HOME=str(RUN/'private/home'),
                   TMPDIR=str(RUN/'private/tmp'), QT_QPA_PLATFORM='offscreen',
                   QT_QPA_PLATFORMTHEME='generic',
                   DBUS_SESSION_BUS_ADDRESS=f'unix:path={RUN}/private/no-bus',
                   DBUS_SYSTEM_BUS_ADDRESS=f'unix:path={RUN}/private/no-system-bus')
        for directory in ('config','data','cache','runtime','state'):
            env['XDG_'+directory.upper()+('_DIR' if directory=='runtime' else '_HOME')] = str(RUN/'private'/directory)
    try:
        p = subprocess.run(argv, capture_output=True, timeout=timeout, env=env, input=data)
        rc, output, error = p.returncode, p.stdout, p.stderr
    except subprocess.TimeoutExpired as e:
        rc, output, error = 124, e.stdout or b'', e.stderr or b''
    for kind, body in [('rc', f'{rc}\n'.encode()), ('stdout',output), ('stderr',error)]:
        write(Path(f'{stem}.{kind}'),body)
    if check and rc:
        raise RuntimeError(f'{name} rc={rc}; see {stem}')
    return output


def snapshot():
    return json.loads(command('observer',[ROOT/'observer','--snapshot']))


def observation(frame):
    if frame.get('coherent') is not True or frame.get('coherence_errors')!=[]:
        raise ValueError('Observer snapshot incoherent')
    rows=[r for r in frame['records'] if r.get('active') is True and r.get('screen')==0]
    if len(rows)!=1:
        raise ValueError('Expected exactly one active screen 0 containment')
    row=rows[0]
    physical=[s for s in frame['topology']['screens'] if s.get('plasma_index')==0]
    if (len(physical)!=1 or not row.get('connector') or row['connector']!=physical[0].get('connector')
        or row.get('geometry')!=physical[0].get('logical_geometry')
        or row.get('parameters_match_plugin') is not True):
        raise ValueError('Unverified physical binding')
    p=row['parameters']
    if (row.get('plugin')!='org.kde.image' or p.get('wallpaperPlugin')!='org.kde.image'
        or row.get('parameters_stable_twice') is not True
        or p.get('ForceImageAnimation') is not False):
        raise ValueError('Unsupported image mode or observation')
    path=local_image(p['Image'])
    preview_value=p['PreviewImage']
    preview=None if preview_value=='null' else local_image(preview_value)
    if type(p.get('DynamicMode')) is not int:
        raise ValueError('Invalid DynamicMode')
    return path, {'owner':frame['owner'],'plugin':row['plugin'],'dynamic_mode':p['DynamicMode'],
                  'activity':frame['identity_after']['current_activity'],'screen':0,
                  'display':frame['topology']['screens'],'connector':row['connector'],
                  'containment':row['containment'],
                  'parameters':{k:v for k,v in p.items() if k not in ('Image','PreviewImage')},
                  'image':str(path),'preview':str(preview) if preview is not None else None}


def local_image(value):
    if (not isinstance(value,str) or not value.isascii()
        or any(ord(char)<=32 or ord(char)==127 for char in value)
        or re.search(r'%(?![0-9A-Fa-f]{2})',value)):
        raise ValueError('Malformed wallpaper URL')
    uri=urlsplit(value)
    if uri.scheme!='file' or uri.netloc or uri.query or uri.fragment:
        raise ValueError('Expected explicit local file URL')
    path=Path(unquote(uri.path,errors='strict'))
    if path not in IMAGES:
        raise ValueError('Wallpaper outside authorized Orange/Blue fixtures')
    return path


def read_file(path, limit=64*1024*1024):
    if path.resolve()!=path:
        raise ValueError(f'Unexpected path ancestry: {path}')
    fd=os.open(path, os.O_RDONLY|os.O_NOFOLLOW|os.O_NONBLOCK)
    with os.fdopen(fd,'rb') as f:
        s=os.fstat(f.fileno())
        if not stat.S_ISREG(s.st_mode) or s.st_size>limit:
            raise ValueError(f'Unexpected file type or size: {path}')
        data=f.read(limit+1)
        end=path.lstat()
        if len(data)!=s.st_size or (s.st_dev,s.st_ino,s.st_mtime_ns,s.st_ctime_ns)!=(end.st_dev,end.st_ino,end.st_mtime_ns,end.st_ctime_ns):
            raise ValueError(f'File changed during read: {path}')
    return data,dict(sha256=sha(data),uid=s.st_uid,gid=s.st_gid,mode=stat.S_IMODE(s.st_mode),
                     inode=s.st_ino,device=s.st_dev)


def generation(image, data, dest, identity, *, replay=True):
    dest.mkdir()
    asset=dest/image.name
    write(asset,data)
    seed=json.loads(command('seed',[ROOT/'seed',asset],private=True))
    if seed['sha256']!=sha(data) or seed['used_fallback'] or not re.fullmatch(r'ff[0-9a-f]{6}',seed['seed']):
        raise RuntimeError('Invalid or fallback seed')
    argb_sha = None
    if replay:
        cfg=f'{int(seed["seed"],16)} 2 1'
        roles=command('argb',[ROOT/'classic_replay'],private=True,
                      data=f'{cfg} 0 0\n{cfg} 1 0\n'.encode())
        write(dest/'roles.tsv',roles)
        canonical = b'\n'.join(b' '.join(line.split()[3:]) for line in roles.splitlines())
        write(dest/'canonical-roles.tsv',canonical)
        argb_sha = sha(canonical)
    output=dest/'schemes'
    command('adapter',[ROOT/'monet_kde_generate','--seed',seed['seed'],
                        '--variant','tonal_spot','--spec','2025','--contrast','0','--output',output],private=True)
    colors=(output/'MonetKDELight.colors').read_bytes()
    named,count=re.subn(rb'(?m)^Name=.*$',b'Name='+identity.encode(),colors)
    if count!=1:
        raise RuntimeError('Unexpected adapter schema name fields')
    write(dest/(identity+'.colors'),named)
    event(kind='ENGINE_GENERATED_MAPPED_PRIVATE',image=str(image),image_sha256=seed['sha256'],
          seed=seed['seed'],argb_sha256=argb_sha,scheme_sha256=sha(named),scheme=identity,
          adapter_sha256=sha(colors),provider_sha256=PIN,variant='tonal_spot',spec=2025,contrast=0,screen=0)
    return named,argb_sha,seed['seed']



POLL_SECONDS=2
GESTURE_SECONDS=120
MAX_POLLS=60


def check_identity(before, current):
    if any(current[k]!=v for k,v in before.items() if k not in ('image','preview')):
        raise RuntimeError('Wallpaper identity or invariant properties changed')


def await_change(previous, expected, baseline, previous_meta, guard, *,
                 clock=time.monotonic, sleep=time.sleep, deadline=None):
    if deadline is None:
        deadline=clock()+GESTURE_SECONDS
    candidate=None
    preview_pending=False
    for poll in range(1,MAX_POLLS+1):
        if clock()>=deadline:
            break
        guard()
        path,identity=observation(snapshot())
        check_identity(baseline,identity)
        if path not in (previous,expected):
            raise RuntimeError('Unexpected wallpaper transition')
        data,meta=read_file(path)
        retained_meta=meta if path==previous else read_file(previous)[1]
        if retained_meta!=previous_meta:
            raise RuntimeError('Previous wallpaper file changed')
        now=clock()
        if now>=deadline:
            break
        if identity['preview'] is not None:
            event(kind='PREVIEW_PENDING',poll=poll,deadline=deadline,
                  image=str(path),preview=identity['preview'])
            preview_pending=True
            candidate=None
        elif path==previous:
            event(kind='PREVIEW_CANCELLED' if preview_pending else 'STABLE_COMMITTED',
                  poll=poll,deadline=deadline,image=str(path))
            preview_pending=False
            candidate=None
        else:
            preview_pending=False
            if candidate is None:
                candidate=(identity,meta,now)
                event(kind='COMMIT_CANDIDATE',poll=poll,deadline=deadline,image=str(path),sha256=meta['sha256'])
            elif (identity,meta)!=candidate[:2]:
                raise RuntimeError('Wallpaper changed during confirmation')
            elif now-candidate[2]>=POLL_SECONDS:
                guard()
                if clock()>=deadline:
                    break
                event(kind='COMMIT_CONFIRMED',poll=poll,image=str(path),sha256=meta['sha256'])
                return path,identity,data,meta
        remaining=deadline-clock()
        if remaining<=0:
            break
        sleep(min(POLL_SECONDS,remaining))
    event(kind='TIMEOUT',deadline=deadline,preview_pending=preview_pending)
    raise RuntimeError('No confirmed change before timeout')


def recheck_commit(path, identity, meta):
    current, observed=observation(snapshot())
    if current!=path or observed!=identity or read_file(path)[1]!=meta:
        raise RuntimeError('Source changed or preview resumed before commit')
    if sha(PRISM.read_bytes())!=PIN:
        raise RuntimeError('PRISM pin differs before commit')


def watch_private(*, replay=True):
    path, baseline = observation(snapshot())
    if baseline['preview'] is not None:
        raise RuntimeError('Start from committed wallpaper')
    data, previous_meta = read_file(path)
    generation(path, data, RUN/'initial', 'prism-private-initial', replay=replay)
    previous = path
    for index in (1, 2):
        expected = next(image for image in IMAGES if image != previous)
        path, observed, data, meta = await_change(
            previous, expected, baseline, previous_meta, lambda: None)
        recheck_commit(path, observed, meta)
        generation(path, data, RUN/f'generation-{index}', f'prism-private-{index}', replay=replay)
        previous, previous_meta = path, meta
    event(kind='WATCHER_FINISHED', mode='SAFE_MANUAL')


def main():
    global RUN
    import argparse
    parser=argparse.ArgumentParser(description='Private PRISM Classic KDE trial bridge (Light, Orange/Blue fixtures)')
    parser.add_argument('--version',action='version',version='prism-kde-wallpaper-bridge 5.1.0-2 SAFE_MANUAL')
    mode=parser.add_mutually_exclusive_group(required=True)
    mode.add_argument('--analyze',metavar='IMAGE',type=Path,help='Generate private artifacts, no KDE observation or apply')
    mode.add_argument('--watch-private', action='store_true', help='Observe two confirmed changes and generate privately')
    mode.add_argument('--export-private', metavar='IMAGE', type=Path, help='Generate and explicitly export Light/Dark outside KDE')
    mode.add_argument('--revoke-export', action='store_true')
    mode.add_argument('--live', action='store_true', help='Retired: fails closed')
    mode.add_argument('--rollback', metavar='RUN', help='Retired: no removal of legacy trials')
    parser.add_argument('--no-replay', action='store_true', help='Skip diagnostic ARGB replay; preserve seed, provider and scheme pins')
    args=parser.parse_args()
    os.umask(0o077)
    try:
        if args.live or args.rollback:
            deny_kde_write()
        if args.revoke_export:
            revoke('bridge')
            return 0
        state=xdg('XDG_STATE_HOME',str(Path.home()/'.local/state'))
        base=state/DATA
        base.mkdir(mode=0o700,parents=True,exist_ok=True)
        owned_directory(base)
        suffix=f'{time.strftime("%Y%m%dT%H%M%S")}-{os.getpid()}'
        RUN=base/suffix
        RUN.mkdir()
        print(RUN,flush=True)
        for sub in ('raw','backup','private/home','private/tmp','private/config','private/data','private/cache','private/runtime','private/state'):
            (RUN/sub).mkdir(parents=True)
        if sha(PRISM.read_bytes())!=PIN:
            raise RuntimeError('PRISM pin differs')
        image = args.analyze or args.export_private
        if image is not None:
            path = image.absolute()
            dest = RUN/'analysis'
            generation(path,read_file(path)[0],dest,'analysis-private', replay=not args.no_replay)
            if args.export_private is not None:
                schemes = {mode: (dest/'schemes'/f'MonetKDE{mode.title()}.colors').read_bytes()
                           for mode in ('light', 'dark')}
                print(export_schemes(schemes, 'bridge'), flush=True)
        else:
            if not (os.environ.get('WAYLAND_DISPLAY') and os.environ.get('DBUS_SESSION_BUS_ADDRESS')):
                raise RuntimeError('Private observation requires the Plasma Wayland session')
            watch_private(replay=not args.no_replay)
    except (Exception,KeyboardInterrupt) as error:
        if RUN is not None and (RUN/'raw').is_dir():
            event(kind='STOP',reason=str(error))
        print(f'STOP: {error}',file=sys.stderr)
        return 1
    return 0


if __name__=='__main__':
    sys.exit(main())
