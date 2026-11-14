extern volatile unsigned preserve_inputs[12];
extern unsigned preserve_step(unsigned value);

unsigned __attribute__((noinline)) abi_preserve_target(void)
{
    unsigned values[12];
    unsigned i;
    unsigned result = 0;

    for (i = 0; i < 12; ++i) {
        values[i] = preserve_inputs[i];
    }
    for (i = 0; i < 12; ++i) {
        result += preserve_step(values[i]);
    }
    return result;
}
