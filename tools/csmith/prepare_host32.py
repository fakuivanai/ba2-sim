#!/usr/bin/env python3
"""Prepare an ILP32 host compiler command from supplied, existing GNU inputs.

Generated Csmith programs use unmodified newlib C declarations and execute
against an x86-32 Linux libc/libgcc. No packages are downloaded or installed.
"""
from pathlib import Path
import argparse

from common import LeafCommands, digest, write_json


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--compiler', type=Path, required=True)
    parser.add_argument('--compiler-include', type=Path, required=True)
    parser.add_argument('--c-headers', type=Path, required=True)
    parser.add_argument('--libc', type=Path, required=True)
    parser.add_argument('--libgcc', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--worker-prefix', type=Path, required=True)
    args = parser.parse_args()
    root = Path(__file__).resolve().parent
    output = args.output.resolve()
    output.mkdir(parents=True, exist_ok=True)
    libc = args.libc.resolve()
    libgcc = args.libgcc.resolve()
    compiler = args.compiler.resolve()
    configuration = dict(compiler=str(compiler),
        before=['-m32', '-fno-pie', '-no-pie', '-nostdlib', '-nostdinc',
            '-isystem', str(args.compiler_include.resolve()),
            '-isystem', str(args.c_headers.resolve()),
            '-Wl,--dynamic-linker=' + str(libc / 'ld-linux.so.2'),
            '-Wl,-rpath,' + str(libc) + ':' + str(libgcc.parent),
            str(libc / 'crt1.o')],
        after=[str(libgcc), str(libc / 'libc.so.6')])
    write_json(output / 'compiler.json', configuration)
    wrapper = output / 'cc32'
    wrapper.write_text('''#!/usr/bin/env python3
import json
import os
from pathlib import Path
import sys

configuration = json.loads(Path(__file__).with_name('compiler.json').read_text())
compiler = configuration['compiler']
os.execv(compiler, [compiler, *configuration['before'], *sys.argv[1:], *configuration['after']])
''')
    wrapper.chmod(0o755)
    leaves = LeafCommands(args.worker_prefix, output, 'csmith-host32-contract')
    result = leaves.run([wrapper, '-std=gnu99', '-O2', root / 'host-contract.c',
        '-o', output / 'contract'], output / 'compile.log')
    if result['exit_code']:
        raise SystemExit('ILP32 host contract compilation failed')
    if (output / 'contract').read_bytes()[:6] != b'\x7fELF\x01\x01':
        raise SystemExit('host contract is not a little-endian ELF32 executable')
    result = leaves.run([output / 'contract'], output / 'contract.stdout',
        stderr=output / 'contract.stderr')
    if result['exit_code']:
        raise SystemExit('native ILP32 host contract execution failed')
    inputs = [compiler, libgcc, libc / 'crt1.o', libc / 'libc.so.6', libc / 'ld-linux.so.2']
    manifest = dict(wrapper=str(wrapper), wrapper_sha256=digest(wrapper),
        configuration=str(output / 'compiler.json'), configuration_sha256=digest(output / 'compiler.json'),
        compiler_configuration=configuration,
        inputs={str(path): digest(path) for path in inputs},
        c_headers=str(args.c_headers.resolve()),
        c_header_sha256={str(path.relative_to(args.c_headers)): digest(path)
            for path in sorted(args.c_headers.rglob('*.h'))},
        contract_source_sha256=digest(root / 'host-contract.c'),
        contract_output=(output / 'contract.stdout').read_text().strip(),
        execution='native Linux x86-32; independent host CPU, not the BA2 model')
    write_json(output / 'host32.json', manifest)
    print(str(output / 'host32.json'), flush=True)


if __name__ == '__main__':
    main()
