#!/usr/bin/env python3
"""Build an outcome ledger from DejaGnu summaries and BA2 execution receipts."""
import argparse
from collections import Counter
import json
from pathlib import Path
import re


def json_lines(path):
    if not path.exists():
        return []
    entries = []
    for line in path.read_text().splitlines():
        try:
            entries.append(json.loads(line))
        except ValueError:
            # A running campaign can have its final record in progress.
            continue
    return entries


def summarize(output):
    results = []
    for summary in sorted(output.glob('*.sum')):
        for line in summary.read_text().splitlines():
            match = re.match(
                r'^(PASS|FAIL|XPASS|XFAIL|UNSUPPORTED|UNRESOLVED|UNTESTED|WARNING|ERROR): (.*)$',
                line,
            )
            if not match:
                continue
            status, name = match.groups()
            source = re.match(r'(.+?\.(?:c|C|S))(?:\s|$)', name)
            phase = 'execution' if ' execution' in name else 'compilation'
            results.append({
                'status': status,
                'name': name,
                'source': source.group(1) if source else None,
                'phase': phase,
                'summary': summary.name,
            })
    executions = json_lines(output / 'executions.jsonl')
    commands = json_lines(output / 'commands.jsonl')
    inventory = json.loads((output / 'source-inputs.json').read_text())
    configuration = json.loads((output / 'configuration.json').read_text())
    invocation_path = output / 'invocation.json'
    invocation = json.loads(invocation_path.read_text()) if invocation_path.exists() else {}
    status_file = output / 'runtest-status.json'
    process_status = json.loads(status_file.read_text()) if status_file.exists() else {}
    console = output / 'console.log'
    driver_errors = [
        line for line in console.read_text().splitlines()
        if 'tcl error sourcing' in line.lower()
    ] if console.exists() else []
    complete = (
        process_status.get('returncode') in {0, 1}
        and not driver_errors
        and not (output / 'correction-note.json').exists()
    )
    counts = Counter(row['status'] for row in results)
    execution_counts = Counter(
        row['status'] for row in results if row['phase'] == 'execution'
    )
    simulator_runs = [row for row in executions if 'command' in row]
    model_counts = Counter(
        row.get('simulator', {}).get('status', 'adapter-error') for row in simulator_runs
    )
    observed = sorted({row['source'] for row in results if row['source']})
    groups = {}
    for row in results:
        source = row['source']
        if not source:
            continue
        if source.startswith('gcc.c-torture/execute/builtins/'):
            group = 'builtins'
        elif source.startswith('gcc.c-torture/execute/ieee/'):
            group = 'ieee'
        elif source.startswith('gcc.c-torture/execute/'):
            group = 'main'
        elif source.startswith('c-c++-common/'):
            group = 'c-c++-common'
        else:
            group = 'c++'
        entry = groups.setdefault(group, {
            'counts': Counter(),
            'execution_outcomes': Counter(),
            'sources': set(),
        })
        entry['counts'].update([row['status']])
        entry['sources'].add(source)
        if row['phase'] == 'execution':
            entry['execution_outcomes'].update([row['status']])
    group_summary = {
        group: {
            'counts': dict(entry['counts']),
            'execution_outcomes': dict(entry['execution_outcomes']),
            'observed_sources': len(entry['sources']),
        }
        for group, entry in groups.items()
    }
    instruction_budgets = Counter()
    for row in simulator_runs:
        command = row['command']
        if '--max-steps' in command:
            budget = command[command.index('--max-steps') + 1]
            instruction_budgets[str(budget)] += 1
    coverage = Counter()
    for row in executions:
        coverage.update(row.get('simulator', {}).get('coverage', {}))
    receipt = {
        'qualification': 'Functional compiler-test model; hardware execution not performed.',
        'version': configuration['version'],
        'suite': configuration['suite'],
        'complete': complete,
        'selection': {
            'drivers': invocation.get('drivers'),
            'test_pattern': invocation.get('test_pattern'),
            'lto_only': configuration.get('lto_only', False),
        },
        'runtest_returncode': process_status.get('returncode'),
        'driver_errors': driver_errors,
        'counts': dict(counts),
        'groups': group_summary,
        'dg_execution_outcomes': dict(execution_counts),
        'simulator_invocations': len(simulator_runs),
        'instruction_budgets': dict(instruction_budgets),
        'simulator_stops': dict(model_counts),
        'simulator_build_ids': dict(Counter(
            row.get('simulator', {}).get('source_build_id',
                row.get('simulator', {}).get('build_id', 'unversioned'))
            for row in simulator_runs
        )),
        'compiler_invocations': len(commands),
        'harness_layout_errors': [
            row for row in [*commands, *executions]
            if row.get('harness_status') == 'harness-layout-error'
        ],
        'linker_revisions': dict(Counter(
            row['linker_sha256'] for row in commands if 'linker_sha256' in row
        )),
        'observed_primary_sources': len(observed),
        'source_inputs_including_helpers': len(inventory),
        'executed_steps': sum(row.get('simulator', {}).get('steps', 0) for row in executions),
        'coverage': dict(sorted(coverage.items())),
        'observed_sources': observed,
        'results': results,
    }
    (output / 'ledger.json').write_text(json.dumps(receipt, indent=2) + '\n')
    return receipt


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('output', type=Path)
    args = parser.parse_args()
    receipt = summarize(args.output.resolve())
    compact = {
        key: value for key, value in receipt.items()
        if key not in {'results', 'observed_sources', 'coverage'}
    }
    print(json.dumps(compact, indent=2))


if __name__ == '__main__':
    main()
