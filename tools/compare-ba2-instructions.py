#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Compare canonical, encoded-form and handler inventories of two BA2 ELFs.

This counts static vendor objdump output. It does not execute firmware or
establish that every decoded byte is a reachable instruction.
"""
from collections import Counter
from pathlib import Path
import argparse
import hashlib
import json
import re
import subprocess


def sha256(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def handler_names(table):
    # The raw opcode table gives EF handler names. Its aliases are separate
    # tables and must not enter this grouping. The vendor file retains its
    # original GPL notice and immutable source is recorded in the output.
    source = table.read_text()
    start = source.index('static const struct ba_opcode ba_ba2_opcodes[]')
    body = source[start:source.index('\n};', start)]
    return dict(re.findall(r'\{\s*"([^"\n]+)"\s*,[^}]*?\bEF\((\w+)\)', body))


def parse_disassembly(text):
    instructions = Counter()
    directives = Counter()
    sections = {}
    samples = {}
    records = []
    skipped_zero_blocks = 0
    object_data_rows = 0
    unparsed_addresses = []
    section = None
    for line in text.splitlines():
        match = re.match(r'^Disassembly of section (.+):$', line)
        if match:
            section = match[1]
            sections[section] = dict(
                instructions=0,
                directives=0,
                displayed_instruction_bytes=0,
                displayed_directive_bytes=0,
                object_data_rows=0,
                displayed_object_data_bytes=0,
            )
            continue
        if section is None:
            continue
        if line.strip() == '...':
            skipped_zero_blocks += 1
            continue
        match = re.match(r'^\s*([0-9a-fA-F]+):\s+((?:[0-9a-fA-F]{2}\s+)+)(\S.*)$', line)
        if not match:
            if re.match(r'^\s*[0-9a-fA-F]+:', line):
                unparsed_addresses.append(line)
            continue
        address, octets, assembly = match.groups()
        mnemonic, _, operands = assembly.partition(' ')
        byte_count = len(octets.split())
        # This vendor objdump uses a second tab before disassembled text.
        # Typed object symbols instead have an ASCII column after spaces.
        if line.count('\t') < 2:
            object_data_rows += 1
            sections[section]['object_data_rows'] += 1
            sections[section]['displayed_object_data_bytes'] += byte_count
            continue
        if mnemonic.startswith('.'):
            directives[mnemonic] += 1
            sections[section]['directives'] += 1
            sections[section]['displayed_directive_bytes'] += byte_count
            continue
        instructions[mnemonic] += 1
        sections[section]['instructions'] += 1
        sections[section]['displayed_instruction_bytes'] += byte_count
        if len(samples.setdefault(mnemonic, [])) < 8:
            samples[mnemonic].append(dict(
                address='0x' + address,
                section=section,
                bytes=''.join(octets.split()),
                assembly=assembly,
            ))
        records.append(dict(
            address='0x' + address,
            section=section,
            bytes=''.join(octets.split()),
            mnemonic=mnemonic,
            operands=operands,
        ))
    return dict(
        instruction_count=sum(instructions.values()),
        mnemonic_counts=dict(sorted(instructions.items())),
        directive_counts=dict(sorted(directives.items())),
        sections=sections,
        skipped_zero_blocks=skipped_zero_blocks,
        object_data_rows=object_data_rows,
        unparsed_address_line_count=len(unparsed_addresses),
        unparsed_address_samples=unparsed_addresses[:8],
        samples=samples,
    ), records


def inventory(objdump, elf, handlers):
    views = {}
    records = {}
    commands = []
    for name, flags in [('canonical', []), ('encoded_forms', ['-M', 'prefix'])]:
        command = [str(objdump), '-d', *flags, str(elf)]
        result = subprocess.run(command, check=True, capture_output=True, text=True)
        views[name], records[name] = parse_disassembly(result.stdout)
        commands.append(dict(view=name, command=command, stderr=result.stderr))
    semantic = Counter()
    unknown = Counter()
    high_registers = Counter()
    register_samples = {}
    for record in records['encoded_forms']:
        name = record['mnemonic']
        if name in handlers:
            semantic[handlers[name]] += 1
        else:
            unknown[name] += 1
        # Count instructions mentioning each register once. This is an
        # inventory hint, not a claim that the instruction is executable code.
        for register in sorted(set(re.findall(r'\br(?:1[6-9]|2[0-9]|3[01])\b', record['operands']))):
            high_registers[register] += 1
            if len(register_samples.setdefault(register, [])) < 8:
                register_samples[register].append(record)
    return dict(
        elf=str(elf),
        elf_sha256=sha256(elf),
        commands=commands,
        **views,
        execution_handler_counts=dict(sorted(semantic.items())),
        unmapped_encoded_mnemonics=dict(sorted(unknown.items())),
        registers_outside_compiler_allocator_pool=dict(
            instruction_counts=dict(sorted(high_registers.items())),
            samples=register_samples,
        ),
    )


def comparison(old, new):
    names = sorted(set(old) | set(new))
    return dict(
        modern_only=[name for name in names if name not in old],
        legacy_only=[name for name in names if name not in new],
        counts={
            name: dict(
                old=old.get(name, 0),
                new=new.get(name, 0),
                delta=new.get(name, 0) - old.get(name, 0),
            )
            for name in names
        },
    )


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--objdump', required=True, type=Path)
    parser.add_argument('--old', required=True, type=Path)
    parser.add_argument('--new', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    table = Path(__file__).resolve().parents[1] / 'cpu/ba2/vendor/ba-isa-ba2.c'
    handlers = handler_names(table)
    if not handlers:
        raise SystemExit('No vendor execution handlers found')
    objdump = args.objdump.resolve()
    old = inventory(objdump, args.old.resolve(), handlers)
    new = inventory(objdump, args.new.resolve(), handlers)
    compared = {
        'canonical': comparison(
            old['canonical']['mnemonic_counts'],
            new['canonical']['mnemonic_counts'],
        ),
        'encoded_forms': comparison(
            old['encoded_forms']['mnemonic_counts'],
            new['encoded_forms']['mnemonic_counts'],
        ),
        'execution_handlers': comparison(
            old['execution_handler_counts'],
            new['execution_handler_counts'],
        ),
    }
    result = dict(
        schema_version=1,
        scope='Static disassembly inventory, not execution coverage or silicon qualification.',
        objdump=dict(
            path=str(objdump),
            sha256=sha256(objdump),
            version=subprocess.check_output(
                [str(objdump), '--version'], text=True
            ).splitlines()[0],
        ),
        normalization=dict(
            kind='Vendor raw opcode EF handler names',
            vendor_table_sha256=sha256(table),
            source_url='https://github.com/GravisZro/BA2-toolchain/blob/077e3c7483dd3af8f4f5a27af5700afdc5211348/binutils-2.22-ba-r33675.tar.xz',
            archive_member='binutils-2.22-ba-r33675/bfd/ba-isa-ba2.c',
            archive_sha256='5d974fa86b83f0b00eea5301c1126f8a6aa98015b8b1db62966a672df332f9e0',
        ),
        caveats=[
            'objdump -d follows executable section/symbol boundaries; embedded data, padding or literal pools can decode as apparent instructions.',
            'A linear sweep through embedded data can also lose instruction alignment for subsequent code until a symbol boundary resynchronizes disassembly.',
            'objdump -d skips some zero runs. Directive counts and skipped-zero blocks are separate from mnemonic counts.',
            'Typed object-symbol data rows and their ASCII columns are counted separately from disassembled instructions and .word directives.',
            'Canonical aliases can hide encoded widths and operand forms. The -M prefix inventory exposes raw bt/bn/bg/bw forms.',
            'EF grouping combines encoding widths but is not an equivalence proof. It can also combine r0 trap/nop/privileged aliases; consult canonical counts and operands.',
            'r16 is the SDK reserved peripheral-base register, normally initialized to 0x02008000. Explicit SDK assembly can use it outside the compiler allocator pool.',
            'Register references beyond the allocator pool require source/site review and do not establish a compiler bug from disassembly alone.',
        ],
        old=old,
        new=new,
        comparison=compared,
    )
    args.output.parent.mkdir(parents=True, exist_ok=True)
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(
        f"Old/new displayed instructions: "
        f"{old['canonical']['instruction_count']}/{new['canonical']['instruction_count']}"
    )
    for view, compared_view in compared.items():
        print(view + ' modern-only: ' + (', '.join(compared_view['modern_only']) or 'none'))
    print(
        'Old/new r16 references: '
        + str(old['registers_outside_compiler_allocator_pool']['instruction_counts'].get('r16', 0))
        + '/'
        + str(new['registers_outside_compiler_allocator_pool']['instruction_counts'].get('r16', 0))
    )


if __name__ == '__main__':
    main()
