// tapa — ver tapa.h.
//
// DOS CAMINOS. La portada de un libro comercial son 1600×2400 píxeles, y
// descomprimirla entera pide unos 10 MB: el aparato tiene 8. Pero aquí se va a
// ver a 128×176, y un JPEG guarda, bloque a bloque, la MEDIA de cada cuadrado de
// 8×8 píxeles antes que ningún detalle. Leyendo solo eso sale una imagen a un
// octavo —200×300 en ese ejemplo— exacta, sin guardar nada más, y también con los
// JPEG progresivos, que son los que peor se llevan con la memoria.
//
// Las imágenes pequeñas, a un octavo se quedarían borrosas. Esas se abren enteras
// con stb_image, que además entiende PNG.
#include "tapa.h"

#include <stdlib.h>
#include <string.h>

#ifdef ESP_PLATFORM
#include "esp_heap_caps.h"
// Los bloques grandes, a la PSRAM. La interna es de la radio y del panel.
static void *grande(size_t n) { return heap_caps_malloc(n, MALLOC_CAP_SPIRAM); }
static void *crecer(void *p, size_t n) { return heap_caps_realloc(p, n, MALLOC_CAP_SPIRAM); }
#else
static void *grande(size_t n) { return malloc(n); }
static void *crecer(void *p, size_t n) { return realloc(p, n); }
#endif

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#define STBI_NO_STDIO
#define STBI_NO_THREAD_LOCALS
#define STBI_NO_FAILURE_STRINGS
#define STBI_NO_SIMD
#define STBI_MAX_DIMENSIONS 4096
#define STBI_ASSERT(x) ((void)0)
#define STBI_MALLOC(n) grande(n)
#define STBI_REALLOC(p, n) crecer(p, n)
#define STBI_FREE(p) free(p)
#include "terceros/stb.h"

// --- El JPEG a un octavo --------------------------------------------------------

typedef struct {
    uint8_t cuantos[17];
    uint8_t valor[256];
    bool hay;
} huff_t;

typedef struct {
    const uint8_t *p, *fin;
    uint32_t bits;
    int n;
} bits_t;

// Los bits se piden de uno en uno. Es lento por bit y da igual: de un octavo de
// imagen progresiva son unos pocos por bloque, y de una normal, una vez por libro.
static int bit(bits_t *b) {
    if (b->n == 0) {
        uint8_t v = 0;
        if (b->p < b->fin) {
            v = *b->p;
            if (v == 0xFF) {
                // FF 00 es un FF de verdad. FF con otra cosa es una marca: se
                // acabaron los datos, y lo que falte se rellena con ceros.
                if (b->p + 1 < b->fin && b->p[1] == 0) b->p += 2;
                else v = 0;
            } else {
                b->p++;
            }
        }
        b->bits = v;
        b->n = 8;
    }
    b->n--;
    return (int)((b->bits >> b->n) & 1);
}

static int simbolo(bits_t *b, const huff_t *h) {
    int codigo = 0, primero = 0, indice = 0;
    for (int l = 1; l <= 16; l++) {
        codigo |= bit(b);
        int c = h->cuantos[l];
        if (codigo - c < primero) return h->valor[(indice + codigo - primero) & 255];
        indice += c;
        primero = (primero + c) << 1;
        codigo <<= 1;
    }
    return -1;
}

static int extender(bits_t *b, int n) {
    int v = 0;
    for (int i = 0; i < n; i++) v = (v << 1) | bit(b);
    return n && v < (1 << (n - 1)) ? v - (1 << n) + 1 : v;
}

static int be16(const uint8_t *p) { return (p[0] << 8) | p[1]; }

typedef struct {
    int id, h, v, q, td, ta, pred;
} comp_t;

