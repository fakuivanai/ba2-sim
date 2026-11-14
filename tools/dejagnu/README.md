# GCC execute campaigns

This board runs installed BA2 compilers with the GCC source version that matches
each compiler. Source archives are pinned in sources.json. The external GCC tree
stays unchanged. Each campaign records hashes of its test sources and harness
libraries in source-inputs.json. The selected installed toolchain bin directory
is first in PATH so the original effective-target probes can find its binutils.

The C campaign runs the complete main, builtins and IEEE execute drivers. The
matching GCC harness selects its standard torture optimizations, applicable LTO
variants, alternate .x drivers, effective-target checks, language options and
expected failures. GCC 4.7 reads its configured ENABLE_LTO site variable; the
pinned compiler supports LTO. Newer GCC probes support itself. LTO compiler leaves
use one worker thread.

The C++ torture campaign runs the complete g++.dg/torture driver, including its
C/C++ common inputs. cxx-stackalign runs the separate complete stack-alignment
driver. The C++ execute campaign runs the unchanged g++.dg driver
with its complete candidate list filtered to sources explicitly marked dg-do run.
The original driver still determines language variants, selectors and outcomes.
Tests in directories with separate drivers stay with those drivers. The optional
cxx-old-deja campaign runs its complete original driver.

```sh
python3 tools/dejagnu/run.py \
    --source "$GCC_SOURCE" --prefix "$TOOLCHAIN" \
    --simulator "$SIMULATOR" --worker-prefix "$WORKER_PREFIX_JSON" \
    --runtest "$DEJAGNU/bin/runtest" --expect "$EXPECT/bin/expect" \
    --suite c-execute --max-steps 750000000 --output "$OUTPUT"
```

Run each source/compiler pair separately in a fresh output directory. Existing
results are rejected so a retry cannot mix command logs with overwritten summaries. Use cxx-torture or cxx-execute for
C++ groups. --driver selects one of a suite's original driver paths for focused
campaigns. --lto-only retains only the torture harness's LTO options. The default
run keeps its entire optimization matrix. --test-pattern is a DejaGnu per-file
selector for harness smoke tests. --prepare-only writes configuration without
running tests.

The default instruction budget is 250 million steps. The million-iteration VLA
lifetime controls can require about 600 million instructions with this backend,
so the full-campaign example grants 750 million. Each retained execution command
records its actual budget. Wall-clock timeouts remain separate and begin after
the shared worker grants a slot.

The worker-prefix JSON contains an argv array ending in --. Every compiler and
simulator invocation goes through that prefix. The shared campaign worker limits
all cooperating campaigns to two active leaves. The runtest controllers are
sequential and do not hold a slot while waiting for another leaf.
Compiler and execution timeouts start after acquiring a slot. Receipts record
the timeout scope and include queue time in elapsed_seconds. A busy campaign
therefore cannot exhaust another test's execution budget before it starts.
Timeout expiration requires GNU timeout's signal diagnostic, recorded as
timeout_expired. A child exit code of 124 alone remains an ordinary child
status, including the simulator's explicit instruction-limit stop.

link.ld uses the simulator's explicit compiler profile: 8 MiB of flash starting
at 0x00080000 and 1 GiB of RAM starting at 0x04000000. The stack starts at
0x44000000, and vendor newlib's heap limit is 0x24000000. This is a software test
profile, separate from the physical chip memory map. The board declares that
OS signal delivery is unavailable, so the original GCC signal directives select
their suppression paths. Normal installed CRT objects
handle initialization, constructors and finalization.

The board enables the standard DejaGnu status wrapper. Vendor crt0 calls main,
then _fini, then its exit instruction without saving main's result register.
Finalization can change that register. DejaGnu's unchanged wrapper calls
exit(main(...)), preserving the program's result and normal libc cleanup.
No vendor startup or library file is changed.

The linker includes BA small-common globals in BSS before end/_end. Every linked
ELF is checked against both allocated RAM sections and PT_LOAD memory extents.
If a heap symbol precedes static RAM, the adapter records harness-layout-error
and prevents execution. Compiler exit status and harness status remain separate.
Each compiler record includes the linker hash for revision-based qualification.

Each campaign keeps the exact invocation, configuration, compiler commands and
diagnostics, DejaGnu .sum/.log files and every executed ELF with its simulator
JSON. The full simulator JSON retains each result's source build identifier when
available, including campaigns that span an atomic simulator update. Unsupported operations, loader failures, step bounds and adapter timeouts
return UNRESOLVED so an expected nonzero exit cannot turn an incomplete simulation
into a pass. Executed guest traps and clear unmapped, unaligned or read-only
memory violations return FAIL, as do actual nonzero exits. The original harness
then applies its expected-failure directives. Raw model stop reasons stay in
the execution ledger. Host file access and guest argument/input-file
redirection are unavailable and remain explicit limitations.

```sh
python3 tools/dejagnu/summarize.py "$OUTPUT"
```

The ledger distinguishes test outcome rows from actual simulator invocations
and counts the instruction budgets used by those invocations.
The torture harness can reuse results for byte-identical executable variants.
It also distinguishes observed primary sources from input helpers. Recursive C
file counts include support files and must not be described as direct tests.
The ledger includes its exact drivers and per-file selector. Complete means that
this selected driver run finished. Some legacy .x scripts exclude inputs without
writing an outcome row, so candidate counts and observed sources can differ.
Record those original exclusions when reporting population coverage.
A campaign interrupted for a harness correction retains its original receipts
and is separate from the corrected complete campaign.

These are compiler and software-model tests. They do not qualify physical BA2
instruction behavior, peripherals, interrupts, timing or firmware boot. A full
execute-group campaign is not a full GCC testsuite run.
