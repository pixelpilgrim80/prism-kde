#!/usr/bin/env python3
"""Project proven E1 call entries. Unlogged returns are explicit DESIGN_CHOICE bridges."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parent.parent
E1 = ROOT / 'tests/fixtures/dynamic-role-dependencies-r3e1'
FIXTURE = ROOT / 'tests/fixtures/dynamic-role-traversal-r3e2c/comparison.json'

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def extract():
    traces = json.loads((E1 / 'traces.json').read_text())['cases']
    stems = ('leaf_repeat', 'single', 'two', 'curve_absent', 'missing_tone')
    selected = {f'{stem}_{v}' for stem in stems for v in range(3)}
    cases = []
    for case in traces:
        if case['id'] not in selected:
            continue
        spec = (2021, 2025, 2026)[int(case['id'][-1])]
        stem = case['id'].rsplit('_', 1)[0]
        commands, expected, observations, bridges = [], [], [], []
        if stem in ('single', 'two', 'curve_absent'):
            commands.append('declare r b background')
        if stem == 'two':
            commands.append('declare r c second')
        ordinal, root, child = 0, None, None
        first_request = {}
        def close(request):
            # Not claimed to be an observed Java return event.
            commands.append(f'complete {request} bridge:return-not-logged')
            expected.append(f'DESIGN_CHOICE complete {request} bridge:return-not-logged')
            bridges.append(request)
        for index, event in enumerate(case['events']):
            match = re.fullmatch(r'([arbc])\.pair:null', event)
            if not match:
                continue
            role = match.group(1)
            if child is not None:
                close(child)
                child = None
            if role in ('r', 'a'):
                if root is not None:
                    close(root)
                ordinal += 1
                root = ordinal
                command = f'root {role} event:{index}'
                parent, kind = 0, 'root'
            else:
                assert root is not None and stem in ('single', 'two')
                ordinal += 1
                child = ordinal
                parent, kind = root, 'background' if role == 'b' else 'second'
                command = f'child {root} {role} {kind} event:{index}'
            commands.append(command)
            repeat = first_request.get(role, 0)
            first_request.setdefault(role, ordinal)
            expected.append(f'REFERENCE_MATCH entry {ordinal} {role} {parent} {kind} event:{index} {spec} repeat:{repeat}')
            observations.append({'event_index': index, 'event': event, 'request': ordinal,
                                 'role_symbol': role, 'parent': parent, 'kind': kind, 'repeat_of': repeat})
        assert root is not None
        if child is not None:
            close(child)
        if case['status'] == 'OK':
            close(root)
        else:
            assert stem == 'missing_tone' and case['status'] == 'NULL_POINTER'
            commands.append(f'fail {root} observed:NULL_POINTER')
            expected.append(f'DESIGN_CHOICE fail {root} observed:NULL_POINTER')
        cases.append({'id': case['id'], 'context_spec': spec,
                      'classification': 'REFERENCE_MATCH', 'observed_status': case['status'],
                      'observed_entries': observations, 'design_return_bridges': bridges,
                      'commands': '\n'.join(commands)+'\n', 'expected': expected})
    assert len(cases) == 15
    return {'E1_traces_sha256': digest(E1 / 'traces.json'),
            'E1_harness_sha256': digest(E1 / 'OrderHarness.java'), 'cases': cases,
            'DESIGN_CHOICE': ['session_request_ids', 'state_machine_and_stack_discipline',
                              'immutable_graph_snapshot', 'rejection_events', 'missing_edge_annotation',
                              'active_recurrence_annotation', 'unlogged_return_bridges',
                              'exception_status_to_explicit_failure'],
            'UNVERIFIED': [{'id': c['id'], 'reason': 'Not projected: call identities/parentage/returns not validated by this adapter'}
                           for c in traces if c['id'] not in selected],
            'MISMATCH': []}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', required=True)
    args = parser.parse_args()
    actual = extract()
    if actual != json.loads(FIXTURE.read_text()):
        raise SystemExit('E1 source or projection changed')
    entries = bridges = stops = 0
    for case in actual['cases']:
        result = subprocess.run([args.executable, 'replay', str(case['context_spec'])],
                                input=case['commands'], capture_output=True, text=True, check=True)
        if result.stdout.splitlines() != case['expected']:
            raise SystemExit(f"MISMATCH {case['id']}: {result.stdout!r}")
        entries += len(case['observed_entries'])
        bridges += len(case['design_return_bridges'])
        stops += case['observed_status'] != 'OK'
    print(json.dumps({'REFERENCE_MATCH_cases': 15, 'observed_entries': entries,
                      'observed_null_stops': stops, 'DESIGN_CHOICE_return_bridges': bridges,
                      'DESIGN_CHOICE_categories': 8, 'UNVERIFIED_E1_cases': len(actual['UNVERIFIED']),
                      'MISMATCH': 0}))

if __name__ == '__main__':
    main()
