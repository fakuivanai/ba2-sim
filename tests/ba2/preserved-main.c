extern unsigned check_preserved(void);

volatile unsigned preserve_inputs[12] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12};

unsigned __attribute__((noinline)) preserve_step(unsigned value)
{
    return value * 3U + 7U;
}

int main(void)
{
    return (int)check_preserved();
}
