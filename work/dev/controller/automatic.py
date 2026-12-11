"""Explicit publication polling, restricted to the R2 isolated executor."""
import fcntl
import math
import os
from pathlib import Path
import stat
import time

from controller import Invalid, load_generation
from transaction import Sandbox, execute


def watch(root, publication, mode='follow-kde', interval=1.0, iterations=0,
          emit=lambda result: None, sleep=time.sleep):
    if not math.isfinite(interval) or interval < 0.05 or iterations < 0:
        raise Invalid('interval must be finite >= 0.05; iterations must be >= 0')
    pointer = Path(publication).absolute()
    if pointer.name != 'current.json':
        raise Invalid('automatic mode requires an explicit authoritative current.json')
    # A separate lifetime lock serializes watchers; execute takes the transaction
    # lock on every event. All destinations retain Sandbox validation.
    box = Sandbox(root)
    lock = None
    try:
        lock = os.open('automatic.lock', os.O_CREAT | os.O_RDWR | os.O_NOFOLLOW |
                       os.O_NONBLOCK, 0o600, dir_fd=box.dirs['journal'])
        st = os.fstat(lock)
        if not stat.S_ISREG(st.st_mode) or st.st_nlink != 1:
            raise Invalid('unsafe automatic lock')
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except BaseException:
        if lock is not None:
            os.close(lock)
        raise
    finally:
        box.close()
    try:
        last = None
        last_receipt = None
        context = None
        seen = set()
        count = 0
        while True:
            loaded = load_generation(pointer)
            metadata, receipt, _ = loaded
            if receipt.get('version') != 2:
                raise Invalid('automatic mode requires producer receipt v2')
            generation = metadata['generation']
            current_context = tuple(metadata.get(key) for key in ('screen', 'activity', 'containment'))
            if context is not None and current_context != context:
                raise Invalid('publication context changed; select one authoritative stream')
            if generation == last and receipt != last_receipt:
                raise Invalid('immutable generation receipt changed')
            if generation != last:
                if generation in seen:
                    raise Invalid('publication replay within watcher lifetime')
                result = execute(root, pointer, mode, _loaded=loaded)
                emit({'event': 'applied', 'generation': generation,
                      'phase': result['phase'], 'noop': result.get('noop', False),
                      'laboratory_only': True})
                last = generation
                last_receipt = receipt
                context = current_context
                seen.add(generation)
            count += 1
            if iterations and count >= iterations:
                return {'phase': 'stopped', 'polls': count, 'generation': last,
                        'laboratory_only': True}
            sleep(interval)
    finally:
        os.close(lock)
