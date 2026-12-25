// Lo poco de la biblioteca de C que usa el núcleo, para compilarlo sin ninguna.
// El navegador pone el reloj, ya en hora local: por eso local y UTC son aquí lo mismo.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

__attribute__((import_module("env"), import_name("ahora_ms"))) double js_ahora_ms(void);

void *memcpy(void *d, const void *s, size_t n) {
    char *a = d; const char *b = s;
    while (n--) *a++ = *b++;
    return d;
}
void *memmove(void *d, const void *s, size_t n) {
    char *a = d; const char *b = s;
    if (a < b) while (n--) *a++ = *b++;
    else while (n--) a[n] = b[n];
    return d;
}
void *memset(void *d, int c, size_t n) {
    char *a = d;
    while (n--) *a++ = (char)c;
    return d;
}
int memcmp(const void *x, const void *y, size_t n) {
    const unsigned char *a = x, *b = y;
    for (; n--; a++, b++) if (*a != *b) return *a - *b;
    return 0;
}
void *memchr(const void *x, int c, size_t n) {
    const unsigned char *a = x;
    for (; n--; a++) if (*a == (unsigned char)c) return (void *)a;
    return 0;
}
size_t strlen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
int strcmp(const char *a, const char *b) {
    while (*a && *a == *b) a++, b++;
    return (unsigned char)*a - (unsigned char)*b;
}
int strncmp(const char *a, const char *b, size_t n) {
    for (; n && *a && *a == *b; n--) a++, b++;
    return n ? (unsigned char)*a - (unsigned char)*b : 0;
}
char *strchr(const char *s, int c) {
    for (;; s++) { if (*s == (char)c) return (char *)s; if (!*s) return 0; }
}
char *strrchr(const char *s, int c) {
    const char *u = 0;
    for (;; s++) { if (*s == (char)c) u = s; if (!*s) return (char *)u; }
}
char *strstr(const char *a, const char *b) {
    const size_t n = strlen(b);
    for (;; a++) { if (!strncmp(a, b, n)) return (char *)a; if (!*a) return 0; }
}
char *strncat(char *d, const char *s, size_t n) {
    char *f = d + strlen(d);
    while (n-- && *s) *f++ = *s++;
    *f = 0;
    return d;
}
char *strncpy(char *d, const char *s, size_t n) {
    size_t i = 0;
    for (; i < n && s[i]; i++) d[i] = s[i];
    for (; i < n; i++) d[i] = 0;
    return d;
}
long long strtoll(const char *s, char **fin, int base) {
    long long v = 0; int neg = 0;
    (void)base;
    while (*s == ' ') s++;
    if (*s == '-') neg = 1, s++;
    while (*s >= '0' && *s <= '9') v = v * 10 + (*s++ - '0');
    if (fin) *fin = (char *)s;
    return neg ? -v : v;
}

