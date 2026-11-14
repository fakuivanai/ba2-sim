#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Report dispatch-declared BA2 implementation separately from execution proof."""
from pathlib import Path
import argparse
import json
import re

from catalogue import REPOSITORY, TABLE, catalogue, sha256

RELATIONS = ('eq', 'ne', 'ges', 'gts', 'les', 'lts', 'geu', 'gtu', 'leu', 'ltu')


def implementation(machine=REPOSITORY / 'cpu/ba2/machine.cpp'):
    source = machine.read_text()
    source = re.sub(r'/\*.*?\*/|//[^\n]*', '', source, flags=re.S)
    start = source.index('void Machine::execute(')
    dispatch = source[start:source.index('\nvoid Machine::step(', start)]
    handlers = set(re.findall(r'\boperation\s*==\s*"([A-Za-z0-9_]+)"', dispatch))
    if 'operation.starts_with("l_sf")' in dispatch:
        handlers.update('l_sf' + relation for relation in RELATIONS)
    if 'operation.starts_with("b_b")' in dispatch:
        handlers.update('b_b' + relation for relation in RELATIONS)
    forms, _ = catalogue()
    implemented = {
        name: form['execution']
        for name, form in forms.items()
        if form['execution'] in handlers
    }
    return {
        'schema_version': 1,
        'machine_sha256': sha256(machine),
        'vendor_table_sha256': sha256(TABLE),
        'decoded_raw_forms': sorted(forms),
        'dispatch_declared_handlers': sorted(handlers),
        'dispatch_declared_ordinary_operand_raw_forms': implemented,
        'decoded_but_not_dispatch_declared': sorted(set(forms) - set(implemented)),
        'method': 'Exact operation == handlers plus ten whitelisted l_sf/b_b relation suffixes.',
        'limits': [
            'A dispatch declaration is not execution or correctness evidence.',
            'Operand restrictions, r0 aliases, r16 SDK context, memory and stack policies still apply.',
            'b_bo/b_bno/b_bc/b_bnc are not whitelisted through the broad b_b prefix.',
            'Comparison F is exposed; arithmetic carry and overflow flags are not implemented or observed.',
        ],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    result = implementation()
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(
        f"{len(result['decoded_raw_forms'])} decoded raw forms; "
        f"{len(result['dispatch_declared_ordinary_operand_raw_forms'])} dispatch declarations"
    )


if __name__ == '__main__':
    main()
