#!/usr/bin/env python3
"""Build and execute a bounded BA2 compiler test selection.

These are functional simulator results, separate from hardware qualification.
"""
from pathlib import Path
import argparse
import hashlib
import json
import subprocess
import sys

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument('--old', type=Path, required=True)
parser.add_argument('--new', type=Path, required=True)
parser.add_argument('--simulator', type=Path, required=True)
parser.add_argument('--output', type=Path, required=True)
parser.add_argument(
    '--gcc-tests-source',
    type=Path,
    help='GCC15.3 gcc.c-torture/execute directory',
)
parser.add_argument('--max-steps', type=int, default=2000000)
parser.add_argument('--timeout', type=float, default=60)
parser.add_argument(
    '--lto',
    action='store_true',
    help='Also test both compilers with slim LTO',
)
parser.add_argument(
    '--lto-only',
    action='store_true',
    help='Skip native and mixed cases',
)
parser.add_argument(
    '--compiler',
    choices=['old', 'new'],
    help='Select one compiler for focused reruns',
)
parser.add_argument(
    '--build-only',
    action='store_true',
    help='Prepare ELFs without executing them',
)
parser.add_argument(
    '--case',
    action='append',
    dest='cases',
    help='Select named cases, repeatable',
)
parser.add_argument(
    '--optimization',
    action='append',
    choices=['O0', 'Os', 'O2'],
    dest='optimizations',
)
args = parser.parse_args()
if args.lto_only and not args.lto:
    parser.error('--lto-only requires --lto')
if args.max_steps <= 0 or args.timeout <= 0:
    parser.error('step and timeout limits must be positive')

repository = Path(__file__).resolve().parents[1]
fixtures = repository / 'tests/ba2'
output = args.output.resolve()
if output == repository or repository in output.parents:
    parser.error('build output must be outside the source repository')
output.mkdir(parents=True, exist_ok=True)
compilers = {
    label: prefix.resolve() / 'bin/ba-elf-gcc'
    for label, prefix in [('old', args.old), ('new', args.new)]
}
simulator = args.simulator.resolve()
commands = []
results = []
cases = {
    'arithmetic': ['arithmetic.c'],
    'softfloat': ['softfloat.c'],
    'memory': ['memory.c'],
    'branches': ['branches.c'],
    'abi': ['abi-main.c', 'abi-caller.c', 'abi-functions.c'],
    'preserved': ['preserved-main.c', 'preserved-target.c', 'preserved.S'],
    'gcc-20000112-1': ['gcc/20000112-1.c'],
    'gcc-20001009-1': ['gcc/20001009-1.c'],
    'gcc-20040625-1': ['gcc/20040625-1.c'],
    'vendor-crt': ['vendor-crt.c'],
    'vendor-printf': ['vendor-printf.c'],
}
suite_standards = {}
if args.gcc_tests_source:
    manifest = json.loads((fixtures / 'gcc-selection.json').read_text())
    for entry in manifest['tests']:
        source = (args.gcc_tests_source / entry['file']).resolve()
        if (
            not source.is_file()
            or hashlib.sha256(source.read_bytes()).hexdigest() != entry['sha256']
        ):
            parser.error('GCC source hash mismatch or missing file: ' + str(source))
        cases['suite-' + source.stem] = [str(source)]
        suite_standards[str(source)] = entry

mixed_cases = {'mixed-old-new', 'mixed-new-old'}
selected = set(args.cases or [*cases, *sorted(mixed_cases)])
if 'suite' in selected:
    selected.remove('suite')
    selected.update(case for case in cases if case.startswith('suite-'))
    if not args.gcc_tests_source:
        parser.error('--case suite requires --gcc-tests-source')
unknown = selected - cases.keys() - mixed_cases
if unknown:
    parser.error('unknown cases: ' + ', '.join(sorted(unknown)))

