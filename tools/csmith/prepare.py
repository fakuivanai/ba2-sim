#!/usr/bin/env python3
"""Build pinned Csmith and its runtime headers outside the simulator repository.

Csmith source and build instructions:
https://github.com/csmith-project/csmith/tree/0cdc710315cfee9035e22ef4363ca479270d1934
No system installation is performed.
"""
from pathlib import Path
import argparse
import shutil

from common import GENERATOR_COMMIT, GENERATOR_URL, LeafCommands, digest, write_json


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--source', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    parser.add_argument('--worker-prefix', type=Path, required=True)
    parser.add_argument('--cmake', default='cmake')
    args = parser.parse_args()
    source = args.source.resolve()
    output = args.output.resolve()
    if output == source or source in output.parents:
        parser.error('output must be outside the source tree')
    commands = LeafCommands(args.worker_prefix, output, 'csmith-build')
    revision = output / 'revision.log'
    result = commands.run(['git', '-C', source, 'rev-parse', 'HEAD'], revision)
    if result['exit_code'] or revision.read_text().strip() != GENERATOR_COMMIT:
        parser.error('Csmith source must be at pinned commit ' + GENERATOR_COMMIT)
    status = output / 'source-status.log'
    result = commands.run(['git', '-C', source, 'status', '--porcelain'], status)
    if result['exit_code'] or status.read_text():
        parser.error('Csmith source must be clean before building')
    build = output / 'build'
    for stage, command in [
        ('configure', [args.cmake, '-S', source, '-B', build,
            '-DCMAKE_BUILD_TYPE=Release']),
        ('build', [args.cmake, '--build', build, '--parallel', '1',
            '--target', 'csmith', 'headers']),
    ]:
        result = commands.run(command, output / (stage + '.log'), timeout=1800)
        if result['exit_code']:
            raise SystemExit(stage + ' failed; see ' + str(output / (stage + '.log')))
    include = output / 'include'
    include.mkdir(exist_ok=True)
    for origin in [source / 'runtime', build / 'runtime']:
        for header in origin.glob('*.h'):
            shutil.copy2(header, include / header.name)
    shutil.copy2(source / 'COPYING', output / 'COPYING.csmith')
    binary = build / 'src/csmith'
    version = output / 'version.log'
    result = commands.run([binary, '--version'], version)
    if result['exit_code']:
        raise SystemExit('Csmith version query failed')
    manifest = dict(repository=GENERATOR_URL, commit=GENERATOR_COMMIT,
        source=str(source), binary=str(binary), binary_sha256=digest(binary),
        version=version.read_text().strip(), runtime=str(include),
        runtime_headers={header.name: digest(header) for header in sorted(include.glob('*.h'))},
        build_parallelism=1)
    write_json(output / 'generator.json', manifest)
    print(str(output / 'generator.json'), flush=True)


if __name__ == '__main__':
    main()