uint8_t *tapa_jpeg_octavo(const uint8_t *d, size_t n, int *pw, int *ph) {
    if (n < 4 || d[0] != 0xFF || d[1] != 0xD8) return NULL;
    huff_t *dc = calloc(8, sizeof(huff_t));  // 0..3 los DC, 4..7 los AC
    if (!dc) return NULL;
    huff_t *ac = dc + 4;
    int q0[4] = {0};
    comp_t c[3];
    memset(c, 0, sizeof(c));
    int w = 0, h = 0, nc = 0, hm = 1, vm = 1, reinicio = 0;
    bool progresivo = false;
    uint8_t *out = NULL;
    size_t i = 2;

    while (i + 4 <= n) {
        if (d[i] != 0xFF) { i++; continue; }
        int m = d[i + 1];
        if (m == 0xFF) { i++; continue; }
        if (m == 0 || m == 0x01 || (m >= 0xD0 && m <= 0xD8)) { i += 2; continue; }
        if (m == 0xD9) break;
        size_t largo = (size_t)be16(d + i + 2);
        if (largo < 2 || i + 2 + largo > n) break;
        const uint8_t *s = d + i + 4, *fin = d + i + 2 + largo;

        if (m == 0xDB) {
            while (s < fin) {
                int ancho = *s >> 4, t = *s & 3;
                s++;
                if (fin - s < (ancho ? 128 : 64)) break;
                q0[t] = ancho ? be16(s) : s[0];
                s += ancho ? 128 : 64;
            }
        } else if (m == 0xC4) {
            while (fin - s >= 17) {
                huff_t *t = ((*s >> 4) ? ac : dc) + (*s & 3);
                int total = 0;
                for (int k = 1; k <= 16; k++) total += t->cuantos[k] = s[k];
                s += 17;
                if (total > 256 || fin - s < total) goto mal;
                memcpy(t->valor, s, (size_t)total);
                t->hay = true;
                s += total;
            }
        } else if (m == 0xDD) {
            if (fin - s >= 2) reinicio = be16(s);
        } else if (m == 0xC0 || m == 0xC1 || m == 0xC2) {
            if (nc || fin - s < 6 || s[0] != 8) goto mal;
            progresivo = m == 0xC2;
            h = be16(s + 1);
            w = be16(s + 3);
            nc = s[5];
            // Cuatro componentes es CMYK: no se intenta.
            if (w <= 0 || h <= 0 || w > 8192 || h > 8192 || (nc != 1 && nc != 3) ||
                fin - s < 6 + 3 * nc) goto mal;
            for (int k = 0; k < nc; k++) {
                const uint8_t *e = s + 6 + 3 * k;
                c[k] = (comp_t){.id = e[0], .h = e[1] >> 4, .v = e[1] & 15, .q = e[2] & 3};
                if (c[k].h < 1 || c[k].h > 4 || c[k].v < 1 || c[k].v > 4) goto mal;
                if (c[k].h > hm) hm = c[k].h;
                if (c[k].v > vm) vm = c[k].v;
            }
        } else if (m > 0xC2 && m < 0xD0 && m != 0xC8 && m != 0xCC) {
            goto mal;  // aritmético, sin pérdida, jerárquico: no salen en libros
        } else if (m == 0xDA) {
            if (!nc || fin - s < 1) goto mal;
            int ns = s[0];
            if (ns < 1 || ns > nc || fin - s < 1 + 2 * ns + 3) goto mal;
            int en[3], bajo = s[1 + 2 * ns + 2] & 15;
            bool esta_y = false;
            for (int k = 0; k < ns; k++) {
                en[k] = -1;
                for (int j = 0; j < nc; j++)
                    if (c[j].id == s[1 + 2 * k]) en[k] = j;
                if (en[k] < 0) goto mal;
                c[en[k]].td = (s[2 + 2 * k] >> 4) & 3;
                c[en[k]].ta = s[2 + 2 * k] & 3;
                if (en[k] == 0) esta_y = true;
            }
            // Solo interesa el primer barrido que traiga la luminancia. En uno
            // progresivo es de los DC, casi siempre con un bit de menos, que se
            // queda sin leer: es un gris de 255 y luego esto va a dos tonos.
            if (!esta_y || (progresivo && s[1 + 2 * ns] != 0)) {
                i += 2 + largo;
                continue;
            }
            for (int k = 0; k < ns; k++)
                if (!dc[c[en[k]].td].hay || (!progresivo && !ac[c[en[k]].ta].hay)) goto mal;

            // La Y no siempre es la de más muestras, pero sí en todo lo que se
            // encuentra. Su tamaño en bloques:
            int yw = (w * c[0].h + hm - 1) / hm, yh = (h * c[0].v + vm - 1) / vm;
            int bw = (yw + 7) / 8, bh = (yh + 7) / 8;
            out = grande((size_t)bw * (size_t)bh);
            if (!out) goto mal;
            memset(out, 128, (size_t)bw * (size_t)bh);

            int mw = ns == 1 ? bw : (w + 8 * hm - 1) / (8 * hm);
            int mh = ns == 1 ? bh : (h + 8 * vm - 1) / (8 * vm);
            bits_t b = {.p = fin, .fin = d + n};
            int faltan = reinicio;
            for (int my = 0; my < mh; my++) {
                for (int mx = 0; mx < mw; mx++) {
                    if (reinicio && faltan == 0) {
                        // Marca de reinicio: se busca, se salta y se empieza de cero.
                        b.n = 0;
                        while (b.p + 1 < b.fin && !(b.p[0] == 0xFF && b.p[1] >= 0xD0 && b.p[1] <= 0xD7)) {
                            if (b.p[0] == 0xFF && b.p[1] != 0 && b.p[1] != 0xFF) goto listo;
                            b.p++;
                        }
                        b.p += 2;
                        for (int k = 0; k < nc; k++) c[k].pred = 0;
                        faltan = reinicio;
                    }
                    faltan--;
                    for (int k = 0; k < ns; k++) {
                        comp_t *cc = &c[en[k]];
                        int bx = ns == 1 ? 1 : cc->h, by = ns == 1 ? 1 : cc->v;
                        for (int v = 0; v < by; v++) {
                            for (int u = 0; u < bx; u++) {
                                int t = simbolo(&b, &dc[cc->td]);
                                if (t < 0 || t > 15) goto listo;
                                cc->pred += extender(&b, t);
                                if (!progresivo) {
                                    // Los detalles se leen para saltarlos: van seguidos.
                                    for (int z = 1; z < 64; z++) {
                                        int rs = simbolo(&b, &ac[cc->ta]);
                                        if (rs < 0) goto listo;
                                        int sz = rs & 15, r = rs >> 4;
                                        if (sz == 0) {
                                            if (r != 15) break;
                                            z += 15;
                                            continue;
                                        }
                                        z += r;
                                        for (int g = 0; g < sz; g++) (void)bit(&b);
                                    }
                                }
                                if (en[k] != 0) continue;
                                int X = mx * bx + u, Y = my * by + v;
                                if (X >= bw || Y >= bh) continue;
                                int val = cc->pred * (1 << (progresivo ? bajo : 0)) * q0[cc->q] / 8 + 128;
                                out[Y * bw + X] = (uint8_t)(val < 0 ? 0 : val > 255 ? 255 : val);
                            }
                        }
                    }
                }
            }
        listo:
            free(dc);
            *pw = bw;
            *ph = bh;
            return out;
        }
        i += 2 + largo;
    }
mal:
    free(dc);
    free(out);
    return NULL;
}

