// Capa mínima de biblioteca estándar para la compilación a WebAssembly.
//
// El navegador no trae libc, y el núcleo usa un puñado de funciones de
// <string.h> y un snprintf. Esto es ese puñado, y nada más: unas 150 líneas
// frente a los 50 MB de instalar Emscripten.
//
// Que haga falta tan poco NO es suerte: es la consecuencia de que el núcleo no
// toque el sistema operativo. No abre ficheros, no reserva memoria, no mira el
// reloj por su cuenta. Todo eso entra por la costura, que aquí la pone el
// navegador en vez del simulador o el aparato.
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

void *memset(void *d, int c, size_t n) {
    unsigned char *p = d;
    while (n--) *p++ = (unsigned char)c;
    return d;
}

void *memcpy(void *d, const void *s, size_t n) {
    unsigned char *a = d;
    const unsigned char *b = s;
    while (n--) *a++ = *b++;
    return d;
}

void *memmove(void *d, const void *s, size_t n) {
    unsigned char *a = d;
    const unsigned char *b = s;
    if (a < b) {
        while (n--) *a++ = *b++;
    } else {
        a += n;
        b += n;
        while (n--) *--a = *--b;
    }
    return d;
}

int memcmp(const void *a, const void *b, size_t n) {
    const unsigned char *x = a, *y = b;
    while (n--) {
        if (*x != *y) return *x - *y;
        x++;
        y++;
    }
    return 0;
}

size_t strlen(const char *s) {
    const char *p = s;
    while (*p) p++;
    return (size_t)(p - s);
}

int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return (unsigned char)*a - (unsigned char)*b;
}

char *strchr(const char *s, int c) {
    for (; *s; s++)
        if (*s == (char)c) return (char *)s;
    return c == 0 ? (char *)s : 0;
}

char *strrchr(const char *s, int c) {
    const char *u = NULL;
    for (;; s++) {
        if (*s == (char)c) u = s;
        if (!*s) return (char *)u;
    }
}

char *strstr(const char *h, const char *n) {
    if (!*n) return (char *)h;
    for (; *h; h++) {
        const char *a = h, *b = n;
        while (*a && *b && *a == *b) {
            a++;
            b++;
        }
        if (!*b) return (char *)h;
    }
    return 0;
}

// --- snprintf ----------------------------------------------------------------
//
// Solo los formatos que el núcleo usa de verdad: %s %c %d %u %x con sus
// variantes de ancho y de longitud. Ni coma flotante ni nada que no haga falta,
// porque cada formato que no se usa es código que no se puede probar.

typedef struct {
    char *buf;
    size_t cap;
    size_t n;  // cuántos se habrían escrito, como manda snprintf
} sal_t;

static void sal_c(sal_t *s, char c) {
    if (s->n + 1 < s->cap) s->buf[s->n] = c;
    s->n++;
}

static void sal_s(sal_t *s, const char *p) {
    while (*p) sal_c(s, *p++);
}

static void sal_u(sal_t *s, unsigned long long v, int base, int mayus, int ancho, int ceros) {
    char tmp[24];
    int i = 0;
    const char *d = mayus ? "0123456789ABCDEF" : "0123456789abcdef";
    if (v == 0) tmp[i++] = '0';
    while (v) {
        tmp[i++] = d[v % (unsigned)base];
        v /= (unsigned)base;
    }
    for (int k = i; k < ancho; k++) sal_c(s, ceros ? '0' : ' ');
    while (i) sal_c(s, tmp[--i]);
}

int vsnprintf(char *buf, size_t cap, const char *fmt, va_list ap) {
    sal_t s = {buf, cap, 0};
    for (; *fmt; fmt++) {
        if (*fmt != '%') {
            sal_c(&s, *fmt);
            continue;
        }
        fmt++;
        int ceros = 0, ancho = 0, largo = 0;
        if (*fmt == '-') fmt++;  // alineación a la izquierda: se ignora
        if (*fmt == '0') {
            ceros = 1;
            fmt++;
        }
        while (*fmt >= '0' && *fmt <= '9') ancho = ancho * 10 + (*fmt++ - '0');
        while (*fmt == 'l' || *fmt == 'z' || *fmt == 'h') {
            if (*fmt == 'l') largo++;
            fmt++;
        }
        switch (*fmt) {
            case 's': {
                const char *p = va_arg(ap, const char *);
                sal_s(&s, p ? p : "(nulo)");
                break;
            }
            case 'c': sal_c(&s, (char)va_arg(ap, int)); break;
            case 'd': {
                long long v = largo ? va_arg(ap, long long) : va_arg(ap, int);
                if (v < 0) {
                    sal_c(&s, '-');
                    v = -v;
                }
                sal_u(&s, (unsigned long long)v, 10, 0, ancho, ceros);
                break;
            }
            case 'u': {
                unsigned long long v = largo ? va_arg(ap, unsigned long long)
                                             : va_arg(ap, unsigned int);
                sal_u(&s, v, 10, 0, ancho, ceros);
                break;
            }
            case 'x':
            case 'X': {
                unsigned long long v = largo ? va_arg(ap, unsigned long long)
                                             : va_arg(ap, unsigned int);
                sal_u(&s, v, 16, *fmt == 'X', ancho, ceros);
                break;
            }
            case '%': sal_c(&s, '%'); break;
            default: sal_c(&s, '%'); sal_c(&s, *fmt); break;
        }
    }
    if (s.cap) s.buf[s.n < s.cap ? s.n : s.cap - 1] = 0;
    return (int)s.n;
}

int snprintf(char *buf, size_t cap, const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, cap, fmt, ap);
    va_end(ap);
    return n;
}

// --- strtoull y strtoll ------------------------------------------------------
// Los usa sinc.c para leer la hora del servidor de un 401 y el último
// envelope_seq de un 409. Solo base 10, que es lo único que se le pasa.

unsigned long long strtoull(const char *s, char **fin, int base) {
    unsigned long long v = 0;
    while (*s == ' ' || *s == '\t') s++;
    if (base == 0) base = 10;
    while (*s >= '0' && *s <= '9') v = v * (unsigned)base + (unsigned long long)(*s++ - '0');
    if (fin) *fin = (char *)s;
    return v;
}

long long strtoll(const char *s, char **fin, int base) {
    while (*s == ' ' || *s == '\t') s++;
    int neg = 0;
    if (*s == '-') {
        neg = 1;
        s++;
    } else if (*s == '+') {
        s++;
    }
    unsigned long long v = strtoull(s, fin, base);
    return neg ? -(long long)v : (long long)v;
}
