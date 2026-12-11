"""Native KDE integration: validate R3 input, register schemes, delegate to KDE.

No kdeglobals writes, palette supervision or application-specific control.
"""
import json
import hashlib
import os
from pathlib import Path
import queue
import signal
import subprocess
import threading
import tempfile

from controller import Invalid, ini, load_generation, read
from writer_guard import deny_kde_write


PROBE = str(Path(__file__).resolve().parent/'monet-kde-session-probe')
PUBLISHER = str(Path(__file__).resolve().parents[2]/'bin/monet-kde-wallpaper')


def inspect_kde(probe=PROBE):
    result = subprocess.run([probe], check=True, capture_output=True, text=True, timeout=15)
    return json.loads(result.stdout)


MANAGED_HEADER = b'# Monet KDE controller managed scheme R7 v1\n'


def managed_bytes(data, mode, slot):
    """Wrap a catalog copy; producer files and chromatic groups stay untouched."""
    label = ini(data)['General']['Name']
    body = data.replace(('Name='+label).encode(),
                        ('Name=Monet KDE '+mode.title()+' ('+str(slot)+')').encode(), 1)
    return MANAGED_HEADER+b'# SHA256: '+hashlib.sha256(body).hexdigest().encode()+b'\n'+body


def managed_read(path):
    """Only our intact, regular catalog copies may be replaced."""
    if path.is_symlink():
        raise Invalid('user schema destination conflict: '+str(path))
    try:
        data = read(path)
    except FileNotFoundError:
        return None
    parts = data.split(b'\n', 2)
    if (len(parts) != 3 or parts[0]+b'\n' != MANAGED_HEADER or
            parts[1] != b'# SHA256: '+hashlib.sha256(parts[2]).hexdigest().encode()):
        raise Invalid('user schema destination conflict: '+str(path))
    return data


def apply_generation(publication, mode='follow-kde', probe=PROBE, applier=None,
                     stopped=None, loaded=None, *, authorized=False):
    if stopped is not None and stopped():
        return {'status': 'disabled', 'applied': False}
    deny_kde_write()


class NativeConsumer:
    """One accepted new source -> one KDE request; no palette monitoring."""
    def __init__(self, publication, mode='follow-kde', apply=apply_generation):
        self.publication = Path(publication)
        self.mode = mode
        self.apply = apply
        self.enabled = True
        self.last_source = None

    def disable(self):
        self.enabled = False

    def consume(self, event):
        if not self.enabled:
            return {'status': 'disabled', 'applied': False}
        if event.get('status') != 'generated':
            return None
        loaded = load_generation(self.publication)
        if loaded[0]['generation'] != event['metadata']['generation']:
            return {'status': 'superseded', 'applied': False}
        meta = loaded[0]
        key = (meta['source_sha256'], meta.get('variant'), meta.get('requested_spec'),
               meta.get('effective_spec'), meta.get('contrast'))
        if key == self.last_source:
            return {'status': 'unchanged', 'applied': False}
        result = {'status': 'generated_private', 'applied': False,
                  'generation': meta['generation'], 'publication': str(self.publication)}
        if result.get('status') == 'generated_private':
            self.last_source = key
        return result


def observe(output, selectors, mode='follow-kde', publisher=PUBLISHER,
            probe=PROBE, applier=None, emit=lambda event: print(json.dumps(event), flush=True)):
    """Consume Observer JSON events through a pipe, without publication polling."""
    if not selectors:
        raise Invalid('native observation requires an explicit Plasma source selector')
    output = Path(output).absolute()
    consumer = NativeConsumer(output/'current.json', mode)
    events = queue.Queue()
    child = subprocess.Popen([publisher, '--observe', '--event-driven', '--json',
                              '--output', str(output), *selectors],
                             stdout=subprocess.PIPE, text=True)
    def receive():
        try:
            for line in child.stdout:
                events.put(json.loads(line))
        except (ValueError, OSError) as error:
            events.put({'status': 'error', 'detail': str(error)})
        finally:
            events.put(None)
    reader = threading.Thread(target=receive, daemon=True)
    reader.start()
    def stop(signum, frame):
        consumer.disable()
        if child.poll() is None:
            child.terminate()
    handlers = {sig: signal.signal(sig, stop) for sig in (signal.SIGTERM, signal.SIGINT)}
    try:
        while consumer.enabled:
            try:
                event = events.get(timeout=0.2)
            except queue.Empty:
                continue
            if event is None:
                break
            # consume() skips events whose publication has already been superseded.
            emit({'producer': event})
            if event.get('status') == 'generated':
                try:
                    result = consumer.consume(event)
                    if result:
                        emit(result)
                except (ValueError, OSError, subprocess.SubprocessError, KeyError) as error:
                    emit({'status': 'error', 'detail': str(error), 'applied': False})
        if consumer.enabled and child.wait(timeout=5) != 0:
            raise Invalid('wallpaper observer exited with error')
        return {'status': 'stopped', 'automation_enabled': False}
    finally:
        consumer.disable()
        if child.poll() is None:
            child.terminate()
        try:
            child.wait(timeout=10)
        except subprocess.TimeoutExpired:
            child.kill()
            child.wait()
        reader.join(timeout=2)
        child.stdout.close()
        for sig, handler in handlers.items():
            signal.signal(sig, handler)
