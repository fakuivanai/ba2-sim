# Generated instruction tests

`generate.py` makes instruction test cases from the vendor's unchanged BA2
encoding table. Each case sets up a machine state, runs one instruction
sequence and states the expected result. Expected arithmetic comes from
Python's integers; branches, memory accesses, frame operations and runtime
calls follow the vendor GCC backend and ABI. Cases that only test a choice of
this simulator say so in their `basis` field. Passing them says nothing about
the chip itself.

For each ordinary instruction form, the generator first uses twelve fixed
boundary operand pairs, then alternates random 32 bit pairs from the seed with
combinations of boundary values. So the usual 12,000 cases do depend on the
seed. The special case generators, such as those for system calls, memory
faults and ELF headers, follow their own lists.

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

Every assembler, linker, runtime lookup and simulator run goes through the
shared [worker](../campaign/README.md), with the same slots as the other
campaigns; timeouts start once a step has a slot. Division cases call the
runtime library, so they run once per `--runtime`: twice in this example.

## Results

The output directory keeps the exact case list and runner sources, the hashes
of the tools and runtimes, copies of the simulator, a journal that each
finished result is appended to, progress, and the final summary. A failed
case keeps its assembly, commands and console output, and its ELF file and
expected and actual states when it got that far. Never reuse a result
directory with changed inputs.

After an interruption, run the same command again with `--resume`. The runner
checks the case list, its own Python sources, the tools, the runtime archives
and the linker script; keeps every finished result, failures included; and
runs only the missing ones. A result is identified by its case and its
`--runtime` label, so a division case has one result per runtime. The runner
refuses duplicate results or results that aren't in the plan. If the last
journal line was cut off, it saves those bytes to an
`interrupted-journal-tail-*.bin` file before dropping them; damage anywhere
else stops it. A changed limit needs a new result directory.

## Coverage

The results tell apart the instructions with a handler, the forms a case
targets, the cases that ran to completion, and what the decoder saw in cases
that faulted. An unsupported instruction rejected as expected passes as a
rejection check; it doesn't mean the instruction is implemented.

- The first, frozen population covers 250 decoded forms: 144 with handlers and
  106 rejected.
- The current generator targets 146 forms with handlers and 104 rejected.

`bn.aadd` cases check the wrapped sum in memory and in rD, on aligned writable
RAM, and that the comparison flag is unchanged. `bn.cmpxchg` cases check that
memory is replaced and the flag is cleared on success, with rD recorded as
`null`, because the vendor backend leaves its value after success
unconstrained; on a mismatch memory is unchanged, rD gets the old value and the
flag is set. Both follow the vendor backend for one thread only. These cases,
with their fixed registers, add to the separate vectors that check register
aliasing; neither says anything about concurrency or memory ordering. The
carry and overflow flags aren't modeled. The closed descriptor system call
cases first close the descriptor, then use a 32 bit load to put the next call's
number in r11, including the unsupported call 999.

Keep the frozen first population and its failures as they are. A corrected
case, a changed generator or a newer simulator gets its own result directory,
with its own input hashes.
