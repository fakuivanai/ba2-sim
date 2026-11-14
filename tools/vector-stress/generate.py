#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Generate replayable BA2 recipes without invoking an assembler or simulator."""
from pathlib import Path
import argparse
import json

from catalogue import TABLE, catalogue, render, sha256
from cases import BASE, MASK, RAM, TOP, WORDS, build, recipes
from implementation_coverage import implementation


def runtime_recipes(operation, bits):
    values = WORDS if bits == 32 else (
        0, 1, 2, 3, 0xffffffff, 0x100000000, 0x100000001,
        0x7fffffffffffffff, 0x8000000000000000, 0xfffffffffffffffe,
        0xffffffffffffffff, 0x5555555555555555, 0xaaaaaaaaaaaaaaaa,
        0x0123456789abcdef, 0x89abcdef01234567,
    )
    helper = {'udiv': '__udiv', 'umod': '__umod', 'sdiv': '__div', 'smod': '__mod'}[operation]
    helper += 'si3' if bits == 32 else 'di3'
    for index in range(1000000):
        left = values[(index // len(values)) % len(values)]
        right = values[index % len(values)]
        if right == 0:
            continue
        if operation.startswith('s') and left == 1 << (bits - 1) and right == (1 << bits) - 1:
            continue
        yield {
            'kind': 'runtime', 'form': None, 'operation': operation, 'bits': bits,
            'left': left, 'right': right, 'helper': helper,
            'basis': 'independent-integer-division-and-vendor-ABI',
        }


def syscall_recipes():
    calls = (3, 4, 6, 21, 22, 2, 999)
    descriptors = (0, 1, 2, 3, MASK)
    counts = (0, 1, 2, 3, 7, 8, 15, 16, 31, 32, 63, 64)
    for index in range(1000000):
        call = calls[index % len(calls)]
        fd = descriptors[(index // len(calls)) % len(descriptors)]
        count = counts[(index // (len(calls) * len(descriptors))) % len(counts)]
        data = bytes((index + byte * 17) & 255 for byte in range(max(1, count)))
        yield {
            'kind': 'syscall', 'form': 'bt.addi', 'call': call,
            'fd': fd, 'count': count, 'data': data.hex(),
            'address': RAM + 0x100, 'closed': index % 11 == 0,
            'basis': 'documented-newlib-semihost-contract',
        }


def memory_fault_recipes():
    variants = (
        ('bn.lwz', 'load', 4, RAM + 1, 'unaligned'),
        ('bn.lhz', 'load', 2, RAM + 1, 'unaligned'),
        ('bn.sw', 'store', 4, RAM + 2, 'unaligned'),
        ('bn.lwz', 'load', 4, TOP, 'unmapped'),
        ('bn.sb', 'store', 1, TOP, 'unmapped'),
        ('bn.sw', 'store', 4, BASE, 'read-only'),
        ('bn.lbz', 'load', 1, 0, 'unmapped'),
        ('bn.sb', 'store', 1, 0xffffffff, 'unmapped'),
    )
    for index in range(1000000):
        form, mode, width, address, error = variants[index % len(variants)]
        field = 'N' if width == 1 else 'M' if width == 2 else 'K'
        yield {
            'kind': 'memory', 'form': form, 'mode': mode, 'width': width,
            'address': address, 'value': WORDS[index % len(WORDS)],
            'registers': {'D': 3, 'A': 4, 'B': 5}, 'immediates': {field: 0},
            'fault': error, 'preflag': bool(index % 2), 'basis': 'model-memory-policy',
        }


def elf_recipes():
    mutations = []
    for size in (0, 1, 4, 16, 51):
        mutations.append(({'field': 'truncate', 'value': size}, 'ELF'))
    fields = (
        ('class', 4, 1, (0, 2), 'ELF'),
        ('encoding', 5, 1, (0, 1, 3), 'ELF'),
        ('ident-version', 6, 1, (0, 2), 'ELF'),
        ('type', 16, 2, (0, 1, 3, 65535), 'executable'),
        ('machine', 18, 2, (0, 0x28, 65535), 'BA32'),
        ('flags', 36, 4, (0, 0x200, 0x202, 0x20f, MASK), 'flags'),
        ('ph-offset', 28, 4, (258, 0xfffffff0, MASK), 'header'),
        ('ph-width', 42, 2, (0, 1, 31, 65535), 'header'),
        ('ph-count', 44, 2, (0, 31, 32767, 65535), ''),
        ('segment-type', 52, 4, (0, 2, MASK), 'load segments'),
        ('file-offset', 56, 4, (258, MASK), 'segment'),
        ('physical-address', 64, 4, (0, TOP, 0xfffffff0), 'unmapped'),
        ('file-size', 68, 4, (3, 0x80000000, MASK), 'segment'),
        ('memory-size-small', 72, 4, (0, 1), 'segment'),
        ('memory-size-outside-flash', 72, 4, (0x80001, MASK), ''),
        ('entry', 24, 4, (0, RAM, TOP, 0x100000), ''),
    )
    for name, offset, width, values, error in fields:
        for value in values:
            mutations.append(({
                'field': name, 'offset': offset, 'width': width, 'value': value,
            }, error))
    for index in range(1000000):
        mutation, error = mutations[index % len(mutations)]
        yield {
            'kind': 'elf', 'form': None, 'mutation': mutation,
            'error': error, 'basis': 'ELF32-and-documented-memory-region-contract',
        }


def call_recipes():
    for index in range(1000000):
        count = 1 + index % 7
        extras = (1, 3, 127, 255) if count % 2 else (0, 2, 128, 254)
        yield {
            'kind': 'call', 'form': 'bn.jal', 'count': count,
            'extra': extras[(index // 7) % len(extras)],
            'values': [WORDS[(index + offset) % len(WORDS)] for offset in range(8)],
            'preflag': bool(index % 2),
            'basis': 'vendor-ABI-register-stack-and-frame-inference',
        }


def rejected_recipe(form, letters):
    registers = {'D': 3, 'A': 4, 'B': 5, 'Q': 6, 'R': 7}
    values = {field: 0 for field in form['immediates']}
    return {
        'kind': 'negative', 'form': form['name'],
        'assembly': [render(form, registers, values)],
        'initial_registers': {'3': 0x12345678, '4': 1, '5': 2},
        'error': '', 'basis': 'model-undispatched-operation-rejection',
    }


def profile_recipes():
    return [
        {
            'kind': 'profile', 'form': 'bn.addi', 'pc': 0x43ffffe0,
            'assembly': ['bn.addi r3,r0,7'], 'results': {3: 7},
            'basis': 'compiler-profile-stack-trampoline-contract',
        },
        {
            'kind': 'profile', 'form': None, 'pc': RAM + 0x100,
            'assembly': ['bn.addi r3,r0,7'], 'status': 'fault',
            'error': 'execution outside code',
            'basis': 'compiler-profile-data-NX-contract',
        },
        {
            'kind': 'profile', 'form': 'bn.sh', 'pc': BASE,
            'assembly': ['bn.sh 0(r4),r5'],
            'registers': {4: BASE, 5: 0x0018}, 'status': 'fault',
            'error': 'read-only', 'basis': 'compiler-profile-flash-read-only-contract',
        },
        {
            'kind': 'profile', 'form': 'bn.jr', 'pc': BASE,
            'assembly': ['bn.sh 0(r4),r5', 'bn.jr r4'],
            'registers': {3: 37, 4: 0x43ffffe0, 5: 0x0018},
            'status': 'exit', 'exit_code': 37, 'result_pc': 0x43ffffe2, 'steps': 3,
            'basis': 'compiler-profile-write-then-execute-stack-trampoline-contract',
        },
    ]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--seed', type=lambda value: int(value, 0), default=0xBA220001)
    parser.add_argument('--count', type=int, default=12000)
    args = parser.parse_args()
    forms, letters = catalogue()
    declared = implementation()
    implemented = declared['dispatch_declared_ordinary_operand_raw_forms']
    families = [recipes(forms[name], letters, args.seed) for name in sorted(implemented)]
    for bits in (32, 64):
        for operation in ('udiv', 'umod', 'sdiv', 'smod'):
            families.append(runtime_recipes(operation, bits))
    families.extend([syscall_recipes(), memory_fault_recipes(), elf_recipes(), call_recipes()])
    initial = profile_recipes()
    initial.extend(rejected_recipe(forms[name], letters) for name in sorted(set(forms) - set(implemented)))
    if args.count < len(initial) + len(families):
        raise SystemExit('Count must cover one sample of every implemented family and rejection form')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    counts = {}
    with args.output.open('w') as stream:
        for index in range(args.count):
            if index < len(initial):
                recipe = initial[index]
            else:
                recipe = next(families[(index - len(initial)) % len(families)])
            recipe['population_index'] = index
            recipe['seed'] = args.seed
            case = build(recipe, forms)
            name = (recipe.get('form') or recipe.get('helper') or recipe['kind']).replace('.', '-')
            case['id'] = f'{index:06d}-{name}'
            stream.write(json.dumps(case, separators=(',', ':')) + '\n')
            key = recipe.get('form') or recipe.get('helper') or recipe['kind']
            counts[key] = counts.get(key, 0) + 1
    metadata = {
        'schema_version': 1, 'seed': args.seed, 'count': args.count,
        'manifest_sha256': sha256(args.output), 'generator_sha256': sha256(Path(__file__)),
        'oracle_sha256': sha256(Path(__file__).with_name('cases.py')),
        'vendor_table_sha256': sha256(TABLE), 'population_by_target': counts,
        'implementation': declared,
        'excluded_language_undefined_division': ['zero divisor', 'signed minimum divided by -1'],
        'limits': 'Independent specified states; no vendor CPU oracle or silicon execution.',
    }
    args.output.with_suffix('.meta.json').write_text(json.dumps(metadata, indent=2) + '\n')
    print(f'Generated {args.count} cases for {len(counts)} targets, seed {args.seed:#x}')


if __name__ == '__main__':
    main()
