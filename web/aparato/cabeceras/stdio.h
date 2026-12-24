#ifndef MINI_STDIO
#define MINI_STDIO
#include "stddef_.h"
typedef struct { int nada; } FILE;
#define stderr ((FILE *)0)
#define stdout ((FILE *)0)
int snprintf(char *, size_t, const char *, ...) __attribute__((format(printf, 3, 4)));
// En el navegador no hay ficheros ni terminal.
#define printf(...) ((void)0)
#define fprintf(...) ((void)0)
#define fopen(a, b) ((FILE *)0)
#define fread(a, b, c, d) ((size_t)0)
#define fclose(f) ((void)(f))
#endif
