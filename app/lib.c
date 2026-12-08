#include "lib.h"


static void text_cat(char *d, const char *s)
{
    while (*d)
        d++;
    while (*s)
        *d++ = *s++;
    *d = 0;
}

void int_text(int32_t v, char *b)     /* signed, no padding */
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do
        t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0)
        *b++ = '-';
    while (n)
        *b++ = t[--n];
    *b = 0;
}

void FloatToString(char* buffer, float value)
{
    int integerPart = (int)value;
    int decimalPart = (int)((value - integerPart) * 100.0f + 0.5f);

    if (decimalPart >= 100)
    {
        integerPart += (value >= 0.0f) ? 1 : -1;
        decimalPart = 0;
    }

    char* p = buffer;

    if (value < 0.0f)
    {
        *p++ = '-';
        integerPart = -integerPart;
    }

    // Integer part
    char temp[16];
    int count = 0;

    do
    {
        temp[count++] = '0' + (integerPart % 10);
        integerPart /= 10;
    } while (integerPart > 0);

    while (count > 0)
        *p++ = temp[--count];

    // Decimal separator
    *p++ = '.';

    // Two decimal digits
    *p++ = '0' + (decimalPart / 10);
    *p++ = '0' + (decimalPart % 10);

    *p = '\0';
}

int WrapIndex(int v, int n)
{
    v %= n;
    return v < 0 ? v + n : v;
}
