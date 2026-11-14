#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-3.0-or-later
"""Assemble and execute generated BA2 cases through the shared leaf limiter."""
from pathlib import Path
import argparse
import collections
import copy
import hashlib
import json
import os
import re
import resource
import shutil
import struct
import subprocess
import sys
import time

from catalogue import REPOSITORY, sha256


def number(value):
    return int(value, 0) if isinstance(value, str) else value


def address(value):
    return f'0x{number(value):08x}'


def elf_contents(path):
    """Extract text and symbols from trusted assembler/linker output only."""
    data = path.read_bytes()
    header = struct.unpack_from('>16sHHIIIIIHHHHHH', data)
    offset = header[6]
    width = header[11]
    count = header[12]
    names_index = header[13]
    sections = [struct.unpack_from('>IIIIIIIIII', data, offset + width * index) for index in range(count)]

    def contents(section):
        return data[section[4]:section[4] + section[5]]

    names = contents(sections[names_index])
    text = None
    symbols = {}
    for section in sections:
        name = names[section[0]:].split(b'\0', 1)[0]
        if name == b'.text':
            text = contents(section)
        if section[1] != 2:
            continue
        strings = contents(sections[section[6]])
        for at in range(section[4], section[4] + section[5], section[9]):
            entry = struct.unpack_from('>IIIBBH', data, at)
            name = strings[entry[0]:].split(b'\0', 1)[0].decode('ascii')
            if name:
                symbols[name] = entry[1]
    if text is None:
        raise ValueError('Assembler ELF has no .text')
    return text, symbols


def resolve(value, symbols):
    if isinstance(value, dict):
        if 'symbol' in value:
            return (symbols[value['symbol']] + value.get('offset', 0)) & 0xffffffff
        return {key: resolve(item, symbols) for key, item in value.items()}
    if isinstance(value, list):
        return [resolve(item, symbols) for item in value]
    return value


def compare(case, actual, stdout, stderr):
    expected = case['expect']
    differences = []
    if 'profile' in case and actual.get('profile') != case['profile']:
        differences.append(
            f"profile: expected {case['profile']!r}, got {actual.get('profile')!r}"
        )
    for field in ('status', 'pc', 'steps', 'flag', 'exit_code'):
        if field in expected and actual.get(field) != expected[field]:
            differences.append(f'{field}: expected {expected[field]!r}, got {actual.get(field)!r}')
    registers = actual.get('registers', [])
    if len(registers) != 32:
        differences.append('Result must have 32 registers')
    else:
        for register, value in expected.get('registers', {}).items():
            if registers[int(register)] != value:
                wanted = 'null' if value is None else f'{value:#x}'
                observed = registers[int(register)]
                received = 'null' if observed is None else f'{observed:#x}'
                differences.append(f'r{register}: expected {wanted}, got {received}')
    memory = {number(key): value for key, value in actual.get('memory', {}).items()}
    for key, value in expected.get('memory', {}).items():
        if memory.get(number(key)) != value:
            differences.append(f'memory {address(key)} differs')
    for name, data in (('stdout_hex', stdout), ('stderr_hex', stderr)):
        if name in expected and data.hex() != expected[name]:
            differences.append(f'{name}: expected {expected[name]}, got {data.hex()}')
    if expected.get('error_contains', '') not in actual.get('error', ''):
        differences.append('Fault diagnostic does not contain ' + expected['error_contains'])
    for form, count in expected.get('needed_coverage', {}).items():
        if actual.get('coverage', {}).get(form, 0) < count:
            differences.append('Tested instruction was not reached: ' + form)
    if expected['status'] in {'fault', 'trap'} and not actual.get('error'):
        differences.append('Stopped case has no diagnostic')
    return differences


