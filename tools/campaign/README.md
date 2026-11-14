# Shared campaign worker

`worker.py` leases one of two slots around an expensive leaf process. Nested
worker calls inherit the same open lock descriptor and execute under that
lease. Put the timeout command inside the worker invocation so queue time does
not count against the leaf's budget.

The controller forks a supervisor before starting a leaf. The supervisor owns
the leaf's new process group and watches the controller lifetime pipe. It
forwards SIGTERM, SIGINT and SIGHUP requests, kills the group if the controller
dies, and kills remaining group members when the immediate child exits. A
normal driver exit therefore cannot leave a same-group descendant holding its
inherited lease. Descendants that deliberately create a different process
group or session are outside this cleanup contract. Campaign compilers and
simulators must remain in the owned process group.

Only expensive leaves receive a lease. Do not wrap a whole coordinator. All
campaigns must use the same slot directory. Leaf processes run at nice 10 or
their inherited lower priority. The supervisor retains the lease through group
cleanup; nested workers do not add start/finish events.

The wrapper returns the immediate child's exit code, or 128 plus its terminating
signal. A controller SIGTERM reaches the leaf and normally returns 143 if the
leaf uses its default signal handler. Fork, launch or supervisor-result failures
return 125 and record an error. Controller SIGKILL has no observable wrapper
return code; its supervisor records cleanup and a finish with returncode -9.
Both start and finish records use the controller PID, including a finish written
by its surviving supervisor. Normal signal termination remains negative in the
JSON event and becomes 128 plus the signal at the wrapper's process boundary.

```sh
python3 tools/campaign/check-worker.py --worker tools/campaign/worker.py \
    --output "$LIFECYCLE_RECEIPT"
```

The regression uses temporary isolated slots and tiny leaves. It checks actual
two-slot concurrency, inheritance, timeout cleanup, signal forwarding, normal
descendant cleanup, controller death during launch, fork and launch failures,
and event pairing. Linux `/proc` supplies process-state observations. It
preserves no production PIDs and does not use the real campaign slot directory.