optimizations = args.optimizations or ['O0', 'Os', 'O2']
base_flags = [
    '-march=ba2',
    '-mcpu=jn51xx',
    '-mredzone-size=4',
    '-mbranch-cost=3',
    '-fshort-enums',
    '-fomit-frame-pointer',
    '-ffreestanding',
    '-fno-builtin',
    '-fno-common',
    '-fno-asynchronous-unwind-tables',
    '-fno-unwind-tables',
    '-fno-stack-protector',
    '-std=gnu99',
    '-Wall',
    '-Wextra',
]


class CommandFailure(Exception):
    pass


def run(command, log, *, nice=True):
    command = [str(item) for item in command]
    actual = ['nice', '-n', '10', *command] if nice else command
    with log.open('w') as stream:
        try:
            completed = subprocess.run(
                actual,
                stdout=stream,
                stderr=subprocess.STDOUT,
                timeout=args.timeout,
            )
            code = completed.returncode
        except subprocess.TimeoutExpired:
            code = 'timeout'
        except OSError as error:
            stream.write(str(error) + '\n')
            code = 'launch-error'
    commands.append({
        'command': actual,
        'exit_code': code,
        'log': str(log.relative_to(output)),
    })
    (output / 'commands.json').write_text(json.dumps(commands, indent=2) + '\n')
    if code != 0:
        raise CommandFailure(str(log.relative_to(output)))


def flags(optimization, lto=False):
    return [
        *base_flags,
        '-' + optimization,
        *(
            ['-flto', '-fuse-linker-plugin', '-fno-fat-lto-objects']
            if lto
            else ['-fno-lto', '-fno-use-linker-plugin']
        ),
    ]


def compile_one(label, source, destination, optimization, lto=False):
    standard = suite_standards.get(str(source), {})
    # Upstream execute tests use hosted main semantics, including implicit return zero.
    extra = (
        [
            '-fhosted',
            '-std=' + standard['legacy_standard' if label == 'old' else 'standard'],
        ]
        if standard
        else []
    )
    run(
        [
            compilers[label],
            *flags(optimization, lto),
            *extra,
            '-save-temps=obj',
            '-c',
            fixtures / source,
            '-o',
            destination,
        ],
        destination.with_suffix('.compile.log'),
    )


def runtime_file(label, name):
    completed = subprocess.run(
        [
            str(compilers[label]),
            '-march=ba2',
            '-mcpu=jn51xx',
            '-Os',
            '-print-file-name=' + name,
        ],
        capture_output=True,
        text=True,
        timeout=args.timeout,
        check=True,
    )
    path = Path(completed.stdout.strip()).resolve()
    if not path.is_file():
        raise CommandFailure(f'{label} compiler did not locate {name}')
    return path


def finish(case, label, optimization, directory, objects, lto=False, vendor_crt=False):
    elf = directory / 'test.elf'
    libraries = (
        ['-lm', '-lc', '-lgcc', '-lc', '-lgcc']
        if case.startswith('suite-')
        else (
            ['-lc', '-lgcc', '-lc']
            if vendor_crt
            else ['-lgcc']
        )
    )
    run(
        [
            compilers[label],
            *flags(optimization, lto),
            '-nostdlib',
            '-Wl,-T,' + str(fixtures / 'link.ld'),
            '-Wl,-Map,' + str(directory / 'test.map'),
            *objects,
            *libraries,
            '-o',
            elf,
        ],
        directory / 'link.log',
    )
    tools = args.old.resolve() / 'bin'
    run([tools / 'ba-elf-objdump', '-dr', elf], directory / 'test.dis')
    run([tools / 'ba-elf-readelf', '-l', elf], directory / 'test.segments')
    result = {
        'case': case,
        'compiler': label,
        'optimization': optimization,
        'lto': lto,
        'elf': str(elf.relative_to(output)),
        'sha256': hashlib.sha256(elf.read_bytes()).hexdigest(),
        'expected_exit_code': 0,
    }
    if args.build_only:
        result['status'] = 'built; execution not performed'
    else:
        result_file = directory / 'result.json'
        try:
            run(
                [
                    simulator,
                    '--max-steps',
                    args.max_steps,
                    '--result',
                    result_file,
                    elf,
                ],
                directory / 'simulator.log',
            )
            actual = json.loads(result_file.read_text())
            result['simulator'] = actual
            result['status'] = (
                'passed'
                if actual.get('status') == 'exit' and actual.get('exit_code') == 0
                else 'failed'
            )
        except (CommandFailure, OSError, ValueError) as error:
            result['status'] = 'failed'
            result['error'] = str(error)
            if result_file.exists():
                try:
                    result['simulator'] = json.loads(result_file.read_text())
                except ValueError:
                    pass
    results.append(result)


