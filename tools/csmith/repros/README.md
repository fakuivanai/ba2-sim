# Packed member alignment

`seed8-packed-address.c` is reduced from seed 8 of the `portable` Csmith
profile. It is an example of what that profile can generate, not a test with
an expected result.

The program has the original packed structure `S0`, 29 bytes long with member
`f2` at offset 3. Taking the address of `f2` as a `uint32_t *` drops the
packed access rules, so the address in that pointer must be four byte aligned
before the program reads or writes through it. The program deliberately puts
the member at an address that is 1 more than a multiple of 4. The host's
alignment sanitizer reports the store:

```sh
cc -O0 -g -fsanitize=alignment -fno-sanitize-recover=alignment \
  tools/csmith/repros/seed8-packed-address.c -o "$BUILD_OUTPUT/alignment"
"$BUILD_OUTPUT/alignment"
```

With `-DMEASURE_ONLY` it still takes the misaligned pointer on purpose, but
only prints the layout and the pointer's alignment, without the invalid store.

In the original seed 8 program, built natively at `-O2` for BA2, `g_137` was
at `0x04000281`, so `g_137[1][0].f2` was at `0x040002a1`. The word store at
`0x00081241` encodes the aligned address `0x040002a0`, and the memory dumps
show the neighboring member overwritten. The vendor compiler's LTO build put
`g_137` at `0x04000658`, where the member is aligned, and its dumps showed no
neighboring member overwritten. These results are kept as an example of
alignment sensitive code, not counted as a compiler pass or as a simulator
bug.

At the pinned Csmith commit, packed structures are on by default
(`src/CGOptions.cpp`), and `src/VariableSelector.cpp` avoids taking the
address of packed members only as part of the broader `--ccomp` mode. No
option keeps both packed structures and pointers while stopping packed
members' addresses from escaping; `--no-pointers` stops all of Csmith's random
pointers, not just these. So the aligned profile passes `--no-packed-struct`.
Packed accesses are still covered by the simulator's instruction vectors and
the GCC test suite.

Csmith source:
https://github.com/csmith-project/csmith/tree/0cdc710315cfee9035e22ef4363ca479270d1934
