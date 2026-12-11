#!/usr/bin/python3 -I
"""Opt-in Plasma wallpaper following for one physically identified desktop."""
import argparse
from contextlib import contextmanager
import hashlib
import json
import os
from pathlib import Path
import re
import signal
import stat
import subprocess
import sys
import tempfile
import time
from urllib.parse import unquote, urlsplit

sys.path.insert(0, str(Path(__file__).resolve().parent.parent/'monet-kde-theme-controller'))
import writer_guard as common

OBSERVER = '/usr/lib/prism-kde-wallpaper-bridge/observer'
WORKER = '/usr/bin/monet-kde-wallpaper'
APPLY = '/usr/bin/plasma-apply-colorscheme'
PIN = '4db72135fdd32505a0824595f942e74841cefb0d82d1db3ab68d272c9eae6af0'
ARCHIVE = Path('/usr/lib/prism-color-engine/classic/lib/libmonet_engine.a')
LEGACY = ('monet-kde-static-follow.service', 'monet-kde@0.service')
MODES = ('Light', 'Dark')
IMAGE_SUFFIXES = {'.jpg', '.jpeg', '.png', '.webp'}


class Hold(RuntimeError):
    pass


class Unsupported(ValueError):
    pass


def emit(kind, **fields):
    print(json.dumps({'event':kind, **fields}, sort_keys=True), flush=True)


def sha(data):
    return hashlib.sha256(data).hexdigest()


def read(path, limit, owned=False):
    if path.resolve() != path:
        raise Hold(f'Percorso non canonico: {path}')
    fd = os.open(path, os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK)
    with os.fdopen(fd, 'rb') as stream:
        info = os.fstat(stream.fileno())
        if not stat.S_ISREG(info.st_mode) or (owned and (info.st_uid != os.getuid() or
                info.st_nlink != 1 or info.st_mode & 0o022)):
            raise Hold(f'File non valido: {path}')
        data = stream.read(limit+1)
        after = os.fstat(stream.fileno())
        now = path.lstat()
        if (len(data)>limit or not os.path.samestat(info, now)
                or info.st_ctime_ns != after.st_ctime_ns or info.st_ctime_ns != now.st_ctime_ns):
            raise Hold(f'File cambiato durante la lettura o troppo grande: {path}')
        return data


def command(argv, timeout=15, env=None):
    proc = subprocess.run(argv, capture_output=True, timeout=timeout, env=env)
    if proc.returncode:
        raise Hold(f'{Path(argv[0]).name} rc={proc.returncode}: {proc.stderr.decode(errors="replace")[-1500:]}')
    return proc.stdout


def kde():
    selected = command(['/usr/bin/kreadconfig6','--file','kdeglobals','--group','General',
                        '--key','ColorScheme']).decode().strip()
    if not re.fullmatch(r'[\w .-]+',selected) or selected in ('.','..'):
        raise Hold('Schema KDE non identificabile')
    config = Path(os.environ.get('XDG_CONFIG_HOME') or Path.home()/'.config')/'kdeglobals'
    return {'scheme':selected,'config':sha(read(config,8*1024*1024,True))}


def legacy_stopped():
    for unit in LEGACY:
        active = command(['/usr/bin/systemctl','--user','show','-p','ActiveState','--value',unit]).strip()
        if active != b'inactive':
            raise Hold(f'Writer legacy non inattivo: {unit} ({active.decode()})')
    rows=command(['/usr/bin/systemctl','--user','list-units','--all','--plain',
                  '--no-legend','--no-pager','monet-kde@*.service']).decode()
    for line in rows.splitlines():
        fields=line.split()
        if len(fields) >= 3 and fields[2] != 'inactive':
            raise Hold(f'Istanza legacy presente: {fields[0]}')
    blocked = {'monet-kde-static-follow','monet-kde-static-follow-cleanup',
               'monet-kde-theme-controller','prism-kde-wallpaper-bridge','plasma-apply-colorscheme'}
    for process in Path('/proc').iterdir():
        if not process.name.isdecimal():
            continue
        try:
            if process.stat().st_uid != os.getuid():
                continue
            args=(process/'cmdline').read_bytes().split(b'\0')
        except FileNotFoundError:
            continue
        if any(Path(os.fsdecode(a)).name in blocked for a in args[:3] if a):
            raise Hold(f'Possibile writer concorrente PID {process.name}')


