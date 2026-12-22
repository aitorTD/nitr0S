// Cabeceras mínimas para la compilación a WebAssembly, donde no hay libc.
// Declaran EXACTAMENTE lo que el núcleo usa: si un día usa algo más, el
// enlazador lo dirá en vez de arrastrarlo en silencio.
#ifndef NITR0S_WASM_STRING_H
#define NITR0S_WASM_STRING_H
#include <stddef.h>
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *h, const char *n);
#endif
