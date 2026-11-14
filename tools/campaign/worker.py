#!/usr/bin/env python3
"""Run one campaign leaf process under the shared two-worker limit."""
import argparse
import fcntl
import json
import os
from pathlib import Path
import select
import signal
import subprocess
import sys
import time


def event(slots, controller_pid, slot, label, command, kind, **fields):
    record = dict(event=kind, time=time.time(), pid=controller_pid, slot=slot,
        label=label, command=command, **fields)
    descriptor = os.open(slots / 'events.jsonl', os.O_WRONLY | os.O_CREAT | os.O_APPEND, 0o600)
    try:
        os.write(descriptor, (json.dumps(record) + '\n').encode())
    finally:
        os.close(descriptor)


def kill_group(child, signum):
    if child is None:
        return
    try:
        os.killpg(child.pid, signum)
    except ProcessLookupError:
        pass


def supervise(command, environment, handle, control, status, log_event):
    """Own the leaf from launch through cleanup, even after controller death."""
    child = None
    controller_dead = False
    code = 125
    error = None
    wake_read, wake_write = os.pipe2(os.O_NONBLOCK | os.O_CLOEXEC)
    requested_signals = []

    def received(signum, frame):
        if signum != signal.SIGCHLD:
            requested_signals.append(signum)

    signal.set_wakeup_fd(wake_write)
    for signum in (signal.SIGCHLD, signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        signal.signal(signum, received)
    try:
        priority = os.getpriority(os.PRIO_PROCESS, 0)
        if priority < 10:
            os.nice(10 - priority)
        # The supervisor exists before Popen starts the leaf. EOF on control
        # therefore remains observable throughout the complete launch window.
        child = subprocess.Popen(command, env=environment, start_new_session=True,
            pass_fds=(handle.fileno(),))
        while True:
            readable, _, _ = select.select([control, wake_read], [], [])
            if control in readable:
                messages = os.read(control, 4096)
                if not messages:
                    controller_dead = True
                    log_event('controller-killed', child_pid=child.pid)
                    code = -signal.SIGKILL
                    break
                requested_signals.extend(messages)
            if wake_read in readable:
                try:
                    while os.read(wake_read, 4096):
                        pass
                except BlockingIOError:
                    pass
            for signum in requested_signals:
                kill_group(child, signum)
            requested_signals.clear()
            returned = child.poll()
            if returned is not None:
                code = returned
                break
    except BaseException as exception:
        error = f'{type(exception).__name__}: {exception}'
    finally:
        # A successful driver can leave a descendant holding its inherited
        # lease. End the whole owned process group before releasing the slot.
        kill_group(child, signal.SIGKILL)
        if child is not None:
            child.wait()
        signal.set_wakeup_fd(-1)
        os.close(wake_read)
        os.close(wake_write)
        if controller_dead:
            log_event('finish', returncode=code, supervisor_pid=os.getpid())
        result = dict(returncode=code)
        if error is not None:
            result['error'] = error
        try:
            os.write(status, (json.dumps(result) + '\n').encode())
        except BrokenPipeError:
            pass
        os.close(control)
        os.close(status)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--slots', type=Path, default=os.environ.get('BA2_WORKER_SLOTS'))
    parser.add_argument('--label', default='leaf')
    parser.add_argument('command', nargs=argparse.REMAINDER)
    args = parser.parse_args()
    command = args.command
    if command and command[0] == '--':
        command = command[1:]
    if not command:
        parser.error('a leaf command is required')
    if args.slots is None:
        parser.error('--slots or BA2_WORKER_SLOTS is required')

    inherited = os.environ.get('BA2_WORKER_LOCK_FD')
    if inherited is not None:
        os.fstat(int(inherited))
        os.execvp(command[0], command)

    slots = Path(args.slots).resolve()
    slots.mkdir(parents=True, exist_ok=True)
    handles = [(slots / f'slot-{index}.lock').open('a+') for index in range(2)]
    chosen = None
    while chosen is None:
        for index, handle in enumerate(handles):
            try:
                fcntl.flock(handle, fcntl.LOCK_EX | fcntl.LOCK_NB)
                chosen = (index, handle)
                break
            except BlockingIOError:
                continue
        if chosen is None:
            time.sleep(0.05)

    index, handle = chosen
    environment = os.environ.copy()
    environment['BA2_WORKER_LOCK_FD'] = str(handle.fileno())
    environment['BA2_WORKER_SLOT'] = str(index)
    os.set_inheritable(handle.fileno(), True)
    controller_pid = os.getpid()

    def log_event(kind, **fields):
        event(slots, controller_pid, index, args.label, command, kind, **fields)

    control_read, control_write = os.pipe()
    status_read, status_write = os.pipe()

    def forward(signum, frame):
        try:
            os.write(control_write, bytes([signum]))
        except (BrokenPipeError, OSError):
            pass

    for signum in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP):
        signal.signal(signum, forward)
    supervisor = None
    code = 125
    log_event('start')
    try:
        supervisor = os.fork()
        if supervisor == 0:
            os.close(control_write)
            os.close(status_read)
            for item in handles:
                if item is not handle:
                    item.close()
            try:
                supervise(command, environment, handle, control_read, status_write, log_event)
            except BaseException as exception:
                result = dict(returncode=125, error=f'{type(exception).__name__}: {exception}')
                try:
                    os.write(status_write, (json.dumps(result) + '\n').encode())
                except (BrokenPipeError, OSError):
                    pass
            finally:
                handle.close()
                os._exit(0)
        os.close(control_read)
        os.close(status_write)
        data = bytearray()
        while True:
            part = os.read(status_read, 4096)
            if not part:
                break
            data.extend(part)
        _, supervisor_status = os.waitpid(supervisor, 0)
        supervisor = None
        if data:
            result = json.loads(data)
            code = result['returncode']
        else:
            result = dict(returncode=125, error='supervisor exited without a result',
                supervisor_status=supervisor_status)
        log_event('finish', **result)
    except BaseException as exception:
        log_event('finish', returncode=125, error=f'{type(exception).__name__}: {exception}')
    finally:
        # Closing the lifetime writer asks an existing supervisor to clean up
        # if setup or result handling failed. It is never inherited by a leaf.
        for descriptor in (control_read, control_write, status_read, status_write):
            try:
                os.close(descriptor)
            except OSError:
                pass
        if supervisor is not None:
            os.waitpid(supervisor, 0)
        for item in handles:
            item.close()
    return code if code >= 0 else 128 - code


if __name__ == '__main__':
    raise SystemExit(main())