def source(frame, index, *, allow_unsupported_format=False):
    if frame.get('type') != 'snapshot' or frame.get('coherent') is not True:
        raise Unsupported('snapshot incoerente')
    screens = [s for s in frame['topology']['screens'] if s.get('plasma_index')==index]
    activity = frame['identity_after']['current_activity']
    rows = [r for r in frame['records'] if r.get('active') is True and r.get('kind')=='desktop'
            and r.get('screen')==index and r.get('activity')==activity]
    if len(screens)!=1 or len(rows)!=1:
        raise Unsupported('output o containment ambiguo')
    s,r = screens[0], rows[0]
    if not s.get('connector') or r.get('connector')!=s['connector'] or r.get('geometry')!=s['logical_geometry']:
        raise Unsupported('binding fisico non verificato')
    p = r['parameters']
    if (r.get('plugin')!='org.kde.image' or p.get('wallpaperPlugin')!='org.kde.image'
            or r.get('parameters_match_plugin') is not True or r.get('parameters_stable_twice') is not True
            or p.get('ForceImageAnimation') is not False):
        raise Unsupported('plugin o parametri non supportati')
    if p.get('PreviewImage')!='null':
        raise Unsupported('anteprima non consolidata')
    uri = p.get('Image')
    if not uri:
        raise Unsupported('Image temporaneamente vuota')
    if not isinstance(uri,str) or re.search(r'[\x00-\x20\x7f]|%(?![0-9a-fA-F]{2})',uri):
        raise Unsupported('URL wallpaper malformato')
    url = urlsplit(uri)
    if url.scheme!='file' or url.netloc or url.query:
        raise Unsupported('URL wallpaper non locale')
    path = Path(unquote(url.path, errors='strict'))
    if not path.is_absolute():
        raise Unsupported('Percorso wallpaper locale non assoluto')
    binding = [frame['owner'],activity,index,r['containment'],s['connector'],s.get('edid_sha256'),s['logical_geometry']]
    if path.is_dir():
        try:
            path=resolve_package(uri,path,url.fragment,s.get('physical_size'),p.get('DynamicMode'))
        except Unsupported:
            if not allow_unsupported_format:
                raise
            return binding,None
    elif url.fragment:
        raise Unsupported('Frammento richiesto su un file wallpaper')
    if path.suffix.lower() not in IMAGE_SUFFIXES:
        if allow_unsupported_format:
            return binding,None
        raise Unsupported(f'Formato wallpaper non supportato: suffisso {path.suffix or "assente"}')
    return binding,path


def resolve_package(uri, root, variant, size, mode):
    if variant == 'day-night':
        raise Unsupported(f'Wallpaper dinamico #day-night senza raster attivo osservabile: {uri}')
    if variant not in ('','light','dark'):
        raise Unsupported(f'Variante non supportata: {uri}')
    if not isinstance(size,list) or len(size)!=2 or any(type(n) is not int or not 1<=n<=16384 for n in size):
        raise Unsupported('Dimensione fisica del display assente o invalida')
    if type(mode) is not int or mode not in (0,1,2,3):
        raise Unsupported('DynamicMode non verificato')
    # A plain URI can be reconstructed only if the package exposes one
    # polarity and the backend is not configured to force the dark variant.
    if not variant and (mode==2 or (root/'contents/images_dark').exists()
                        or (root/'contents/images_daynight').exists()):
        raise Unsupported(f'Pacchetto con variante attiva non attestata: {uri}')
    try:
        result=json.loads(command([WORKER,'--resolve-package',uri,'--target-width',str(size[0]),
                                   '--target-height',str(size[1]),'--package-dynamic-mode',str(mode)]))
    except (Hold,OSError,ValueError,subprocess.SubprocessError) as exc:
        raise Unsupported(f'Resolver KDE: {uri}: {exc}') from exc
    if (result.get('resolution_status')!='resolved_package_candidate'
            or result.get('file_selection_verified') is not True
            or result.get('original_uri')!=uri):
        raise Unsupported(f'{uri}: {result.get("reason","nessun asset verificato")}')
    selected=Path(result['selected_asset'])
    if not selected.is_absolute() or selected != selected.resolve() or not selected.is_relative_to(root.resolve()):
        raise Unsupported(f'Asset fuori dal pacchetto: {uri}')
    return selected