// Los formatos que aparecen en el núcleo: %s %.*s %c %d %u %x, con ancho, ceros y l, ll o z.
int snprintf(char *d, size_t cap, const char *f, ...) {
    va_list va;
    size_t n = 0;
    va_start(va, f);
#define PON(c) do { if (n + 1 < cap) d[n] = (char)(c); n++; } while (0)
    for (; *f; f++) {
        if (*f != '%') { PON(*f); continue; }
        f++;
        int izq = 0, cero = 0, mas = 0, ancho = 0, prec = -1, largo = 0;
        for (;; f++) { if (*f == '-') izq = 1; else if (*f == '0') cero = 1; else if (*f == '+') mas = 1; else break; }
        if (*f == '*') { ancho = va_arg(va, int); f++; } else while (*f >= '0' && *f <= '9') ancho = ancho * 10 + *f++ - '0';
        if (*f == '.') { f++; prec = 0; if (*f == '*') { prec = va_arg(va, int); f++; } else while (*f >= '0' && *f <= '9') prec = prec * 10 + *f++ - '0'; }
        while (*f == 'l' || *f == 'z' || *f == 'h') { if (*f == 'l') largo++; f++; }
        char t[24]; const char *s = t; int k = 0; char signo = 0;
        if (*f == 's') {
            s = va_arg(va, const char *);
            if (!s) s = "";
            while ((prec < 0 || k < prec) && s[k]) k++;
            cero = 0;
        } else if (*f == 'c') { t[0] = (char)va_arg(va, int); k = 1; cero = 0; }
        else if (*f == '%') { PON('%'); continue; }
        else {
            unsigned long long v; const unsigned b = *f == 'x' || *f == 'X' ? 16 : 10;
            if (*f == 'd' || *f == 'i') {
                long long i = largo > 1 ? va_arg(va, long long) : va_arg(va, int);
                if (i < 0) signo = '-'; else if (mas) signo = '+';
                v = i < 0 ? 0ull - (unsigned long long)i : (unsigned long long)i;
            } else v = largo > 1 ? va_arg(va, unsigned long long) : va_arg(va, unsigned);
            int p = 24;
            do t[--p] = "0123456789abcdef"[v % b]; while (v /= b);
            s = t + p; k = 24 - p;
        }
        int hueco = ancho - k - (signo != 0);
        if (!izq && !cero) while (hueco-- > 0) PON(' ');
        if (signo) PON(signo);
        if (!izq && cero) while (hueco-- > 0) PON('0');
        for (int i = 0; i < k; i++) PON(s[i]);
        if (izq) while (hueco-- > 0) PON(' ');
    }
    if (cap) d[n < cap ? n : cap - 1] = 0;
    va_end(va);
    return (int)n;
}

time_t time(time_t *t) {
    const time_t s = (time_t)(js_ahora_ms() / 1000);
    if (t) *t = s;
    return s;
}
int clock_gettime(int c, struct timespec *t) {
    const double ms = js_ahora_ms();
    (void)c;
    t->tv_sec = (time_t)(ms / 1000);
    t->tv_nsec = (long)((ms - (double)t->tv_sec * 1000) * 1000000);
    return 0;
}
static long long dias_civil(int a, int m, int d) {
    a -= m <= 2;
    const int era = a / 400, y = a - era * 400, n = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    return era * 146097ll + y * 365 + y / 4 - y / 100 + n - 719468;
}
struct tm *gmtime_r(const time_t *t, struct tm *r) {
    const long long dias = *t / 86400, s = *t % 86400, z = dias + 719468, era = z / 146097;
    const int e = (int)(z - era * 146097), y = (e - e / 1460 + e / 36524 - e / 146096) / 365;
    const int n = e - (365 * y + y / 4 - y / 100), mp = (5 * n + 2) / 153;
    r->tm_mday = n - (153 * mp + 2) / 5 + 1;
    r->tm_mon = mp < 10 ? mp + 2 : mp - 10;
    r->tm_year = (int)(y + era * 400) + (r->tm_mon < 2) - 1900;
    r->tm_hour = (int)(s / 3600); r->tm_min = (int)(s / 60 % 60); r->tm_sec = (int)(s % 60);
    r->tm_wday = (int)((dias + 4) % 7);
    r->tm_yday = (int)(dias - dias_civil(r->tm_year + 1900, 1, 1));
    r->tm_isdst = 0;
    return r;
}
struct tm *localtime_r(const time_t *t, struct tm *r) { return gmtime_r(t, r); }
struct tm *gmtime(const time_t *t) { static struct tm r; return gmtime_r(t, &r); }
time_t timegm(struct tm *r) {
    return dias_civil(r->tm_year + 1900, r->tm_mon + 1, r->tm_mday) * 86400 + r->tm_hour * 3600 + r->tm_min * 60 + r->tm_sec;
}
time_t mktime(struct tm *r) { return timegm(r); }

// Lo que se pide es lo que se abre de lo comprimido (nucleo/prensado.c), que no se suelta nunca:
// una detrás de otra, y fuera.
void *malloc(size_t n) {
    static _Alignas(8) unsigned char sitio[1200 * 1024];
    static size_t van;
    n = (n + 7) & ~(size_t)7;
    if (n > sizeof(sitio) - van) return 0;
    van += n;
    return sitio + van - n;
}
