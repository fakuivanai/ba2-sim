#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check BA2 integer atomics with vendor-assembled cases."""
import argparse
import hashlib
import json
from pathlib import Path
import subprocess

RAM = 0x04001000


def word(value):
    return f'{value:08x}'


def cases():
    # Contract source: pinned vendor gcc/config/ba/ba-sync.md, from
    # https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/gcc-4.7.4-ba-r36379.tar.xz
    # The emitter constrains failure D and both memory/flag paths. Success D
    # is intentionally unknown, and these policy tests require explicit null.
    rows = []

    def add(name, assembly, registers, memory, expected, dump=RAM):
        rows.append(dict(name=name, assembly=assembly, registers=registers,
                         memory=memory, expected=expected, dump=dump))

    initial = {3: 0x11, 4: 0x22, 5: RAM, 7: 0x11}
    add('success-unknown', ['bn.sfnei r7,0', 'bn.cmpxchg r3,r4,r5'],
        initial, {RAM: 0x11}, dict(status='step', flag=False, registers={3: None}, memory=0x22))
    add('failure-observed', ['bn.cmpxchg r3,r4,r5'],
        initial | {3: 0x33}, {RAM: 0x11},
        dict(status='step', flag=True, registers={3: 0x11}, memory=0x11))
    add('success-lazy-cmov', ['bn.cmpxchg r3,r4,r5', 'bn.cmov r6,r3,r7'],
        initial, {RAM: 0x11}, dict(status='step', flag=False, registers={3: None, 6: 0x11}, memory=0x22))
    add('failure-cmov', ['bn.cmpxchg r3,r4,r5', 'bn.cmov r6,r3,r7'],
        initial | {3: 0x33}, {RAM: 0x11},
        dict(status='step', flag=True, registers={3: 0x11, 6: 0x11}, memory=0x11))
    add('unknown-consumption', ['bn.cmpxchg r3,r4,r5', 'bn.add r6,r3,r7'],
        initial, {RAM: 0x11}, dict(status='fault', registers={3: None}, memory=0x22,
                                 error_contains='read of indeterminate r3'))
    add('overwrite-clears-unknown', ['bn.cmpxchg r3,r4,r5', 'bn.ori r3,r0,7', 'bn.add r6,r3,r7'],
        initial, {RAM: 0x11}, dict(status='step', registers={3: 7, 6: 0x18}, memory=0x22))
    add('alias-d-a-success', ['bn.cmpxchg r3,r3,r5'],
        initial, {RAM: 0x11}, dict(status='step', flag=False, registers={3: None}, memory=0x11))
    add('alias-d-a-failure', ['bn.cmpxchg r3,r3,r5'],
        initial | {3: 0x33}, {RAM: 0x11}, dict(status='step', flag=True, registers={3: 0x11}, memory=0x11))
    add('alias-d-b-success', ['bn.cmpxchg r3,r4,r3'],
        initial | {3: RAM}, {RAM: RAM}, dict(status='step', flag=False, registers={3: None}, memory=0x22))
    add('alias-d-b-failure', ['bn.cmpxchg r3,r4,r3'],
        initial | {3: RAM}, {RAM: 0x11}, dict(status='step', flag=True, registers={3: 0x11}, memory=0x11))
    add('alias-a-b-success', ['bn.cmpxchg r3,r5,r5'],
        initial, {RAM: 0x11}, dict(status='step', flag=False, registers={3: None}, memory=RAM))
    add('alias-all-success', ['bn.cmpxchg r3,r3,r3'],
        initial | {3: RAM}, {RAM: RAM}, dict(status='step', flag=False, registers={3: None}, memory=RAM))
    add('unaligned-address', ['bn.cmpxchg r3,r4,r5'],
        initial | {5: RAM + 1}, {RAM: 0x11},
        dict(status='fault', registers={3: 0x11}, memory=0x11, error_contains='unaligned/invalid read'))
    add('unmapped-address', ['bn.cmpxchg r3,r4,r5'],
        initial | {5: 0x02000000}, {RAM: 0x11},
        dict(status='fault', registers={3: 0x11}, memory=0x11, error_contains='unmapped memory'))
    add('read-only-success', ['bn.cmpxchg r3,r4,r5'],
        initial | {5: 0x00080100}, {0x00080100: 0x11},
        dict(status='fault', memory=0x11, error_contains='write to code/read-only region'), dump=0x00080100)
    add('read-only-failure', ['bn.cmpxchg r3,r4,r5'],
        initial | {3: 0x33, 5: 0x00080100}, {0x00080100: 0x11},
        dict(status='fault', memory=0x11, error_contains='write to code/read-only region'), dump=0x00080100)
    add('mismatch-unused-unknown-new', ['bn.cmpxchg r3,r4,r5', 'bn.cmpxchg r6,r3,r5'],
        initial | {6: 0x33}, {RAM: 0x11},
        dict(status='step', flag=True, registers={3: None, 6: 0x22}, memory=0x22))
    add('aadd-basic', ['bn.aadd r3,r4,r5'],
        initial, {RAM: 0x11}, dict(status='step', flag=False, registers={3: 0x33}, memory=0x33))
    add('aadd-wrap', ['bn.aadd r3,r4,r5'],
        initial | {4: 3}, {RAM: 0xfffffffe},
        dict(status='step', flag=False, registers={3: 1}, memory=1))
    add('aadd-decrement-preserves-flag', ['bn.sfnei r7,0', 'bn.aadd r3,r4,r5'],
        initial | {4: 0xffffffff}, {RAM: 0},
        dict(status='step', flag=True, registers={3: 0xffffffff}, memory=0xffffffff))
    add('aadd-alias-d-a', ['bn.aadd r3,r3,r5'],
        initial | {3: 3}, {RAM: 5}, dict(status='step', registers={3: 8}, memory=8))
    add('aadd-alias-d-b', ['bn.aadd r3,r4,r3'],
        initial | {3: RAM, 4: 3}, {RAM: 5}, dict(status='step', registers={3: 8}, memory=8))
    add('aadd-alias-a-b', ['bn.aadd r3,r5,r5'],
        initial, {RAM: 5}, dict(status='step', registers={3: RAM + 5}, memory=RAM + 5))
    add('aadd-alias-all', ['bn.aadd r3,r3,r3'],
        initial | {3: RAM}, {RAM: 5}, dict(status='step', registers={3: RAM + 5}, memory=RAM + 5))
    add('aadd-unaligned-address', ['bn.aadd r3,r4,r5'],
        initial | {5: RAM + 1}, {RAM: 5},
        dict(status='fault', registers={3: 0x11}, memory=5, error_contains='unaligned/invalid read'))
    add('aadd-unmapped-address', ['bn.aadd r3,r4,r5'],
        initial | {5: 0x02000000}, {RAM: 5},
        dict(status='fault', registers={3: 0x11}, memory=5, error_contains='unmapped memory'))
    add('aadd-read-only', ['bn.aadd r3,r4,r5'],
        initial | {5: 0x00080100}, {0x00080100: 5},
        dict(status='fault', memory=5, error_contains='write to code/read-only region'), dump=0x00080100)
    return rows