def frame_source(frame,index,*,allow_unsupported_format=False):
    try:
        binding,path=source(frame,index,allow_unsupported_format=allow_unsupported_format)
        return binding,path,sha(read(path,64*1024*1024)) if path is not None else None
    except (ValueError,TypeError,KeyError,OSError,Hold) as exc:
        raise Unsupported(str(exc)) from exc


def fresh(index,*,allow_unsupported_format=False):
    env = os.environ | {'QT_QPA_PLATFORM':'wayland','QT_QPA_PLATFORMTHEME':'generic'}
    return frame_source(json.loads(command([OBSERVER,'--snapshot'],env=env)),index,
                        allow_unsupported_format=allow_unsupported_format)


def generate(path, digest, scratch):
    # The generator sees the same immutable bytes the observer accepted.
    image = scratch/('source'+path.suffix.lower())
    data = read(path,64*1024*1024)
    if sha(data)!=digest:
        raise Unsupported('wallpaper mutato durante la lettura')
    image.write_bytes(data)
    for var in ('home','config','data','state','runtime','cache'):
        (scratch/var).mkdir(mode=0o700)
    env={'HOME':str(scratch/'home'),'PATH':'/usr/bin','LC_ALL':'C',
         'DBUS_SESSION_BUS_ADDRESS':f'unix:path={scratch}/absent-bus',
         'DBUS_SYSTEM_BUS_ADDRESS':f'unix:path={scratch}/absent-system'}
    env |= {f'XDG_{var.upper()}_HOME':str(scratch/var) for var in ('config','data','state','cache')}
    env['XDG_RUNTIME_DIR']=str(scratch/'runtime')
    output=scratch/'output'
    command([WORKER,'--image',str(image),'--output',str(output),'--variant','fidelity','--spec','2025',
             '--contrast','0','--json'],90,env)
    meta=json.loads(read(output/'current.json',1024*1024))
    generation=meta['generation']
    if re.fullmatch(r'[0-9a-f]{64}',generation) is None or meta['source_sha256']!=digest:
        raise Hold('Generazione non correlata al wallpaper')
    receipt=json.loads(read(output/generation/'receipt.json',1024*1024))
    result={}
    for mode in MODES:
        scheme_data=read(output/generation/f'MonetKDE{mode}.colors',1024*1024)
        if sha(scheme_data)!=receipt[f'{mode.lower()}_sha256']:
            raise Hold('SHA-256 dello schema diverso dalla ricevuta')
        result[mode]=scheme_data
    emit('GENERATED', requested_spec=meta.get('requested_spec'),effective_spec=meta.get('effective_spec'),
         digest=digest, hashes={mode:sha(data) for mode,data in result.items()})
    return result


def fsync_dir(path):
    fd=os.open(path,os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW)
    try:
        os.fsync(fd)
    finally:
        os.close(fd)


def state_write(path, state):
    fd,tmp=tempfile.mkstemp(prefix='.state-',dir=path.parent)
    with os.fdopen(fd,'w') as stream:
        json.dump(state,stream,sort_keys=True)
        stream.flush()
        os.fsync(stream.fileno())
    os.replace(tmp,path)
    fsync_dir(path.parent)


def guarded_catalog():
    home=Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')
    catalog=home/'color-schemes'
    if catalog.resolve()!=catalog or not catalog.is_absolute():
        raise Hold('Catalogo utente non canonico')
    catalog.mkdir(mode=0o700,parents=True,exist_ok=True)
    for path in (home,catalog):
        info=path.lstat()
        if info.st_uid!=os.getuid() or not stat.S_ISDIR(info.st_mode) or info.st_mode&0o022:
            raise Hold('Catalogo non posseduto o scrivibile da terzi')
    return catalog


