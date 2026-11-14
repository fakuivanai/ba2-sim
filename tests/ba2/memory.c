typedef unsigned int u32;

struct record {
    unsigned char tag;
    u32 word;
    unsigned short half;
} __attribute__((packed));

volatile struct record device;
volatile u32 samples[17];

int main(void)
{
    struct record value = {0xa5, 0x12345678U, 0x9abc};
    struct record copy;
    unsigned i;
    u32 sum = 0;

    device = value;
    copy = device;
    if (copy.tag != 0xa5 || copy.word != 0x12345678U || copy.half != 0x9abc) {
        return 1;
    }
    if (((volatile unsigned char *)&device)[1] != 0x12 ||
        ((volatile unsigned char *)&device)[4] != 0x78) {
        return 2;
    }
    for (i = 0; i < 17; ++i) {
        samples[i] = i * 37U + 11U;
    }
    for (i = 0; i < 17; ++i) {
        sum += samples[i];
    }
    if (sum != 5219U) {
        return 3;
    }
    return 0;
}
