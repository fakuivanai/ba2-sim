/* Small freestanding runtime used only by compiler execution tests. */
typedef __SIZE_TYPE__ size_type;

void *memcpy(void *destination, const void *source, size_type length)
{
    unsigned char *out = destination;
    const unsigned char *in = source;
    size_type i;

    for (i = 0; i < length; ++i) {
        out[i] = in[i];
    }
    return destination;
}

void *memset(void *destination, int value, size_type length)
{
    unsigned char *out = destination;
    size_type i;

    for (i = 0; i < length; ++i) {
        out[i] = (unsigned char)value;
    }
    return destination;
}

char *strchr(const char *text, int value)
{
    for (;;) {
        if (*text == (char)value) {
            return (char *)text;
        }
        if (!*text) {
            return 0;
        }
        ++text;
    }
}

void exit(int status) __attribute__((noreturn));

void exit(int status)
{
    register int result __asm__("r3") = status;

    __asm__ volatile ("b.nop 1" : : "r"(result) : "memory");
    for (;;) {
    }
}

void abort(void) __attribute__((noreturn));

void abort(void)
{
    exit(93);
}
