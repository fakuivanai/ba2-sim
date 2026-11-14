# BA2 execution qualification

Recorded on 2026-11-14 using the pinned inputs in `sources.ba2.json`. The full
compiler and generated-program campaigns ran on functional software models.
Separate finite JN5169 hardware controls establish only the observations below.
The checked SDK/toolchain supplied no independent vendor CPU simulator.

## Current model and focused checks

The current release executable SHA256 is
`e2a39aab752591bdabdd5f916fc0cd698779677636f446c9998053781c97ffc4`;
its source/build ID is
`ac500abd892832fd3da15adaa3fe7d99a330de8e29d7cbc0a1cb815a53529ac2`.
Every receipt records the actual binary, source/build identity and profile.

| Check | Result |
| --- | --- |
| Vendor-assembler decoder fixture, all four instruction lengths | Passed |
| Original chip-profile instruction/state vectors | 116/116 passed |
| Compiler-profile atomic instruction/state vectors | 27/27 passed |
| ELF and semihosting regressions | 9/9 passed |
| Memory/profile checks, including atomic profile separation | 17/17 passed |
| All preceding checks with ASan and UBSan | Passed |
| Build-flag identity and unchanged-rebuild checks | Passed |
| Instruction oracle/protocol/recovery unit tests | 20/20 passed |
| Shared worker lifecycle and interruption controls | 10/10 passed |

The full profile-policy stress run and retained-ELF replays used executable
`1f32eba8015805fadfc405e8c1b66a34a35c1be119bd288a71463b38e9409dc2`,
source/build ID
`32721dd903b40da92450bfbe7e78b2f12219abbad077122aad0e9942bc1f2592`.
The release above changes one core comment and documentation after further
hardware evidence. Its five executable sections and every other allocated
section match that stress-tested binary, except one 64-byte source-ID string
in `.rodata`. Release and sanitizer checks were repeated on the publication
candidate. The stress run and 43 replays are not falsely attributed to a
different executable hash.

The initial stage separately passed 282 compiler/runtime program runs and 42
fresh focused cases. It preserved 72 handwritten C objects byte for byte across
GCC 4.7.4 and 15.3 at O0, Os and O2. Those historical results include mixed
compiler objects, vendor crt0/libc and formatted printf.

## Generated instruction populations

The frozen initial population contains 12,000 cases and 12,608 case/runtime
records, with 12,607 actual simulator calls. It retains 12,605 passes and three
failures. Two exposed missing full-`p_memsz` flash checks in the original loader;
their unchanged malformed ELFs pass separate expected-fault replays after the
repair. One fixture used an immediate outside the instruction's range and was
rejected before execution. Its corrected assembly passes separately. This
boundary/Cartesian population did not reach the generator's random operands.
Frozen source snapshots reproduce its manifest exactly:
`485047df86e0b78c46c026f12c157f789121c85dc52399b8fb1d6b4f5d4978f3`.

The seeded generator retains twelve fixed boundary pairs, then alternates
random and Cartesian pairs. Its earlier separate 3,000-case population passed
all 3,144 calls. The profile-policy update required another frozen population:
atomic cases explicitly select compiler mode. Its first run retains 3,106 passes
and 38 failures caused solely by an inherited chip-stack-pointer expectation.
Only those 38 expectations changed in a new manifest. The corrected population
passes all 3,144 calls, with 3,102 chip and 42 compiler-profile executions.
Its manifest SHA256 is
`7bd359e3fef4ba00d75154aa2c776381e4fd5204e1d263cad0a187a30d20ed0d`.

Across the selected profiles, 146 raw instruction forms execute positively and
104 unsupported forms pass explicit rejection checks. Rejection is a different
kind of evidence from implementation. All 19 aadd and 19 cmpxchg cases pass;
ten successes retain the required unknown destination representation. The 43
retained compiler atomic replay records, representing 41 unique ELF byte
images, also exit zero unchanged under compiler profile.

