# Campaign worker

`worker.py` runs one costly step, such as a compile or a simulator run, while
holding one of two slots, so cooperating campaigns never run more than two
steps at once.

The campaign tools take it through `--worker-prefix`: a JSON file holding the
worker's command line, ending in `--` (the [main README](../../README.md#testing-a-compiler)
shows how to write it). Some rules:

- Wrap only the costly steps, never a whole campaign.
- All campaigns must use the same slot directory.
- Put a step's timeout inside the worker, so time spent waiting for a slot
  doesn't count against it.
- A worker started from inside a step that already holds a slot uses that slot
  instead of taking another, and records no extra start or finish.
- Steps run at nice 10, or at a lower priority they inherit.

## Cleaning up

Before starting a step, the worker forks a supervisor. The supervisor runs the
step in a new process group of its own and watches the worker:

- it passes SIGTERM, SIGINT and SIGHUP on to that process group;
- it kills the group if the worker dies;
- it waits for the step's own process, then kills whatever is left of the
  group.

The supervisor keeps the slot until the group is cleaned up, so a process left
behind in the group can't keep holding it. A process that moves itself to
another process group or session escapes this cleanup and can keep the slot it
inherited, so compilers and simulators must stay in the group they start in.

## Exit codes

The worker exits with the step's code, or 128 plus the signal that ended it:
143 for a SIGTERM the step doesn't handle. It exits with 125, and records an
error, when forking, launching or the supervisor fails. If the worker itself is
killed with SIGKILL it can't exit with anything, but the supervisor records the
cleanup and a finish with return code -9.

The start and finish records both carry the worker's PID, including a finish
the supervisor writes. In these JSON records a step ended by a signal has the
negative signal number as its return code; only the worker's own exit code
adds 128.

## Tests

```sh
python3 tools/campaign/check-worker.py --worker tools/campaign/worker.py \
    --output "$WORKER_TEST_RESULT"
```

`--output` names the JSON file for the result, in a directory that already
exists. The test uses temporary slots and tiny steps, never the real slot
directory. It checks that two steps really run at once, slot inheritance,
cleanup after a timeout, signal forwarding, cleanup of leftover processes, the
worker dying while launching a step, fork and launch failures, and that start
and finish records pair up. It reads process states from Linux `/proc`.
