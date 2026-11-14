# Packed-member alignment prerequisite

`seed8-packed-address.c` is a diagnostic negative example reduced from the
original Csmith seed8 population. It isolates the original packed S0 layout,
whose size is29 and f2 offset is3. Taking the address of such a field as a
`uint32_t*` loses its packed-member access semantics; the pointed-to address
must satisfy the ordinary four-byte integer alignment before dereferencing it.

The diagnostic deliberately places that field at an address congruent to1
modulo4. Host alignment sanitization reports the misaligned store:

```sh
cc -O0 -g -fsanitize=alignment -fno-sanitize-recover=alignment \
  tools/csmith/repros/seed8-packed-address.c -o "$BUILD_OUTPUT/alignment"
"$BUILD_OUTPUT/alignment"
```

It is not a test with a defined expected value after the store. Compile with
`-DMEASURE_ONLY` to report the layout and pointer alignment without executing
the invalid access.

The original, uninstrumented seed8 native O2 ELF placed g_137 at0x04000281;
g_137[1][0].f2 therefore has address0x040002a1. Its word store at PC0x00081241
encodes the aligned absolute address0x040002a0. The same source's old LTO ELF
placed g_137 at0x04000658, making that field naturally aligned. Raw global-memory
dumps show the resulting neighboring-field corruption only in the native case.
These are retained as alignment-sensitive workload observations, not relabeled
as a passing compiler test or as a demonstrated BA2 emulator defect.

At the pinned generator commit, `packed_struct(true)` is the default in
`src/CGOptions.cpp`. `src/VariableSelector.cpp` only avoids packed-field
addresses as part of the broader `--ccomp` policy. There is no separate exposed
switch to retain packed structures while preventing all escaped packed-member
addresses. The strict-alignment campaign therefore uses `--no-packed-struct`;
direct packed-access coverage remains in the simulator vectors and GCC suite.

Generator source:
https://github.com/csmith-project/csmith/tree/0cdc710315cfee9035e22ef4363ca479270d1934
