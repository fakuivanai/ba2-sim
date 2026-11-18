#!/usr/bin/env python3
"""Run version-matched GCC execute drivers through the BA2 DejaGnu board."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import subprocess
import sys

sys.dont_write_bytecode = True

from summarize import summarize

SUITES = {
    'c-execute': ('gcc', [
        'gcc.c-torture/execute/execute.exp',
        'gcc.c-torture/execute/builtins/builtins.exp',
        'gcc.c-torture/execute/ieee/ieee.exp',
    ]),
    'cxx-torture': ('g++', ['g++.dg/torture/dg-torture.exp']),
    'cxx-execute': ('g++', ['g++.ba2/execute.exp']),
    'cxx-stackalign': ('g++', ['g++.dg/torture/stackalign/stackalign.exp']),
    'cxx-old-deja': ('g++', ['g++.old-deja/old-deja.exp']),
}


def tcl_string(value):
    text = str(value)
    for character in ['\\', '"', '$', '[', ']']:
        text = text.replace(character, '\\' + character)
    return '"' + text + '"'


def source_inventory(source, suite):
    testsuite = source / 'gcc/testsuite'
    roots = {
        'c-execute': ['gcc.c-torture/execute'],
        'cxx-torture': ['g++.dg/torture', 'c-c++-common/torture'],
        'cxx-execute': ['g++.dg', 'c-c++-common'],
        'cxx-stackalign': ['g++.dg/torture/stackalign'],
        'cxx-old-deja': ['g++.old-deja'],
    }[suite]
    files = set((testsuite / 'lib').glob('*.exp'))
    for directory in roots:
        files.update(path for path in (testsuite / directory).rglob('*') if path.is_file())
    entries = []
    for path in sorted(files):
        entries.append({
            'file': str(path.relative_to(testsuite)),
            'sha256': hashlib.sha256(path.read_bytes()).hexdigest(),
        })
    return entries


def prepare(arguments):
    directory = Path(__file__).resolve().parent
    repository = directory.parents[1]
    output = arguments.output.resolve()
    if output == repository or repository in output.parents:
        raise ValueError('output must be outside the repository')
    if (output / 'commands.jsonl').exists() or list(output.glob('*.sum')):
        raise ValueError('output already contains campaign results; choose a fresh directory')
    output.mkdir(parents=True, exist_ok=True)
    source = arguments.source.resolve()
    testsuite = source / 'gcc/testsuite'
    version = (source / 'gcc/BASE-VER').read_text().strip()
    pinned = {name.removeprefix('gcc-') for name in json.loads((directory / 'sources.json').read_text())
              if name.startswith('gcc-')}
    if version not in pinned:
        raise ValueError('source version is not pinned: ' + version)
    prefix = arguments.prefix.resolve()
    worker_prefix = json.loads(arguments.worker_prefix.read_text())
    if not worker_prefix or worker_prefix[-1] != '--':
        raise ValueError('worker-prefix must be a command array ending in --')
    configuration = {
        'output': str(output),
        'source': str(source),
        'version': version,
        'suite': arguments.suite,
        'lto_only': arguments.lto_only,
        'cc': str(prefix / 'bin/ba-elf-gcc'),
        'cxx': str(prefix / 'bin/ba-elf-g++'),
        'simulator': str(arguments.simulator.absolute()),
        'linker_script': str(directory / 'link.ld'),
        'worker_prefix': worker_prefix,
        'target_flags': [
            '-march=ba2',
            '-mcpu=jn51xx',
            '-mredzone-size=4',
            '-fshort-enums',
        ],
        'max_steps': arguments.max_steps,
        'compile_timeout': arguments.compile_timeout,
        'execute_timeout': arguments.execute_timeout,
    }
    configuration_file = output / 'configuration.json'
    configuration_file.write_text(json.dumps(configuration, indent=2) + '\n')
    inventory = source_inventory(source, arguments.suite)
    (output / 'source-inputs.json').write_text(json.dumps(inventory, indent=2) + '\n')
    overlay = output / 'testsuite'
    overlay.mkdir(exist_ok=True)
    for item in testsuite.iterdir():
        destination = overlay / item.name
        if not destination.exists():
            destination.symlink_to(item, target_is_directory=item.is_dir())
    custom_suite = overlay / 'g++.ba2'
    custom_suite.mkdir(exist_ok=True)
    custom_driver = custom_suite / 'execute.exp'
    if not custom_driver.exists():
        custom_driver.symlink_to(directory / 'cxx-execute.exp')
    launchers = {}
    for name, mode in [('cc', 'c'), ('cxx', 'c++'), ('run-target', 'execute')]:
        path = output / name
        command = [sys.executable, str(directory / 'leaf.py'), str(configuration_file), mode]
        path.write_text('#!/bin/sh\nexec ' + shlex.join(command) + ' "$@"\n')
        path.chmod(0o755)
        launchers[name] = str(path)
    site = {
        'host_triplet': 'x86_64-pc-linux-gnu',
        'build_triplet': 'x86_64-pc-linux-gnu',
        'target_triplet': 'ba-unknown-elf',
        'target_alias': 'ba-elf',
        'rootme': str(output),
        'tmpdir': str(output / 'tmp'),
        'GCC_UNDER_TEST': launchers['cc'],
        'GXX_UNDER_TEST': launchers['cxx'],
        'tool_root_dir': str(prefix),
        'TEST_ALWAYS_FLAGS': ' '.join(configuration['target_flags']),
        'test_timeout': arguments.execute_timeout + 30,
    }
    (output / 'tmp').mkdir(exist_ok=True)
    site_text = ''.join(
        'set ' + key + ' ' + tcl_string(value) + '\n' for key, value in site.items()
    )
    # GCC4.7's harness reads this configured-build variable instead of probing.
    if version == '4.7.4':
        site_text += 'set ENABLE_LTO 1\n'
    if arguments.lto_only:
        site_text += 'set TORTURE_OPTIONS {}\n'
    (output / 'site.exp').write_text(site_text)
    board_file = output / 'boards.exp'
    board_file.write_text('lappend boards_dir ' + tcl_string(directory / 'boards') + '\n')
    environment = os.environ.copy()
    environment.update(
        DEJAGNU=str(board_file),
        BA2_DG_CC=launchers['cc'],
        BA2_DG_CXX=launchers['cxx'],
        BA2_DG_RUN=launchers['run-target'],
        LC_ALL='C',
        EXPECT=str(arguments.expect.resolve()),
        PATH=str(prefix / 'bin') + os.pathsep + environment.get('PATH', ''),
    )
    tool, drivers = SUITES[arguments.suite]
    if arguments.drivers:
        unknown = set(arguments.drivers) - set(drivers)
        if unknown:
            raise ValueError('driver is not part of the suite: ' + str(unknown))
        drivers = arguments.drivers
    if arguments.lto_only and arguments.suite not in {'c-execute', 'cxx-torture', 'cxx-stackalign'}:
        raise ValueError('--lto-only requires a torture driver')
    if arguments.test_pattern:
        drivers = [Path(drivers[0]).name + '=' + arguments.test_pattern]
    command = [
        str(arguments.runtest.resolve()),
        '--tool', tool,
        '--srcdir', str(overlay),
        '--target_board=ba2',
        *drivers,
    ]
    (output / 'invocation.json').write_text(json.dumps({
        'command': command,
        'cwd': str(output),
        'source_version': version,
        'suite': arguments.suite,
        'test_pattern': arguments.test_pattern,
        'drivers': drivers,
        'lto_only': arguments.lto_only,
        'environment': {key: environment[key] for key in [
            'DEJAGNU', 'BA2_DG_CC', 'BA2_DG_CXX', 'BA2_DG_RUN', 'LC_ALL', 'EXPECT', 'PATH',
        ]},
    }, indent=2) + '\n')
    return output, command, environment


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--prefix', type=Path, required=True)
    parser.add_argument('--simulator', type=Path, required=True)
    parser.add_argument('--worker-prefix', type=Path, required=True)
    parser.add_argument('--runtest', type=Path, required=True)
    parser.add_argument('--expect', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--suite', choices=SUITES, default='c-execute')
    parser.add_argument('--max-steps', type=int, default=250000000)
    parser.add_argument('--compile-timeout', type=int, default=180)
    parser.add_argument('--execute-timeout', type=int, default=180)
    parser.add_argument('--test-pattern')
    parser.add_argument('--driver', action='append', dest='drivers')
    parser.add_argument('--lto-only', action='store_true')
    parser.add_argument('--prepare-only', action='store_true')
    arguments = parser.parse_args()
    output, command, environment = prepare(arguments)
    if arguments.prepare_only:
        print('Prepared ' + str(output))
        return 0
    with (output / 'console.log').open('w') as stream:
        completed = subprocess.run(command, cwd=output, env=environment,
                                   stdout=stream, stderr=subprocess.STDOUT)
    (output / 'runtest-status.json').write_text(json.dumps({
        'returncode': completed.returncode,
    }, indent=2) + '\n')
    receipt = summarize(output)
    print('DejaGnu finished with code ' + str(completed.returncode) + ': ' + str(output))
    print(json.dumps(receipt['counts'], sort_keys=True))
    return completed.returncode


if __name__ == '__main__':
    raise SystemExit(main())
