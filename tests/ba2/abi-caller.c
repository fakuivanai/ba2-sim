/* Adapted from BA2 GCC tests/abi/abi-caller.c at commit eedb24c31540be18cf1ae08b03602b4046685252: https://github.com/fakuivanai/ba2-gcc/blob/eedb24c31540be18cf1ae08b03602b4046685252/tests/abi/abi-caller.c */
#include "abi-probes.h"

/* Return zero on success, otherwise the first failed ABI case. */
abi_u32 abi_execute(void)
{
    const abi_u64 wide = 0x1122334455667788ULL;
    struct abi_s3 a3 = {{0x12, 0x34, 0x56}};
    struct abi_s5 a5 = {{0x12, 0x34, 0x56, 0x78, 0x9a}};
    struct abi_s8 a8 = {0x12345678, 0x9abcdef0};
    struct abi_s9 a9 = {{1, 2, 3, 4, 5, 6, 7, 8, 9}};
    struct abi_s3 b3;
    struct abi_s5 b5;
    struct abi_s8 b8;
    struct abi_s9 b9;
    abi_u32 index;

    if (abi_narrow(-127, 254, -32767, 65534, abi_negative) != 31) {
        return 1;
    }
    if (abi_split(1, 2, 3, 4, 5, wide, 17) != (wide ^ ((abi_u64)15 << 32) ^ 17)) {
        return 2;
    }
    if (abi_odd_pair(7, wide, 13) != (wide ^ ((abi_u64)7 << 32) ^ 13)) {
        return 3;
    }
    b3 = abi_return3(a3);
    for (index = 0; index < 3; ++index) {
        if (b3.value[index] != a3.value[index]) {
            return 4;
        }
    }
    b5 = abi_return5(a5);
    for (index = 0; index < 5; ++index) {
        if (b5.value[index] != a5.value[index]) {
            return 5;
        }
    }
    b8 = abi_return8(a8);
    if (b8.first != a8.first || b8.second != a8.second) {
        return 6;
    }
    b9 = abi_return9(a9);
    for (index = 0; index < 9; ++index) {
        if (b9.value[index] != a9.value[index]) {
            return 7;
        }
    }
    if (abi_variadic(6, 1U, 2U, 3U, 4U, 5U, 6U, wide) != (wide ^ 21)) {
        return 8;
    }
    if (abi_variadic5(1, 2, 3, 4, 5, wide, 17U) !=
        (wide ^ ((abi_u64)15 << 32) ^ 17)) {
        return 9;
    }
    if (abi_boundary(1, 2, 3, 4, 5, a8, 17) != (32U + a8.first + a8.second)) {
        return 10;
    }
    if (abi_stackstruct(a9) != 45) {
        return 11;
    }
    return 0;
}