def build_case(case, label, optimization, lto=False):
    directory = output / (label + ('-lto' if lto else '')) / optimization / case
    directory.mkdir(parents=True, exist_ok=True)
    try:
        sources = cases[case]
        objects = []
        if case in {'vendor-crt', 'vendor-printf'}:
            objects.append(runtime_file('old', 'crt0.o'))
        else:
            sources = ['start.S', 'support.c', *sources]
        for index, source in enumerate(sources):
            destination = directory / (str(index) + '-' + Path(source).stem + '.o')
            compile_one(
                label,
                source,
                destination,
                optimization,
                lto and source != 'support.c',
            )
            objects.append(destination)
        finish(
            case,
            label,
            optimization,
            directory,
            objects,
            lto,
            case in {'vendor-crt', 'vendor-printf'},
        )
    except (CommandFailure, subprocess.SubprocessError, OSError) as error:
        results.append({
            'case': case,
            'compiler': label,
            'optimization': optimization,
            'lto': lto,
            'status': 'build failed',
            'error': str(error),
        })


def build_mixed(case, optimization):
    caller, callee = ('old', 'new') if case == 'mixed-old-new' else ('new', 'old')
    directory = output / 'mixed' / optimization / case
    directory.mkdir(parents=True, exist_ok=True)
    try:
        objects = []
        for index, source in enumerate([
            'start.S',
            'support.c',
            'abi-main.c',
            'abi-caller.c',
            'abi-functions.c',
        ]):
            label = callee if source == 'abi-functions.c' else caller
            destination = directory / (str(index) + '-' + Path(source).stem + '.o')
            compile_one(label, source, destination, optimization)
            objects.append(destination)
        finish(case, caller, optimization, directory, objects)
    except (CommandFailure, subprocess.SubprocessError, OSError) as error:
        results.append({
            'case': case,
            'compiler': caller,
            'callee': callee,
            'optimization': optimization,
            'status': 'build failed',
            'error': str(error),
        })


def checkpoint():
    summary = {
        'qualification': 'functional simulator only; hardware execution not performed',
        'build_only': args.build_only,
        'results': results,
        'counts': {
            status: sum(item['status'] == status for item in results)
            for status in sorted(set(item['status'] for item in results))
        },
    }
    (output / 'results.json').write_text(json.dumps(summary, indent=2) + '\n')


# Run vendor controls before modern output in each requested mode.
labels = [args.compiler] if args.compiler else ['old', 'new']
if not args.lto_only:
    for label in labels:
        for optimization in optimizations:
            for case in cases:
                if case in selected:
                    build_case(case, label, optimization)
                    checkpoint()
                    print(label, optimization, case, results[-1]['status'], flush=True)
    for optimization in optimizations:
        for case in sorted(mixed_cases & selected):
            build_mixed(case, optimization)
            checkpoint()
            print('mixed', optimization, case, results[-1]['status'], flush=True)
if args.lto:
    for label in labels:
        for optimization in optimizations:
            for case in cases:
                if case in selected and case not in {'vendor-crt', 'vendor-printf'}:
                    build_case(case, label, optimization, True)
                    checkpoint()
                    print(label + '-lto', optimization, case, results[-1]['status'], flush=True)
checkpoint()
sys.exit(any(item['status'] in {'failed', 'build failed'} for item in results))