// --- De grises a tinta ------------------------------------------------------------

// Encoge promediando y agranda interpolando, que es lo mismo escrito una vez: cada
// píxel de destino es la media de los de origen que tapa, con su parte.
static void encajar(const uint8_t *g, int w, int h, uint8_t *d, int dw, int dh) {
    // Se recorta por el centro lo que sobre de proporción. Las portadas rondan el
    // 2:3 y esto también, así que lo normal es perder unos píxeles de borde.
    float sx = (float)w / (float)dw, sy = (float)h / (float)dh;
    float e = sx < sy ? sx : sy;
    float x0 = ((float)w - e * (float)dw) / 2, y0 = ((float)h - e * (float)dh) / 2;
    for (int y = 0; y < dh; y++) {
        for (int x = 0; x < dw; x++) {
            float ax = x0 + e * (float)x, ay = y0 + e * (float)y;
            float bx = ax + e, by = ay + e;
            if (e < 1) {  // al agrandar, una ventana de un píxel centrada
                ax += (e - 1) / 2; bx = ax + 1;
                ay += (e - 1) / 2; by = ay + 1;
            }
            float suma = 0, peso = 0;
            for (int j = (int)ay - (ay < 0); (float)j < by; j++) {
                float py = (by < (float)j + 1 ? by : (float)j + 1) - (ay > (float)j ? ay : (float)j);
                int jj = j < 0 ? 0 : j >= h ? h - 1 : j;
                if (py <= 0) continue;
                for (int i = (int)ax - (ax < 0); (float)i < bx; i++) {
                    float px = (bx < (float)i + 1 ? bx : (float)i + 1) - (ax > (float)i ? ax : (float)i);
                    int ii = i < 0 ? 0 : i >= w ? w - 1 : i;
                    if (px <= 0) continue;
                    suma += px * py * g[jj * w + ii];
                    peso += px * py;
                }
            }
            d[y * dw + x] = (uint8_t)(peso > 0 ? suma / peso + 0.5f : 255);
        }
    }
}

