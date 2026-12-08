#ifndef LIB_H
#define LIB_H

/*
    Basic library functions
*/
#include <stdint.h>

static void text_cat(char *d, const char *s);

void int_text(int32_t v, char *b);

void FloatToString(char* buffer, float value);

int WrapIndex(int v, int n);

#endif