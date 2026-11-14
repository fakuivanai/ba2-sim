#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Check observable memory-profile, sparse BSS and ELF stack-bound behavior."""
import argparse
import json
from pathlib import Path
import resource
import struct
import subprocess


# The vendor-libc b.nop1 exit encoding is also used by the existing
# tools/check-ba2-loader.py control. No compiler or assembler is needed here.
EXIT = bytes.fromhex('0018')
CODE = 0x00080000
RAM = 0x04000000


def make_elf(segments, *, heap_limit=None):
    """Create small synthetic ELF32 fixtures using the public ELF layout.

    Each segment is (virtual address, physical address, file bytes, memory
    extent). The optional absolute symbol is a linker contract, not code.
    Format reference: https://refspecs.linuxfoundation.org/elf/gabi4+/contents.html
    """
    contents = bytearray(52 + 32 * len(segments))
    program_headers = []
    for virtual, physical, payload, memory_size in segments:
        offset = len(contents)
        contents.extend(payload)
        program_headers.append(struct.pack('>8I', 1, offset, virtual, physical,
            len(payload), memory_size, 7, 1))

    section_offset = 0
    section_count = 0
    if heap_limit is not None:
        while len(contents) % 4:
            contents.append(0)
        symbol_offset = len(contents)
        symbols = bytes(16) + struct.pack('>IIIBBH', 1, heap_limit, 0, 0x10, 0, 0xfff1)
        contents.extend(symbols)
        strings_offset = len(contents)
        strings = b'\0_heap_limit\0'
        contents.extend(strings)
        while len(contents) % 4:
            contents.append(0)
        section_offset = len(contents)
        section_count = 3
        contents.extend(bytes(40))
        contents.extend(struct.pack('>10I', 0, 2, 0, 0, symbol_offset,
            len(symbols), 2, 1, 4, 16))
        contents.extend(struct.pack('>10I', 0, 3, 0, 0, strings_offset,
            len(strings), 0, 0, 1, 0))

    identification = b'\x7fELF\x01\x02\x01' + bytes(9)
    contents[:52] = struct.pack('>16sHHIIIIIHHHHHH', identification, 2, 0x8472,
        1, CODE, 52, section_offset, 0x201, 52, 32, len(segments), 40,
        section_count, 0)
    contents[52:52 + 32 * len(segments)] = b''.join(program_headers)
    return contents


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--simulator', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    simulator = args.simulator.resolve()
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    records = []

    def fixture(name, segments, **options):
        path = output / (name + '.elf')
        path.write_bytes(make_elf(segments, **options))
        return path

    def run(name, arguments, status, *, error=None, memory=None, registers=None,
            flag=None, profile=None, rss_limit_kib=None):
        result_path = output / (name + '.json')
        result_path.unlink(missing_ok=True)
        command = [str(simulator), *map(str, arguments), '--result', str(result_path)]
        completed = subprocess.run(command, capture_output=True, text=True, timeout=15)
        result = json.loads(result_path.read_text())
        checks = {
            'status': result['status'] == status,
            'process_status': completed.returncode == (0 if status in {'exit', 'step'} else 125),
        }
        if error is not None:
            checks['diagnostic'] = error in result['error']
        if memory is not None:
            checks['memory'] = all(result['memory'].get(address) == value
                for address, value in memory.items())
        if registers is not None:
            checks['registers'] = all(result['registers'][number] == value
                for number, value in registers.items())
        if flag is not None:
            checks['flag'] = result['flag'] == flag
        if profile is not None:
            checks['profile'] = result['profile'] == profile
        maximum_rss = resource.getrusage(resource.RUSAGE_CHILDREN).ru_maxrss
        if rss_limit_kib is not None:
            # This runner targets the same Linux/POSIX host as mmap-backed RAM.
            # ru_maxrss is KiB here and includes all earlier children of this
            # small test process. A materialized 768 MiB BSS would exceed it.
            checks['sparse_host_memory'] = maximum_rss < rss_limit_kib
        record = dict(id=name, passed=all(checks.values()), checks=checks,
            command=command, returncode=completed.returncode,
            maximum_child_rss_kib=maximum_rss, result=result)
        records.append(record)
        if not record['passed']:
            print(name, json.dumps(record), flush=True)

    # Ordinary integer code shares both profiles. The compiler test machine
    # also has room beyond the chip's flash and RAM capacities.
    run('compiler-large-code', ['--profile', 'compiler', '--pc', '0x0087fffe',
        '--code', EXIT.hex()], 'exit')
    run('chip-large-code-rejected', ['--profile', 'chip', '--pc', '0x0087fffe',
        '--code', EXIT.hex()], 'fault', error='unmapped')
    large_ram = ['--code', EXIT.hex(), '--load', '0x10000000:12345678',
        '--dump', '0x10000000:4']
    run('compiler-large-ram', ['--profile', 'compiler', *large_ram], 'exit',
        memory={'0x10000000': '12345678'})
    # No dump is requested after the rejected load, since dumping an unmapped
    # address would itself prevent the CLI from writing a complete result.
    run('chip-large-ram-rejected', ['--profile', 'chip', '--code', EXIT.hex(),
        '--load', '0x10000000:12345678'], 'fault', error='unmapped')

    # Reuse unchanged vendor-assembled bytes from the static atomic controls.
    # Profile policy is checked separately from their compiler-only semantics.
    vector_file = Path(__file__).resolve().parents[1] / 'tests/ba2/atomics.json'
    atomic_vectors = {vector['id']: vector
        for vector in json.loads(vector_file.read_text())['vectors']}
    for operation, vector_id in [('cmpxchg', 'failure-observed'), ('aadd', 'aadd-basic')]:
        vector = atomic_vectors[vector_id]
        initial = vector['initial']
        arguments = ['--code', vector['code'], '--pc', initial['pc'], '--steps', '1']
        for register, value in initial['registers'].items():
            arguments.extend(['--register', register + '=' + value])
        for address, value in initial['memory'].items():
            arguments.extend(['--load', address + ':' + value])
        for address, size in vector['dumps'].items():
            arguments.extend(['--dump', address + ':' + str(size)])
        run('chip-' + operation + '-unqualified', arguments, 'fault',
            error='not qualified for chip profile', memory=initial['memory'],
            registers={3: int(initial['registers']['3'], 0)}, flag=False, profile='chip')
        expected = vector['expect']
        run('compiler-' + operation + '-contract', ['--profile', 'compiler', *arguments],
            'step', memory=expected['memory'],
            registers={3: int(expected['registers']['3'], 0)},
            flag=expected['flag'], profile='compiler')

    # The BSS starts partway through a page. Its 16 initialized prefix bytes
    # must survive, while widely separated BSS reads remain zero and the
    # simulator uses substantially less host RAM than the declared extent.
    sparse = fixture('sparse-bss', [
        (CODE, CODE, EXIT, len(EXIT)),
        (RAM + 0xf0, RAM + 0xf0, bytes([0xa5]) * 16, 0x30000000),
    ])
    sparse_dumps = {
        '0x040000f0': 'a5' * 16,
        '0x04000100': '00' * 16,
        '0x20000000': '00' * 16,
        '0x340000e0': '00' * 16,
    }
    dump_arguments = []
    for address, value in sparse_dumps.items():
        dump_arguments.extend(['--dump', address + ':' + str(len(value) // 2)])
    run('compiler-sparse-bss', ['--profile', 'compiler', sparse, *dump_arguments],
        'exit', memory=sparse_dumps, rss_limit_kib=192 * 1024)

    # Tiny valid file contents cannot excuse an unmapped virtual memory extent.
    oversized = fixture('mapped-filesz-unmapped-memsz', [
        (CODE, CODE, EXIT, 0x00800001),
    ])
    run('compiler-unmapped-memsz-rejected', ['--profile', 'compiler', oversized],
        'fault', error='unmapped')

    bounded = fixture('heap-limit', [
        (CODE, CODE, EXIT, len(EXIT)),
        (RAM, RAM, b'', 64),
    ], heap_limit=RAM + 0x1000)
    run('heap-limit-stack-rejected', [bounded, '--register', '1=0x04000ffc'],
        'fault', error='stack pointer')
    run('heap-limit-stack-boundary', [bounded, '--register', '1=0x04001000'], 'exit')

    # Stack execution is an explicit compiler-test capability. The chip keeps
    # RAM nonexecutable, and the compiler's heap remains nonexecutable too.
    run('chip-stack-nx', ['--profile', 'chip', '--pc', '0x04004000', '--code',
        EXIT.hex()], 'fault', error='execution outside code')
    run('compiler-stack-execution', ['--profile', 'compiler', '--pc',
        '0x24000000', '--code', EXIT.hex()], 'exit')
    run('compiler-heap-nx', ['--profile', 'compiler', '--pc', '0x23fffffe',
        '--code', EXIT.hex()], 'fault', error='execution outside code')

    moved_stack = fixture('compiler-heap-limit', [(CODE, CODE, EXIT, len(EXIT))],
        heap_limit=0x30000000)
    run('compiler-elf-stack-boundary', ['--profile', 'compiler', moved_stack,
        '--pc', '0x30000000', '--load', '0x30000000:' + EXIT.hex()], 'exit')
    run('compiler-elf-heap-nx', ['--profile', 'compiler', moved_stack,
        '--pc', '0x2ffffffc', '--load', '0x2ffffffc:' + EXIT.hex()],
        'fault', error='execution outside code')

    receipt = dict(passed=sum(record['passed'] for record in records),
        total=len(records), results=records)
    (output / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print(f"{receipt['passed']}/{receipt['total']} profile/ELF regressions passed")
    return int(receipt['passed'] != receipt['total'])


if __name__ == '__main__':
    raise SystemExit(main())
