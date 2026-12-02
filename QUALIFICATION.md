# Qualification

What has been checked with this simulator, and its limits. The test programs
below ran on the simulator, except the tests on a JN5169 near the end; the
checks of their results ran on the host.

There is no other BA2 simulator to compare against: the NXP SDK and the vendor
debugger bundle that were checked include no BA2 simulator that runs programs.
So the simulator and a compiler could share a mistake that no test here would
catch. The tests on hardware cover only the few programs they name.

## The simulator's own tests

| Check | Result |
| --- | --- |
| Decoder against vendor assembled instructions, all four instruction lengths | Pass |
| Instruction vectors, `chip` profile | 116 of 116 |
| Atomic instruction vectors, `compiler` profile | 27 of 27 |
| ELF loader and system calls | 9 of 9 |
| Memory profiles, including keeping atomics out of `chip` | 17 of 17 |
| All of the above with AddressSanitizer and UndefinedBehaviorSanitizer | Pass |
| The build fingerprint changes with the build flags and not on a rebuild | Pass |
| Instruction oracle, result format and recovery unit tests | 20 of 20 |
| Worker command lifecycle and interruption | 10 of 10 |

These ran on the build with source and build fingerprint `ac500abd…`, which
also ran all 18,218 GCC 16.2 tests below. The second generated instruction
population and 43 saved atomic programs ran on an earlier build, `32721dd9…`,
that differs only in one code comment, the documentation and the fingerprint
itself; every executable section is the same. The GCC 4.7.4 and 15.3 and
Csmith runs used earlier builds. The published source changes only comments in
`cpu/ba2/machine.cpp`, so it has another fingerprint, but its executable
sections are byte for byte those of the `ac500abd…` build.

The instruction vectors hold bytes assembled by the vendor assembler and
expected machine states written independently of the simulator. Each one says
where its expectation comes from: arithmetic, the vendor GCC backend, inferred
frame behavior, or a choice of this test machine.

## Generated instruction tests

- **The first population**, 12,000 cases, made 12,607 simulator runs: 12,605
  passed. Two failures found missing checks in the ELF loader; after the fix,
  the same malformed files fault as they should. The third case used an
  immediate the instruction can't encode, and passes once corrected.
- **The second population**, 3,144 runs, passes completely: 3,102 in the
  `chip` profile and 42 in `compiler`. When atomics moved to the `compiler`
  profile, 38 expectations about the chip stack pointer changed; nothing else
  did.

Across both, 146 instruction forms run and 104 unsupported forms are rejected
as they should be. All 19 `bn.aadd` and 19 `bn.cmpxchg` cases pass, and 43
saved programs that use atomics (41 distinct) still exit normally.

## Compiler tests

### GCC 4.7.4 and 15.3, November 2026

Four groups of the GCC test suite (C execute, C++ execute, C++ torture and C++
stack alignment) ran with both the vendor GCC 4.7.4 and BA2 GCC 15.3, in
29,492 simulator runs: 11,501 for 4.7.4 and 17,991 for 15.3. Together they
gave:

| PASS | FAIL | UNRESOLVED | UNSUPPORTED | XFAIL |
| ---: | ---: | ---: | ---: | ---: |
| 71,508 | 68 | 125 | 1,890 | 131 |

These count result lines, not programs. One 4.7.4 C run was interrupted and
its last 31 tests were run separately; the interrupted run stays recorded as
interrupted. The failures fall into a few kinds: limits of the target C
library, variadic adjustment thunks, expected text in optimization dumps,
missing operating system signals and files, tests that assume a size for empty
objects or placement buffers, and resource limits. Some VLA tests need more
than the default 250 million instructions. BA2 GCC's
[`QUALIFICATION.md`](https://github.com/fakuivanai/ba2-gcc/blob/main/QUALIFICATION.md)
gives the GCC 15.3 results by group.

Random programs from Csmith, seeds 1 to 1,000, made 12,000 records and 10,900
simulator runs. The 890 seeds whose host `-O0` and `-O2` builds printed
matching checksums pass with both compilers at `-O0`, `-Os` and `-O2`, as
native code and with slim LTO, matching the host. The other 110 seeds compiled
on the host but timed out when run there, so they have no reference: they got 220 bounded runs on the simulator and 1,100 recorded as not
run. These programs avoid unions, bitfields and packed structures.

These runs came before later fixes in BA2 GCC.

### GCC 16.2, November 2026

The same four groups ran with BA2 GCC 16.2 and the test runner at commit
`9b5ea19`, in 18,218 simulator runs with up to 750 million instructions and
180 seconds per compile or run:

| Group | PASS | FAIL | UNRESOLVED | UNSUPPORTED | XFAIL |
| --- | ---: | ---: | ---: | ---: | ---: |
| C execute | 26,603 | 8 | 1 | 125 | 0 |
| C++ execute | 9,344 | 26 | 13 | 772 | 13 |
| C++ torture | 9,889 | 22 | 15 | 626 | 105 |
| C++ stack alignment | 148 | 0 | 0 | 72 | 0 |

BA2 GCC's
[`QUALIFICATION.md`](https://github.com/fakuivanai/ba2-gcc/blob/main/QUALIFICATION.md)
explains each failure.

## Tests on a JN5169

One JN5169, running its existing firmware, ran a few small programs:

- **Nested function trampolines.** A program that keeps values live across a
  call through a trampoline returned the wrong sum with both compilers. The
  trampoline overwrote r15 while the caller kept a value there. With BA2 GCC's
  fix, it returns the expected 155. Ordinary calls and unsigned 64 bit
  arithmetic pass with both compilers, including calls into the vendor
  compiler's arithmetic runtime.
- **Atomics.** `bn.cmpxchg`, and separately `bn.aadd`, raised an illegal
  instruction exception, at the address of the instruction, on aligned RAM.
  That is why the `chip` profile rejects them. This was one device with one
  firmware; no atomic result or memory ordering was measured.

## Limits

- No peripherals, interrupts, radio, flash controller, sleep, cycle timing or
  firmware boot.
- The `compiler` profile is a test machine: its memory and executable stack go
  beyond the chip, so passing in it says nothing about the chip's capacity or
  instructions.
- Results for the atomics in the `compiler` profile follow the vendor GCC
  backend for one thread; they say nothing about concurrency.
- The simulator and the compilers could share a mistake, as above.
