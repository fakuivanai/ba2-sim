"""Shared command receipts for the pinned Csmith campaign."""
from pathlib import Path
import hashlib
import json
import subprocess
import time


GENERATOR_URL = 'https://github.com/csmith-project/csmith'
GENERATOR_COMMIT = '0cdc710315cfee9035e22ef4363ca479270d1934'


def digest(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def write_json(path, value):
    path = Path(path)
    temporary = path.with_suffix(path.suffix + '.tmp')
    temporary.write_text(json.dumps(value, indent=2) + '\n')
    temporary.replace(path)


class LeafCommands:
    """Acquire the shared worker lease for each child, then apply its timeout."""
    def __init__(self, prefix_file, output, label='csmith'):
        self.prefix = json.loads(Path(prefix_file).read_text())
        if not isinstance(self.prefix, list) or not self.prefix:
            raise ValueError('worker prefix must be a nonempty JSON argv array')
        if self.prefix[-1] == '--':
            self.prefix[-1:] = ['--label', label, '--']
        self.output = Path(output)
        self.output.mkdir(parents=True, exist_ok=True)

    def run(self, command, stdout, *, stderr=None, cwd=None, timeout=120):
        command = [str(item) for item in command]
        wrapped = [*self.prefix, 'timeout', '--signal=TERM', '--kill-after=5',
            str(timeout), *command]
        stdout = Path(stdout)
        stdout.parent.mkdir(parents=True, exist_ok=True)
        started = time.time()
        with stdout.open('w') as output:
            if stderr is None:
                result = subprocess.run(wrapped, cwd=cwd, stdout=output,
                    stderr=subprocess.STDOUT)
            else:
                with Path(stderr).open('w') as error:
                    result = subprocess.run(wrapped, cwd=cwd, stdout=output,
                        stderr=error)
        receipt = dict(command=command, worker_command=wrapped,
            cwd=str(cwd) if cwd else None, timeout_seconds=timeout,
            exit_code=result.returncode, elapsed_including_queue_seconds=time.time() - started,
            stdout=str(stdout), stderr=str(stderr) if stderr else None)
        with (self.output / 'commands.jsonl').open('a') as journal:
            journal.write(json.dumps(receipt) + '\n')
        return receipt
