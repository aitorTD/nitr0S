#ifndef NITR0S_WASM_STDLIB_H
#define NITR0S_WASM_STDLIB_H
#include <stddef.h>
unsigned long long strtoull(const char *s, char **fin, int base);
long long strtoll(const char *s, char **fin, int base);
#endif
