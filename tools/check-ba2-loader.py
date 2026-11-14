#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Regression checks for the ELF and semihosting failures found during review."""
from pathlib import Path
import argparse
import json
import struct
import subprocess

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--simulator', required=True, type=Path)
parser.add_argument('--output', required=True, type=Path)
args = parser.parse_args()
output = args.output.resolve()
output.mkdir(parents=True, exist_ok=True)
simulator = args.simulator.resolve()

def elf(*, flags=0x201, machine=0x8472, bss=0):
    # 0018 is vendor-assembled b.nop1, confirmed in unchanged libc _exit.
    payload = bytes.fromhex('0018')
    count = 2 if bss else 1
    ident = b'\x7fELF\x01\x02\x01\x00\x03' + bytes(7)
    header = struct.pack('>16sHHIIIIIHHHHHH', ident, 2, machine, 1,
        0x80000, 52, 0, flags, 52, 32, count, 40, 0, 0)
    segments = struct.pack('>IIIIIIII', 1, 0x100, 0x80000, 0x80000, 2, 2, 5, 1)
    if bss:
        # Real binutils output can put p_offset beyond EOF when p_filesz=0.
        segments += struct.pack('>IIIIIIII', 1, 0x4000, 0x4000000, 0x4000000, 0, bss, 6, 4)
    return (header + segments).ljust(0x100, b'\x00') + payload

records = []
def run(name, arguments, expected, *, error='', stdout=None, register=None):
    result_path = output / (name + '.json')
    result_path.unlink(missing_ok=True)
    command = [str(simulator), *map(str, arguments), '--result', str(result_path)]
    completed = subprocess.run(command, capture_output=True, text=True, timeout=10)
    actual = json.loads(result_path.read_text())
    passed = actual['status'] == expected
    if error:
        passed &= error in actual['error']
    if stdout is not None:
        passed &= completed.stdout == stdout
    if register is not None:
        index, value = register
        passed &= actual['registers'][index] == value
    passed &= completed.returncode == (0 if expected in {'exit', 'step'} else 124 if expected == 'limit' else 125)
    records.append(dict(id=name, passed=passed, command=command,
        returncode=completed.returncode, result=actual))
    if not passed:
        print(name, actual, repr(completed.stdout))

for name, options, expected, error in [
    ('ba2', {}, 'exit', ''),
    ('ba1-rejected', {'flags': 0x200}, 'fault', 'architecture flags'),
    ('reserved-machine-rejected', {'flags': 0x202}, 'fault', 'architecture flags'),
    ('other-elf-machine-rejected', {'machine': 0x28}, 'fault', 'BA32'),
    ('bss-only-past-eof', {'bss': 8}, 'exit', ''),
    ('oversized-bss', {'bss': 0xffffffff}, 'fault', 'beyond RAM'),
]:
    path = output / (name + '.elf')
    path.write_bytes(elf(**options))
    run(name, [path], expected, error=error)

path = output / 'static-ram-stack-bound.elf'
path.write_bytes(elf(bss=64))
run('static-ram-stack-bound', ['--register', '1=0x04000020', path], 'fault', error='stack pointer')
path = output / 'truncated-header.elf'
path.write_bytes(elf()[:40])
run('truncated-header', [path], 'fault', error='ELF32')

# Vendor-assembled sequence: b.nop6; bt.movi r11,4; b.nop6.
# Begin with SYS_close6 for stdout, then attempt SYS_write4. Closing the guest
# descriptor must not close the host stream or leave the guest descriptor open.
run('closed-stdout', ['--code', '001601620016', '--steps', 3,
    '--register', '11=6', '--register', '3=1', '--register', '4=0x04000000',
    '--register', '5=1', '--load', '0x04000000:78'],
    'step', stdout='', register=(11, 0xfffffff7))

receipt = dict(passed=sum(item['passed'] for item in records), total=len(records), results=records)
(output / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
print(f"{receipt['passed']}/{receipt['total']} ELF/semihosting regressions passed")
raise SystemExit(receipt['passed'] != receipt['total'])
