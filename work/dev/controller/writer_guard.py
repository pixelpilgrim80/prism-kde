"""Private export authority. KDE selection always belongs to the user."""
from contextlib import contextmanager, ExitStack
import fcntl
import hashlib
import json
import os
from pathlib import Path
import stat
import uuid


class WriterDenied(ValueError):
    pass


def deny_kde_write():
    raise WriterDenied("SAFE_MANUAL: KDE catalog and apply are disabled; export privately and import in KDE")


@contextmanager
def directory(path, create=False):
    path = Path(path)
    if not path.is_absolute() or '..' in path.parts or path == Path('/'):
        raise WriterDenied("unsafe directory path")
    fd = os.open('/', os.O_RDONLY | os.O_DIRECTORY)
    try:
        for part in path.parts[1:]:
            if create:
                try:
                    os.mkdir(part, 0o700, dir_fd=fd)
                except FileExistsError:
                    pass
                else:
                    os.fsync(fd)
            child = os.open(part, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
            os.close(fd)
            fd = child
        info = os.fstat(fd)
        if info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
            raise WriterDenied("unsafe authority directory")
        yield fd
    finally:
        os.close(fd)


def runtime_path():
    value = os.environ.get('XDG_RUNTIME_DIR')
    if not value:
        raise WriterDenied("missing XDG_RUNTIME_DIR")
    return Path(value)


def state_path():
    value = os.environ.get('XDG_STATE_HOME')
    return (Path(value) if value else Path.home()/'.local/state')/'prism-kde-authority'


def verify_file(fd):
    info = os.fstat(fd)
    if (not stat.S_ISREG(info.st_mode) or info.st_uid != os.getuid()
            or info.st_nlink != 1 or stat.S_IMODE(info.st_mode) != 0o600):
        raise WriterDenied("unsafe authority file")
    return info


@contextmanager
def lock(directory_fd, name):
    fd = os.open(name, os.O_RDWR | os.O_CREAT | os.O_NOFOLLOW | os.O_NONBLOCK,
                 0o600, dir_fd=directory_fd)
    try:
        info = verify_file(fd)
        try:
            fcntl.flock(fd, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except BlockingIOError as exc:
            raise WriterDenied("authority busy") from exc
        if not os.path.samestat(info, os.stat(name, dir_fd=directory_fd, follow_symlinks=False)):
            raise WriterDenied("lock identity changed")
        yield
    finally:
        os.close(fd)


def exclusive(directory_fd, name, data):
    fd = os.open(name, os.O_WRONLY | os.O_CREAT | os.O_EXCL | os.O_NOFOLLOW,
                 0o600, dir_fd=directory_fd)
    with os.fdopen(fd, 'wb') as stream:
        stream.write(data)
        stream.flush()
        os.fsync(stream.fileno())
    os.fsync(directory_fd)


def journal_read(fd):
    try:
        handle = os.open('journal.json', os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK, dir_fd=fd)
    except FileNotFoundError:
        # A crash during first journal installation still leaves its evidence.
        if any(name.startswith('.journal-') or name.startswith('export-') for name in os.listdir(fd)):
            raise WriterDenied("unreconciled authority artifacts")
        return {'version': 1, 'epoch': 0, 'state': 'REVOKED'}
    with os.fdopen(handle, 'rb') as stream:
        verify_file(stream.fileno())
        row = json.loads(stream.read(65537))
    if (not isinstance(row, dict) or type(row.get('version')) is not int or row['version'] != 1
            or type(row.get('epoch')) is not int or row['epoch'] < 1
            or row.get('state') not in {'OWNED','PENDING','APPLIED','REVOKING','REVOKED','FAILED_HOLD'}
            or row.get('owner_uid') != os.getuid() or row.get('engine') != 'PRISM_CLASSIC'
            or row.get('scope') != 'PRIVATE_EXPORT'):
        raise WriterDenied("invalid authority journal")
    return row


def journal_write(fd, row):
    name = '.journal-' + uuid.uuid4().hex
    exclusive(fd, name, json.dumps(row, sort_keys=True).encode()+b'\n')
    os.replace(name, 'journal.json', src_dir_fd=fd, dst_dir_fd=fd)
    os.fsync(fd)


def check_auto_follow_pending(state_fd):
    try:
        directory_fd = os.open('auto-follow', os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW,
                               dir_fd=state_fd)
    except FileNotFoundError:
        return
    try:
        info = os.fstat(directory_fd)
        if info.st_uid != os.getuid() or stat.S_IMODE(info.st_mode) != 0o700:
            raise WriterDenied("unsafe Auto Follow authority directory")
        try:
            fd = os.open('state.json', os.O_RDONLY | os.O_NOFOLLOW | os.O_NONBLOCK,
                         dir_fd=directory_fd)
        except FileNotFoundError:
            return
        with os.fdopen(fd, 'rb') as stream:
            verify_file(stream.fileno())
            data = stream.read(65537)
        row = json.loads(data)
        if (len(data) > 65536 or not isinstance(row, dict) or type(row.get('version')) is not int
                or row['version'] != 1
                or row.get('phase') not in ('ARMED', 'DISARMED', 'SUSPENDED', 'PENDING')):
            raise WriterDenied("invalid Auto Follow authority state")
        if row['phase'] == 'PENDING':
            raise WriterDenied("Auto Follow PENDING requires reconciliation")
    except (OSError, ValueError) as error:
        if isinstance(error, WriterDenied):
            raise
        raise WriterDenied("cannot verify Auto Follow authority state") from error
    finally:
        os.close(directory_fd)


@contextmanager
def authority():
    base = state_path()
    with ExitStack() as stack:
        state = stack.enter_context(directory(base, create=True))
        stack.enter_context(lock(state, 'authority.lock'))
        runtime = stack.enter_context(directory(runtime_path()))
        stack.enter_context(lock(runtime, 'prism-kde-wallpaper-bridge.lock'))
        check_auto_follow_pending(state)
        if 'prism-kde-writer.pending' in os.listdir(runtime):
            raise WriterDenied('legacy runtime PENDING requires reconciliation')
        info = os.fstat(runtime)
        identity = [info.st_dev, info.st_ino]
        row = journal_read(state)
        if any(name.startswith('.journal-') for name in os.listdir(state)):
            raise WriterDenied("unreconciled journal staging")
        if row['state'] in {'OWNED','PENDING','REVOKING','FAILED_HOLD'}:
            if row['state'] != 'FAILED_HOLD':
                journal_write(state, dict(row, state='FAILED_HOLD'))
            raise WriterDenied("export requires reconciliation; previous artifacts preserved")
        yield base, state, identity, row


def export_schemes(schemes, origin):
    if set(schemes) != {'light','dark'} or any(type(data) is not bytes or not data
                                                for data in schemes.values()):
        raise WriterDenied("complete Light/Dark bytes required")
    if origin not in {'controller','bridge'}:
        raise WriterDenied("unrecognized export origin")
    hashes = {mode: hashlib.sha256(data).hexdigest() for mode,data in schemes.items()}
    with authority() as (base, fd, identity, previous):
        epoch = previous['epoch']+1
        row = {'version':1, 'epoch':epoch, 'owner_uid':os.getuid(), 'engine':'PRISM_CLASSIC',
               'scope':'PRIVATE_EXPORT', 'origin':origin, 'runtime':identity, 'schemes':hashes,
               'generation':hashlib.sha256(json.dumps(hashes, sort_keys=True).encode()).hexdigest()}
        name = f"export-{epoch}-{row['generation'][:16]}"
        journal_write(fd, dict(row, state='OWNED', export=name))
        journal_write(fd, dict(row, state='PENDING', export=name))
        os.mkdir(name, 0o700, dir_fd=fd)
        os.fsync(fd)
        child = os.open(name, os.O_RDONLY | os.O_DIRECTORY | os.O_NOFOLLOW, dir_fd=fd)
        try:
            for mode,data in sorted(schemes.items()):
                exclusive(child, f'PRISM-Classic-{mode.title()}.colors', data)
        finally:
            os.close(child)
        journal_write(fd, dict(row, state='APPLIED', export=name))
        return base/name


def revoke(origin):
    if origin not in {'controller','bridge'}:
        raise WriterDenied("unrecognized revocation origin")
    with authority() as (_, fd, identity, previous):
        row = {'version':1, 'epoch':previous['epoch']+1, 'owner_uid':os.getuid(),
               'engine':'PRISM_CLASSIC','scope':'PRIVATE_EXPORT','origin':origin,'runtime':identity}
        journal_write(fd, dict(row, state='REVOKING'))
        journal_write(fd, dict(row, state='REVOKED'))
