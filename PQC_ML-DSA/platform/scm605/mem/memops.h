#ifndef MEMOPS_H
#define MEMOPS_H

#include <stddef.h>
#include <stdint.h>

#define USE_SYSTEM_STDLIB
#ifndef USE_SYSTEM_STDLIB

#ifdef memcpy
#undef memcpy
#endif
#ifdef memset
#undef memset
#endif

void* memcpy(void* dest, const void* src, size_t size);
void* memset(void* dest, int value, size_t size);

#endif // USE_SYSTEM_STDLIB

#endif // MEMOPS_H
