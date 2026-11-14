# BA2 compiler-test simulator

This or1ksim fork adds a small BA2 execution runner for testing the JN51xx GCC
port. The new `cpu/ba2` core adapts the integer operations in or1ksim's
`cpu/or32/insnset.c`. Its decoder is generated from the unchanged vendor
`bfd/ba-isa-ba2.c` table. `sources.ba2.json` records immutable inputs and hashes.
The original OpenRISC simulator and its build remain separate.
Recorded checks and their limits are in `QUALIFICATION.ba2.md`.

## Build and run

A C++20 host compiler, GNU Make and Python 3 are required on a Linux host.
Memory uses anonymous mappings and Linux demand-zero page reclamation to keep
large compiler-test allocations sparse. Keep build and test outputs outside
the source checkout.

```sh
make -f Makefile.ba2 BUILD_DIR="$BUILD_ROOT/host" -j2 all check-decoder
python3 tools/check-ba2-vectors.py --simulator "$BUILD_ROOT/host/ba2-sim" \
    --output "$BUILD_ROOT/vectors"
python3 tools/check-ba2-loader.py --simulator "$BUILD_ROOT/host/ba2-sim" \
    --output "$BUILD_ROOT/loader"
python3 tools/check-ba2-compilers.py --old "$VENDOR_TOOLCHAIN" \
    --new "$MODERN_TOOLCHAIN" --simulator "$BUILD_ROOT/host/ba2-sim" \
    --output "$BUILD_ROOT/compiler-tests" --lto
```

`tests/ba2/README.md` describes the fixtures and the separately selected forty
upstream GCC execute tests. Their source hashes are checked before compilation.
Run that selection with an explicit bound for its longest arithmetic test:

```sh
python3 tools/check-ba2-compilers.py --old "$VENDOR_TOOLCHAIN" \
    --new "$MODERN_TOOLCHAIN" --simulator "$BUILD_ROOT/host/ba2-sim" \
    --gcc-tests-source "$GCC_SOURCE/gcc/testsuite/gcc.c-torture/execute" \
    --case suite --optimization Os --lto --max-steps 100000000 \
    --output "$BUILD_ROOT/gcc-selection"
```

Run an ELF directly with `ba2-sim --result result.json program.elf`.
`--max-steps` bounds execution and `--trace` records instruction addresses and
mnemonics. `--code`, `--register`, `--load`, `--dump` and `--steps` support raw
state-vector tests. Results include the stop reason, PC, registers, comparison
flag, instruction count, executed opcode counts and requested memory ranges.
Every result also contains a source/build fingerprint and the selected memory
profile. The binary hash in each campaign receipt distinguishes actual host
executables. Changing build flags refreshes the fingerprint and executable;
repeating the same build leaves them unchanged.

For sustained tests, see [the GCC driver](tools/dejagnu/README.md),
[the Csmith campaign](tools/csmith/README.md) and
[the generated instruction campaign](tools/vector-stress/README.md).
They share a two-slot worker prefix, with limits applied after acquiring a
slot. Their populations, compiler/runtime inputs and model binaries are pinned
in each receipt. Replays preserve previous outcomes.

## Execution model

The runner accepts big-endian BA32 executables whose ELF flags select BA2.
The default `--profile chip` has flash `0x00080000..0x00100000` and RAM
`0x04000000..0x04008000`, matching the small test linker script and JN5169
memory sizes. `--profile compiler` has 8 MiB of code at `0x00080000` and
1 GiB of sparse RAM at `0x04000000` for tests whose allocations exceed the chip.
These larger regions are test-machine policy. ELF load segments initialize
memory; BSS starts zeroed. ROM initializers use `p_paddr`, leaving startup code
responsible for a copy when the virtual RAM address differs. Flash writes,
unaligned halfword/word accesses and unmapped accesses stop with a diagnostic.
Chip RAM is non-executable. The compiler profile permits stack trampolines,
decoding their writable instruction bytes on each fetch. For an ELF, the stack
starts above all static RAM and any defined `_heap_limit`; raw-state tests use
the upper half of RAM for trampolines. Stack-pointer changes must stay above
that floor and within RAM. The linker scripts explicitly divide heap and stack
through vendor newlib's `_heap_limit` symbol.

