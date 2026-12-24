#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>

#include "eassert.h"

void eassert_func(bool condition, const char* file, const char* func, int line) {
    if (!condition) {
        fprintf(stderr, "Assert failed! (%s:%d [%s])\n", file, line, func);
        exit(1);
    }
}