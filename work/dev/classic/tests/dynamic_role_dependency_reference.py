#!/usr/bin/env python3
"""Replay selected, already captured E1 relations; never run a callback or getTone."""
import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess

ROOT = Path(__file__).resolve().parent.parent
E1 = ROOT / 'tests/fixtures/dynamic-role-dependencies-r3e1'
FIXTURE = ROOT / 'tests/fixtures/dynamic-role-dependencies-r3e2b/comparison.json'

def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def extract():
    traces = json.loads((E1 / 'traces.json').read_text())
    selected = {f'{stem}_{v}' for stem in ('single', 'two', 'curve_absent') for v in range(3)}
    cases = []
    for case in traces['cases']:
        if case['id'] not in selected:
            continue
        rows, expected, first = [], [], {}
        for index, event in enumerate(case['events']):
            match = re.fullmatch(r'r\.(background|second)->([bc])', event)
            if not match:
                continue
            kind, target = match.groups()
            rows.append(f'{index} r {kind} {target}\n')
            key = (kind, target)
            repeat = str(first[key]) if key in first else '-'
            first.setdefault(key, len(expected))
            expected.append(f'event:{index} {kind} {target} {repeat}')
        cases.append({'id': case['id'], 'context_spec': (2021, 2025, 2026)[int(case['id'][-1])],
                      'classification': 'REFERENCE_MATCH',
                      'input': ''.join(rows), 'expected': expected})
    assert len(cases) == 9
    return {'E1_traces_sha256': digest(E1 / 'traces.json'),
            'E1_harness_sha256': digest(E1 / 'OrderHarness.java'), 'cases': cases,
            'DESIGN_CHOICE': ['typed_edges_and_provenance', 'graph_node_snapshot',
                              'derived_missing_status', 'repeat_annotation', 'breadth_first_reachability',
                              'iterative_cycle_witnesses', 'context_vertices', 'scope_filters'],
            'UNVERIFIED': ['complete_catalog', 'all_callback_results', 'ART',
                           'runtime_cycles_from_structural_union', 'cross_process_identity'],
            'MISMATCH': []}

def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--executable', required=True)
    args = parser.parse_args()
    actual = extract()
    if actual != json.loads(FIXTURE.read_text()):
        raise SystemExit('E1 projection or fixture changed')
    count = 0
    for case in actual['cases']:
        result = subprocess.run([args.executable, 'replay', str(case['context_spec'])], input=case['input'],
                                text=True, capture_output=True, check=True)
        if result.stdout.splitlines() != [f"context-spec:{case['context_spec']}", *case['expected']]:
            raise SystemExit(f"MISMATCH {case['id']}: {result.stdout!r}")
        count += len(case['expected'])
    print(json.dumps({'REFERENCE_MATCH_cases': 9, 'observed_relations': count,
                      'DESIGN_CHOICE': 8, 'UNVERIFIED': 5, 'MISMATCH': 0}))

if __name__ == '__main__':
    main()