def current_bytes(path):
    try:
        return read(path,1024*1024,True)
    except FileNotFoundError:
        return None


def publish(path, payload, expected):
    def check():
        data=current_bytes(path)
        if (sha(data) if data is not None else None)!=expected:
            raise Hold(f'Collisione o schema modificato: {path.name}')
    check()
    fd,temp=tempfile.mkstemp(prefix='.prism-auto-',dir=path.parent)
    try:
        with os.fdopen(fd,'wb') as stream:
            stream.write(payload)
            stream.flush()
            os.fsync(stream.fileno())
        check()
        if expected is None:
            os.link(temp,path,follow_symlinks=False)
        else:
            os.replace(temp,path)
            temp=None
        fsync_dir(path.parent)
    finally:
        if temp is not None:
            os.unlink(temp)


def guarded_kde(state):
    current=kde()
    expected=state['expected']
    differences=[]
    if current['scheme'] != expected['scheme']:
        differences.append(f"ColorScheme atteso={expected['scheme']} osservato={current['scheme']}")
    if current['config'] != expected['config']:
        differences.append(f"kdeglobals SHA-256 atteso={expected['config']} osservato={current['config']}")
    if differences:
        raise Hold('; '.join(differences) + '; scelta esterna preservata')
    return current


def verify_owned_selection(state, selected):
    name=selected['scheme']
    slot=re.fullmatch(r'PRISM-Auto-(Light|Dark)-[AB]',name)
    if slot is None or name not in state['owned']:
        raise Hold(f"ColorScheme {name} non registrato come slot posseduto")
    catalog=Path(os.environ.get('XDG_DATA_HOME') or Path.home()/'.local/share')/'color-schemes'
    path=catalog/(name+'.colors')
    data=current_bytes(path)
    if data is None or sha(data)!=state['owned'][name]:
        raise Hold(f"SHA-256 dello slot {name} non coincide con il journal")
    actual=command(['/usr/bin/kreadconfig6','--file','kdeglobals','--group',
                    'General','--key','ColorSchemeHash']).decode().strip()
    if actual != hashlib.sha1(data).hexdigest():
        raise Hold(f"ColorSchemeHash KDE non coincide con i byte dello slot {name}")
    return slot[1]


def verify_resume(state):
    current=guarded_kde(state)
    if current['scheme'].startswith('PRISM-Auto-'):
        verify_owned_selection(state,current)
    if state.get('last') == current['scheme']:
        emit('RESUMED',scheme=current['scheme'],mode=state['mode'])


def reacquire(path,state,screen=None):
    if state['phase']=='PENDING':
        raise Hold('PENDING preservato; verificare intent e file')
    legacy_stopped()
    with common.authority():
        selected=kde()
        mode=verify_owned_selection(state,selected)
        screen=state.get('screen',0) if screen is None else screen
        bus=bus_id()
        binding,image,digest=fresh(screen,allow_unsupported_format=True)
        if kde()!=selected or bus_id()!=bus:
            raise Hold('ColorScheme, configurazione o bus cambiati durante la riacquisizione')
        verify_owned_selection(state,selected)
        state.update(phase='ARMED',mode=mode,screen=screen,bus=bus,expected=selected,
                     binding=binding,digest=digest,last=selected['scheme'])
        state_write(path,state)
    emit('REACQUIRED',scheme=selected['scheme'],mode=mode,screen=screen,
         waiting_for_supported_wallpaper=digest is None,
         source=str(image) if image is not None else None)