def read_journal(path, planned):
    """Recover completed records and preserve an interrupted final write."""
    if not path.exists():
        return []
    data = path.read_bytes()
    records = []
    seen = set()
    offset = 0
    for line in data.splitlines(keepends=True):
        try:
            record = json.loads(line)
        except (ValueError, UnicodeDecodeError):
            if offset + len(line) != len(data) or line.endswith(b'\n'):
                raise ValueError('Invalid completed journal record')
            tail = path.with_name(f'interrupted-journal-tail-{time.time_ns()}.bin')
            tail.write_bytes(line)
            with path.open('r+b') as stream:
                stream.truncate(offset)
            break
        key = (record['id'], record.get('runtime'))
        if key not in planned:
            raise ValueError('Journal record is outside the pinned population: ' + str(key))
        if key in seen:
            raise ValueError('Duplicate journal record: ' + str(key))
        if not isinstance(record.get('passed'), bool):
            raise ValueError('Journal record has no boolean outcome: ' + str(key))
        seen.add(key)
        records.append(record)
        offset += len(line)
    if records and offset == len(data) and not data.endswith(b'\n'):
        with path.open('ab') as stream:
            stream.write(b'\n')
    return records


class Campaign:
    def __init__(self, args):
        if os.environ.get('BA2_WORKER_LOCK_FD'):
            raise ValueError('Run the orchestrator outside a worker lease; only its leaves acquire leases')
        self.output = args.output.resolve()
        invocation_path = self.output / 'invocation.json'
        previous = None
        if self.output.exists() and any(self.output.iterdir()):
            if not args.resume:
                raise ValueError('Output is not empty; use --resume to continue its pinned population')
            if not invocation_path.exists():
                raise ValueError('Cannot resume an output without its input identity')
            previous = json.loads(invocation_path.read_text())
        elif args.resume:
            raise ValueError('No existing population to resume')
        self.output.mkdir(parents=True, exist_ok=True)
        self.cache = (args.cache or self.output / 'cache').resolve()
        self.cache.mkdir(parents=True, exist_ok=True)
        self.inputs = self.output / 'inputs'
        self.inputs.mkdir(exist_ok=True)
        self.live = self.output / 'live'
        self.live.mkdir(exist_ok=True)
        self.prefix = json.loads(args.worker_prefix.read_text())
        self.timeout = shutil.which('timeout')
        if self.timeout is None:
            raise ValueError('GNU timeout is required to bound leaf execution after acquiring a slot')
        self.leaf_seconds = args.leaf_seconds
        self.address_space = args.address_space_mib * 1024 * 1024
        self.vendor = args.vendor.resolve()
        self.simulator_alias = args.simulator.absolute()
        self.last_simulator_identity = None
        self.last_simulator_snapshot = None
        self.simulator, self.simulator_sha256 = self.snapshot_simulator()
        source_hashes = {path.name: sha256(path) for path in Path(__file__).parent.glob('*.py')}
        input_identity = {
            'manifest_sha256': sha256(args.manifest),
            'python_sources': source_hashes,
            'worker_prefix': self.prefix,
            'simulator_path': str(self.simulator_alias),
            'leaf_seconds': args.leaf_seconds,
            'address_space_mib': args.address_space_mib,
            'limit': args.limit,
        }
        if previous and any(previous['inputs'].get(key) != value for key, value in input_identity.items()):
            raise ValueError('Resume inputs differ from the original population')
        if previous:
            for name, digest in source_hashes.items():
                if sha256(self.inputs / name) != digest:
                    raise ValueError('Preserved runner source differs: ' + name)
            if sha256(self.inputs / 'cases.jsonl') != input_identity['manifest_sha256']:
                raise ValueError('Preserved population manifest differs')
        else:
            shutil.copy2(args.manifest, self.inputs / 'cases.jsonl')
        metadata = args.manifest.with_suffix('.meta.json')
        if metadata.exists() and not previous:
            shutil.copy2(metadata, self.inputs / 'cases.meta.json')
        if not previous:
            for path in Path(__file__).parent.glob('*.py'):
                shutil.copy2(path, self.inputs / path.name)
        self.tools = {name: self.vendor / 'bin' / ('ba-elf-' + name) for name in ('as', 'ld', 'gcc')}
        self.tool_hashes = {name: sha256(path.resolve()) for name, path in self.tools.items()}
        self.script = self.inputs / 'link.ld'
        linker_source = REPOSITORY / 'tests/ba2/link.ld'
        if previous:
            if sha256(self.script) != sha256(linker_source):
                raise ValueError('Preserved linker script differs')
        else:
            shutil.copy2(linker_source, self.script)
        self.runtimes = {}
        self.commands = []
        for value in args.runtime:
            label, prefix = value.split('=', 1)
            if re.fullmatch(r'[A-Za-z0-9_-]+', label) is None:
                raise ValueError('Invalid runtime label')
            compiler = Path(prefix).resolve() / 'bin/ba-elf-gcc'
            result = self.leaf([compiler, '-march=ba2', '-mcpu=jn51xx', '-mredzone-size=4', '-print-libgcc-file-name'])
            if result.returncode:
                raise ValueError('Runtime library lookup failed')
            library = Path(result.stdout.decode().strip()).resolve()
            frozen = self.inputs / (label + '-libgcc.a')
            if previous:
                if sha256(frozen) != sha256(library):
                    raise ValueError('Preserved runtime differs: ' + label)
            else:
                shutil.copy2(library, frozen)
            self.runtimes[label] = {'path': frozen, 'sha256': sha256(frozen), 'compiler_sha256': sha256(compiler)}
        input_identity.update(
            tools=self.tool_hashes,
            linker_script_sha256=sha256(self.script),
            runtimes={name: {key: str(value) for key, value in runtime.items()}
                for name, runtime in self.runtimes.items()},
        )
        if previous:
            if previous['inputs'] != input_identity:
                raise ValueError('Resume tool or runtime inputs differ from the original population')
            self.initial_simulator_sha256 = previous['initial_simulator_sha256']
        else:
            self.initial_simulator_sha256 = self.simulator_sha256
            invocation_path.write_text(json.dumps({
                'inputs': input_identity,
                'initial_simulator_sha256': self.initial_simulator_sha256,
                'started_at': time.time(),
            }, indent=2) + '\n')

    def snapshot_simulator(self):
        source = self.simulator_alias.resolve()
        stat = source.stat()
        identity = (str(source), stat.st_ino, stat.st_size, stat.st_mtime_ns)
        if identity != self.last_simulator_identity:
            data = source.read_bytes()
            digest = hashlib.sha256(data).hexdigest()
            frozen = self.inputs / ('ba2-sim-' + digest)
            if not frozen.exists():
                frozen.write_bytes(data)
                frozen.chmod(0o755)
            self.last_simulator_snapshot = (frozen, digest)
            self.last_simulator_identity = identity
        return self.last_simulator_snapshot

    def leaf(self, command):
        command = [str(item) for item in command]
        bounded = [self.timeout, '--signal=TERM', '--kill-after=2s', f'{self.leaf_seconds}s', *command]

        def limits():
            resource.setrlimit(resource.RLIMIT_AS, (self.address_space, self.address_space))

        completed = subprocess.run(self.prefix + bounded, capture_output=True, preexec_fn=limits)
        self.commands.append({
            'command': command, 'returncode': completed.returncode,
            'stdout': completed.stdout.hex(), 'stderr': completed.stderr.hex(),
        })
        return completed

    def assemble(self, case, runtime=None):
        source = '.abi 3\n.text\n.global _start\n_start:\n' + '\n'.join(case['assembly']) + '\n'
        identity = json.dumps({
            'source': source, 'entry': case['initial']['pc'], 'tools': self.tool_hashes,
            'runtime': runtime['sha256'] if runtime else None,
            'linker_script': sha256(self.script) if runtime else None,
        }, sort_keys=True)
        key = hashlib.sha256(identity.encode()).hexdigest()
        directory = self.cache / key
        directory.mkdir(exist_ok=True)
        source_path = directory / 'program.S'
        object_path = directory / 'program.o'
        elf_path = directory / 'program.elf'
        receipt = directory / 'build.json'
        if not receipt.exists():
            source_path.write_text(source)
            command = [self.tools['as'], '-mba2', '-o', object_path, source_path]
            result = self.leaf(command)
            if result.returncode:
                raise ValueError('Vendor assembler failed: ' + result.stderr.decode(errors='replace'))
            command = [self.tools['ld'], '--no-relax', '-e', '_start', '-o', elf_path]
            if runtime:
                command.extend(['-T', self.script, object_path, runtime['path']])
            else:
                command.extend(['-Ttext', address(case['initial']['pc']), object_path])
            result = self.leaf(command)
            if result.returncode:
                raise ValueError('Vendor linker failed: ' + result.stderr.decode(errors='replace'))
            receipt.write_text(json.dumps({'identity': json.loads(identity), 'elf_sha256': sha256(elf_path)}, indent=2) + '\n')
        code, symbols = elf_contents(elf_path)
        return elf_path, code, symbols

    def execute(self, case, runtime_label=None):
        self.commands = []
        selected = copy.deepcopy(case)
        started = time.time()
        record = {
            'id': case['id'], 'kind': case['recipe']['kind'], 'form': case['form'],
            'basis': case['basis'], 'runtime': runtime_label, 'passed': False,
        }
        stdout = b''
        stderr = b''
        result_path = self.live / 'result.json'
        result_path.unlink(missing_ok=True)
        try:
            if 'elf' in case:
                image = self.live / 'malformed.elf'
                image.write_bytes(bytes.fromhex(case['elf']))
                symbols = {}
                code = b''
                simulator, simulator_hash = self.snapshot_simulator()
                command = [simulator, '--profile', case.get('profile', 'chip'), image]
            else:
                runtime = self.runtimes[runtime_label] if runtime_label else None
                image, code, symbols = self.assemble(case, runtime)
                selected['expect'] = resolve(case['expect'], symbols)
                simulator, simulator_hash = self.snapshot_simulator()
                command = [simulator, '--profile', case.get('profile', 'chip')]
                if runtime:
                    command.append(image)
                else:
                    command.extend(['--code', code.hex(), '--pc', address(case['initial']['pc'])])
            record['encoded_sha256'] = sha256(image)
            record['encoded_program'] = str(image)
            record['simulator_sha256'] = simulator_hash
            for register, value in case['initial']['registers'].items():
                command.extend(['--register', f'{register}={address(value)}'])
            for location, data in case['initial']['memory'].items():
                command.extend(['--load', address(location) + ':' + data])
            for location, size in case['dumps'].items():
                command.extend(['--dump', address(location) + ':' + str(size)])
            if 'input_hex' in case:
                input_path = self.live / 'input.bin'
                input_path.write_bytes(bytes.fromhex(case['input_hex']))
                command.extend(['--input', input_path])
            command.extend(['--max-steps' if case.get('max_steps') else '--steps', str(case['steps']), '--result', result_path])
            result = self.leaf(command)
            stdout = result.stdout
            stderr = result.stderr
            actual = json.loads(result_path.read_text())
            record['actual'] = actual
            record['returncode'] = result.returncode
            differences = compare(selected, actual, stdout, stderr)
            expected_status = selected['expect']['status']
            expected_code = {'step': 0, 'fault': 125, 'trap': 126}.get(expected_status)
            if expected_status == 'exit':
                expected_code = selected['expect']['exit_code'] & 255
            if result.returncode != expected_code:
                differences.append(f'Process exit expected {expected_code}, got {result.returncode}')
            record['differences'] = differences
            record['passed'] = not differences
        except (OSError, ValueError, KeyError, struct.error) as error:
            record['differences'] = [str(error)]
            record['failure_layer'] = 'assembly-or-protocol'
        record['seconds'] = time.time() - started
        if not record['passed']:
            name = case['id'] + ('-' + runtime_label if runtime_label else '')
            failure = self.output / 'failures' / name
            failure.mkdir(parents=True, exist_ok=True)
            if record.get('encoded_program'):
                shutil.copy2(record['encoded_program'], failure / 'program.elf')
                record['preserved_program'] = str(failure / 'program.elf')
            assembly = '.abi 3\n.text\n.global _start\n_start:\n' + '\n'.join(case['assembly']) + '\n'
            (failure / 'program.S').write_text(assembly)
            (failure / 'case.json').write_text(json.dumps(selected, indent=2) + '\n')
            (failure / 'result.json').write_text(json.dumps(record, indent=2) + '\n')
            (failure / 'commands.json').write_text(json.dumps(self.commands, indent=2) + '\n')
            (failure / 'stdout.bin').write_bytes(stdout)
            (failure / 'stderr.bin').write_bytes(stderr)
            if result_path.exists():
                shutil.copy2(result_path, failure / 'actual.json')
        return record