// Estira el contraste hasta usar todo el rango, dejando fuera el 2 % de cada punta.
// Una portada en tonos medios, tramada tal cual, es una mancha gris.
static void contraste(uint8_t *d, int n) {
    int hist[256] = {0};
    for (int i = 0; i < n; i++) hist[d[i]]++;
    int lo = 0, hi = 255, corte = n / 50;
    for (int s = 0; lo < 255 && (s += hist[lo]) <= corte;) lo++;
    for (int s = 0; hi > 0 && (s += hist[hi]) <= corte;) hi--;
    if (hi - lo < 16) return;  // casi lisa: estirarla sería dibujar el ruido
    for (int i = 0; i < n; i++) {
        int v = (d[i] - lo) * 255 / (hi - lo);
        d[i] = (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v);
    }
}

// Floyd–Steinberg en zigzag, con un realce de bordes antes: el tramado se come los
// filos, y en una portada los filos son el título.
static bool tramar(const uint8_t *d, int w, int h, uint8_t *bits) {
    const int paso = (w + 7) / 8;
    int16_t *err = calloc((size_t)(w + 2) * 2, sizeof(int16_t));
    if (!err) return false;
    memset(bits, 0, (size_t)paso * (size_t)h);
    int16_t *ahora = err, *luego = err + w + 2;
    for (int y = 0; y < h; y++) {
        memset(luego, 0, (size_t)(w + 2) * sizeof(int16_t));
        int dir = y & 1 ? -1 : 1;
        for (int k = 0; k < w; k++) {
            int x = dir > 0 ? k : w - 1 - k;
            int v = d[y * w + x];
            int iz = d[y * w + (x ? x - 1 : x)], de = d[y * w + (x + 1 < w ? x + 1 : x)];
            int ar = d[(y ? y - 1 : y) * w + x], ab = d[(y + 1 < h ? y + 1 : y) * w + x];
            v += (4 * v - iz - de - ar - ab) / 3;
            if (v < 0) v = 0;
            if (v > 255) v = 255;
            v += ahora[x + 1] / 16;
            int sale = v >= 128 ? 255 : 0;
            if (!sale) bits[y * paso + x / 8] |= (uint8_t)(0x80 >> (x % 8));
            int e = v - sale;
            ahora[x + 1 + dir] = (int16_t)(ahora[x + 1 + dir] + e * 7);
            luego[x + 1 - dir] = (int16_t)(luego[x + 1 - dir] + e * 3);
            luego[x + 1] = (int16_t)(luego[x + 1] + e * 5);
            luego[x + 1 + dir] = (int16_t)(luego[x + 1 + dir] + e);
        }
        int16_t *t = ahora;
        ahora = luego;
        luego = t;
    }
    free(err);
    return true;
}

bool tapa_de_imagen(const uint8_t *datos, size_t n, uint8_t *bits, int ancho, int alto) {
    if (!datos || !bits || n < 16 || n > 0x7FFFFFFF) return false;
    uint8_t *g = NULL;
    int w = 0, h = 0, canales = 0;
    bool conocida = stbi_info_from_memory(datos, (int)n, &w, &h, &canales) != 0;
    bool jpeg = datos[0] == 0xFF && datos[1] == 0xD8;
    // A un octavo tiene que seguir siendo al menos tan grande como lo que se ve.
    bool grande_ = !conocida || (w / 8 >= ancho && h / 8 >= alto) || (long)w * h > 1000000L;
    if (jpeg && grande_) g = tapa_jpeg_octavo(datos, n, &w, &h);
    // Entera solo si va a caber: más de 2 millones de píxeles no se intenta.
    if (!g && conocida) {
        stbi_info_from_memory(datos, (int)n, &w, &h, &canales);
        if ((long)w * h <= 2000000L) {
            // Dos canales: gris y transparencia, que se aplana sobre blanco.
            g = stbi_load_from_memory(datos, (int)n, &w, &h, &canales, 2);
            if (g)
                for (long i = 0; i < (long)w * h; i++)
                    g[i] = (uint8_t)(255 - (255 - g[2 * i]) * g[2 * i + 1] / 255);
        }
    }
    if (!g) return false;

    uint8_t *d = grande((size_t)ancho * (size_t)alto);
    bool ok = d != NULL;
    if (ok) {
        encajar(g, w, h, d, ancho, alto);
        contraste(d, ancho * alto);
        ok = tramar(d, ancho, alto, bits);
    }
    free(d);
    free(g);
    return ok;
}
