# Compiler test programs

[`tools/check-ba2-compilers.py`](../../tools/check-ba2-compilers.py) builds
these programs with the vendor GCC 4.7.4 and then with a new compiler, at
`-O0`, `-Os` and `-O2`, and runs them on the simulator:

```sh
python3 tools/check-ba2-compilers.py --old "$VENDOR_TOOLCHAIN" \
    --new "$MODERN_TOOLCHAIN" --simulator "$SIMULATOR" \
    --output "$TEST_OUTPUT" --lto
```

- `--lto` adds slim LTO builds with both compilers. The small support runtime
  stays native, like the C library, so a `memcpy` call that GCC generates late
  in the link still finds its definition.
- `--build-only` builds the programs without running them.
- `--case NAME` and `--optimization Os` rerun one case or one level.
- `--lto --lto-only --compiler old` adds only the vendor compiler's LTO builds.

Keep the output directory outside the checkout. It keeps the commands,
assembly, ELF files, disassembly, link maps and simulator results. A case
passes when the simulator process succeeds and its result has `status` `exit`
and `exit_code` zero; faults, instruction limits, nonzero exits and build
failures are listed in `results.json`.

## What they cover

- Fixed arithmetic vectors; signed and unsigned 64 bit division, remainder,
  multiplication and shifts; software `float` and `double`.
- Packed and volatile accesses, branches, indirect calls, recursion, variadic
  calls, structure returns, arguments split between registers and the stack,
  and the callee saved registers r10 to r15.
- Calls between objects from the two compilers, in both directions, at each
  native optimization level.

The expected integer results were computed with Python's integers, not with a
compiler under test, and the expected floating point values are exactly
representable.

Two programs check the vendor's own runtime, always as native code:

- `vendor-crt` links the vendor's unchanged `crt0` and C library with a small
  `main` and empty `_init` and `_fini`. It writes four bytes through the
  vendor `_write` and exits through the vendor startup code.
- `vendor-printf` formats integers and strings with the vendor `printf` and
  checks that it returns seventeen bytes.

`start.S` calls `main` and exits with `b.nop 1`. `link.ld` puts flash at
`0x00080000` to `0x00100000` and RAM at `0x04000000` to `0x04008000`. The
simulator starts the stack pointer at the end of RAM, and the vendor `crt0`
sets it from `_stack` itself. The script gives the upper half of RAM to the
stack through the vendor C library's `_heap_limit`, because the library's
default 64 KiB stack is larger than this RAM.

## Forty GCC tests

```sh
python3 tools/check-ba2-compilers.py --old "$VENDOR_TOOLCHAIN" \
    --new "$MODERN_TOOLCHAIN" --simulator "$SIMULATOR" \
    --gcc-tests-source "$GCC_SOURCE/gcc/testsuite/gcc.c-torture/execute" \
    --case suite --optimization Os --lto --max-steps 100000000 \
    --output "$GCC_TEST_OUTPUT"
```

This runs the forty files listed in `gcc-selection.json`, from GCC 15.3's
`gcc.c-torture/execute`, with the vendor compiler first and then the new one,
as native code and with LTO. Each file must match its recorded SHA256 before
anything runs, and the files are used unchanged from the GCC source.
`--case suite-arith-1` and so on select one file.

Each file's language mode is recorded: `bitops-1` needs C99, and GCC 4.7 gets
GNU99 where a test asks for GNU11 or GNU17, which it doesn't know. The tests
use hosted `main` semantics, including C99's implicit `return 0`, and the
vendor C and math libraries. The randomized 64 bit arithmetic test ran about
23 to 38 million instructions in the builds of the compilers tested so far,
hence the larger `--max-steps`.

## Provenance

- The ABI programs are adapted from
  [BA2 GCC's tests/abi at commit eedb24c](https://github.com/fakuivanai/ba2-gcc/tree/eedb24c31540be18cf1ae08b03602b4046685252/tests/abi).
- The three files in `gcc/` keep their test bodies unchanged from GCC 15.3.0's
  `gcc.c-torture/execute`, and each gives its source URL. The GCC 15.3.0
  archive's SHA256 is
  `fa59c1beef8995f27c4d71c1df227587189315d3e6faff1bb4306e61b0c530eb`. They
  test a conditional string search, signed char masking and packed pointer
  access, and are GPL 3.0 or later, like GCC.
- Everything else here was written for this simulator.

These programs only run on the simulator, so they can't show timing,
interrupts, peripherals, the radio, sleep or how a real JN5169 behaves. Their
expected results are fixed, so they can catch some simulator mistakes. But
comparing the two compilers' programs on the same simulator can miss a mistake
that affects both.
