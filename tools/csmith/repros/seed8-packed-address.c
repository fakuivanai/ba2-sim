/* Reduced alignment prerequisite from Csmith seed8, generator commit
 * 0cdc710315cfee9035e22ef4363ca479270d1934. The original input is retained
 * by the campaign; this is a diagnostic negative example, not an execute test
 * whose post-store value has a defined expectation. Csmith's source is at
 * https://github.com/csmith-project/csmith/tree/0cdc710315cfee9035e22ef4363ca479270d1934
 */
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

#pragma pack(push, 1)
struct S0 {
    uint8_t f0;
    volatile uint16_t f1;
    uint32_t f2;
    volatile int64_t f3;
    int32_t f4;
    volatile int64_t f5;
    int16_t f6;
};

struct Container {
    uint8_t prefix;
    struct S0 items[3];
};
#pragma pack(pop)

static struct Container object __attribute__((aligned(8)));

static __attribute__((noinline)) void store(uint32_t *pointer)
{
    *pointer = UINT32_C(0xffff0023);
}

int main(void)
{
    uint32_t *pointer = &object.items[1].f2;

    fprintf(stderr, "size=%u field=%u required_alignment=%u address_mod=%u\n",
        (unsigned)sizeof(struct S0), (unsigned)offsetof(struct S0, f2),
        (unsigned)__alignof__(uint32_t),
        (unsigned)((uintptr_t)pointer % __alignof__(uint32_t)));
#ifndef MEASURE_ONLY
    store(pointer);
#endif
    return 0;
}