The implemented instructions cover ordinary compiler-generated integer code,
comparison and branch forms, calls, shifts, bit operations, multiple-register
loads/stores and `entri`/`reti`/`rtnei`. Floating point and wide arithmetic run
through the compiled software runtime. Unsupported instructions stop explicitly.
The model has r0-r15 plus the SDK's reserved r16 peripheral-base register.
The SDK initializes r16 to `0x02008000`; this runner leaves it zero until test
code initializes it. Accessing its peripheral addresses still faults because
there are no peripheral models.

Optional `bn.aadd` and `bn.cmpxchg` contracts require explicit `--profile compiler`.
The chip profile rejects both with a qualification diagnostic. Both instructions
faulted as illegal in the tested JN5169 runtime context. AADD was tested on
aligned private RAM. Other products and privilege modes remain unqualified.
The compiler profile retains the vendor-RTL, single-thread contracts below.

`bn.aadd` adds rA to the word at rB, stores the wrapped 32-bit result in memory
and rD, and preserves the comparison flag. Its contract follows the vendor
backend's `sync_new_addsi` RTL. Atomic operations require aligned writable RAM
in this single-thread model.

`bn.cmpxchg` has a partial, single-thread compiler-test contract inferred from
the pinned vendor backend's `gcc/config/ba/ba-sync.md`. It compares word memory
at rB with the original rD, writes rA on equality, and sets the comparison flag
on mismatch. A mismatch returns the observed memory value in rD. The emitter
does not constrain rD after success, so the runner marks it unknown. Its JSON
register entry is `null`, and reading it stops with an explicit unqualified
semantics diagnostic until another instruction overwrites it. Conditional moves
only read the selected operand. This accepts the vendor's compare-and-swap
sequences without inventing the success destination value. It can reject valid
assembly that reads or saves that value. No concurrency or memory-order model
is implied, and `bn.xcmpxchg` remains unsupported.

Vendor libc uses `b.nop 1` to exit with r3 and `b.nop 6` for calls with the
number/result in r11 and arguments in r3-r5. The runner implements console
read/write, close, isatty and the measured BA32 character-device fstat layout.
Guest descriptors have their own open/closed state. Other calls return newlib
ENOSYS. Guest programs cannot open host files. The compatibility fixtures use
unchanged vendor crt0 and libc, including `_write` and formatted `printf`.

## Evidence and limits

The raw vectors contain vendor-assembled bytes and independently specified
expected states. Their bases distinguish arithmetic facts, vendor GCC RTL,
inferred frame behavior and test-machine policies. They can be reused through
a future QEMU or hardware adapter implementing the same result protocol.

The checked NXP SDK and vendor GDB bundle contain no runnable BA2 CPU
simulator. The available serial programmer emulator executes no instructions.
The full campaigns therefore use no independent vendor CPU simulator. Old and
new compiler outputs can share a model error. Separate finite JN5169 hardware
controls confirmed an inherited trampoline register-preservation defect and its
new-caller mitigation, and faulted at optional cmpxchg/aadd instructions in the
observed runtime. These bounded controls do not validate the full ISA or firmware
behavior; see QUALIFICATION.ba2.md for their scope.

This stage models no interrupts, exceptions beyond stopping on a trap, radio,
flash controller, retained sleep, cycle timing or firmware boot. It does not
attempt to execute the full sensor images. Linear instruction inventories of
those images include embedded data that the disassembler can mistake for code;
their modern-only opcode lists need inspection. Executed opcode counts apply
only to the programs actually run.

QEMU is the next implementation stage. The encoding table, portable state
vectors, ELF fixtures, compiler harness and semihosting contract can carry
forward. A QEMU decoder/translator and independent execution comparisons remain
future work. This fork retains GPL-3.0-or-later notices; the imported vendor
table retains its GPL-2.0-or-later notice.
