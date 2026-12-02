/* Adapted from BA2 GCC tests/abi/abi-probes.h at commit eedb24c31540be18cf1ae08b03602b4046685252: https://github.com/fakuivanai/ba2-gcc/blob/eedb24c31540be18cf1ae08b03602b4046685252/tests/abi/abi-probes.h */
#ifndef ABI_PROBES_H
#define ABI_PROBES_H

/* Original test inputs for comparing the vendor ABI and the maintained port. */
typedef unsigned char abi_u8;
typedef signed char abi_s8;
typedef unsigned short abi_u16;
typedef signed short abi_s16;
typedef unsigned int abi_u32;
typedef unsigned long long abi_u64;

enum abi_small_enum {
    abi_zero = 0,
    abi_byte = 255
};

enum abi_signed_enum {
    abi_negative = -1,
    abi_positive = 127
};

enum abi_wide_enum {
    abi_word = 256
};

struct abi_s3 {
    abi_u8 value[3];
};

struct abi_s5 {
    abi_u8 value[5];
};

struct abi_s8 {
    abi_u32 first;
    abi_u32 second;
};

struct abi_s9 {
    abi_u8 value[9];
};

struct abi_layout {
    abi_u8 first;
    abi_u64 wide;
    enum abi_small_enum small;
    enum abi_signed_enum signed_value;
    enum abi_wide_enum half;
    abi_u8 last;
};

struct abi_packed {
    abi_u8 first;
    abi_u64 wide;
    abi_u16 last;
} __attribute__((packed));

struct abi_bits {
    unsigned int first : 3;
    unsigned int second : 6;
    unsigned char third : 5;
    abi_u8 tail;
};

abi_u32 abi_narrow(abi_s8, abi_u8, abi_s16, abi_u16, enum abi_signed_enum);
abi_u64 abi_split(abi_u32, abi_u32, abi_u32, abi_u32, abi_u32, abi_u64, abi_u32);
abi_u64 abi_odd_pair(abi_u32, abi_u64, abi_u32);
struct abi_s3 abi_return3(struct abi_s3);
struct abi_s5 abi_return5(struct abi_s5);
struct abi_s8 abi_return8(struct abi_s8);
struct abi_s9 abi_return9(struct abi_s9);
abi_u64 abi_variadic(abi_u32, ...);
abi_u64 abi_variadic5(abi_u32, abi_u32, abi_u32, abi_u32, abi_u32, ...);
abi_u32 abi_boundary(abi_u32, abi_u32, abi_u32, abi_u32, abi_u32,
                    struct abi_s8, abi_u32);
abi_u32 abi_stackstruct(struct abi_s9) __attribute__((stackstruct));
abi_u32 abi_execute(void);

#endif
