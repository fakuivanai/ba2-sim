/* Adapted from BA2 GCC tests/abi/abi-functions.c at commit eedb24c31540be18cf1ae08b03602b4046685252: https://github.com/fakuivanai/ba2-gcc/blob/eedb24c31540be18cf1ae08b03602b4046685252/tests/abi/abi-functions.c */
#include "abi-probes.h"

abi_u32 abi_narrow(abi_s8 a, abi_u8 b, abi_s16 c, abi_u16 d, enum abi_signed_enum e)
{
    return (a == -127) + ((b == 254) << 1) + ((c == -32767) << 2)
        + ((d == 65534) << 3) + ((e == abi_negative) << 4);
}

abi_u64 abi_split(abi_u32 a, abi_u32 b, abi_u32 c, abi_u32 d, abi_u32 e,
                 abi_u64 wide, abi_u32 tail)
{
    return wide ^ ((abi_u64)(a + b + c + d + e) << 32) ^ tail;
}

abi_u64 abi_odd_pair(abi_u32 first, abi_u64 wide, abi_u32 last)
{
    return wide ^ ((abi_u64)first << 32) ^ last;
}

struct abi_s3 abi_return3(struct abi_s3 value)
{
    return value;
}

struct abi_s5 abi_return5(struct abi_s5 value)
{
    return value;
}

struct abi_s8 abi_return8(struct abi_s8 value)
{
    return value;
}

struct abi_s9 abi_return9(struct abi_s9 value)
{
    return value;
}

abi_u64 abi_variadic(abi_u32 count, ...)
{
    __builtin_va_list arguments;
    abi_u32 index;
    abi_u64 sum = 0;

    __builtin_va_start(arguments, count);
    for (index = 0; index < count; ++index) {
        sum += __builtin_va_arg(arguments, abi_u32);
    }
    sum ^= __builtin_va_arg(arguments, abi_u64);
    __builtin_va_end(arguments);
    return sum;
}

abi_u64 abi_variadic5(abi_u32 a, abi_u32 b, abi_u32 c, abi_u32 d, abi_u32 e, ...)
{
    __builtin_va_list arguments;
    abi_u64 wide;

    __builtin_va_start(arguments, e);
    wide = __builtin_va_arg(arguments, abi_u64);
    wide ^= __builtin_va_arg(arguments, abi_u32);
    __builtin_va_end(arguments);
    return wide ^ ((abi_u64)(a + b + c + d + e) << 32);
}

abi_u32 abi_boundary(abi_u32 a, abi_u32 b, abi_u32 c, abi_u32 d, abi_u32 e,
                    struct abi_s8 pair, abi_u32 tail)
{
    return a + b + c + d + e + pair.first + pair.second + tail;
}

abi_u32 abi_stackstruct(struct abi_s9 value)
{
    abi_u32 index;
    abi_u32 sum = 0;

    for (index = 0; index < sizeof(value.value); ++index) {
        sum += value.value[index];
    }
    return sum;
}
