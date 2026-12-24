#ifndef EASSERT_H
#define EASSERT_H

#include <stdbool.h>

#define eassert(cond)               eassert_func(cond, __FILE__, __func__, __LINE__)

void eassert_func(bool condition, const char* file, const char* func, int line);

#endif
