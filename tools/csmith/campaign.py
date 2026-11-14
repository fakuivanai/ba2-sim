#!/usr/bin/env python3
"""Run recorded Csmith seeds across host and BA2 compiler configurations.

The generated programs and Csmith runtime headers remain unmodified. All
generator, build and execution leaves use the shared worker-lease prefix.
"""
from pathlib import Path
import argparse
from collections import Counter
import json
import re
import shutil
import time

from common import GENERATOR_COMMIT, LeafCommands, digest, write_json


OPTIMIZATIONS = ['O0', 'Os', 'O2']
BASE_OPTIONS = ['--int-size', '4', '--ptr-size', '4', '--max-funcs', '4',
    '--max-block-depth', '3', '--max-expr-complexity', '6']
PROFILES = {
    'portable': ['--no-unions', '--no-bitfields'],
    'portable-aligned': ['--no-unions', '--no-bitfields', '--no-packed-struct'],
    'ba-abi': [],
}
BA_FLAGS = ['-march=ba2', '-mcpu=jn51xx', '-mredzone-size=4',
    '-fshort-enums', '-std=gnu99', '-fhosted', '-fno-common',
    '-fno-stack-protector', '-ffunction-sections', '-fdata-sections']


def checksum(path):
    matches = re.findall(r'^checksum = ([0-9a-fA-F]{1,8})\s*$',
        Path(path).read_text(errors='replace'), re.MULTILINE)
    if len(matches) != 1:
        return None
    return int(matches[0], 16)


