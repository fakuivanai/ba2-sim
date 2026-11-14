volatile unsigned values[] = {0, 1, 5, 17, 255, 1234567};

static unsigned __attribute__((noinline)) choose(unsigned value)
{
    switch (value) {
    case 0:
        return 3;
    case 1:
        return 7;
    case 5:
        return 11;
    case 17:
        return 19;
    case 255:
        return 23;
    default:
        return value ^ 0x5a5aU;
    }
}

static unsigned __attribute__((noinline)) factorial(unsigned value)
{
    return value < 2 ? 1 : value * factorial(value - 1);
}

int main(void)
{
    unsigned (*function)(unsigned) = choose;
    unsigned i;
    unsigned result = 0;

    for (i = 0; i < 6; ++i) {
        result += function(values[i]);
    }
    if (result != 1215772U) {
        return 1;
    }
    if (factorial(values[2]) != 120U) {
        return 2;
    }
    return 0;
}
