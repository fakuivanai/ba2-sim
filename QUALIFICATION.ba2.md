# BA2 software execution qualification

These are functional software-model checks recorded on 2026-11-14. The pinned
inputs are in `sources.ba2.json`. Neither silicon nor an independent vendor CPU
simulator supplied an execution oracle.

The qualified release has source/build ID
`4bea721a11cf8f709cdd3392dfc7ee2ab87e53637e60025153a421bdc434e2a2`
and executable SHA256
`2a926c900fba42bb36815f4b1011701aaf680685105f6d95a12391f5bddb6e22`.
Later campaign-tool and documentation edits do not change those core inputs.
Each execution receipt records its actual executable and source/build identity.

## Focused checks

| Check | Result |
| --- | --- |
| Vendor-assembler decoder fixture, all four instruction lengths | Passed |
| Original instruction/state vectors | 116/116 passed |
| Atomic instruction/state vectors | 27/27 passed |
| ELF and semihosting regressions | 9/9 passed |
| Chip/compiler memory-profile checks | 13/13 passed |
| All checks above with ASan and UBSan | Passed |
| Build-flag changes refresh identity; unchanged rebuild preserves executable | Passed |
| Retained GCC ELFs previously stopped by missing atomic operations | 43/43 exit zero unchanged |
| Shared worker lifecycle, concurrency and interruption controls | 10/10 passed |

The initial stage separately passed 282 compiler/runtime program runs and 42
fresh focused cases. It preserved 72 handwritten C objects byte for byte across
GCC 4.7.4 and 15.3 at O0, Os and O2. Those historical results include mixed
compiler objects, vendor crt0/libc and formatted printf. They remain distinct
from the later campaign totals.

## Generated instruction populations

The frozen initial population contains 12,000 cases and 12,608 case/runtime
result records. It made 12,607 actual simulator invocations: 12,605 records
passed and three failed. Two failures exposed missing full-`p_memsz` flash
range checks in the original loader. Their unchanged malformed ELFs pass the
expected-fault checks on the release above. The third was an assembler rejection
of an out-of-range immediate in syscall setup, before target execution. A
width-corrected fixture passes on both models. Original failures remain intact.

Its manifest SHA256 is
`485047df86e0b78c46c026f12c157f789121c85dc52399b8fb1d6b4f5d4978f3`.
Frozen model and generator source snapshots reproduce that manifest exactly.
This population used boundary and Cartesian operands; its ordinary budget did
not reach the generator's random operands.

The updated generator retains twelve fixed boundary pairs, then alternates
seeded random and Cartesian operands. Its separate 3,000-case population passed
all 3,144 actual executions on the qualified release. It positively executed
146 raw instruction forms and checked explicit rejection of 104 unsupported
forms. These categories describe different evidence. All 19 aadd and 19 cmpxchg
cases passed, including ten explicitly unknown cmpxchg success destinations.
Nineteen generator/oracle/recovery unit tests passed. The new manifest SHA256 is
`4a15cfad1c50c1ed180e565a5bab51272c80137e6f164745fe1ca854dbfb747f`.

## Compiler campaigns

The DejaGnu harness uses each compiler release's original C/C++ drivers and
unchanged test bodies, with explicit freestanding target capabilities. Leased
wall time excludes waiting for a shared worker. Compiler, runtime, source,
model and per-execution resource settings remain recorded. Earlier instruction
limits retain their original budgets even when later leaves use a larger one.

Full C++ torture, execute and stack-alignment groups completed for both
compilers. Full C execute groups and the fixed 1,000-seed portable-aligned
Csmith population are still running. Their current counts are progress,
not final qualification.

Completed triage found a vendor linker merged-symbol relaxation defect shared
by both compiler versions. The maintained toolchain patch fixes the linker;
unchanged failing objects then link and execute. All 20 bounded linker controls
pass, while the original linker fails five. This requires a freshly configured
driver/collect2 bound to the repaired linker, since an existing driver can
retain an absolute old linker path.

Other outcomes retain their original DejaGnu status: unsupported hosted or
experimental libraries, unavailable variadic adjustment thunks, optimization
dump expectations, source assumptions incompatible with the target's four-byte
minimum structure size, absent OS signals, and explicit resource bounds.
Declaring `gcc,signal_suppress` uses the modern suite's existing conditional
paths. Separate corrected controls pass without editing upstream sources.
A legacy PMF-return test calls a side-effecting function twice; the modern
compiler passes its unchanged source in native and LTO controls. The legacy
compiler therefore supplies a comparison, rather than an architectural oracle.

## Model and deployment limits

Instruction expectations distinguish arithmetic facts, pinned vendor RTL,
inferred frame behavior and explicit test-machine policy. Atomics implement
only the evidenced single-thread compiler contract. Successful cmpxchg leaves
its unconstrained destination explicitly unknown until overwritten. No
concurrency or memory-order behavior is qualified. Carry/overflow arithmetic
and other unsupported forms stop explicitly.

The default chip profile keeps the chip-sized memory map. The compiler profile
uses larger sparse memory and executable stack trampolines for software tests.
Passing the latter does not establish that a program fits the chip. Reserved
r16 can represent the SDK's peripheral base; peripheral accesses remain
unmapped. Linear firmware disassembly includes embedded data that can resemble
instructions, so static opcode inventories need inspection.

The model has no peripheral, interrupt, radio, retained-sleep, flash-controller,
cycle or full-firmware-boot behavior. Both compilers can share a model error.
A later QEMU implementation can reuse the vectors and result protocol, but
silicon remains necessary for independent instruction/frame/ABI confirmation.
