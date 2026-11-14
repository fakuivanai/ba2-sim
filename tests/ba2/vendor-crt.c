/* Keep the vendor crt0 and libc unmodified for this separate compatibility test. */
extern int _write(int descriptor, const void *buffer, unsigned length);

void _init(void)
{
}

void _fini(void)
{
}

int main(void)
{
    static const char message[] = "BA2\n";

    return _write(1, message, 4) == 4 ? 0 : 71;
}
