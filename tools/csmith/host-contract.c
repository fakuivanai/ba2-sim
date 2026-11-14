/* Integer-model prerequisite for an independent Linux ILP32 Csmith reference. */
#include <limits.h>
#include <stdint.h>
#include <stdio.h>

_Static_assert(CHAR_BIT == 8, "Csmith campaign requires eight-bit bytes");
_Static_assert(sizeof(short) == 2, "Csmith campaign requires sixteen-bit short");
_Static_assert(sizeof(int) == 4 && sizeof(long) == 4, "Csmith campaign requires ILP32 integers");
_Static_assert(sizeof(void *) == 4 && sizeof(long long) == 8, "Csmith campaign requires ILP32 pointers and 64-bit long long");
_Static_assert(sizeof(uint32_t) == 4 && sizeof(uint64_t) == 8, "Csmith checksum widths");
_Static_assert((char)-1 < 0, "match the BA2 signed-char default");

int main(void)
{
    printf("char_bits=%u short=%u int=%u long=%u pointer=%u longlong=%u int64_alignment=%u\n",
        (unsigned)CHAR_BIT, (unsigned)sizeof(short), (unsigned)sizeof(int),
        (unsigned)sizeof(long), (unsigned)sizeof(void *),
        (unsigned)sizeof(long long), (unsigned)__alignof__(int64_t));
    return 0;
}