def arguments():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--manifest', required=True, type=Path)
    parser.add_argument('--vendor', required=True, type=Path)
    parser.add_argument('--simulator', required=True, type=Path)
    parser.add_argument('--worker-prefix', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    parser.add_argument('--cache', type=Path)
    parser.add_argument('--runtime', action='append', default=[], metavar='LABEL=PREFIX')
    parser.add_argument('--limit', type=int, default=0)
    parser.add_argument('--resume', action='store_true')
    parser.add_argument('--leaf-seconds', type=int, default=30)
    parser.add_argument('--address-space-mib', type=int, default=1536)
    return parser


def main():
    args = arguments().parse_args()
    campaign = Campaign(args)
    counts = collections.Counter()
    completed = collections.Counter()
    rejected = collections.Counter()
    forms = collections.Counter()
    success_targets = collections.Counter()
    fault_targets = collections.Counter()
    build_ids = collections.Counter()
    failures = []
    with args.manifest.open() as source:
        cases = [json.loads(line) for line in source]
    if args.limit:
        cases = cases[:args.limit]
    planned = set()
    for case in cases:
        if re.fullmatch(r'[A-Za-z0-9_-]+', case['id']) is None:
            raise ValueError('Invalid case ID')
        variants = list(campaign.runtimes) if case.get('runtime') else [None]
        if not variants:
            raise ValueError('Division recipes require at least one --runtime LABEL=PREFIX')
        for runtime in variants:
            key = (case['id'], runtime)
            if key in planned:
                raise ValueError('Duplicate planned case: ' + str(key))
            planned.add(key)
    journal = campaign.output / 'results.jsonl'
    existing = read_journal(journal, planned) if args.resume else []
    completed_keys = {(record['id'], record.get('runtime')) for record in existing}
    cases_by_id = {case['id']: case for case in cases}

    def account(case, record):
        counts['executions'] += 1
        counts['passed' if record['passed'] else 'failed'] += 1
        if record['form']:
            forms[record['form']] += 1
            if case['expect']['status'] == 'fault':
                fault_targets[record['form']] += 1
            else:
                success_targets[record['form']] += 1
        actual = record.get('actual', {})
        if actual.get('source_build_id'):
            build_ids[actual['source_build_id']] += 1
        if record['passed'] and actual.get('status') in {'step', 'exit', 'trap'}:
            completed.update(actual.get('coverage', {}))
        else:
            rejected.update(actual.get('coverage', {}))
        if not record['passed']:
            failures.append(record['id'])

    for record in existing:
        account(cases_by_id[record['id']], record)
    if existing:
        print(f'Resuming {len(existing)} preserved execution records', flush=True)
    source_count = 0
    started = time.time()
    with journal.open('a' if args.resume else 'w') as results:
        for case in cases:
            source_count += 1
            variants = list(campaign.runtimes) if case.get('runtime') else [None]
            for runtime in variants:
                if (case['id'], runtime) in completed_keys:
                    continue
                record = campaign.execute(case, runtime)
                results.write(json.dumps(record, separators=(',', ':')) + '\n')
                results.flush()
                account(case, record)
                if not record['passed']:
                    print('FAIL', record['id'], '; '.join(record['differences']), flush=True)
            if source_count % 100 == 0:
                progress = dict(cases=source_count, counts=dict(counts), seconds=time.time() - started)
                (campaign.output / 'progress.json').write_text(json.dumps(progress, indent=2) + '\n')
                print(f"{source_count} generated cases; {counts['passed']}/{counts['executions']} passed", flush=True)
    receipt = {
        'schema_version': 1, 'manifest_sha256': sha256(args.manifest),
        'initial_simulator_sha256': campaign.initial_simulator_sha256,
        'returned_source_build_ids': dict(build_ids),
        'selected_generated_cases': source_count, 'counts': dict(counts),
        'resumed_execution_records': len(existing),
        'seconds': time.time() - started, 'targeted_raw_form_counts': dict(forms),
        'vector_targeted_success_outcome_form_counts': dict(success_targets),
        'vector_targeted_fault_outcome_form_counts': dict(fault_targets),
        'completed_case_execution_counts': dict(completed),
        'fault_or_failed_case_decoder_attempt_counts': dict(rejected), 'failures': failures,
        'runtime_inputs': {name: {key: str(value) for key, value in data.items()} for name, data in campaign.runtimes.items()},
        'qualification': 'Specified-state execution on one model; faults/rejections are decoder attempts, not implemented-instruction proof.',
    }
    (campaign.output / 'receipt.json').write_text(json.dumps(receipt, indent=2) + '\n')
    print(json.dumps(counts), flush=True)
    return int(bool(failures))


if __name__ == '__main__':
    raise SystemExit(main())
