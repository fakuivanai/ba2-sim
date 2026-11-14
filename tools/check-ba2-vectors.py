#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Run portable BA2 state vectors through the execution-test CLI.

The JSON contains independently specified expectations and vendor-assembled
instruction bytes. A future QEMU or hardware adapter can implement the same
CLI/result protocol. Model-policy cases are labelled separately in the data.
"""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess


def number(value):
    return int(value, 0) if isinstance(value, str) else value


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def compare(vector, actual):
    expected = vector['expect']
    differences = []
    for field in ('status', 'flag', 'steps', 'exit_code', 'pc'):
        if field not in expected:
            continue
        wanted = number(expected[field]) if field == 'pc' else expected[field]
        if actual.get(field) != wanted:
            differences.append(f'{field}: expected {wanted!r}, got {actual.get(field)!r}')
    registers = actual.get('registers')
    if not isinstance(registers, list) or len(registers) != 32:
        differences.append('registers: result must contain 32 register values')
    else:
        for register, value in expected.get('registers', {}).items():
            index = int(register)
            wanted = None if value is None else number(value)
            if registers[index] != wanted:
                description = 'unknown' if wanted is None else f'0x{wanted:08x}'
                differences.append(
                    f'r{index}: expected {description}, got {registers[index]!r}'
                )
    memory = {
        number(address): value.lower()
        for address, value in actual.get('memory', {}).items()
    }
    for address, value in expected.get('memory', {}).items():
        if memory.get(number(address)) != value.lower():
            differences.append(
                f'memory {address}: expected {value}, got {memory.get(number(address))!r}'
            )
    if actual.get('status') in {'fault', 'trap'} and not actual.get('error'):
        differences.append('stopped result must explain its fault or trap')
    if 'error_contains' in expected and expected['error_contains'] not in actual.get('error', ''):
        differences.append(
            f"error: expected {expected['error_contains']!r}, got {actual.get('error')!r}"
        )
    return differences


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--simulator', required=True, type=Path)
    parser.add_argument('--profile', choices=['chip', 'compiler'], default='chip')
    parser.add_argument(
        '--vectors',
        type=Path,
        default=Path(__file__).resolve().parents[1] / 'tests/ba2/instructions.json',
    )
    parser.add_argument(
        '--output',
        required=True,
        type=Path,
        help='Directory for result JSON, stdout/stderr and the receipt',
    )
    parser.add_argument('--filter', default='', help='Run IDs containing this text')
    parser.add_argument(
        '--timeout',
        type=float,
        default=10,
        help='Maximum seconds per vector, including an external adapter startup',
    )
    args = parser.parse_args()
    simulator = args.simulator.resolve()
    if not simulator.is_file():
        raise SystemExit(f'Simulator does not exist: {simulator}')
    document = json.loads(args.vectors.read_text())
    if document['schema_version'] != 1:
        raise SystemExit('Unsupported instruction-vector schema')
    vectors = [
        vector for vector in document['vectors']
        if args.filter in vector['id']
    ]
    if not vectors:
        raise SystemExit('No vectors matched')
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    records = []
    coverage = {}
    for vector in vectors:
        name = vector['id']
        # IDs are source-controlled filenames rather than paths supplied to
        # the emulated program. Keep results in the requested output directory.
        if not name or any(char not in 'abcdefghijklmnopqrstuvwxyz0123456789-' for char in name):
            raise SystemExit(f'Invalid vector ID: {name!r}')
        initial = vector['initial']
        expected = vector['expect']
        result_path = output / (name + '.json')
        command = [str(simulator), '--profile', args.profile,
                   '--code', vector['code'], '--pc', initial['pc']]
        for register, value in initial.get('registers', {}).items():
            command.extend(['--register', f'{register}={value}'])
        for address, data in initial.get('memory', {}).items():
            command.extend(['--load', f'{address}:{data}'])
        for address, size in vector.get('dumps', {}).items():
            command.extend(['--dump', f'{address}:{size}'])
        command.extend([
            '--steps', str(vector['steps']),
            '--result', str(result_path),
        ])
        record = dict(id=name, basis=vector['basis'], command=command, passed=False)
        try:
            # Remove only this runner's old result, so a failed adapter cannot
            # accidentally satisfy a test with a result from a prior run.
            result_path.unlink(missing_ok=True)
            result = subprocess.run(
                command,
                capture_output=True,
                text=True,
                timeout=args.timeout,
            )
            (output / (name + '.stdout')).write_text(result.stdout)
            (output / (name + '.stderr')).write_text(result.stderr)
            record['returncode'] = result.returncode
            actual = json.loads(result_path.read_text())
            differences = compare(vector, actual)
            if actual.get('profile') != args.profile:
                differences.append(
                    f"profile: expected {args.profile!r}, got {actual.get('profile')!r}"
                )
            expected_returncode = dict(
                step=0,
                fault=125,
                trap=126,
                limit=124,
            ).get(expected['status'])
            if expected['status'] == 'exit':
                expected_returncode = expected['exit_code'] & 255
            if result.returncode != expected_returncode:
                differences.append(
                    f'process return code: expected {expected_returncode}, got {result.returncode}'
                )
            for instruction, count in actual.get('coverage', {}).items():
                coverage[instruction] = coverage.get(instruction, 0) + count
            record['differences'] = differences
            record['passed'] = not differences
        except (OSError, ValueError, TypeError, subprocess.TimeoutExpired) as error:
            record['differences'] = [str(error)]
        records.append(record)
        if not record['passed']:
            print(name + ': ' + '; '.join(record['differences']))

    passed = sum(record['passed'] for record in records)
    receipt = dict(
        schema_version=1,
        profile=document['profile'],
        execution_profile=args.profile,
        vectors_sha256=sha256(args.vectors),
        simulator_sha256=sha256(simulator),
        vector_count=len(records),
        passed=passed,
        failed=len(records) - passed,
        raw_opcode_execution_counts=coverage,
        results=records,
        qualification='Independent specified vectors; vendor-simulator/silicon execution is not implied.',
    )
    (output / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print(f'{passed}/{len(records)} BA2 instruction vectors passed; {len(coverage)} raw opcodes observed')
    return 0 if passed == len(records) else 1


if __name__ == '__main__':
    raise SystemExit(main())
