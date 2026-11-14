/* Exercise unchanged vendor crt0/libc stdio and semihosting, without float formatting. */
#include <stdio.h>

void _init(void)
{
}

void _fini(void)
{
}

int main(void)
{
    int count = printf("BA2: %d %u %x %s\n", -7, 42U, 0x2aU, "ok");

    return count == 17 ? 0 : 72;
}
