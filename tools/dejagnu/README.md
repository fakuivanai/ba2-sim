# GCC test suite runs

`run.py` runs groups of the GCC test suite against an installed BA2 toolchain,
through DejaGnu, with this simulator as the target board. Use the GCC source
that matches the compiler. [`sources.json`](sources.json) pins the GCC 4.7.4,
15.3 and 16.2 archives and DejaGnu's. The GCC source tree isn't modified. Each
run records the hashes of the test sources and harness files it used in
`source-inputs.json`, and puts the toolchain's `bin` first in `PATH` so GCC's
own target checks find its tools.

## Groups

- **`c-execute`**: all of the C execute tests' main, builtins and IEEE drivers.
  GCC's own harness picks the optimization levels, LTO variants, `.x` scripts,
  target checks, language options and expected failures. GCC 4.7's harness
  doesn't check for LTO itself, so the runner sets its `ENABLE_LTO` to 1; newer
  GCC checks on its own. LTO compiles use one job.
- **`cxx-torture`**: the whole `g++.dg/torture` driver, including the inputs it
  shares with C.
- **`cxx-stackalign`**: the stack alignment driver.
- **`cxx-execute`**: the `g++.dg` driver, limited to the tests marked
  `dg-do run`. Tests in directories with their own driver stay with it.
- **`cxx-old-deja`**, optionally: the whole old deja driver.

The main README shows a full command, including how to write the worker file.
Run each source and compiler pair in its own new output directory; the runner
refuses a directory that already holds `commands.jsonl` or a `.sum` file, so a
retry can't mix its logs with an earlier run's. Other options:

- `--driver` runs one of a group's drivers; repeat it for more.
- `--lto-only` keeps only the torture harness's LTO options. It works only with
  `c-execute`, `cxx-torture` and `cxx-stackalign`.
- `--test-pattern` selects files for a quick check, in the first selected
  driver only.
- `--prepare-only` writes the configuration without running anything.

## Limits

Each program may run 250 million instructions by default. GCC's VLA lifetime
tests, which loop a million times, need about 600 million with this backend,
so a full run should pass `--max-steps 750000000`. Each command records the
limit it ran with.

Every compile and simulator run goes through the worker. DejaGnu itself runs
one test at a time and holds no slot while it waits. Compile and run timeouts
start once a step has a slot; the records give the time spent waiting as part
of `elapsed_seconds`. A step counts as timed out only when GNU `timeout`
reports it (`timeout_expired`). An exit code of 124 alone is an ordinary exit
code, and the simulator uses it when a program reaches its instruction limit.

## The target

- `link.ld` uses the simulator's `compiler` profile: 8 MiB of flash at
  `0x00080000` and 1 GiB of RAM at `0x04000000`, with the stack at
  `0x44000000` and the C library's heap limit at `0x24000000`. This is a test
  machine, not the chip's memory.
- The board says signals aren't available, so GCC's signal tests take their
  paths for that case.
- The installed startup files run initialization, constructors and
  finalization as usual.
- The board turns on DejaGnu's status wrapper. The vendor `crt0` calls `main`,
  then `_fini`, then exits without saving `main`'s return value, which `_fini`
  can overwrite. DejaGnu's wrapper calls `exit(main(...))` instead. No vendor
  file is changed.
- The linker places small common variables in BSS, before `end` and `_end`.
  Every linked program is checked against its RAM sections and load segments;
  if a heap symbol comes before static RAM, the run records
  `harness-layout-error` and doesn't execute it. Each link record includes the
  linker script's hash.

## Results

Each run keeps the exact command, the configuration, every compiler command
and its messages, DejaGnu's `.sum` and `.log` files, and every program it ran
with its simulator result. The simulator's fingerprint is recorded whenever
the simulator wrote a result.

- Unsupported instructions, loader failures, instruction limits and timeouts
  are UNRESOLVED, so a test that expects a nonzero exit can't pass on an
  unfinished run.
- Once the program is running, traps, accesses outside memory, unaligned
  accesses, writes to read only memory, and nonzero exits are FAIL. Reading
  read only memory is allowed. GCC's expected failure rules then apply as
  usual. A fault before the program starts, while loading it, stays
  UNRESOLVED.
- The simulator's own reason for stopping stays in the run's ledger.
- Programs can't use host files, arguments or redirected input.

```sh
python3 tools/dejagnu/summarize.py "$OUTPUT"
```

The summary counts result lines and simulator runs separately, and the
instruction limits those runs used. Some things to keep in mind when reading
it:

- The torture harness reuses a result when two builds give the same program.
- It tells the tests apart from the helper files they include, so a count of C
  files isn't a count of tests.
- "Complete" means the selected driver run finished. Some old `.x` scripts skip
  a test without writing a result line, so the number of candidate files and
  of tests seen can differ; note those skips when reporting coverage.
- A run interrupted to fix the harness keeps its records, apart from the
  corrected run.

These are tests of the compilers on the simulator, not of BA2 hardware,
peripherals, interrupts, timing or firmware boot. And a few groups of the GCC
test suite are not the whole suite.
