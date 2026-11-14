#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Verify that changing build flags rebuilds the model and its source identity."""
import argparse
import json
from pathlib import Path
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--repository', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
args = parser.parse_args()
args.output.mkdir(parents=True, exist_ok=True)
build = args.output / 'build'
binary = build / 'ba2-sim'
records = []
previous = None
for name, optimization in [('initial', '-O0'), ('unchanged', '-O0'), ('changed', '-O2')]:
    flags = optimization + ' -std=c++20 -Wall -Wextra -Werror -Wconversion'
    command = ['make', '-f', 'Makefile.ba2', 'BUILD_DIR=' + str(build),
        'BA2_CXXFLAGS=' + flags, '-j1', 'all']
    with (args.output / (name + '.log')).open('w') as log:
        subprocess.run(command, cwd=args.repository, stdout=log,
            stderr=subprocess.STDOUT, check=True)
    result = subprocess.run([str(binary), '--code', '0018'],
        capture_output=True, text=True, check=True)
    state = json.loads(result.stdout)
    current = dict(build_id=state['source_build_id'], mtime=binary.stat().st_mtime_ns)
    passed = state['status'] == 'exit'
    if previous is not None:
        passed &= current == previous if name == 'unchanged' else (
            current['build_id'] != previous['build_id'] and current['mtime'] != previous['mtime'])
    records.append(dict(name=name, command=command, passed=passed, **current))
    previous = current
receipt = dict(passed=all(row['passed'] for row in records), checks=records)
(args.output / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
print(json.dumps(receipt, indent=2))
raise SystemExit(not receipt['passed'])
