# Generated instruction campaign

The generator creates deterministic specified-state cases from the unchanged
vendor BA2 encoding table. Expected arithmetic uses Python integers. Branches,
memory accesses, frame operations and runtime calls use the pinned vendor
RTL/ABI evidence. Cases that exercise only the simulator's policy say so in
their `basis` field. Passing these cases does not qualify silicon behavior.
Each instruction family keeps the first twelve fixed boundary operand pairs,
then alternates seeded 32-bit random pairs with Cartesian boundary pairs.
The ordinary 12,000-case budget therefore exercises seed-dependent operands.

```sh
python3 -m unittest discover -s tools/vector-stress -p 'test_*.py'
python3 tools/vector-stress/generate.py --output "$CASES/cases.jsonl" \
    --seed 0xba220001 --count 12000
python3 tools/vector-stress/run.py --manifest "$CASES/cases.jsonl" \
    --vendor "$VENDOR_TOOLCHAIN" --simulator "$SIMULATOR" \
    --worker-prefix "$WORKER_PREFIX_JSON" --cache "$ENCODING_CACHE" \
    --runtime "old=$VENDOR_TOOLCHAIN" --runtime "new=$MODERN_TOOLCHAIN" \
    --output "$RESULTS"
```

Every assembler, linker, runtime lookup and simulator invocation acquires a
shared worker lease. Use the same two-slot prefix as other campaigns. Leaf
timeouts begin after the lease is acquired. Runtime division cases execute
once for each supplied library, adding one execution for each division case
when the two libraries in this example are supplied.

The result directory contains the exact manifest and runner sources, tool and
runtime hashes, simulator snapshots, an append-only execution journal, progress
and the final receipt. Every failed case preserves its assembly, ELF, expected
state, actual state, commands and console output. Do not overwrite an existing
population with changed inputs.

Repeat the identical command with `--resume` after an interruption. The runner
verifies the manifest, Python sources, tools, runtime archives and linker script.
It retains completed records, including failures, and executes only missing
case/runtime pairs. It rejects duplicate records or records outside the pinned
population. If the last JSON record was interrupted, it saves those exact bytes
to an `interrupted-journal-tail-*.bin` file before removing that incomplete tail.
Corruption in a completed line stops recovery. A changed test budget or limit
requires a new result directory.

Coverage fields distinguish declared handlers, targeted forms, completed
execution and decoder attempts in faulting cases. An unsupported instruction
rejected as expected is a passing rejection check, not an implemented
instruction. The frozen initial-model campaign has 250 decoded raw forms,
144 ordinary forms with execution handlers and 106 explicit rejection forms.
The current generator separately targets 146 ordinary forms with execution
handlers and 104 explicit rejection forms. Positive `bn.aadd` cases check the
wrapped sum in aligned writable RAM and rD while preserving comparison F.
`bn.cmpxchg` cases check memory replacement and F=false on success, with rD
explicitly `null` because its success value is unconstrained by the evidenced
vendor emitter. A mismatch preserves memory, returns its old value in rD and
sets F=true. These are partial single-thread compiler contracts. Fixed-register
generated cases complement the separate static alias vectors; neither implies
concurrency or memory ordering. Arithmetic carry and overflow flags remain
outside the model. Closed-descriptor syscall setup uses a width-safe 32-bit
load, including unsupported syscall 999.

Keep the frozen initial-model population and its failures unchanged. Testing a
corrected fixture, changed generator or later model requires a separate result
directory with its own input hashes.