def step(path, state, candidate):
    guarded_kde(state)
    binding,image,digest=candidate
    if state['binding'] is not None and binding[:6]!=state['binding'][:6]:
        raise Hold('Owner, attività o output cambiato; serve un nuovo consenso')
    if state['binding'] is None:
        state.update(binding=binding,digest=digest)
        state_write(path,state)
        emit('BASELINE',digest=digest,mode=state['mode'])
        return
    if digest==state['digest']:
        return
    with tempfile.TemporaryDirectory(prefix='generate-',dir=path.parent) as temp:
        payloads=generate(image,digest,Path(temp))
    with common.authority():
        legacy_stopped()
        guarded_kde(state)
        if fresh(state['screen'])!=candidate:
            raise Unsupported('sorgente sostituita prima del commit')
        catalog=guarded_catalog()
        selected=state['expected']['scheme']
        targets={}
        for mode,payload in payloads.items():
            first=f'PRISM-Auto-{mode}-A'
            name=f'PRISM-Auto-{mode}-B' if selected==first else first
            # Alternate the applied ID; the non-selected polarity retains a single slot.
            if mode==state['mode'] and state.get('last')==first:
                name=f'PRISM-Auto-{mode}-B'
            label=f'PRISM Auto {mode} ({name[-1]})'.encode()
            data,count=re.subn(rb'(?m)^Name=[^\r\n]*$',b'Name='+label,payload)
            if count!=1 or name==selected:
                raise Hold('Slot non sicuro o nome schema ambiguo')
            targets[name]=data
        target=next(name for name in targets if name.startswith(f'PRISM-Auto-{state["mode"]}-'))
        state.update(phase='PENDING',intent={'scheme':target,'digest':digest,
                    'files':{name:sha(data) for name,data in targets.items()}})
        state_write(path,state)
        for name,data in targets.items():
            guarded_kde(state)
            dest=catalog/(name+'.colors')
            publish(dest,data,state['owned'].get(name))
        guarded_kde(state)
        if fresh(state['screen'])!=candidate:
            raise Hold('Sorgente mutata dopo la pubblicazione, nessun apply')
        guarded_kde(state)
        for name,data in targets.items():
            if current_bytes(catalog/(name+'.colors'))!=data:
                raise Hold('File del catalogo mutato prima dell’apply')
        # KDE offers no atomic compare-and-swap for this transition.
        command([APPLY,target],30)
        after=kde()
        if after['scheme']!=target or current_bytes(catalog/(target+'.colors'))!=targets[target]:
            raise Hold('Selezione KDE o contenuto non confermati')
        state['owned'].update(state['intent']['files'])
        state.update(phase='ARMED',expected=after,digest=digest,last=target)
        state.pop('intent')
        state_write(path,state)
        emit('APPLIED',scheme=target,mode=state['mode'],digest=digest,source=str(image))


def bus_id():
    return command(['/usr/bin/busctl','--user','call','org.freedesktop.DBus','/org/freedesktop/DBus',
                    'org.freedesktop.DBus','GetId']).decode().strip()


def watch(path,state):
    # The installed observer reconciles at intervals because signal delivery is not guaranteed.
    # A wallpaper signal also causes an immediate bounded recapture.
    env=os.environ | {'QT_QPA_PLATFORM':'wayland','QT_QPA_PLATFORMTHEME':'generic'}
    child=subprocess.Popen([OBSERVER,'--watch-authorized','--interval-ms','3000','--duration-seconds','0'],
                           stdout=subprocess.PIPE,text=True,env=env)
    try:
        candidate=None
        issue=None
        stamp=0.0
        for line in child.stdout:
            guarded_kde(state)
            row=json.loads(line)
            if row.get('type')=='observer_started':
                emit('OBSERVER_STARTED',wallpaper_signal=row.get('wallpaper_match_registered'))
                continue
            try:
                if row.get('type')=='signal':
                    if row.get('signal') in ('NameOwnerChanged','CurrentActivityChanged'):
                        raise Hold('Owner Plasma o attività modificato')
                    if row.get('signal')!='wallpaperChanged' or row.get('screen')!=state['screen']:
                        continue
                    observed=fresh(state['screen'])
                else:
                    observed=frame_source(row,state['screen'])
                if observed!=candidate:
                    candidate,stamp=observed,time.monotonic()
                elif time.monotonic()-stamp>=1:
                    step(path,state,candidate)
            except Unsupported as exc:
                if state['phase']=='PENDING':
                    raise
                detail=str(exc)
                if detail!=issue:
                    emit('SOURCE_UNSUPPORTED',detail=detail,screen=state['screen'])
                    issue=detail
                candidate=None
            else:
                if issue is not None:
                    emit('SOURCE_AVAILABLE',source=str(observed[1]),screen=state['screen'])
                    issue=None
        raise RuntimeError(f'Observer terminato: rc={child.wait(timeout=5)}')
    finally:
        if child.poll() is None:
            child.terminate()
            try:
                child.wait(timeout=5)
            except subprocess.TimeoutExpired:
                child.kill()
                child.wait()


