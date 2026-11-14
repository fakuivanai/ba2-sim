typedef unsigned int u32;
typedef unsigned long long u64;
typedef long long s64;

volatile u32 words[] = {0xffffffffU, 0x80000001U, 0x12345678U, 37U};
volatile u64 wide[] = {0x1122334455667788ULL, 0xfedcba9876543210ULL, 37ULL};
volatile s64 signed_wide = -0x1122334455667788LL;

int main(void)
{
    u32 a = words[0];
    u32 b = words[1];
    u32 c = words[2];
    u32 n = words[3];
    u64 x = wide[0];
    u64 y = wide[1];
    u64 d = wide[2];

    if (a + b != 0x80000000U) {
        return 1;
    }
    if ((c << 7 | c >> 25) != 0x1a2b3c09U) {
        return 2;
    }
    if (c / n != 8254591U || c % n != 29U) {
        return 3;
    }
    if ((int)b >> 5 != -67108864) {
        return 4;
    }
    if (x + y != 0x0ffeeddccbbaa998ULL) {
        return 5;
    }
    if (y - x != 0xedba875420edba88ULL) {
        return 6;
    }
    if (x * d != 0x79f168e057cf46a8ULL) {
        return 7;
    }
    if (y / d != 0x06e35efd33a16923ULL || y % d != 1ULL) {
        return 8;
    }
    if (signed_wide / (s64)d != -33367719363148879LL) {
        return 9;
    }
    if (signed_wide % (s64)d != -29LL) {
        return 10;
    }
    if ((x << 37) != 0xaccef10000000000ULL || (x >> 37) != 0x89119aULL) {
        return 11;
    }
    return 0;
}
