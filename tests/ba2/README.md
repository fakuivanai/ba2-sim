# Compiler execution fixtures

`tools/check-ba2-compilers.py` compiles and runs these tests with the pinned
vendor compiler first, then the modern compiler, at O0, Os and O2. Pass
`--lto` to add slim LTO for both compilers. The small support runtime remains native,
as ordinary libc does, so late generated memcpy calls retain an external
definition. `--build-only` prepares the ELFs without claiming execution.
`--case NAME` and `--optimization Os` select focused reruns.
`--lto --lto-only --compiler old` adds legacy LTO controls without rebuilding
native or modern cases.

```sh
python3 tools/check-ba2-compilers.py --old "$VENDOR_TOOLCHAIN" \
    --new "$MODERN_TOOLCHAIN" --simulator "$SIMULATOR" \
    --output "$TEST_OUTPUT" --lto
```

Keep TEST_OUTPUT outside the source repository. Commands, compiler assembly,
ELFs, disassembly, link maps and simulator JSON are retained there. A passing
case must report status `exit` and exit code zero. Faults, instruction limits,
nonzero exits and build failures remain explicit in results.json.

The test selection covers fixed arithmetic vectors, signed and unsigned
64-bit division/remainder/multiplication/shifts, software float and double,
packed/volatile accesses, branches, indirect calls, recursion, variadic calls,
structure returns, split arguments, and preserved r10-r15. Two cross-compiler
caller/callee combinations run at each native optimization level. Arithmetic
expected constants were computed with host Python integer arithmetic, not with
the compiler under test. Floating expectations are exactly representable values.

`vendor-crt` is separate. It links the vendor's unchanged crt0 object and C
library against a small main and empty _init/_fini functions. It writes four
bytes through the vendor _write implementation and exits through the original
startup. This checks vendor startup and semihosting compatibility in the model.
It remains native even when the optional LTO selection is enabled.
`vendor-printf` separately exercises actual vendor printf integer/string
formatting and checks its return count against the expected seventeen bytes.

start.S invokes main and exits through b.nop1. link.ld uses flash
0x00080000..0x00100000 and RAM0x04000000..0x04008000. The simulator initializes
SP at the RAM end; the vendor crt0 independently initializes it from _stack.
The ELF loader supplies initialized data and zeroes BSS in this execution model.
The linker reserves the upper half of RAM for the stack via vendor newlib's
_heap_limit symbol; its default 64 KiB stack reservation exceeds this RAM size.

## Provenance

The ABI fixtures are from the BA2 GCC port tests/abi at commit
dae08b1645819b8fd8c13fe4ed8fba5b05fe653f. They were originally written for this
compiler-port task. The remaining local test inputs and driver were written for
this simulator task.

The three files in gcc/ retain unmodified test bodies from GCC15.3.0's
gcc.c-torture/execute suite. Each has its upstream source URL. The GCC archive
SHA256 is fa59c1beef8995f27c4d71c1df227587189315d3e6faff1bb4306e61b0c530eb.
They cover conditional string search, signed-char masking, and packed pointer
access. This is a small selection, not a full GCC testsuite run. GCC sources
are under GPL3-or-later; the repository COPYING retains that license.

These results exercise a functional simulator. They cannot establish timing,
interrupt, peripheral, radio, retained-sleep or physical JN5169 behavior. Vendor
and modern binaries executing the same model are useful controls; they are not
an independent hardware oracle for that model's instruction semantics.

## External upstream selection

`--gcc-tests-source PATH --case suite --optimization Os --lto
--max-steps 100000000` runs the
forty files pinned by gcc-selection.json, old compiler before new in each
native/LTO mode. PATH is GCC15.3's gcc.c-torture/execute directory. Every file
must match its recorded SHA256 before any test runs. The bodies stay external
and unchanged. Each case is also selectable as `--case suite-arith-1`, etc.
The required language mode is recorded per file (bitops-1 needs C99 declarations); GCC4.7 uses GNU99
for tests annotated GNU11/GNU17 because it cannot accept those mode names.
The exact commands retain the chosen mode. External tests use hosted main
semantics, including the C99 implicit zero return. Vendor libc/libm provide ordinary
runtime dependencies. Build failures, execution limits and unsupported
instructions remain explicit results. The 64-bit randomized arithmetic test
needs roughly 23 to 38 million instructions in the tested compiler outputs.
