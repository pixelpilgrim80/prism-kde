#!/usr/bin/env python3
"""Explicit laboratory bridge. Receipt binds supplied bytes, it is not a signature."""
import argparse
import json
from pathlib import Path
from controller import read, document, digest, schema

def seal(root):
    root = Path(root).absolute()
    mbytes = read(root / 'metadata.json')
    m = document(mbytes)
    receipt = {'version': 1, 'generation': m['generation'], 'source_sha256': m['source_sha256'],
               'metadata_sha256': digest(mbytes)}
    for mode in ('light','dark'):
        data = read(root / ('MonetKDE' + mode.title() + '.colors'))
        schema(data)
        receipt[mode + '_sha256'] = digest(data)
    destination = root / 'controller-input.json'
    with destination.open('x') as f:
        json.dump(receipt, f, sort_keys=True, indent=2)
    return receipt

if __name__ == '__main__':
    p = argparse.ArgumentParser(description=__doc__)
    p.add_argument('generation')
    seal(p.parse_args().generation)
