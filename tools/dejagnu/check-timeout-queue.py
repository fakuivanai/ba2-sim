#!/usr/bin/env python3
"""Check that a queued DejaGnu leaf keeps its full execution budget."""
import argparse
import fcntl
import hashlib
import importlib.util
import json
from pathlib import Path
import sys
import tempfile
import threading
import time

sys.dont_write_bytecode = True


def load_adapter(path, name):
    sys.path.insert(0, str(path.parent))
    spec = importlib.util.spec_from_file_location(name, path)
    module = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(module)
    return module


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--before', type=Path, required=True)
    parser.add_argument('--after', type=Path, required=True)
    parser.add_argument('--worker', type=Path, required=True)
    parser.add_argument('--output', type=Path, required=True)
    args = parser.parse_args()
    rows = []
    with tempfile.TemporaryDirectory(prefix='ba2-timeout-queue-') as temporary:
        root = Path(temporary)
        slots = root / 'slots'
        slots.mkdir()
        prefix = [sys.executable, str(args.worker.resolve()), '--slots', str(slots), '--']
        for label, path in [('before', args.before), ('after', args.after)]:
            adapter = load_adapter(path.resolve(), 'adapter_' + label)
            locks = [(slots / f'slot-{index}.lock').open('a+') for index in range(2)]
            for handle in locks:
                fcntl.flock(handle, fcntl.LOCK_EX)

            def release_slots():
                time.sleep(0.5)
                for handle in locks:
                    fcntl.flock(handle, fcntl.LOCK_UN)
                    handle.close()

            releaser = threading.Thread(target=release_slots)
            releaser.start()
            record = adapter.run_leaf(
                {'worker_prefix': prefix}, 'queue-regression',
                [sys.executable, '-c', 'print("executed")'], 0.2, root / (label + '.log'),
            )
            releaser.join()
            record['case'] = label + '-queued'
            record['stdout'] = (root / (label + '.log')).read_text()
            rows.append(record)
        adapter = load_adapter(args.after.resolve(), 'adapter_timeout')
        limited = adapter.run_leaf(
            {'worker_prefix': prefix}, 'timeout-regression',
            [sys.executable, '-c', 'import time; time.sleep(2)'], 0.2, root / 'limited.log',
        )
        limited['case'] = 'after-running-limit'
        rows.append(limited)
        ordinary = adapter.run_leaf(
            {'worker_prefix': prefix}, 'ordinary-status-regression',
            [sys.executable, '-c', 'raise SystemExit(124)'], 1, root / 'status.log',
        )
        ordinary['case'] = 'after-child-exit-124'
        rows.append(ordinary)
    assert rows[0]['returncode'] == 'timeout'
    assert rows[0]['stdout'] == ''
    assert rows[1]['returncode'] == 0
    assert rows[1]['stdout'] == 'executed\n'
    assert rows[1]['elapsed_seconds'] >= 0.5
    assert rows[2]['returncode'] == 'timeout'
    assert rows[2]['timeout_expired'] is True
    assert rows[3]['returncode'] == 124
    assert rows[3]['timeout_expired'] is False
    receipt = {
        'before_sha256': hashlib.sha256(args.before.read_bytes()).hexdigest(),
        'after_sha256': hashlib.sha256(args.after.read_bytes()).hexdigest(),
        'checks': rows,
        'passed': True,
    }
    args.output.write_text(json.dumps(receipt, indent=2) + '\n')
    print('Queued command retains its budget; running command still times out.')


if __name__ == '__main__':
    main()
