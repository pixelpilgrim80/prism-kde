#!/usr/bin/env python3
"""Real Ruby publications -> automatic isolated application -> KF6 readback."""
import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
from automatic import watch
from controller import load_generation, read
from transaction import initialize, execute


def main():
    parser = argparse.ArgumentParser()
    parser.add_argument('--publisher', required=True)
    parser.add_argument('--native', required=True)
    parser.add_argument('--output', required=True)
    args = parser.parse_args()
    output = Path(args.output).absolute()
    output.mkdir(parents=True, exist_ok=True)
    lab = initialize()
    try:
        (lab/'home').mkdir()
        (lab/'empty').mkdir()
        env = dict(os.environ, HOME=str(lab/'home'), XDG_CONFIG_HOME=str(lab/'config'),
                   XDG_DATA_HOME=str(lab/'data'), XDG_CONFIG_DIRS=str(lab/'empty'),
                   XDG_DATA_DIRS=str(lab/'empty'), QT_QPA_PLATFORM='offscreen',
                   QT_QPA_PLATFORMTHEME='generic', KDE_SKIP_KDERC='1',
                   DBUS_SESSION_BUS_ADDRESS='unix:path='+str(lab/'absent-bus'))
        def publish(size):
            subprocess.run([args.publisher, '--image',
                            '/usr/share/wallpapers/GooglebookRuby/contents/images/'+size+'.png',
                            '--output', str(output/'publications'), '--json'],
                           env=env, check=True, stdout=subprocess.DEVNULL)
        publish('2560x1600')
        pointer = output/'publications/current.json'
        first = load_generation(pointer)
        state = lab/'config/kdeglobals'
        state.write_bytes(first[2]['light'][1])
        events = []
        first_state = []
        def emitted(event):
            events.append(event)
            files = load_generation(pointer)[2]
            subprocess.run([args.native, str(files['light'][0]), str(state)],
                           env=env, check=True)
            if len(events) == 1:
                first_state.append(read(state))
        def next_publication(_):
            publish('1920x1080')
        watch(lab, pointer, 'dark', iterations=2, emit=emitted, sleep=next_publication)
        assert len(events) == 2 and events[0]['generation'] != events[1]['generation']
        execute(lab, action='rollback')
        assert read(state) == first_state[0]
        result = dict(status='PASS', events=events, native_readbacks=2,
                      rollback_to_previous_generation=True, laboratory_only=True,
                      graphical_session_certified=False)
        (output/'result.json').write_text(json.dumps(result, indent=2)+'\n')
        print(json.dumps(result))
    finally:
        shutil.rmtree(lab)


if __name__ == '__main__':
    main()
