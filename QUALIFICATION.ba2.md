# BA2 software execution qualification

This is the first compiler-test runner in the or1ksim fork, using the pinned
inputs in `sources.ba2.json`. It performs functional software execution.
No vendor CPU simulator or silicon supplied an independent execution oracle.

## Recorded checks

| Check | Result |
| --- | --- |
| Vendor-assembler decoder fixture, all four instruction lengths | Passed |
| Portable instruction/state vectors | 116/116 passed |
| ELF and semihosting regression cases | 9/9 passed |
| Compiler and runtime program replays after readability cleanup | 282/282 passed |
| Fresh focused compiler cases after fixture/driver cleanup | 42/42 passed |
| Before/after handwritten C objects at O0, Os and O2, old/new compilers | 72 byte-identical objects |
| Decoder, vectors and loader checks with ASan and UBSan | Passed |

The 282 program runs include 120 local-fixture/mixed-object runs, forty
upstream GCC15.3 execute tests in four compiler/LTO combinations at Os, and
two formatted vendor-printf runs. Local fixtures run at O0, Os and O2. Both
GCC4.7.4 and GCC15.3 build native and LTO application code, while the small
support runtime stays native. Six runs execute mixed old/new ABI objects;
six use unchanged vendor crt0/libc with the `_write` hook. The two printf
runs additionally check their complete output bytes and return count.

The selection exercises integer and 64-bit arithmetic, software floating
point, branches, packed/volatile access, bitfields, computed goto, loops,
structure arguments/returns, varargs and preserved registers. This is a
selected GCC execute run, not a complete GCC testsuite or DejaGNU campaign.
The upstream source manifest verifies every selected file's hash.

The longest upstream case, arith-rand-ll, takes about 22-38 million modeled
instructions. The recorded successful run uses an explicit 100-million bound.
Earlier 10-million limit results remain in the run history. Initial failures
also exposed BSS-only ELF handling and test configuration issues: language
mode/hosted main semantics, vendor heap limits and LTO runtime placement.
Those were corrected without changing upstream test bodies or treating a
failed case as a pass. Review added architecture-flag and descriptor-close
regressions. No compiler-code-generation mismatch was found in this selection.

## Instruction evidence

The vectors use independently vendor-assembled bytes and hand-derived expected
states. They observe seventy raw opcode forms, including explicitly rejected
operations. Arithmetic facts, vendor RTL/frame inference and model-policy
requirements have separate labels in the data. Instruction execution remains
subject to the model assumptions; mixed old/new success cannot remove a shared
model error.

SDK source explains the reserved r16 peripheral base at `0x02008000`. The
SDK's exact `bg.lwz` encoding matches both existing firmware images. The
runner supports the register while leaving peripheral accesses unmapped.

The full-image inventory tool records canonical and prefixed disassembly
separately. Its displayed instruction counts include embedded switch-table
bytes that can resemble DSP, carry or floating-point instructions and disturb
subsequent linear decoding. Treat its modern-only lists as inspection leads.
Executed opcode counts describe only the test programs actually run.

## Deployment boundary and next stage

This stage has no peripheral, interrupt, sleep, radio, flash-controller or
cycle model and performs no real firmware boot. Hardware execution remains
required for independent instruction/frame/ABI confirmation. A later QEMU
target can use the same vectors, program fixtures, result protocol and syscall
contract, then compare both implementations.