def resume_session(path,state):
    current_bus=bus_id()
    if state['bus']==current_bus:
        verify_resume(state)
        return
    with common.authority():
        selected=guarded_kde(state)
        verify_owned_selection(state,selected)
        binding,_,_=fresh(state['screen'],allow_unsupported_format=True)
        old=state.get('binding')
        if not old or not binding[5] or binding[1:6]!=old[1:6]:
            raise Hold('Cambio sessione: attività, containment o display fisico non verificati')
        if bus_id()!=current_bus:
            raise Hold('Cambio del bus durante la verifica di ripresa')
        guarded_kde(state)
        verify_owned_selection(state,selected)
        state.update(bus=current_bus,binding=binding)
        state_write(path,state)
    emit('RESUMED',scheme=selected['scheme'],mode=state['mode'],new_session=True)


def interrupted(*_):
    raise KeyboardInterrupt


def main():
    parser=argparse.ArgumentParser(description=__doc__)
    parser.add_argument('action',choices=['arm','run','status','disarm','reacquire'])
    parser.add_argument('--mode',choices=MODES,default='Light')
    parser.add_argument('--screen',type=int)
    args=parser.parse_args()
    os.umask(0o077)
    signal.signal(signal.SIGTERM,interrupted)
    root=common.state_path()/'auto-follow'
    path=root/'state.json'
    try:
        if os.getuid()==0 or (args.screen is not None and args.screen<0):
            raise Hold('UID o schermo non valido')
        with common.directory(root,create=True) as fd, common.lock(fd,'service.lock'):
            try:
                state=json.loads(read(path,1024*1024,True))
                if state['version']!=1 or state['phase'] not in ('ARMED','PENDING','DISARMED','SUSPENDED'):
                    raise Hold('Journal non compatibile')
            except FileNotFoundError:
                state={'version':1,'phase':'DISARMED','owned':{}}
            if args.action=='status':
                emit('STATUS',**state)
            elif args.action=='disarm':
                if state['phase']=='PENDING':
                    raise Hold('PENDING preservato; verificare intent e file')
                state['phase']='DISARMED'
                state_write(path,state)
            elif args.action=='reacquire':
                reacquire(path,state,args.screen)
            elif args.action=='arm':
                if state['phase']=='PENDING':
                    raise Hold('PENDING preservato; verificare intent e file')
                legacy_stopped()
                with common.authority():
                    selected=kde()
                    screen=0 if args.screen is None else args.screen
                    state.update(phase='ARMED',mode=args.mode,screen=screen,bus=bus_id(),
                                 expected=selected,previous=selected['scheme'],binding=None,digest=None)
                    state_write(path,state)
                    emit('ARMED',mode=args.mode,screen=screen,previous=selected['scheme'])
            else:
                if state['phase']!='ARMED':
                    emit('SUSPENDED',phase=state['phase'],detail='Nessuna autorizzazione operativa; journal preservato')
                    return 0
                if sha(read(ARCHIVE,64*1024*1024))!=PIN:
                    raise RuntimeError('PRISM Classic installato diverso dal pin')
                try:
                    legacy_stopped()
                    resume_session(path,state)
                    watch(path,state)
                except KeyboardInterrupt:
                    emit('STOPPED',phase=state['phase'])
                    return 0
                except (Hold,Unsupported) as exc:
                    if state['phase']!='PENDING':
                        state['phase']='SUSPENDED'
                        state_write(path,state)
                    emit('SUSPENDED',phase=state['phase'],detail=str(exc))
                    return 0
        return 0
    except (ValueError,KeyError,OSError,RuntimeError,subprocess.SubprocessError) as exc:
        emit('STOP',detail=str(exc))
        return 1


if __name__=='__main__':
    sys.exit(main())