## Completed compiler campaigns

Both compiler releases' original C/C++ execute, torture and stack-alignment
groups completed. Original source bodies, release-specific drivers and expected
failure rules remain intact. These selected groups are not the whole GCC
testsuite. There are 29,492 canonical simulator invocations. Outcome rows also
include compilation, scans, exclusions and reused identical executables.

Legacy C coverage uses the interrupted original run plus its separate 31-source
tail: all 1,331 outcome-bearing sources among 1,337 candidates are accounted
for, with six original `.x` exclusions. The original supervisor remains
interrupted; recovery does not invent a successful status. Modern C accounts
for 1,808 sources among 1,809 candidates, with the original C99-runtime `.x`
exclusion. Its completed raw rows include 20 FAIL and 12 UNRESOLVED. Historical
outcomes remain separate from corrected controls and larger-budget replays.

Triage distinguishes target library limitations, variadic adjustment thunks,
optimization dump expectations, resource bounds, absent OS signals/filesystem,
and incompatible source assumptions about empty objects or placement buffers.
The original fileio feature means link-time symbol availability; failed runtime
file creation is not hidden by redefining that probe. Some VLA programs need
more than 250 million modeled instructions. Actual per-call 250M/750M budgets
remain recorded, with wall time beginning after the shared worker lease.

The fixed Csmith interval 1..1000 also completed: 12,000 records, 10,900 model
calls and 10,680 matching comparisons. All 890 available-oracle inputs pass
both compilers at O0, Os and O2, native and slim LTO. The checked native ILP32
host O0/O2 references agree. The other 110 seeds retain paired host timeouts,
220 bounded target probes and 1,100 explicit not-runs, not passing comparisons.
The portable-aligned profile excludes unions, bitfields and packed structures
before seed selection. Independent audits reconcile source/ELF/model hashes,
saved outputs and exact command counts. These baseline populations predate the
later hardware-informed compiler corrections.

## Limited physical controls and profile policy

On one JN5169 under its existing firmware, a finite defined unsigned trampoline
control returns an incorrect sum under both compilers and both O3 selections.
Generated trampolines overwrite r15 while callers keep an ordinary live value
there. A narrow compiler change records that write on new indirect calls.
The same finite helper then returns the expected 155 in both physical controls.
Separate finite ordinary ABI and unsigned 64-bit controls pass for both
compilers, including calls into the existing legacy arithmetic runtime.

The caller mitigation preserves ordinary register conventions and call-site
unwind rules. It does not repair already compiled legacy callback callers
receiving nested trampolines. General asynchronous unwinding and full firmware
behavior are outside those controls. Compiler/linker corrections and matching
runtime qualification belong to the companion compiler's own receipts.

Separate physical probes fault at the first cmpxchg and at an isolated aadd,
with aligned private RAM and retained illegal-instruction PCs matching the
exact helper bytes. These observations concern that device/runtime/configuration;
they do not establish every BA2 or JN51xx variant's instruction membership.
No atomic output, successful cmpxchg destination value, concurrency or memory
ordering was measured.

The chip profile rejects both optional atomics as unqualified. The explicit
compiler profile retains the pinned vendor RTL's partial single-thread contracts
for generic compiler experiments. Successful cmpxchg leaves its destination
unknown (`null`) until overwritten; reading it stops with a diagnostic.
The chip memory map remains the default. Larger sparse memory and executable
stack trampolines belong only to the compiler profile. Passing that profile
does not establish chip capacity or instruction availability.

## Remaining boundaries

This runner has no peripheral, interrupt, radio, retained-sleep, flash-controller,
cycle or full-firmware-boot model. Limited physical controls do not validate
every modeled instruction or remove possible shared model errors. Static
firmware opcode inventories include embedded data that can resemble code.
A later QEMU implementation can reuse the portable cases and result protocol.
