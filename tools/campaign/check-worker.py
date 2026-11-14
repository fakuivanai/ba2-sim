#!/usr/bin/env python3
"""Check worker lifecycle with tiny isolated leaves, without real campaign slots."""
import argparse
import fcntl
import hashlib
import json
import os
from pathlib import Path
import signal
import shutil
import subprocess
import sys
import tempfile
import time


def wait_for(predicate, seconds=5):
    deadline = time.monotonic() + seconds
    while time.monotonic() < deadline:
        if predicate():
            return
        time.sleep(0.01)
    raise AssertionError('Lifecycle observation timed out')


def running(pid):
    try:
        stat = Path(f'/proc/{pid}/stat').read_text()
    except FileNotFoundError:
        return False
    return stat[stat.rindex(')') + 2] != 'Z'


def command(worker, slots, label, payload):
    return [sys.executable, str(worker), '--slots', str(slots), '--label', label,
            '--', *payload]


def locked_slots(slots):
    blocked = []
    for index in range(2):
        with (slots / f'slot-{index}.lock').open('a+') as stream:
            try:
                fcntl.flock(stream, fcntl.LOCK_EX | fcntl.LOCK_NB)
            except BlockingIOError:
                blocked.append(index)
    return blocked


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--worker', required=True, type=Path)
    parser.add_argument('--output', required=True, type=Path)
    args = parser.parse_args()
    worker = args.worker.resolve()
    checks = {}
    with tempfile.TemporaryDirectory(prefix='ba2-worker-review-') as temporary:
        root = Path(temporary)
        slots = root / 'slots'
        journal = root / 'payload.jsonl'
        payload = '''
import json, os, sys, time
def event(name):
    descriptor = os.open(sys.argv[1], os.O_WRONLY | os.O_CREAT | os.O_APPEND, 0o600)
    os.write(descriptor, (json.dumps(dict(event=name,pid=os.getpid(),time=time.monotonic()))+'\\n').encode())
    os.close(descriptor)
event('start')
time.sleep(.15)
event('finish')
'''
        processes = [subprocess.Popen(command(worker, slots, f'concurrency-{index}',
            [sys.executable, '-c', payload, str(journal)])) for index in range(6)]
        codes = [process.wait(timeout=5) for process in processes]
        assert codes == [0] * 6
        events = sorted((json.loads(line) for line in journal.read_text().splitlines()),
            key=lambda row: row['time'])
        active = 0
        maximum = 0
        for event in events:
            active += 1 if event['event'] == 'start' else -1
            maximum = max(maximum, active)
            assert 0 <= active <= 2
        assert active == 0 and maximum == 2 and len(events) == 12
        checks['two_slot_limit'] = dict(maximum_active=maximum, leaves=6, returncodes=codes)

        inherited_slots = root / 'inherited'
        nested = command(worker, inherited_slots, 'inner', [sys.executable, '-c', 'pass'])
        code = subprocess.run(command(worker, inherited_slots, 'outer', nested)).returncode
        events = [json.loads(line) for line in (inherited_slots / 'events.jsonl').read_text().splitlines()]
        assert code == 0
        assert [row['event'] for row in events] == ['start', 'finish']
        assert all(row['label'] == 'outer' for row in events)
        checks['nested_inheritance'] = dict(returncode=code, leased_labels=['outer'])

        killed_slots = root / 'killed'
        pids_path = root / 'pids.json'
        payload = '''
import json, os, subprocess, sys, time
from pathlib import Path
child=subprocess.Popen([sys.executable,'-c','import time; time.sleep(60)'],close_fds=False)
Path(sys.argv[1]).write_text(json.dumps([os.getpid(),child.pid]))
time.sleep(60)
'''
        process = subprocess.Popen(command(worker, killed_slots, 'killed-controller',
            [sys.executable, '-c', payload, str(pids_path)]))
        pids = []
        try:
            wait_for(pids_path.exists)
            pids = json.loads(pids_path.read_text())
            time.sleep(0.05)
            process.kill()
            assert process.wait(timeout=5) == -signal.SIGKILL
            wait_for(lambda: all(not running(pid) for pid in pids))
            probe = subprocess.run(command(worker, killed_slots, 'after-kill',
                [sys.executable, '-c', 'pass']), timeout=5)
            assert probe.returncode == 0
            events = [json.loads(line) for line in (killed_slots / 'events.jsonl').read_text().splitlines()]
            assert any(row['event'] == 'controller-killed' for row in events)
            assert locked_slots(killed_slots) == []
            checks['controller_sigkill_cleanup'] = dict(
                child_and_descendant_stopped=True, next_leaf_returncode=probe.returncode)
        finally:
            for pid in pids:
                if running(pid):
                    os.kill(pid, signal.SIGKILL)
            if process.poll() is None:
                process.kill()
                process.wait()

        timeout = shutil.which('timeout')
        assert timeout is not None
        timeout_slots = root / 'timeout'
        timeout_pids = root / 'timeout-pids.json'
        payload = '''
import json, os, signal, subprocess, sys, time
from pathlib import Path
signal.signal(signal.SIGTERM,signal.SIG_IGN)
child=subprocess.Popen([sys.executable,'-c','import signal,time; signal.signal(signal.SIGTERM,signal.SIG_IGN); time.sleep(60)'],close_fds=False)
Path(sys.argv[1]).write_text(json.dumps([os.getpid(),child.pid]))
time.sleep(60)
'''
        code = subprocess.run(command(worker, timeout_slots, 'timeout', [timeout,
            '--signal=TERM', '--kill-after=.15s', '.3s', sys.executable, '-c', payload,
            str(timeout_pids)]), capture_output=True, timeout=5).returncode
        pids = json.loads(timeout_pids.read_text())
        try:
            wait_for(lambda: all(not running(pid) for pid in pids))
            assert code == 137 and locked_slots(timeout_slots) == []
            checks['timeout_cleanup'] = dict(returncode=code, child_and_descendant_stopped=True,
                locked_slots=[])
        finally:
            for pid in pids:
                if running(pid):
                    os.kill(pid, signal.SIGKILL)

        surviving_slots = root / 'surviving-descendant'
        survivor_path = root / 'survivor.json'
        payload = '''
import json, subprocess, sys
from pathlib import Path
child=subprocess.Popen([sys.executable,'-c','import time; time.sleep(60)'],close_fds=False)
Path(sys.argv[1]).write_text(json.dumps(child.pid))
'''
        code = subprocess.run(command(worker, surviving_slots, 'normal-exit',
            [sys.executable, '-c', payload, str(survivor_path)]), timeout=5).returncode
        survivor = json.loads(survivor_path.read_text())
        try:
            wait_for(lambda: not running(survivor))
            wait_for(lambda: locked_slots(surviving_slots) == [])
            checks['normal_exit_descendant'] = dict(returncode=code, descendant_running=running(survivor),
                locked_slots=locked_slots(surviving_slots))
            assert code == 0 and not running(survivor)
        finally:
            if running(survivor):
                os.kill(survivor, signal.SIGKILL)
            wait_for(lambda: not running(survivor))

        race_slots = root / 'launch-race'
        race_marker = root / 'race-marker.json'
        bootstrap = '''
import json, runpy, subprocess, sys, time
from pathlib import Path
worker=sys.argv[1]
marker=Path(sys.argv[2])
original=subprocess.Popen
def delayed(*args,**kwargs):
    child=original(*args,**kwargs)
    marker.write_text(json.dumps(child.pid))
    time.sleep(2)
    return child
subprocess.Popen=delayed
sys.argv=[worker,*sys.argv[3:]]
runpy.run_path(worker,run_name='__main__')
'''
        process = subprocess.Popen([sys.executable, '-c', bootstrap, str(worker),
            str(race_marker), '--slots', str(race_slots), '--label', 'launch-race', '--',
            sys.executable, '-c', 'import time; time.sleep(60)'])
        child_pid = None
        try:
            wait_for(race_marker.exists)
            child_pid = json.loads(race_marker.read_text())
            process.kill()
            assert process.wait(timeout=5) == -signal.SIGKILL
            try:
                wait_for(lambda: not running(child_pid), seconds=3)
                stopped = True
            except AssertionError:
                stopped = False
            checks['launch_before_guardian_window'] = dict(
                child_running=not stopped, locked_slots=locked_slots(race_slots),
                method='Popen return delayed after child starts, before existing guardian setup')
            assert stopped and locked_slots(race_slots) == []
        finally:
            if child_pid is not None and running(child_pid):
                os.kill(child_pid, signal.SIGKILL)
                wait_for(lambda: not running(child_pid))
            if process.poll() is None:
                process.kill()
                process.wait()

        forwarded_slots = root / 'forwarded-signal'
        forwarded_path = root / 'forwarded-pids.json'
        process = subprocess.Popen(command(worker, forwarded_slots, 'forwarded-signal',
            [sys.executable, '-c', 'import os,sys,time; from pathlib import Path; '
             'Path(sys.argv[1]).write_text(str(os.getpid())); time.sleep(60)', str(forwarded_path)]))
        wait_for(forwarded_path.exists)
        leaf_pid = int(forwarded_path.read_text())
        process.send_signal(signal.SIGTERM)
        code = process.wait(timeout=5)
        wait_for(lambda: not running(leaf_pid))
        assert code == 143 and locked_slots(forwarded_slots) == []
        checks['signal_forwarding'] = dict(returncode=code, leaf_stopped=True, locked_slots=[])

        failed_slots = root / 'fork-failure'
        bootstrap = '''
import os, runpy, sys
worker=sys.argv[1]
def failed_fork():
    raise OSError('injected fork failure')
os.fork=failed_fork
sys.argv=[worker,*sys.argv[2:]]
runpy.run_path(worker,run_name='__main__')
'''
        code = subprocess.run([sys.executable, '-c', bootstrap, str(worker), '--slots',
            str(failed_slots), '--label', 'fork-failure', '--', sys.executable, '-c', 'pass'],
            capture_output=True, timeout=5).returncode
        events = [json.loads(line) for line in (failed_slots / 'events.jsonl').read_text().splitlines()]
        checks['fork_failure'] = dict(returncode=code, events=[row['event'] for row in events],
            locked_slots=locked_slots(failed_slots))
        assert code == 125 and [row['event'] for row in events] == ['start', 'finish']
        assert events[0]['pid'] == events[1]['pid']
        assert locked_slots(failed_slots) == []

        missing_slots = root / 'missing-command'
        code = subprocess.run(command(worker, missing_slots, 'missing-command',
            [str(root / 'command-does-not-exist')]), capture_output=True, timeout=5).returncode
        events = [json.loads(line) for line in (missing_slots / 'events.jsonl').read_text().splitlines()]
        assert code == 125 and events[-1]['returncode'] == 125
        assert 'FileNotFoundError' in events[-1]['error']
        assert locked_slots(missing_slots) == []
        checks['launch_failure'] = dict(returncode=code, locked_slots=[], error='FileNotFoundError')

        paired = 0
        for events_path in root.glob('*/events.jsonl'):
            identities = {}
            for line in events_path.read_text().splitlines():
                row = json.loads(line)
                identity = (row['pid'], row['slot'], row['label'])
                identities.setdefault(identity, []).append(row['event'])
            for identity, events in identities.items():
                assert events.count('start') == 1, (identity, events)
                assert events.count('finish') == 1, (identity, events)
                paired += 1
        checks['event_pairing'] = dict(paired_controller_identities=paired)
    result = dict(worker_sha256=hashlib.sha256(worker.read_bytes()).hexdigest(), checks=checks)
    args.output.write_text(json.dumps(result, indent=2) + '\n')
    print(json.dumps(result, indent=2))


if __name__ == '__main__':
    main()
