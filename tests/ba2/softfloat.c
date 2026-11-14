volatile float floats[] = {1.5f, -2.25f, 12.0f, 4.0f};
volatile double doubles[] = {12.5, 0.75, -7.0, 4.0};
volatile unsigned numerator = 12345U;

int main(void)
{
    float a = floats[0];
    float b = floats[1];
    float c = floats[2];
    float d = floats[3];
    double x = doubles[0];
    double y = doubles[1];
    double z = doubles[2];
    double w = doubles[3];

    if (a + b != -0.75f || a * b != -3.375f || c / d != 3.0f) {
        return 1;
    }
    if ((int)b != -2 || (unsigned)c != 12U) {
        return 2;
    }
    if (x + y != 13.25 || x - z != 19.5 || z * w != -28.0) {
        return 3;
    }
    if (x / w != 3.125 || !(z < x) || x == z) {
        return 4;
    }
    if ((double)a != 1.5 || (float)y != 0.75f) {
        return 5;
    }
    if ((unsigned)(double)numerator != 12345U) {
        return 6;
    }
    return 0;
}
