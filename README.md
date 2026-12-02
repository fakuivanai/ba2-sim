# BA2 simulator

An instruction set simulator for the BA2 processor in NXP's JN516x and JN5169
microcontrollers. It exists to test [BA2 GCC](https://github.com/fakuivanai/ba2-gcc)
without hardware: it runs BA2 programs built with the vendor GCC 4.7.4 or with
BA2 GCC, and reports how each one ended as JSON.

This is a fork of [or1ksim](https://github.com/openrisc/or1ksim). The BA2
simulator is a separate core in [`cpu/ba2`](cpu/ba2) with its own build,
[`Makefile.ba2`](Makefile.ba2). It adapts the integer operations of or1ksim's
`cpu/or32/insnset.c`, and its instruction decoder is generated from the vendor
binutils opcode table. The OpenRISC simulator and its build are unchanged; see
[the original README](#the-original-or1ksim) at the end.

What has been checked with it, and how, is in
[`QUALIFICATION.md`](QUALIFICATION.md).

## What it models

- **Programs**: big endian BA32 ELF files whose flags select BA2. Load segments
  initialize memory and BSS starts zeroed. Initialized data in flash is loaded
  at its physical address; the startup code copies it to RAM, as on the chip.
- **Instructions**: the integer instructions compilers generate, including
  compares and branches, calls, shifts, bit operations, multiple register loads
  and stores, and `entri`, `reti` and `rtnei`. Floating point and wide
  arithmetic run through the compiled software runtime. Any other instruction
  stops the program with a diagnostic.
- **Registers**: r0 to r15, plus the SDK's r16 peripheral base register. The
  SDK startup code sets r16 to `0x02008000`; the simulator leaves it zero until
  the program sets it, and peripheral accesses fault because there are no
  peripheral models.
- **Memory**, in two profiles:
  - `chip`, the default: flash at `0x00080000` to `0x00100000` and RAM at
    `0x04000000` to `0x04008000`, the JN5169's sizes. RAM isn't executable.
  - `compiler`: 8 MiB of code at `0x00080000` and 1 GiB of sparse RAM at
    `0x04000000`, with an executable stack for nested function trampolines. It
    is for GCC test programs that don't fit the chip, and passing in it says
    nothing about the chip.

  Flash writes, unaligned halfword and word accesses, and accesses outside
  memory stop the program. The stack starts above all static RAM and the
  program's `_heap_limit`, and the stack pointer must stay inside RAM above
  that.
- **Exit and console output** through the vendor C library's simulator calls:
  `b.nop 1` exits with the code in r3, and `b.nop 6` makes a system call with
  its number in r11 and arguments in r3 to r5. Console read and write, `close`,
  `isatty` and `fstat` work; other calls return `ENOSYS`. Programs can't open
  host files.
- **Optional atomics.** `bn.aadd` and `bn.cmpxchg` run only in the `compiler`
  profile; the `chip` profile rejects them, because both faulted on a JN5169.
  Their behavior follows the vendor GCC backend, for one thread only. After a
  successful `bn.cmpxchg`, the destination register is unknown: the result
  shows it as `null`, and reading it before it is overwritten stops the
  program. `bn.xcmpxchg` isn't supported.

It doesn't model peripherals, interrupts, exceptions other than stopping at a
trap, the radio, the flash controller, sleep, cycle timing or a firmware boot.

## Building

On Linux, with a C++20 compiler, GNU Make and Python 3:

```sh
make -f Makefile.ba2 BUILD_DIR="$BUILD_ROOT/host" -j2 check
```

This builds `ba2-sim` and runs its own tests: the decoder against vendor
assembled instructions, the instruction vectors for both profiles, the ELF
loader and system calls, and the memory profiles. Keep `BUILD_DIR` outside the
checkout.

## Running a program

```sh
ba2-sim --result result.json program.elf
```

- `--profile chip` or `--profile compiler` selects the memory profile.
- `--max-steps N` stops the program after N instructions.
- `--trace FILE` records each instruction's address and mnemonic.
- `--input FILE` supplies the console input.
- `--code`, `--register`, `--load`, `--dump` and `--steps` set up and inspect
  raw machine states, for instruction tests without an ELF file.

The result holds why the program stopped (`status`, which is `exit` for a
normal exit), the `exit_code`, the program counter, the `registers`, the
comparison flag, the number of instructions run and how often each opcode ran,
and any memory ranges requested. It also names the memory profile and a
fingerprint of the simulator's source and build flags.

## Testing a compiler

These need complete BA2 toolchains: C and C++ compilers, the linker and LTO
plugin, and the vendor assembler, startup code (`crt0.o`) and C library. The
vendor toolchain isn't included; [BA2 GCC](https://github.com/fakuivanai/ba2-gcc)
says which one its checks used.

- [`tools/check-ba2-compilers.py`](tools/check-ba2-compilers.py) builds the
  programs in [`tests/ba2`](tests/ba2) with the vendor compiler and a new one,
  at several optimization levels, and runs them. `--lto` adds slim LTO builds,
  and `--gcc-tests-source` adds forty selected GCC tests.
- [`tools/dejagnu`](tools/dejagnu/README.md) runs groups of the GCC test suite
  (`c-execute`, `cxx-execute`, `cxx-torture`, `cxx-stackalign`) through
  DejaGnu, with this simulator as the target.
- [`tools/csmith`](tools/csmith/README.md) compares random Csmith programs
  between the two compilers and the host.
- [`tools/vector-stress`](tools/vector-stress/README.md) generates and runs
  instruction test populations.

The campaign tools run their costly steps through a worker command, which
limits how many run at once; the limits on each step start once it has a slot.
The worker is [`tools/campaign/worker.py`](tools/campaign/worker.py). The tools
take it as a JSON file holding its command line, ending in `--`, and insert
`--label LABEL --` before each step. For example, to run the C execute group
for one compiler:

```sh
RUN_ROOT=$(realpath -m "$RUN_ROOT")  # the slot path must be absolute
mkdir -p "$RUN_ROOT"
python3 -c 'import json, sys; print(json.dumps([sys.executable, sys.argv[1], "--slots", sys.argv[2], "--"]))' \
  "$PWD/tools/campaign/worker.py" "$RUN_ROOT/slots" > "$RUN_ROOT/worker.json"
python3 tools/dejagnu/run.py \
  --source "$GCC_SOURCE" --prefix "$TOOLCHAIN" --simulator "$SIMULATOR" \
  --worker-prefix "$RUN_ROOT/worker.json" --runtest "$RUNTEST" --expect "$EXPECT" \
  --suite c-execute --max-steps 750000000 --output "$OUTPUT"
```

Runs that share the slot directory share the slots. The runner accepts GCC
4.7.4, 15.3 and 16.2 sources; check the source archive against the hash in
[`tools/dejagnu/sources.json`](tools/dejagnu/sources.json), and check that
`ba-elf-gcc -dumpfullversion -dumpversion` matches the source's
`gcc/BASE-VER`, because the runner doesn't compare them. It also needs GNU
`timeout`, from coreutils. Python 3.13, DejaGnu 1.6.3 and Expect 5.45.4 on
x86_64 Linux are known to work.

## License

The BA2 work is a modified version of or1ksim, begun on 14 November 2026; the
Git history records each change and its date. The files written for the BA2
simulator are GPL 3.0 or later, including those without a notice of their own.

- The vendor opcode table, [`cpu/ba2/vendor/ba-isa-ba2.c`](cpu/ba2/vendor/ba-isa-ba2.c),
  is GPL 2.0 or later and keeps its Beyond Semiconductor and Free Software
  Foundation notices. It is byte for byte the `bfd/ba-isa-ba2.c` of the vendor
  binutils archive pinned in [`sources.ba2.json`](sources.ba2.json), from
  [GravisZro/BA2-toolchain at 077e3c7](https://github.com/GravisZro/BA2-toolchain/tree/077e3c7483dd3af8f4f5a27af5700afdc5211348).
- `cpu/ba2/machine.cpp` adapts or1ksim's `cpu/or32/insnset.c` and keeps its
  copyright and contributor credits.
- The three GCC tests in [`tests/ba2/gcc`](tests/ba2/gcc) are from GCC 15.3.0
  and keep its GPL 3.0 or later terms; [`tests/ba2/README.md`](tests/ba2/README.md)
  says where each comes from.

The inherited or1ksim code keeps its own terms: or1ksim itself is GPL 3.0 or
later ([`COPYING`](COPYING)); Argtable 2.9 and its `getopt` in
[`argtable2`](argtable2) are under the GNU Library GPL 2.0 or later
([`argtable2/COPYING.LIB`](argtable2/COPYING.LIB)); SoftFloat 2b and TestFloat
2a have their own terms, in their source files; and the manual in
[`doc`](doc) is under the GNU Free Documentation License 1.2 or later. The BA2
simulator links none of Argtable, `getopt` or SoftFloat.

No binaries are published. The inherited or1ksim workflows, which built and
released OpenRISC binaries, are removed.

## The original or1ksim

The rest of this file is or1ksim's own README.

Or1ksim is a generic OpenRISC 1000 architecture simulator capable of emulating
OpenRISC based computer systems at the instruction level. It includes models
of a range of peripherals, allowing complete systems to be modelled.

For full details see http://opencores.org/or1k/Or1ksim

*This is a variant of the standard Or1ksim, which uses or1k as the
architecture name, rather than or32. At some stage in the future this will be
merged in, so that either architecture name is supported.*

### Installation

Or1ksim uses a standard GNU autoconf/automake installation and is designed to
be built in a separate build directory. So from the main directory, a minimal
install can be done with

    mkdir bd
    cd bd
    ../configure
    make
    sudo make install

Full details on installation are provided in the user manual, in the *doc*
directory.

Jeremy Bennett <jeremy.bennett@embecosm.com>
21 August 2012
