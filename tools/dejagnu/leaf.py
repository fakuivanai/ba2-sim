#!/usr/bin/env python3
"""Compiler and simulator adapters used by the DejaGnu board."""
import hashlib
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

sys.dont_write_bytecode = True

from layout import inspect_layout


def run_leaf(configuration, label, command, timeout, log):
    prefix = configuration['worker_prefix']
    # Start the limit after the worker obtains a slot. Queue time belongs to
    # campaign scheduling and must not consume a compiler or guest budget.
    limited = [
        'timeout', '--verbose', '--signal=TERM', '--kill-after=10', str(timeout),
        *map(str, command),
    ]
    actual = [*prefix[:-1], '--label', label, '--', *limited]
    started = time.monotonic()
    with log.open('wb') as stream:
        process = subprocess.Popen(
            actual,
            stdout=stream,
            stderr=subprocess.STDOUT,
            start_new_session=True,
        )
        process_code = process.wait()
        code = process_code
    timeout_expired = (
        process_code in {124, 137}
        and b'timeout: sending signal ' in log.read_bytes()
    )
    if timeout_expired:
        code = 'timeout'
    return {
        'command': actual,
        'returncode': code,
        'process_returncode': process_code,
        'timeout_seconds': timeout,
        'timeout_scope': 'leased-command',
        'timeout_expired': timeout_expired,
        'elapsed_seconds': round(time.monotonic() - started, 6),
        'log': str(log),
    }


def append_record(path, record):
    with path.open('a') as stream:
        stream.write(json.dumps(record) + '\n')


def compile_program(configuration, language, arguments, directory):
    compiler = configuration['cxx' if language == 'c++' else 'cc']
    # Limit LTO worker count without changing whether LTO is enabled.
    arguments = [
        '-flto=1' if item == '-flto' or item.startswith('-flto=') else item
        for item in arguments
    ]
    # GCC's TEST_ALWAYS_FLAGS exposes these to directive checks. Direct
    # compiler introspection calls still need the same CPU and ABI profile.
    target_flags = configuration['target_flags']
    missing_profile = [] if all(flag in arguments for flag in target_flags) else target_flags
    command = [compiler, *missing_profile, *arguments]
    inputs = [
        item for item in arguments
        if not item.startswith('-')
        and Path(item).suffix in {'.c', '.C', '.cc', '.cpp', '.cxx', '.S', '.s', '.o', '.a'}
    ]
    compile_only = any(
        item in {'-c', '-S', '-E', '-fsyntax-only'} for item in arguments
    )
    linking = bool(inputs) and not compile_only
    if linking:
        command.append('-Wl,-T,' + configuration['linker_script'])
        if '-nostdlib' not in arguments and '-nodefaultlibs' not in arguments:
            command.append('-lm')
    record = run_leaf(
        configuration,
        'dejagnu-' + language,
        command,
        configuration['compile_timeout'],
        directory / 'compiler.log',
    )
    record.update(
        kind='compiler',
        language=language,
        arguments=arguments,
        cwd=os.getcwd(),
        inputs=inputs,
    )
    if linking:
        linker = Path(configuration['linker_script'])
        record['linker_sha256'] = hashlib.sha256(linker.read_bytes()).hexdigest()
        if record['returncode'] == 0:
            destination = Path(arguments[arguments.index('-o') + 1]) if '-o' in arguments else Path('a.out')
            layout = inspect_layout(destination)
            record['elf_layout'] = layout
            if layout and layout['heap_overlaps_static_ram']:
                record['layout_error'] = 'heap start precedes the end of allocated static RAM'
                record['harness_status'] = 'harness-layout-error'
                record['harness_returncode'] = 125
                with (directory / 'compiler.log').open('ab') as stream:
                    stream.write(b'BA2 harness layout error: heap overlaps static RAM\n')
    append_record(Path(configuration['output']) / 'commands.jsonl', record)
    sys.stdout.buffer.write((directory / 'compiler.log').read_bytes())
    code = record.get('harness_returncode', record['returncode'])
    return code if isinstance(code, int) and code >= 0 else 124


def execute_program(configuration, arguments, directory):
    if len(arguments) != 1:
        print('BA2_RESULT unresolved')
        print('The execution adapter requires exactly one ELF path.')
        return 0
    elf = Path(arguments[0]).resolve()
    layout = inspect_layout(elf)
    if layout and layout['heap_overlaps_static_ram']:
        record = {
            'kind': 'execute',
            'original_elf': str(elf),
            'harness_status': 'harness-layout-error',
            'elf_layout': layout,
            'dejagnu_status': 'unresolved',
        }
        append_record(Path(configuration['output']) / 'executions.jsonl', record)
        print('BA2_RESULT unresolved')
        print('BA2 harness-layout-error: heap symbols precede allocated static RAM.')
        return 0
    retained = directory / 'program.elf'
    shutil.copyfile(elf, retained)
    result_path = directory / 'result.json'
    simulator = Path(configuration['simulator']).resolve()
    command = [
        str(simulator),
        '--profile',
        'compiler',
        '--max-steps',
        str(configuration['max_steps']),
        '--result',
        str(result_path),
        str(retained),
    ]
    record = run_leaf(
        configuration,
        'dejagnu-execute',
        command,
        configuration['execute_timeout'],
        directory / 'simulator.log',
    )
    record.update(
        kind='execute',
        original_elf=str(elf),
        elf=str(retained),
        sha256=hashlib.sha256(retained.read_bytes()).hexdigest(),
        simulator_binary=str(simulator),
        simulator_sha256=hashlib.sha256(simulator.read_bytes()).hexdigest(),
    )
    if result_path.is_file():
        record['simulator'] = json.loads(result_path.read_text())
    result = record.get('simulator', {})
    stop = result.get('status')
    guest_memory_fault = (
        stop == 'fault'
        and result.get('steps', 0) > 0
        and result.get('error', '').startswith((
            'unmapped memory',
            'unaligned/invalid ',
            'write to code/read-only region ',
        ))
    )
    if record['returncode'] == 'timeout':
        status = 'unresolved'
    elif stop == 'exit':
        status = 'pass' if result.get('exit_code') == 0 else 'fail'
    elif stop == 'trap' or guest_memory_fault:
        status = 'fail'
    else:
        status = 'unresolved'
    record['dejagnu_status'] = status
    append_record(Path(configuration['output']) / 'executions.jsonl', record)
    print('BA2_RESULT ' + status, flush=True)
    sys.stdout.buffer.write((directory / 'simulator.log').read_bytes())
    if status == 'unresolved':
        print('\nBA2 execution did not reach a guest exit; see ' + str(directory))
    return 0


def main():
    configuration = json.loads(Path(sys.argv[1]).read_text())
    mode = sys.argv[2]
    arguments = sys.argv[3:]
    directory = Path(configuration['output']) / 'leaves' / str(time.time_ns())
    directory.mkdir(parents=True)
    if mode in {'c', 'c++'}:
        return compile_program(configuration, mode, arguments, directory)
    if mode == 'execute':
        return execute_program(configuration, arguments, directory)
    raise ValueError('unknown adapter mode ' + mode)


if __name__ == '__main__':
    raise SystemExit(main())