def argument_parser():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--generator', type=Path, required=True,
        help='generator.json from prepare.py')
    parser.add_argument('--old', type=Path, required=True)
    parser.add_argument('--new', type=Path, required=True)
    parser.add_argument('--simulator', type=Path)
    parser.add_argument('--host-cc', default='gcc')
    parser.add_argument('--host-manifest', type=Path,
        help='host32.json from prepare_host32.py; validates the ILP32 reference inputs')
    parser.add_argument('--worker-prefix', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--stage', choices=['all', 'prepare', 'target'], default='all')
    parser.add_argument('--profile', choices=list(PROFILES), action='append')
    parser.add_argument('--seed-start', type=int, default=1)
    parser.add_argument('--count', type=int, default=1000)
    parser.add_argument('--max-steps', type=int, default=100000000)
    parser.add_argument('--timeout', type=int, default=120)
    parser.add_argument('--generation-timeout', type=int, default=120)
    parser.add_argument('--host-timeout', type=int, default=10)
    parser.add_argument('--reference-probe-steps', type=int, default=1000000)
    parser.add_argument('--wait-inputs', action='store_true',
        help='target stage waits for a concurrent prepare stage')
    parser.add_argument('--replay', action='store_true',
        help='rerun existing target ELFs and retain earlier execution receipts')
    parser.add_argument('--pause-file', type=Path,
        help='finish the current seed, then exit75 when this file exists')
    return parser


class Campaign:
    def __init__(self, args):
        self.args = args
        self.profiles = args.profile or ['portable-aligned']
        if len(set(self.profiles)) != len(self.profiles):
            raise ValueError('each profile may be selected only once')
        if any(profile != 'ba-abi' for profile in self.profiles) and not args.host_manifest:
            raise ValueError('portable profiles require --host-manifest from prepare_host32.py')
        self.root = Path(__file__).resolve().parent
        self.repository = self.root.parents[1]
        self.output = args.output.resolve()
        if self.output == self.repository or self.repository in self.output.parents:
            raise ValueError('campaign output must be outside the simulator repository')
        self.output.mkdir(parents=True, exist_ok=True)
        self.leaves = LeafCommands(args.worker_prefix, self.output, 'csmith')
        self.generator = json.loads(args.generator.read_text())
        if self.generator['commit'] != GENERATOR_COMMIT:
            raise ValueError('generator commit is not pinned Csmith ' + GENERATOR_COMMIT)
        self.binary = Path(self.generator['binary'])
        self.runtime = Path(self.generator['runtime'])
        if digest(self.binary) != self.generator['binary_sha256']:
            raise ValueError('Csmith binary hash changed')
        for name, expected in self.generator['runtime_headers'].items():
            if digest(self.runtime / name) != expected:
                raise ValueError('Csmith runtime header changed: ' + name)
        self.host = shutil.which(args.host_cc)
        if self.host is None:
            raise ValueError('host compiler is unavailable: ' + args.host_cc)
        host_manifest = None
        if args.host_manifest:
            host_manifest = json.loads(args.host_manifest.read_text())
            if digest(self.host) != host_manifest['wrapper_sha256']:
                raise ValueError('host compiler wrapper changed')
            if digest(host_manifest['configuration']) != host_manifest['configuration_sha256']:
                raise ValueError('host compiler configuration changed')
            for path, expected in host_manifest['inputs'].items():
                if digest(path) != expected:
                    raise ValueError('ILP32 host input changed: ' + path)
            headers = Path(host_manifest['c_headers'])
            for name, expected in host_manifest['c_header_sha256'].items():
                if digest(headers / name) != expected:
                    raise ValueError('ILP32 host C header changed: ' + name)
        self.compilers = {label: prefix.resolve() / 'bin/ba-elf-gcc'
            for label, prefix in [('old', args.old), ('new', args.new)]}
        self.seeds = list(range(args.seed_start, args.seed_start + args.count))
        self.simulator = args.simulator.absolute() if args.simulator else None
        self.simulator_identity = None
        if args.stage != 'prepare':
            if self.simulator is None or not self.simulator.is_file():
                raise ValueError('--simulator is required for target execution')
            self.simulator_identity = self.pin_simulator()
        settings = dict(generator_commit=self.generator['commit'],
            generator_sha256=self.generator['binary_sha256'],
            runtime_headers=self.generator['runtime_headers'],
            generator_base_options=BASE_OPTIONS,
            profiles={name: PROFILES[name] for name in self.profiles},
            seeds=self.seeds, optimizations=OPTIMIZATIONS,
            lto_modes=[False, True],
            compilers={label: dict(path=str(path), sha256=digest(path))
                for label, path in self.compilers.items()},
            host_compiler=dict(path=self.host, sha256=digest(self.host), manifest=host_manifest),
            ba_flags=BA_FLAGS, linker_script_sha256=digest(self.root / 'link.ld'),
            init_source_sha256=digest(self.root / 'init.c'),
            qualification='functional model; no silicon execution or independent BA2 CPU oracle')
        settings_path = self.output / 'campaign.json'
        if settings_path.exists():
            if json.loads(settings_path.read_text()) != settings:
                raise ValueError('campaign inputs changed; use a new output directory')
        else:
            write_json(settings_path, settings)
        run = dict(stage=args.stage, replay=args.replay, simulator=self.simulator_identity,
            generation_timeout_seconds=args.generation_timeout,
            leaf_timeout_seconds=args.timeout, host_timeout_seconds=args.host_timeout,
            max_steps=args.max_steps, reference_probe_steps=args.reference_probe_steps,
            started=time.time())
        with (self.output / 'runs.jsonl').open('a') as stream:
            stream.write(json.dumps(run) + '\n')
        self.cached_runtime = {}

    @staticmethod
    def stat_identity(path):
        value = Path(path).stat()
        return value.st_ino, value.st_size, value.st_mtime_ns

    def pin_simulator(self):
        resolved = self.simulator.resolve(strict=True)
        before = self.stat_identity(resolved)
        identity = dict(path=str(resolved), sha256=digest(resolved))
        if self.stat_identity(resolved) != before:
            raise ValueError('resolved simulator changed while hashing; use immutable model files')
        return identity

    def directory(self, profile, seed):
        return self.output / 'programs' / profile / str(seed).zfill(10)

    def validate_source(self, directory, receipt):
        if receipt.get('source_sha256') and digest(directory / 'program.c') != receipt['source_sha256']:
            raise ValueError('recorded program changed: ' + str(directory))

    def prepare(self, profile, seed):
        directory = self.directory(profile, seed)
        directory.mkdir(parents=True, exist_ok=True)
        receipt_path = directory / 'input.json'
        if receipt_path.exists():
            receipt = json.loads(receipt_path.read_text())
            self.validate_source(directory, receipt)
            return receipt
        source = directory / 'program.c'
        options = [*BASE_OPTIONS, *PROFILES[profile], '--seed', str(seed)]
        generated = self.leaves.run([self.binary, *options], source,
            stderr=directory / 'generator.stderr', timeout=self.args.generation_timeout,
            cwd=directory)
        receipt = dict(profile=profile, seed=seed, generator_options=options,
            generation=generated, source_sha256=digest(source),
            source_bytes=source.stat().st_size, host=[])
        if generated['exit_code']:
            receipt['status'] = 'generator_timeout' if generated['exit_code'] == 124 else 'generator_error'
            write_json(receipt_path, receipt)
            return receipt
        receipt['status'] = 'generated'
        for optimization in ['O0', 'O2']:
            host_directory = directory / 'host' / optimization
            host_directory.mkdir(parents=True, exist_ok=True)
            binary = host_directory / 'program'
            built = self.leaves.run([self.host, '-' + optimization, '-std=gnu99',
                '-I', self.runtime, source, '-o', binary], host_directory / 'compile.log',
                timeout=self.args.timeout)
            result = dict(optimization=optimization, build=built)
            if built['exit_code']:
                result['status'] = 'host_build_timeout' if built['exit_code'] == 124 else 'host_build_error'
            else:
                executed = self.leaves.run([binary], host_directory / 'stdout.log',
                    stderr=host_directory / 'stderr.log', timeout=self.args.host_timeout)
                result['execution'] = executed
                result['checksum'] = checksum(host_directory / 'stdout.log')
                if executed['exit_code']:
                    result['status'] = 'host_timeout' if executed['exit_code'] == 124 else 'host_execution_error'
                elif result['checksum'] is None:
                    result['status'] = 'host_checksum_missing'
                else:
                    result['status'] = 'passed'
            receipt['host'].append(result)
        references = receipt['host']
        if profile != 'ba-abi' and all(item['status'] == 'passed' for item in references):
            values = {item['checksum'] for item in references}
            if len(values) == 1:
                receipt['oracle'] = dict(status='available', checksum=values.pop(),
                    kind='host O0/O2 independent execution of portable Csmith profile')
            else:
                receipt['oracle'] = dict(status='host_disagreement')
        elif profile != 'ba-abi' and all(item['status'] == 'host_timeout' for item in references):
            receipt['oracle'] = dict(status='reference_timeout')
        else:
            receipt['oracle'] = dict(status='not_applicable' if profile == 'ba-abi' else 'unavailable')
        write_json(receipt_path, receipt)
        return receipt

    def flags(self, optimization, lto):
        mode = ['-flto=1', '-fuse-linker-plugin', '-fno-fat-lto-objects'] if lto else [
            '-fno-lto', '-fno-use-linker-plugin']
        return [*BA_FLAGS, '-' + optimization, *mode]

    def runtime_files(self, label):
        if label in self.cached_runtime:
            return self.cached_runtime[label]
        directory = self.output / 'runtime' / label
        directory.mkdir(parents=True, exist_ok=True)
        query = self.leaves.run([self.compilers['old'], '-march=ba2', '-mcpu=jn51xx',
            '-Os', '-print-file-name=crt0.o'], directory / 'crt0-path.log',
            timeout=self.args.timeout)
        if query['exit_code']:
            raise ValueError('vendor crt0 query failed')
        crt = Path((directory / 'crt0-path.log').read_text().strip()).resolve()
        if not crt.is_file():
            raise ValueError('vendor crt0 is unavailable')
        init = directory / 'init.o'
        if not init.exists():
            built = self.leaves.run([self.compilers[label], *self.flags('Os', False),
                '-c', self.root / 'init.c', '-o', init], directory / 'compile.log',
                timeout=self.args.timeout)
            if built['exit_code']:
                raise ValueError('empty runtime hook compilation failed')
        record = dict(crt0=str(crt), crt0_sha256=digest(crt), init=str(init),
            init_sha256=digest(init))
        write_json(directory / 'inputs.json', record)
        self.cached_runtime[label] = record
        return record

    def execute(self, directory, result, reference_probe=False):
        identity = self.pin_simulator()
        machine_path = directory / 'machine.json'
        if machine_path.exists():
            machine_path.unlink()
        max_steps = min(self.args.max_steps, self.args.reference_probe_steps) if reference_probe else self.args.max_steps
        result['max_steps'] = max_steps
        executed = self.leaves.run([identity['path'], '--profile', 'compiler', '--max-steps',
            max_steps, '--result', machine_path, directory / 'program.elf'],
            directory / 'stdout.log', stderr=directory / 'stderr.log', timeout=self.args.timeout)
        result['execution'] = executed
        result['simulator'] = identity
        result['checksum'] = checksum(directory / 'stdout.log')
        machine = None
        if machine_path.exists():
            try:
                machine = json.loads(machine_path.read_text())
            except ValueError:
                pass
        if machine is not None:
            result['machine'] = dict(status=machine.get('status'), error=machine.get('error'),
                exit_code=machine.get('exit_code'), pc=machine.get('pc'),
                steps=machine.get('steps'), coverage=machine.get('coverage'))
            for field in ['source_build_id', 'build_id']:
                if field in machine:
                    result['machine'][field] = machine[field]
        if machine and machine.get('status') == 'limit':
            result['status'] = 'instruction_limit'
        elif executed['exit_code'] == 124:
            result['status'] = 'wall_timeout'
        elif executed['exit_code'] or not machine or machine.get('status') != 'exit' or machine.get('exit_code') != 0:
            result['status'] = 'execution_error'
        elif result['checksum'] is None:
            result['status'] = 'checksum_missing'
        elif result.get('expected_checksum') is None:
            result['status'] = 'executed_without_oracle'
        elif result['checksum'] != result['expected_checksum']:
            result['status'] = 'checksum_mismatch'
        else:
            result['status'] = 'passed'

    def target(self, profile, seed, source_receipt):
        source_directory = self.directory(profile, seed)
        source = source_directory / 'program.c'
        results = []
        for label in ['old', 'new']:
            for lto in [False, True]:
                for optimization in OPTIMIZATIONS:
                    directory = source_directory / (label + ('-lto' if lto else '-native')) / optimization
                    directory.mkdir(parents=True, exist_ok=True)
                    path = directory / 'result.json'
                    if path.exists() and not self.args.replay:
                        result = json.loads(path.read_text())
                        results.append(result)
                        continue
                    previous = json.loads(path.read_text()) if path.exists() else None
                    elf = directory / 'program.elf'
                    replay_elf = self.args.replay and previous is not None and 'elf_sha256' in previous
                    if replay_elf and digest(elf) != previous['elf_sha256']:
                        raise ValueError('recorded ELF changed: ' + str(elf))
                    if previous is not None:
                        history = directory / 'history' / str(time.time_ns())
                        history.mkdir(parents=True)
                        for name in ['compile.log', 'link.log', 'stdout.log', 'stderr.log', 'machine.json', 'program.elf']:
                            if (directory / name).is_file():
                                shutil.copy2(directory / name, history / name)
                        write_json(history / 'result.json', previous)
                        path.unlink()
                    result = dict(profile=profile, seed=seed, compiler=label,
                        optimization=optimization, lto=lto,
                        source_sha256=source_receipt['source_sha256'],
                        expected_checksum=source_receipt.get('oracle', {}).get('checksum'))
                    reference_timeout = source_receipt.get('oracle', {}).get('status') == 'reference_timeout'
                    reference_probe = reference_timeout and not lto and optimization == 'O0'
                    if source_receipt['status'] != 'generated':
                        result['status'] = 'blocked_generation'
                    elif reference_timeout and not reference_probe:
                        result['status'] = 'not_run_reference_timeout'
                        result['reason'] = 'Both independent host optimization runs reached their wall limit; no checksum oracle'
                    elif replay_elf:
                        result['elf_sha256'] = previous['elf_sha256']
                        self.execute(directory, result, reference_probe)
                    else:
                        runtime = self.runtime_files(label)
                        flags = self.flags(optimization, lto)
                        built = self.leaves.run([self.compilers[label], *flags, '-I', self.runtime,
                            '-c', source, '-o', directory / 'program.o'], directory / 'compile.log',
                            timeout=self.args.timeout)
                        result['build'] = built
                        if built['exit_code']:
                            result['status'] = 'compile_timeout' if built['exit_code'] == 124 else 'compile_error'
                        else:
                            linked = self.leaves.run([self.compilers[label], *flags, '-nostdlib',
                                '-Wl,-T,' + str(self.root / 'link.ld'), '-Wl,--gc-sections',
                                '-Wl,-Map,' + str(directory / 'program.map'), runtime['crt0'],
                                runtime['init'], directory / 'program.o', '-Wl,--start-group',
                                '-lc', '-lm', '-lgcc', '-Wl,--end-group', '-o', directory / 'program.elf'],
                                directory / 'link.log', timeout=self.args.timeout)
                            result['link'] = linked
                            if linked['exit_code']:
                                result['status'] = 'link_timeout' if linked['exit_code'] == 124 else 'link_error'
                            else:
                                result['elf_sha256'] = digest(directory / 'program.elf')
                                self.execute(directory, result, reference_probe)
                    write_json(path, result)
                    results.append(result)
        if profile == 'ba-abi':
            baseline = next(item for item in results if item['compiler'] == 'old'
                and item['optimization'] == 'O0' and not item['lto'])
            expected = baseline.get('checksum') if baseline['status'] == 'executed_without_oracle' else None
            if expected is not None:
                for result in results:
                    result['expected_checksum'] = expected
                    result['oracle_kind'] = 'same-model old O0 BA ABI differential control'
                    if result['status'] == 'executed_without_oracle':
                        result['status'] = 'passed' if result['checksum'] == expected else 'checksum_mismatch'
                    directory = source_directory / (result['compiler'] + ('-lto' if result['lto'] else '-native')) / result['optimization']
                    write_json(directory / 'result.json', result)
        return results

    def summary(self):
        inputs = []
        configurations = []
        history = 0
        for profile in self.profiles:
            for seed in self.seeds:
                directory = self.directory(profile, seed)
                if (directory / 'input.json').exists():
                    inputs.append(json.loads((directory / 'input.json').read_text()))
                for path in directory.glob('*-*/O*/result.json'):
                    configurations.append(json.loads(path.read_text()))
                    history += len(list((path.parent / 'history').glob('*/result.json')))
        summary = dict(planned_programs=len(self.seeds) * len(self.profiles),
            planned_configurations=len(self.seeds) * len(self.profiles) * 12,
            prepared_programs=len(inputs), completed_configurations=len(configurations),
            actual_target_executions=sum('execution' in item for item in configurations),
            passing_comparisons=sum(item['status'] == 'passed' for item in configurations),
            unexecuted_configurations=sum('execution' not in item for item in configurations),
            input_status=dict(Counter(item['status'] for item in inputs)),
            host_status=dict(Counter(item['status'] for source in inputs for item in source.get('host', []))),
            configuration_status=dict(Counter(item['status'] for item in configurations)),
            configuration_models=dict(Counter(
                item.get('simulator', {}).get('sha256', 'not_executed') + ':'
                + item.get('machine', {}).get('source_build_id',
                    item.get('machine', {}).get('build_id', 'not_reported'))
                for item in configurations)),
            earlier_execution_receipts=history,
            failures=[dict(profile=item['profile'], seed=item['seed'], compiler=item['compiler'],
                optimization=item['optimization'], lto=item['lto'], status=item['status'])
                for item in configurations if item['status'] != 'passed'])
        write_json(self.output / (self.args.stage + '-summary.json'), summary)
        return summary

    def run(self):
        for profile in self.profiles:
            for seed in self.seeds:
                if self.args.pause_file and self.args.pause_file.exists():
                    self.summary()
                    with (self.output / 'runs.jsonl').open('a') as stream:
                        stream.write(json.dumps(dict(event='paused', time=time.time(),
                            next_profile=profile, next_seed=seed)) + '\n')
                    print('paused before seed', profile, seed, flush=True)
                    return 75
                if self.args.stage != 'target':
                    source = self.prepare(profile, seed)
                else:
                    path = self.directory(profile, seed) / 'input.json'
                    while self.args.wait_inputs and not path.exists():
                        time.sleep(1)
                    if not path.exists():
                        raise ValueError('input is not prepared: ' + str(path))
                    source = json.loads(path.read_text())
                    self.validate_source(self.directory(profile, seed), source)
                if self.args.stage != 'prepare':
                    configurations = self.target(profile, seed, source)
                    counts = dict(Counter(item['status'] for item in configurations))
                else:
                    counts = dict(Counter(item['status'] for item in source.get('host', [])))
                self.summary()
                print(profile, seed, source['status'], counts, flush=True)
        result = self.summary()
        print(json.dumps(result), flush=True)
        if any(status != 'passed' for status in result['configuration_status']):
            return 1
        if any(status != 'generated' for status in result['input_status']):
            return 1
        if self.args.stage != 'target' and any(status != 'passed' for status in result['host_status']):
            return 1
        return 0


def main():
    parser = argument_parser()
    args = parser.parse_args()
    if args.count <= 0 or args.seed_start < 0:
        parser.error('count must be positive and seed-start nonnegative')
    if min(args.max_steps, args.timeout, args.generation_timeout, args.host_timeout, args.reference_probe_steps) <= 0:
        parser.error('execution limits must be positive')
    try:
        campaign = Campaign(args)
        raise SystemExit(campaign.run())
    except (OSError, ValueError, KeyError) as error:
        raise SystemExit(str(error)) from error


if __name__ == '__main__':
    main()