def export_vectors(path, rows, assembler_sha256):
    vectors = []
    for row in rows:
        vector = row['vector']
        initial = {
            'pc': '0x00080000',
            'registers': {
                str(register): f'0x{value:08x}'
                for register, value in vector['registers'].items()
            },
            'memory': {
                f'0x{address:08x}': word(value)
                for address, value in vector['memory'].items()
            },
        }
        expected = vector['expected'].copy()
        expected['memory'] = {f'0x{vector["dump"]:08x}': word(expected['memory'])}
        expected['registers'] = {
            str(register): None if value is None else f'0x{value:08x}'
            for register, value in expected.get('registers', {}).items()
        }
        vectors.append({
            'id': vector['name'],
            'assembly': vector['assembly'],
            'initial': initial,
            'steps': len(vector['assembly']),
            'dumps': {f'0x{vector["dump"]:08x}': 4},
            'expect': expected,
            'basis': 'vendor-gcc-rtl-and-partial-model-policy',
            'code': row['code'],
        })
    document = {
        'schema_version': 1,
        'profile': 'BA2 compiler-visible integer atomics',
        'scope': 'Partial single-thread integer atomic contract. Compare/exchange success destination '
                 'is unknown. No silicon, concurrency, ordering or timing qualification.',
        'reference_execution': 'Memory, mismatch destination and flag expectations follow '
                               'vendor GCC RTL. Unknown destination and faults are model policies.',
        'provenance': {
            'vendor_gcc_source': 'https://github.com/GravisZro/BA2-toolchain/blob/'
                                 '077e3c7483dd3af8f4f5a27af5700afdc5211348/'
                                 'gcc-4.7.4-ba-r36379.tar.xz',
            'member': 'gcc/config/ba/ba-sync.md',
            'vendor_binutils_source': 'https://github.com/GravisZro/BA2-toolchain/blob/'
                                      '077e3c7483dd3af8f4f5a27af5700afdc5211348/'
                                      'binutils-2.22-ba-r33675.tar.xz',
            'assembler_sha256': assembler_sha256,
            'generator': 'tools/check-ba2-atomics.py',
            'generator_sha256': hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
        },
        'regeneration': {
            'command': 'python3 tools/check-ba2-atomics.py --toolchain "$VENDOR_TOOLCHAIN" '
                       '--simulator "$SIMULATOR" --worker-prefix "$WORKER_PREFIX_JSON" '
                       '--output "$GENERATED_OUTPUT" --export-vectors tests/ba2/atomics.json',
        },
        'vectors': vectors,
    }
    path.write_text(json.dumps(document, indent=2) + '\n')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--toolchain', type=Path, required=True)
    parser.add_argument('--simulator', type=Path, required=True)
    parser.add_argument('--worker-prefix', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--export-vectors', type=Path)
    args = parser.parse_args()
    args.output.mkdir(parents=True, exist_ok=True)
    prefix = json.loads(args.worker_prefix.read_text())
    assert prefix[-1] == '--'
    journal = []

    def run(command, name):
        command = [*prefix[:-1], '--label', 'atomic-vector-check', '--',
                   'timeout', '--signal=TERM', '--kill-after=10', '30', *map(str, command)]
        completed = subprocess.run(command, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
        (args.output / (name + '.log')).write_bytes(completed.stdout)
        journal.append(dict(command=command, returncode=completed.returncode))
        return completed

    vectors = cases()
    assembly = ['.abi 3', '.text']
    for index, vector in enumerate(vectors):
        assembly.extend([f'.global case_{index}', f'case_{index}:', *vector['assembly']])
    assembly.extend(['.global case_end', 'case_end:'])
    source = args.output / 'cases.S'
    source.write_text('\n'.join(assembly) + '\n')
    object_file = args.output / 'cases.o'
    binary_file = args.output / 'cases.bin'
    tools = args.toolchain / 'bin'
    assert run([tools / 'ba-elf-as', '-mba2', '-o', object_file, source], 'assembler').returncode == 0
    assert run([tools / 'ba-elf-objcopy', '-j', '.text', '-O', 'binary', object_file, binary_file], 'objcopy').returncode == 0
    symbols = run([tools / 'ba-elf-nm', '-n', object_file], 'symbols')
    assert symbols.returncode == 0
    offsets = {parts[2]: int(parts[0], 16) for line in symbols.stdout.decode().splitlines()
               if len(parts := line.split()) == 3}
    binary = binary_file.read_bytes()
    rows = []
    model = args.simulator.resolve()
    for index, vector in enumerate(vectors):
        end = offsets.get(f'case_{index + 1}', offsets['case_end'])
        code = binary[offsets[f'case_{index}']:end].hex()
        result = args.output / (vector['name'] + '.json')
        command = [model, '--profile', 'compiler', '--code', code, '--pc', '0x80000',
                   '--steps', str(len(vector['assembly'])), '--result', result]
        for register, value in vector['registers'].items():
            command.extend(['--register', f'{register}={value}'])
        for address, value in vector['memory'].items():
            command.extend(['--load', f'{address}:{word(value)}'])
        command.extend(['--dump', f'{vector["dump"]}:4'])
        completed = run(command, vector['name'])
        actual = json.loads(result.read_text())
        wanted = vector['expected']
        differences = []
        for key in ['status', 'flag']:
            if key in wanted and actual[key] != wanted[key]:
                differences.append(f'{key}: {actual[key]!r}, expected {wanted[key]!r}')
        for register, value in wanted.get('registers', {}).items():
            if actual['registers'][register] != value:
                differences.append(f'r{register}: {actual["registers"][register]!r}, expected {value!r}')
        memory = actual['memory'].get(f'0x{vector["dump"]:08x}')
        if memory != word(wanted['memory']):
            differences.append(f'memory: {memory}, expected {word(wanted["memory"])}')
        if wanted.get('error_contains', '') not in actual.get('error', ''):
            differences.append('missing fault explanation')
        row = dict(vector=vector, code=code, actual=actual, differences=differences,
                   process_returncode=completed.returncode)
        rows.append(row)
        print(vector['name'], 'PASS' if not differences else differences, flush=True)
    receipt = dict(qualification='Partial compiler-visible integer atomic contract; no silicon evidence.',
                   source_sha256=hashlib.sha256(Path(__file__).read_bytes()).hexdigest(),
                   simulator_sha256=hashlib.sha256(model.read_bytes()).hexdigest(),
                   assembler_sha256=hashlib.sha256((tools / 'ba-elf-as').read_bytes()).hexdigest(),
                   passed=all(not row['differences'] for row in rows), vectors=rows, commands=journal)
    (args.output / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    if args.export_vectors:
        export_vectors(args.export_vectors, rows, receipt['assembler_sha256'])
    return 0 if receipt['passed'] else 1


if __name__ == '__main__':
    raise SystemExit(main())
