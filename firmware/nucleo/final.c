// final — ver final.h.
#include "final.h"

#include <string.h>

#include "cielo.h"
#include "logo.h"
#include "mar.h"
#include "patio.h"
#include "surcos.h"
#include "trazo.h"

typedef struct {
    const n0_maqueta_t *m;
    const char *titulo;
} final_t;

static const n0_fuente_t *fuerte(const final_t *a) { return a->m->f_fuerte ? a->m->f_fuerte : a->m->f_cuerpo; }

// El título en dos renglones, con el centro en `cy`: la última palabra, de `ancho` puntos.
static void palabras(n0_lienzo_t *l, const final_t *a, int32_t cy, int32_t ancho, int32_t c, bool altas, uint8_t v) {
    const n0_fuente_t *f = a->m->f_aviso ? a->m->f_aviso : a->m->f_titulo;
    char t[40];
    size_t n = 0, corte = 0;
    for (; a->titulo[n] && n < sizeof(t) - 1; n++) {
        const char s = a->titulo[n];
        t[n] = altas && s >= 'a' && s <= 'z' ? (char)(s - 32) : s;
        if (s == ' ') corte = n;
    }
    t[n] = 0;
    const char *ultima = corte ? t + corte + 1 : t;
    t[corte] = corte ? 0 : t[0];
    const int32_t wu = n0_texto_ancho(f, ultima), alto = letrero(NULL, f, ultima, 0, 0, ancho, c, v);
    if (wu <= 0) return;
    if (!corte) {
        letrero(l, f, ultima, CX, cy + alto / 2, ancho, c, v);
        return;
    }
    const int32_t salto = alto * 155 / 100, arriba = cy - (alto + salto) / 2 + alto;
    letrero(l, f, t, CX, arriba, ancho * n0_texto_ancho(f, t) / wu, c, v);
    letrero(l, f, ultima, CX, arriba + salto, ancho, c, v);
}

// Cómo se sigue, en la última estampa: un botón con el centro en `cy`, y alrededor un hueco del otro
// color para que lo de detrás no lo toque.
static const char PULSA[] = "Pulsa cualquier botón para continuar";
static void boton(n0_lienzo_t *l, const final_t *a, int32_t cy, int32_t radio, uint8_t v) {
    const n0_fuente_t *f = fuerte(a);
    const int32_t w = n0_texto_ancho(f, PULSA) + 44, h = 46, m = 8;
    n0_rect_redondo(l, (n0_rect_t){(int16_t)(CX - w / 2 - m), (int16_t)(cy - h / 2 - m), (int16_t)(w + 2 * m), (int16_t)(h + 2 * m)},
                    (int16_t)(radio ? radio + m : 0), !v);
    n0_rect_redondo(l, (n0_rect_t){(int16_t)(CX - w / 2), (int16_t)(cy - h / 2), (int16_t)w, (int16_t)h}, (int16_t)radio, v);
    centrado(l, f, CX, base_en(f, cy), PULSA, !v);
}

// Una estrella de `n` puntas desiguales: el estallido de los tebeos.
static void estallido(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r1, int32_t r0, int32_t n, int32_t giro, int32_t c, uint8_t v) {
    xy_t q[48];
    for (int32_t i = 0; i < 2 * n && i < 48; i++) {
        const int32_t r = i & 1 ? r0 : r1 - (int32_t)(n0_dado((uint32_t)i + 9) % 100u) * r1 / 420;
        q[i] = polar(cx, cy, r, giro + i * 1800 / n);
    }
    poligono(l, q, (int)(2 * n), c, v);
}
// Una raya de grosor `g0` al empezar y `g1` al acabar.
static void raya(n0_lienzo_t *l, xy_t a, xy_t b, int32_t g0, int32_t g1, int32_t c, uint8_t v) {
    const int32_t dx = b.x - a.x, dy = b.y - a.y, d = n0_abs(dx) > n0_abs(dy) ? n0_abs(dx) + n0_abs(dy) * 2 / 5 : n0_abs(dy) + n0_abs(dx) * 2 / 5;
    if (d == 0) return;
    const xy_t q[4] = {{a.x - dy * g0 / d / 2, a.y + dx * g0 / d / 2}, {a.x + dy * g0 / d / 2, a.y - dx * g0 / d / 2},
                       {b.x + dy * g1 / d / 2, b.y - dx * g1 / d / 2}, {b.x - dy * g1 / d / 2, b.y + dx * g1 / d / 2}};
    poligono(l, q, 4, c, v);
}

// Un arco de luz arriba a la izquierda, a `r` del centro.
static void brillo(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint8_t v) {
    for (int32_t w = 2750; w <= 3450; w += 100) {
        const xy_t b = polar(cx, cy, r, w);
        disco(l, b.x, b.y, r / 8, v);
    }
}

// --- nitr0S: un cuentarrevoluciones que se pasa de vueltas, y el nitro ----------------------------

enum { DESDE = -1350, HASTA_G = 1350 };
// Un corro de luces cuadradas que se encienden hasta `mil`. Las últimas son las de la zona roja.
static void luz(n0_lienzo_t *l, xy_t q, int32_t lado, int32_t c, uint8_t v) {
    const int32_t m = 64 * c;
    caja(l, (q.x - lado / 2 + c / 2 + m) / c * c - m, (q.y - lado / 2 + c / 2 + m) / c * c - m, lado, lado, v);
}
static void cuentarrevoluciones(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mil, int32_t c, uint8_t v) {
    enum { N = 24 };
    const int32_t va = DESDE + (HASTA_G - DESDE) * mil / 1000;
    for (int32_t i = 0; i <= N; i++) {
        const int32_t g = DESDE + (HASTA_G - DESDE) * i / N;
        const bool roja = i > N - 7;
        luz(l, polar(cx, cy, r, g), g <= va ? (roja ? 4 : 3) * c : c, c, v);
        if (roja || g <= va) luz(l, polar(cx, cy, r - (g <= va ? 4 : 3) * c, g), g <= va ? 2 * c : c, c, v);
    }
    raya(l, polar(cx, cy, 0, va), polar(cx, cy, r * 58 / 100, va), 4 * c, 2 * c, c, v);
    mordida(l, cx - 3 * c, cy - 3 * c, 6 * c, 6 * c, c, v);
    caja(l, cx - c, cy - c, 2 * c, 2 * c, !v);
}
// Las rayas de la velocidad: salen del centro y engordan al alejarse.
static void tunel(n0_lienzo_t *l, int32_t desde, int32_t semilla, uint8_t v) {
    enum { N = 44 };
    for (int32_t i = 0; i < N; i++) {
        const uint32_t d = n0_dado((uint32_t)(i * 31 + semilla));
        const int32_t g = i * 3600 / N + (int32_t)(d % 40u), r0 = desde + (int32_t)((d >> 8) % 210u), r1 = r0 + 90 + (int32_t)((d >> 17) % 420u);
        raya(l, polar(CX, CY, r0, g), polar(CX, CY, r1, g), 4 + r0 / 24, 6 + r1 / 13, 10, v);
    }
}
static void la_s(n0_lienzo_t *l, int32_t k, uint8_t v) {
    caja(l, CX - 25 * k / 2, CY - 25 * k / 2, 25 * k, 25 * k, v);
    n0_logo_s(l, (int16_t)(CX - 13 * k / 2), (int16_t)(CY + 19 * k / 2), (int)k, !v);
}
static void con_nitro(n0_lienzo_t *l, const final_t *a, int k) {
    todo(l, NEGRO);
    switch (k) {
        case 0: cuentarrevoluciones(l, CX, CY, 210, 180, 10, BLANCO); return;
        case 1: cuentarrevoluciones(l, CX, CY, 210, 640, 10, BLANCO); break;
        case 2: cuentarrevoluciones(l, CX, CY, 210, 1000, 10, BLANCO); return;
        case 3: cuentarrevoluciones(l, 30, 470, 400, 1060, 20, BLANCO); break;
        case 4: tunel(l, 90, 3, BLANCO); la_s(l, 5, BLANCO); return;
        case 5: tunel(l, 200, 700, BLANCO); la_s(l, 12, BLANCO); break;
        default:
            tunel(l, 190, 50, BLANCO);
            caja(l, 0, CY - 130, W, 260, NEGRO);
            palabras(l, a, CY, 440, 4, true, BLANCO);
            boton(l, a, 736, 0, BLANCO);
            return;
    }
    del_reves(l);
}

// --- Limpio: la bolita se cae del aro -------------------------------------------------------------

// Las ondas del golpe, en bandas que se ensanchan.
static void golpe(n0_lienzo_t *l, int32_t cy, int32_t fase) {
    for (int32_t i = 12; i >= 0; i--) {
        const int32_t r = 26 * i + 5 * i * i / 2 + fase;
        if (r > 0) disco(l, CX, cy, r, i & 1 ? NEGRO : BLANCO);
    }
}
static void una_bolita(n0_lienzo_t *l, const final_t *a, int k) {
    todo(l, BLANCO);
    switch (k) {
        case 0:
            aro(l, CX, CY, 200, 196, NEGRO);
            disco(l, CX, CY - 198, 22, NEGRO);
            return;
        case 1:
            aro(l, CX, CY, 200, 196, NEGRO);
            for (int32_t y = 200; y < 560; y++) caja(l, CX - 58 * (y - 200) / 360, y, 116 * (y - 200) / 360, 1, NEGRO);
            disco(l, CX, 572, 60, NEGRO);
            del_reves(l);
            return;
        case 2:
            for (int32_t y = -78; y <= 0; y++) {
                int32_t m = 0;
                while (m * m * 78 / 236 * 78 / 236 + y * y < 78 * 78) m++;
                caja(l, CX - m, H - 1 + y, 2 * m, 1, NEGRO);
            }
            return;
        case 3: golpe(l, H, 0); return;
        case 4: golpe(l, H, 40); del_reves(l); return;
        case 5: disco(l, CX, CY - 60, 232, NEGRO); return;
        default:
            disco(l, CX, CY, 452, NEGRO);
            palabras(l, a, CY, 420, 1, false, BLANCO);
            boton(l, a, 736, 23, BLANCO);
    }
}

// --- Papel: la página del reloj, que se rasga ------------------------------------------------------

static void pagina(n0_lienzo_t *l) {
    enum { RY = 372, R = 196 };
    todo(l, BLANCO);
    marco(l, 10, 10, W - 20, H - 20, 5, NEGRO);
    marco(l, 19, 19, W - 38, H - 38, 1, NEGRO);
    aro(l, CX, RY - R - 48, 34, 25, NEGRO);
    caja(l, CX - 17, RY - R - 22, 34, 20, NEGRO);
    aro(l, CX, RY, R, R - 12, NEGRO);
    aro(l, CX, RY, R - 18, R - 20, NEGRO);
    for (int32_t i = 0; i < 60; i++) {
        const int32_t g = i * 60, largo = i % 5 ? 10 : 34;
        raya(l, polar(CX, RY, R - 28, g), polar(CX, RY, R - 28 - largo, g), i % 5 ? 3 : 9, i % 5 ? 3 : 9, 1, NEGRO);
    }
    raya(l, (xy_t){CX, RY + 30}, (xy_t){CX, RY - 142}, 14, 4, 1, NEGRO);
    disco(l, CX, RY, 13, NEGRO);
    disco(l, CX, RY, 5, BLANCO);
    for (int32_t y = RY + R + 34; y < H - 36; y += 14)
        for (int32_t lado = 0; lado < 2; lado++) caja(l, lado ? CX + 10 : 34, y, y > H - 60 && lado ? 110 : 196, 4, NEGRO);
}
// Un tajo de arriba abajo hasta `fin`. Los dos lados se apartan, más cuanto más arriba.
static void rasga(n0_lienzo_t *l, int32_t fin, int32_t mil) {
    for (int32_t y = 0; y < H && y < fin; y++) {
        const int32_t d = (int32_t)(n0_dado((uint32_t)(y / 9)) % 23u), e = (int32_t)(n0_dado((uint32_t)(y / 9 + 1)) % 23u);
        const int32_t corte = CX - 11 + d + (e - d) * (y % 9) / 9 + 22 * n0_seno(y * 9) / 1000, hueco = (fin - y) * mil / 1000;
        for (int32_t x = 0; x < corte - hueco; x++) n0_punto(l, x, y, n0_leer(l, (int16_t)(x + hueco), (int16_t)y));
        for (int32_t x = W - 1; x >= corte + hueco; x--) n0_punto(l, x, y, n0_leer(l, (int16_t)(x - hueco), (int16_t)y));
        caja(l, corte - hueco, y, 2 * hueco, 1, NEGRO);
        // El canto del papel roto se queda sin tinta.
        caja(l, corte - hueco - 5, y, 5, 1, BLANCO);
        caja(l, corte + hueco, y, 5, 1, BLANCO);
    }
}
// Trozos de papel: cuatro, cinco o seis cantos desiguales, repartidos en `col` columnas.
static void trizas(n0_lienzo_t *l, int32_t col, int32_t y0, int32_t r, uint32_t semilla) {
    const int32_t paso = W / col;
    for (int32_t i = 0; i * paso / col < H - y0 + paso; i++) {
        const uint32_t d = n0_dado((uint32_t)i * 7u + semilla), e = n0_dado(d + 3u);
        const int32_t x = (i % col) * paso + (int32_t)(d % (uint32_t)paso), y = y0 + i / col * paso + (int32_t)((d >> 12) % (uint32_t)paso);
        const int32_t g = (int32_t)(e % 3600u), n = 4 + (int32_t)((e >> 13) % 3u), q = r * (60 + (int32_t)((e >> 16) % 75u)) / 100;
        xy_t t[6];
        for (int32_t j = 0; j < n; j++) t[j] = polar(x, y, q * (62 + (int32_t)(n0_dado(e + (uint32_t)j) % 66u)) / 100 + 4, g + j * 3600 / n);
        poligono(l, t, n, 1, NEGRO);
        for (int32_t j = 0; j < n; j++) t[j] = (xy_t){x + (t[j].x - x) * (q - 3) / q, y + (t[j].y - y) * (q - 3) / q};
        poligono(l, t, n, 1, BLANCO);
        // Lo que llevaba escrito: renglones, o un trozo del reloj.
        for (int32_t j = -1; j <= 1 && q > 16; j++) {
            if (i % 5 == 0) {
                if (j == 0) raya(l, girado(x, y, -q / 2, 0, g), girado(x, y, q / 2, q / 6, g), q / 3, q / 3, 1, NEGRO);
                continue;
            }
            const xy_t a = girado(x, y, -q * 4 / 10, j * q / 4, g), b = girado(x, y, q * (j == 1 ? 1 : 4) / 10, j * q / 4, g);
            raya(l, a, b, q / 12 + 1, q / 12 + 1, 1, NEGRO);
        }
    }
}
static void de_un_tiron(n0_lienzo_t *l, const final_t *a, int k) {
    if (k < 4) {
        pagina(l);
        if (k == 1) rasga(l, 470, 150);
        if (k == 2) rasga(l, 1350, 88);
        if (k == 3) {
            rasga(l, 1500, 112);
            // Y otra vez, de lado a lado.
            for (int32_t x = 0; x < W; x++) {
                const int32_t d = (int32_t)(n0_dado((uint32_t)(x / 11 + 90)) % 27u), e = (int32_t)(n0_dado((uint32_t)(x / 11 + 91)) % 27u);
                const int32_t corte = 400 + d + (e - d) * (x % 11) / 11, h = 40 + x / 9;
                for (int32_t y = 0; y < corte - h; y++) n0_punto(l, x, y, n0_leer(l, (int16_t)x, (int16_t)(y + h)));
                for (int32_t y = H - 1; y >= corte + h; y--) n0_punto(l, x, y, n0_leer(l, (int16_t)x, (int16_t)(y - h)));
                caja(l, x, corte - h, 1, 2 * h, NEGRO);
            }
            del_reves(l);
        }
        return;
    }
    todo(l, NEGRO);
    if (k == 4) trizas(l, 4, -30, 66, 21);
    if (k == 5) {
        trizas(l, 9, -10, 34, 400);
        del_reves(l);
    }
    if (k == 6) {
        trizas(l, 11, 620, 32, 77);
        palabras(l, a, 290, 420, 1, false, BLANCO);
        boton(l, a, 540, 0, BLANCO);
    }
}

// --- Clásico: una bomba de dibujos ------------------------------------------------------------------

// A celdas de `c`. La mecha mide `mecha` por mil, y en la punta lleva la chispa.
static void bomba(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t mecha, int32_t c, uint8_t v) {
    const int32_t c2 = c * c;
    for (int32_t j = -r / c - 1; j <= r / c + 1; j++)
        for (int32_t i = -r / c - 1; i <= r / c + 1; i++) {
            const int32_t d = (i * i + j * j) * c2;
            // El brillo: un arco arriba a la izquierda.
            const bool brillo = d < r * r * 62 / 100 && d > r * r * 42 / 100 && i < -1 && j < -1 && n0_abs(i - j) < r / c / 2;
            if (d <= (r - 4) * (r - 4) && !brillo) caja(l, cx + i * c - c / 2, cy + j * c - c / 2, c, c, v);
        }
    const xy_t cuello = polar(cx, cy, r * 122 / 100, 380);
    raya(l, polar(cx, cy, r * 88 / 100, 380), cuello, r * 62 / 100, r * 62 / 100, c, v);
    // La mecha: sale recta y se dobla hacia la derecha.
    xy_t punta = cuello;
    for (int32_t t = 0; t <= mecha; t += 12) {
        punta = (xy_t){cuello.x + r * (1000 - coseno(t * 12 / 10)) / 1000 * 50 / 100, cuello.y - r * n0_seno(t * 12 / 10) / 1000};
        caja(l, (punta.x + 32 * c) / c * c - 32 * c, (punta.y + 32 * c) / c * c - 32 * c, c, c, v);
    }
    for (int32_t i = 0; i < 8; i++) {
        const int32_t g = i * 450 + 100, q = r * (i & 1 ? 32 : 46) / 100;
        raya(l, polar(punta.x, punta.y, r * 14 / 100, g), polar(punta.x, punta.y, q, g), c, c, c, v);
    }
}
static void explota(n0_lienzo_t *l, const final_t *a, int k) {
    todo(l, BLANCO);
    switch (k) {
        case 0: bomba(l, 172, 560, 148, 1000, 10, NEGRO); return;
        case 1: bomba(l, 190, 510, 172, 620, 10, NEGRO); del_reves(l); return;
        case 2: bomba(l, 205, 470, 206, 90, 10, NEGRO); return;
        case 3: estallido(l, CX, CY, 330, 130, 14, 0, 10, NEGRO); del_reves(l); return;
        case 4:
            estallido(l, CX, CY, 620, 330, 14, 60, 10, NEGRO);
            estallido(l, CX, CY, 330, 170, 14, 60, 10, BLANCO);
            estallido(l, CX, CY, 170, 80, 14, 60, 10, NEGRO);
            return;
        default: break;
    }
    for (int32_t r = 900, i = 0; r > 60; r = r * 72 / 100, i++) estallido(l, CX, CY, r, r * 62 / 100, 14, k == 5 ? 120 : 0, 10, i & 1 ? BLANCO : NEGRO);
    if (k == 5) {
        del_reves(l);
        return;
    }
    // La ventana, con sus rayas en el título.
    enum { X = 24, Y = 246, AN = 427, AL = 300 };
    caja(l, X + 8, Y + 8, AN, AL, NEGRO);
    caja(l, X, Y, AN, AL, BLANCO);
    marco(l, X, Y, AN, AL, 3, NEGRO);
    for (int32_t j = 0; j < 6; j++) caja(l, X + 8, Y + 10 + 4 * j, AN - 16, 2, NEGRO);
    const n0_fuente_t *f = fuerte(a);
    const int32_t w = n0_texto_ancho(f, "Pomodoro");
    caja(l, X + (AN - w) / 2 - 10, Y + 5, w + 20, 32, BLANCO);
    centrado(l, f, X + AN / 2, base_en(f, Y + 21), "Pomodoro", NEGRO);
    caja(l, X + 18, Y + 7, 28, 28, BLANCO);
    marco(l, X + 22, Y + 11, 20, 20, 2, NEGRO);
    caja(l, X, Y + 39, AN, 3, NEGRO);
    palabras(l, a, Y + 40 + (AL - 40) / 2, 370, 1, false, NEGRO);
    boton(l, a, 736, 10, BLANCO);
}

// --- Cupertino: el sol se pone, y amanece de golpe ----------------------------------------------------

// Rayos de puntas redondas, en corros que engordan al alejarse. Los de un corro caen entre los del otro.
static void rayos(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r0, int32_t giro, uint8_t v) {
    for (int32_t i = 0, r = r0; r < 1000; i++) {
        const int32_t gordo = 7 + r / 21, largo = 34 + r / 4;
        for (int32_t g = 0; g < 3600; g += 200)
            for (int32_t t = 0; t <= largo; t += 5) {
                const xy_t q = polar(cx, cy, r + t, g + giro + (i & 1) * 100);
                if (q.x > -60 && q.x < W + 60 && q.y > -60 && q.y < H + 60) disco(l, q.x, q.y, gordo * (300 + r + t) / (300 + r), v);
            }
        r += largo * 7 / 10;
    }
}
// El sol a medio esconder y su reflejo, que se va deshaciendo en el agua.
static void poniente(n0_lienzo_t *l, int32_t cy, int32_t r) {
    enum { MAR = 500 };
    disco(l, CX, cy, r, BLANCO);
    caja(l, 0, MAR, W, H - MAR, NEGRO);
    for (int32_t j = 0; j < 9; j++) {
        const int32_t y = MAR + 14 + j * (18 + j), lejos = y - MAR, m = r - lejos * r / 330 - (int32_t)(n0_dado((uint32_t)j + 3) % 40u);
        if (m > 12) n0_rect_redondo(l, (n0_rect_t){(int16_t)(CX - m + (j & 1 ? 14 : -10)), (int16_t)y, (int16_t)(2 * m), (int16_t)(12 - j / 2)}, 5, BLANCO);
    }
}
static void amanece(n0_lienzo_t *l, const final_t *a, int k) {
    todo(l, NEGRO);
    switch (k) {
        case 0: poniente(l, 400, 176); return;
        case 1: poniente(l, 590, 130); return;
        case 2:
            rayos(l, CX, H, 300, 0, BLANCO);
            disco(l, CX, H, 236, BLANCO);
            return;
        case 3:
            rayos(l, CX, 590, 260, 100, BLANCO);
            disco(l, CX, 590, 200, BLANCO);
            del_reves(l);
            return;
        case 4:
        case 5:
            rayos(l, CX, CY, k == 4 ? 190 : 290, k == 4 ? 0 : 100, BLANCO);
            disco(l, CX, CY, k == 4 ? 140 : 226, BLANCO);
            if (k == 5) del_reves(l);
            return;
        default: break;
    }
    // El sol entero, con sus rayos de puntas redondas. Algo más arriba, para que quepa el botón.
    enum { SOL = 356 };
    for (int32_t g = 0; g < 3600; g += 225)
        for (int32_t r = 262; r < 336; r += 4) {
            const xy_t q = polar(CX, SOL, r, g);
            disco(l, q.x, q.y, 15, BLANCO);
        }
    disco(l, CX, SOL, 226, BLANCO);
    palabras(l, a, SOL, 350, 1, false, NEGRO);
    boton(l, a, 748, 23, BLANCO);
}

// --- Windows 95: el reloj de arena vuelca, y el ordenador se cuelga ------------------------------------

// Con `queda` por mil de arena arriba, de `e` puntos la unidad y girado.
static void arena(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t e, int32_t giro, int32_t queda, int32_t c) {
    // Medio reloj: de la cintura a la tapa. El otro medio es el mismo, del revés.
    static const int8_t VIDRIO[5][2] = {{1, 0}, {3, -4}, {9, -10}, {11, -16}, {11, -21}}, HUECO[5][2] = {{0, 0}, {1, -4}, {7, -10}, {9, -16}, {9, -21}};
    xy_t q[10];
#define EN(X, Y) girado(cx, cy, cx + 0 * (X) + (X) * e - cx, (Y) * e, giro)
    for (int32_t s = -1; s <= 1; s += 2) {
        for (int pasada = 0; pasada < 2; pasada++) {
            for (int i = 0; i < 5; i++) {
                const int8_t *t = pasada ? HUECO[i] : VIDRIO[i];
                q[i] = EN(t[0], s * -t[1] * -1);
                q[9 - i] = EN(-t[0], s * -t[1] * -1);
            }
            poligono(l, q, 10, c, pasada ? BLANCO : NEGRO);
        }
        const xy_t tapa[4] = {EN(-14, s * 21), EN(14, s * 21), EN(14, s * 25), EN(-14, s * 25)};
        poligono(l, tapa, 4, c, NEGRO);
    }
    if (queda > 0) {  // lo de arriba: una cuña que baja
        const int32_t alto = 4 + 10 * queda / 1000, m = alto > 10 ? 6 : alto * 6 / 10;
        const xy_t t[3] = {EN(0, -1), EN(m + 1, -alto), EN(-m - 1, -alto)};
        poligono(l, t, 3, c, NEGRO);
        const xy_t hilo[4] = {EN(-1, -2), EN(1, -2), EN(1, 19), EN(-1, 19)};
        poligono(l, hilo, 4, c, NEGRO);
    }
    const int32_t alto = 14 - 9 * queda / 1000;
    const xy_t t[5] = {EN(-8, 20), EN(8, 20), EN(8, 20 - alto / 3), EN(0, 20 - alto), EN(-8, 20 - alto / 3)};
    poligono(l, t, 5, c, NEGRO);
#undef EN
}
// Las líneas se corren de sitio, cada tira por su lado.
static void se_cuelga(n0_lienzo_t *l, int32_t cuanto, uint32_t semilla) {
    uint8_t fila[W / 8];
    for (int32_t y = 0, tira = 0; y < H; tira++) {
        const uint32_t d = n0_dado((uint32_t)tira + semilla);
        const int32_t alto = 6 + (int32_t)(d % 44u), corre = (int32_t)((d >> 8) % (uint32_t)(2 * cuanto + 1)) - cuanto;
        const bool negativo = (d >> 20) % 4u == 0;
        for (int32_t j = y; j < y + alto && j < H; j++) {
            uint8_t *b = l->bits + j * l->paso;
            memcpy(fila, b, sizeof(fila));
            for (int32_t i = 0; i < W / 8; i++) {
                const uint8_t o = fila[(i + corre + 4 * W / 8) % (W / 8)];
                b[i] = negativo ? (uint8_t)~o : o;
            }
        }
        y += alto;
    }
}
static void se_ha_colgado(n0_lienzo_t *l, const final_t *a, int k) {
    const n0_fuente_t *f = fuerte(a);
    if (k < 4) {
        static const int16_t E[4] = {12, 13, 13, 9}, G[4] = {0, 0, 420, 900}, Q[4] = {420, 0, 0, 0};
        escritorio(l);
        arena(l, CX, CY, E[k], G[k], Q[k], 10);
        if (k & 1) del_reves(l);
        return;
    }
    if (k < 6) {
        escritorio(l);
        for (int32_t i = 0; i < 6; i++) ventana_95(l, f, "Pomodoro", 10 + i * 34, 30 + i * 96, 300, 210);
        if (k == 5) arena(l, CX, CY, 12, 200, 0, 10);
        se_cuelga(l, k == 4 ? 12 : 29, k == 4 ? 5 : 60);
        if (k == 5) del_reves(l);
        return;
    }
    // La pantalla azul, que aquí es negra.
    todo(l, NEGRO);
    const int32_t w = n0_texto_ancho(f, "nitr0S") + 32;
    caja(l, CX - w / 2, 226, w, 36, BLANCO);
    centrado(l, f, CX, base_en(f, 244), "nitr0S", NEGRO);
    palabras(l, a, 392, 400, 1, false, BLANCO);
    const int32_t x = CX - (n0_texto_ancho(f, PULSA) + 18) / 2;
    n0_texto_pintar(l, f, (int16_t)x, 752, PULSA, BLANCO);
    caja(l, x + n0_texto_ancho(f, PULSA) + 6, 752, 14, 3, BLANCO);
}

// --- Outer Wilds: un agujero negro se lo traga todo ------------------------------------------------------

// Lo que cae: `n` brazos que se enrollan. Cada uno ocupa `parte` por ciento de lo que hay hasta el siguiente.
static void remolino(n0_lienzo_t *l, int32_t n, int32_t r0, int32_t vueltas, int32_t parte, uint8_t v) {
    // Cuanto más cerca, más corre: `r16` avanza en dieciseisavos de punto, lo justo para no dejar huecos.
    for (int32_t i = 0; i < n; i++)
        for (int32_t r16 = r0 * 16, paso; r16 < 540 * 16; r16 += paso) {
            const int32_t r = r16 / 16, g = i * 3600 / n + vueltas * 16000 / (r16 + 960), corre = r * vueltas / (r + 60) * 1750 / (r + 60) / 1000;
            paso = corre > 23 ? 1 : 24 / (corre + 1);
            // Lo que hay de un brazo a otro hacia fuera, de lado y, de esas dos, en perpendicular.
            const int32_t s = 3600 / n * (r + 60) / vueltas * (r + 60) / 1000 + 1, t = 63 * r / (10 * n) + 1;
            const int32_t hay = s > t ? s * t / (s + t * 2 / 5) : s * t / (t + s * 2 / 5);
            const xy_t q = polar(CX, CY, r, g);
            disco(l, q.x, q.y, 1 + hay * parte / 200, v);
        }
}
static void agujero(n0_lienzo_t *l, int32_t r) {
    // Lo de detrás se ve por encima y por debajo, doblado; lo de delante lo cruza.
    for (int32_t i = 0; i < 8; i++) {
        const int32_t q = r + 52 + i * 15 - i * i / 2;
        aro(l, CX, CY, q, q - 8 + i, BLANCO);
    }
    aro(l, CX, CY, r + 32, r + 6, BLANCO);
    disco(l, CX, CY, r, NEGRO);
    for (int32_t y = -30; y <= 30; y++) {
        const int32_t m = 300 - y * y * 300 / 1000;
        caja(l, CX - m, CY + y, 2 * m, 1, n0_abs(y) > 26 || (y % 9 == 0 && y) ? NEGRO : BLANCO);
    }
}
static void engullido(n0_lienzo_t *l, const final_t *a, int k) {
    todo(l, NEGRO);
    switch (k) {
        case 0:
            n0_cielo_estrellas(l, (n0_rect_t){0, 0, W, H}, 31, BLANCO);
            n0_cielo_sistema(l, CX, CY, 900, 7, NULL, 0, BLANCO);
            disco(l, CX, CY, 74, NEGRO);
            aro(l, CX, CY, 70, 58, BLANCO);
            return;
        case 1:
            remolino(l, 9, 60, 420, 22, BLANCO);
            n0_cielo_astro(l, N0_ASTRO_LUMBRE, 96, 190, 44, BLANCO);
            n0_cielo_astro(l, N0_ASTRO_GIGANTE, 372, 640, 66, BLANCO);
            disco(l, CX, CY, 66, NEGRO);
            aro(l, CX, CY, 62, 52, BLANCO);
            del_reves(l);
            return;
        case 2: remolino(l, 6, 60, 900, 50, BLANCO); disco(l, CX, CY, 84, NEGRO); return;
        case 3: remolino(l, 4, 90, 1500, 50, BLANCO); disco(l, CX, CY, 130, NEGRO); del_reves(l); return;
        case 4:
            n0_cielo_estrellas(l, (n0_rect_t){0, 0, W, H}, 31, BLANCO);
            agujero(l, 96);
            return;
        case 5:  // y por el otro lado sale todo, en blanco
            for (int32_t i = 0; i < 64; i++) {
                const uint32_t d = n0_dado((uint32_t)i + 200u);
                const int32_t g = i * 3600 / 64 + (int32_t)(d % 30u), r0 = 150 + (int32_t)((d >> 7) % 120u);
                raya(l, polar(CX, CY, r0, g), polar(CX, CY, r0 + 120 + (int32_t)((d >> 15) % 300u), g), 2, 13, 1, BLANCO);
            }
            disco(l, CX, CY, 116, BLANCO);
            del_reves(l);
            return;
        default: break;
    }
    n0_cielo_estrellas(l, (n0_rect_t){0, 0, W, H}, 31, BLANCO);
    aro(l, CX, CY, 236, 222, BLANCO);
    aro(l, CX, CY, 218, 215, BLANCO);
    disco(l, CX, CY, 214, NEGRO);
    palabras(l, a, CY, 356, 1, false, BLANCO);
    n0_cielo_astro(l, N0_ASTRO_HUECO, 92, 118, 58, BLANCO);
    n0_cielo_astro(l, N0_ASTRO_GEMELOS, 398, 652, 46, BLANCO);
    n0_cielo_astro(l, N0_ASTRO_COMETA, 380, 100, 26, BLANCO);
    boton(l, a, 744, 23, BLANCO);
}

// --- Abisal: un calamar gigante, y su tinta ---------------------------------------------------------------

// Un brazo, desde (x, y) y hacia `g`. Se dobla `curva` por paso, cada vez más, y las ventosas van por dentro.
static void brazo(n0_lienzo_t *l, int32_t x, int32_t y, int32_t g, int32_t largo, int32_t r0, int32_t curva, uint8_t v) {
    int32_t fx = x * 1000, fy = y * 1000, a = g * 100;
    for (int pasada = 0; pasada < 2; pasada++) {
        fx = x * 1000;
        fy = y * 1000;
        a = g * 100;
        int32_t luego = 0;
        for (int32_t t = 0; t < largo; t += 2) {
            const int32_t queda = largo - t, r = 3 + r0 * queda / largo;
            a += curva * (40 + 200 * t / largo) / 10;
            fx += 2 * n0_seno(a / 100);
            fy -= 2 * coseno(a / 100);
            if (!pasada) {
                disco(l, fx / 1000, fy / 1000, r, v);
                continue;
            }
            if (t < luego || r < 7) continue;
            const int32_t s = r * 42 / 100, lado = curva < 0 ? -900 : 900;
            const xy_t q = polar(fx / 1000, fy / 1000, r - s - 2, a / 100 + lado);
            disco(l, q.x, q.y, s, !v);
            if (s > 5) disco(l, q.x, q.y, s / 2, v);
            luego = t + 2 * s + 6;
        }
    }
}
static void borron(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, uint32_t semilla, uint8_t v) {
    disco(l, cx, cy, r, v);
    for (int32_t i = 0; i < 26; i++) {
        const uint32_t d = n0_dado((uint32_t)i + semilla);
        const int32_t g = i * 138 + (int32_t)(d % 90u), q = r * (12 + (int32_t)((d >> 8) % 24u)) / 100, lejos = r * (84 + (int32_t)((d >> 15) % 62u)) / 100;
        const xy_t s = polar(cx, cy, lejos, g);
        disco(l, s.x, s.y, q, v);
        if (d >> 28 > 9) raya(l, polar(cx, cy, r * 8 / 10, g), s, 2 * q, q, 1, v);
    }
}
static void de_las_profundidades(n0_lienzo_t *l, const final_t *a, int k) {
    // Desde dónde sale cada brazo, hacia dónde, cuánto mide, lo gordo que es y cuánto se dobla.
    static const int16_t B[8][6] = {
        {70, 860, 40, 700, 50, -26}, {400, 860, -60, 760, 56, 30}, {240, 880, 0, 620, 62, 34}, {-60, 560, 900, 350, 44, -34},
        {540, 430, -900, 480, 46, -34}, {-50, 160, 1150, 440, 38, 38}, {530, 60, -1250, 460, 40, 36}, {240, -70, 1700, 330, 34, -46}};
    todo(l, BLANCO);
    if (k == 0) {
        n0_mar_ola(l, 0, 92, W, 3, NEGRO);
        n0_mar_buceador(l, 214, 392, NEGRO);
        n0_mar_burbujas(l, 222, 384, NEGRO);
        brazo(l, 60, 880, 60, 230, 40, -40, NEGRO);
        brazo(l, 390, 880, -40, 170, 40, 44, NEGRO);
        return;
    }
    if (k < 4) {
        const int n = k == 1 ? 3 : 8;
        for (int i = 0; i < n; i++) brazo(l, B[i][0], B[i][1], B[i][2], B[i][3] * (k == 3 ? 118 : 100) / 100, B[i][4] * (k == 3 ? 132 : 100) / 100, B[i][5], NEGRO);
        if (k < 3) {
            disco(l, 226, 398, 26, BLANCO);
            n0_mar_buceador(l, 214, 392, NEGRO);
        }
        if (k & 1) del_reves(l);
        return;
    }
    if (k < 6) {
        borron(l, CX, CY, k == 4 ? 120 : 214, 11, NEGRO);
        borron(l, 90, 180, k == 4 ? 52 : 132, 50, NEGRO);
        borron(l, 410, 640, k == 4 ? 60 : 140, 90, NEGRO);
        if (k == 5) borron(l, 60, 690, 96, 130, NEGRO);
        return;
    }
    todo(l, NEGRO);
    brazo(l, 40, 860, 60, 400, 46, -40, BLANCO);
    brazo(l, 440, 860, -60, 400, 46, 40, BLANCO);
    palabras(l, a, 300, 420, 1, false, BLANCO);
    n0_mar_buceador(l, 226, 482, BLANCO);
    n0_mar_burbujas(l, 234, 474, BLANCO);
    boton(l, a, 566, 23, BLANCO);
}

// --- Vinilo: un altavoz a todo volumen -----------------------------------------------------------------------

// El cono, que con `empuja` sale hacia fuera.
static void cono(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, bool empuja, uint8_t v) {
    disco(l, cx, cy, r, v);
    aro(l, cx, cy, r * 94 / 100, r * 90 / 100, !v);
    disco(l, cx, cy, r * (empuja ? 86 : 78) / 100, !v);
    disco(l, cx, cy, r * (empuja ? 80 : 74) / 100, v);
    for (int32_t g = 0; g < 3600; g += 100)  // los pliegues del papel
        raya(l, polar(cx, cy, r * (empuja ? 52 : 38) / 100, g), polar(cx, cy, r * (empuja ? 76 : 70) / 100, g), 1 + r / 120, 2 + r / 60, 1, !v);
    disco(l, cx, cy, r * (empuja ? 46 : 32) / 100, !v);
    disco(l, cx, cy, r * (empuja ? 41 : 28) / 100, v);
    brillo(l, cx, cy, r * (empuja ? 31 : 20) / 100, !v);
}
// La onda, de arriba abajo: cada renglón, una barra. En el hueco del centro van las palabras.
static void onda(n0_lienzo_t *l, int32_t semilla, int32_t fuerza, int32_t hueco, uint8_t v) {
    for (int32_t y = 8, i = 0; y < H; y += 16, i++) {
        const int32_t lejos = n0_abs(y - CY);
        if (lejos < hueco) continue;
        const int32_t golpe_ = 300 + n0_abs(n0_seno(i * 517 + semilla)) * 4 / 10 + (int32_t)(n0_dado((uint32_t)(i + semilla)) % 300u);
        const int32_t m = fuerza * golpe_ / 1000 * (hueco ? 1000 : 1150 - lejos) / 1000;
        n0_rect_redondo(l, (n0_rect_t){(int16_t)(CX - (m > CX ? CX : m)), (int16_t)(y - 5), (int16_t)(2 * (m > CX ? CX : m)), 11}, m > CX ? 0 : 5, v);
    }
}
static void a_todo_volumen(n0_lienzo_t *l, const final_t *a, int k) {
    todo(l, BLANCO);
    switch (k) {
        case 0:
        case 1:
            n0_rect_redondo(l, (n0_rect_t){12, 12, W - 24, H - 24}, 26, NEGRO);
            cono(l, CX, 176, 98, k == 1, BLANCO);
            cono(l, CX, 532, 212, k == 1, BLANCO);
            for (int32_t i = 0; i < 4; i++) disco(l, i & 1 ? W - 44 : 44, i & 2 ? H - 44 : 44, 9, BLANCO);
            if (k == 1) del_reves(l);
            return;
        case 2: cono(l, CX, CY, 330, false, NEGRO); return;
        case 3:  // el cono sale, y el ruido lo rompe todo alrededor
            for (int32_t r = 620, i = 0; r > 250; r -= 62, i++) estallido(l, CX, CY, r, r * 86 / 100, 22, i * 40, 1, i & 1 ? BLANCO : NEGRO);
            cono(l, CX, CY, 214, true, BLANCO);
            del_reves(l);
            return;
        case 4: onda(l, 40, 250, 0, NEGRO); return;
        case 5: onda(l, 900, 420, 0, NEGRO); del_reves(l); return;
        default: break;
    }
    onda(l, 333, 300, 150, NEGRO);
    palabras(l, a, CY, 430, 1, false, NEGRO);
    boton(l, a, 736, 23, NEGRO);
}

// --- Alhambra: una granada, que por algo es de aquí ---------------------------------------------------------------

// Un grano suelto, con la punta hacia `g`.
static void grano(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t g, uint8_t v) {
    for (int32_t t = 0; t <= 6; t++) {
        const xy_t q = polar(cx, cy, r * t / 7, g);
        disco(l, q.x, q.y, r * (12 - t) / 12, v);
    }
    brillo(l, cx, cy, r * 62 / 100, !v);
}
// Los granos, apretados y con sus caras, donde diga la estrella (o en todas partes, con `r` a cero). `q` es
// lo que hay de uno a otro.
static void granos(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t q, uint8_t v) {
    const int32_t alto = q * 87 / 100;
    for (int32_t j = -H / alto; j <= H / alto; j++)
        for (int32_t i = -W / q; i <= W / q; i++) {
            const int32_t x = i * q + (j & 1 ? q / 2 : 0), y = j * alto, ax = n0_abs(x), ay = n0_abs(y), m = ax > ay ? ax : ay;
            if (r && ax + ay > r - q * 7 / 10 && m > (r - q * 7 / 10) * 7 / 10) continue;
            const uint32_t d = n0_dado((uint32_t)(j * 64 + i + 4096));
            xy_t c[12];
            for (int32_t k = 0; k < 12; k++) {  // un hexágono con las esquinas matadas, y ninguno igual
                const int32_t lado = q * (53 - (int32_t)(n0_dado(d + (uint32_t)(k / 2)) % 6u)) / 100 - 2;
                c[k] = polar(cx + x, cy + y, lado, k / 2 * 600 + (k & 1 ? 110 : -110));
            }
            poligono(l, c, 12, 1, v);
            brillo(l, cx + x, cy + y, q * 30 / 100, !v);
        }
}
// La fruta, a píxel gordo y con la luz por la izquierda. Con `abre`, una estrella de ocho por la que se ve lo de dentro.
static void granada(n0_lienzo_t *l, int32_t cx, int32_t cy, int32_t r, int32_t abre, int32_t giro) {
    static const uint8_t T[4][4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
    enum { C = 4 };
    // La corona.
    for (int32_t i = -2; i <= 2; i++) {
        const xy_t q[3] = {{cx + i * r / 9 - r / 9, cy - r * 9 / 10}, {cx + i * r / 9 + r / 9, cy - r * 9 / 10}, {cx + i * r * 24 / 100, cy - r * (142 - 5 * n0_abs(i)) / 100}};
        poligono(l, q, 3, C, BLANCO);
    }
    for (int32_t j = -r / C; j <= r / C; j++)
        for (int32_t i = -r * 11 / 10 / C; i <= r * 11 / 10 / C; i++) {
            const int32_t x = i * C * 10 / 11, y = j * C, d = x * x + y * y;
            if (d > r * r) continue;
            const int32_t a = x + r * 42 / 100, b = y + r * 42 / 100, luz = 17 - (a * a + b * b) * 13 / (r * r);
            const bool borde = d > (r - 7) * (r - 7);
            caja(l, cx + i * C, cy + j * C, C, C, borde || luz > T[j & 3][i & 3] ? BLANCO : NEGRO);
        }
    if (!abre) return;
    n0_patio_estrella(l, cx, cy, abre + 16, giro, NEGRO);
    n0_patio_estrella(l, cx, cy, abre + 10, giro, BLANCO);
    n0_patio_estrella(l, cx, cy, abre, giro, NEGRO);
    granos(l, cx, cy, abre, abre > 120 ? 42 : 30, BLANCO);
}
static void revienta(n0_lienzo_t *l, const final_t *a, int k) {
    todo(l, NEGRO);
    switch (k) {
        case 0: granada(l, CX, 430, 176, 0, 0); return;
        case 1: granada(l, CX, 430, 196, 84, 0); del_reves(l); return;
        case 2: granada(l, CX, 430, 214, 190, 0); return;
        case 3:
        case 4:
            for (int32_t i = 0; i < 90; i++) {
                const uint32_t d = n0_dado((uint32_t)i + (k == 3 ? 5u : 300u));
                const int32_t g = i * 1375 + (int32_t)(d % 60u), r = (k == 3 ? 40 : 90) + i * (k == 3 ? 42 : 46) / 10;
                const xy_t q = polar(CX, CY, r, g);
                grano(l, q.x, q.y, (k == 3 ? 9 : 12) + r / 17, g, BLANCO);
            }
            if (k == 4) del_reves(l);
            return;
        case 5: granos(l, CX, CY, 0, 76, BLANCO); return;
        default: break;
    }
    granos(l, CX, CY, 0, 76, BLANCO);
    del_reves(l);
    const n0_rect_t c = {22, 244, W - 44, 312};
    n0_patio_cartela(l, (n0_rect_t){(int16_t)(c.x - 8), (int16_t)(c.y - 8), (int16_t)(c.w + 16), (int16_t)(c.h + 16)}, BLANCO);
    n0_patio_cartela(l, c, NEGRO);
    palabras(l, a, CY - 4, 352, 1, false, BLANCO);
    const n0_fuente_t *f = fuerte(a);
    const int32_t w = n0_texto_ancho(f, PULSA) + 24;
    n0_patio_cartela(l, (n0_rect_t){(int16_t)(CX - w / 2 - 8), 696, (int16_t)(w + 16), 80}, BLANCO);
    n0_patio_cartela(l, (n0_rect_t){(int16_t)(CX - w / 2), 704, (int16_t)w, 64}, NEGRO);
    centrado(l, f, CX, base_en(f, 736), PULSA, BLANCO);
}

// --- Lo de fuera ---------------------------------------------------------------------------------------------------

void n0_final_cuadro(n0_lienzo_t *l, const n0_maqueta_t *m, int cuadro, const char *titulo) {
    static void (*const TEMAS[])(n0_lienzo_t *, const final_t *, int) = {
        [N0_CAJA_SOMBRA] = con_nitro, [N0_CAJA_REDONDA] = una_bolita, [N0_CAJA_RAYA] = de_un_tiron, [N0_CAJA_VENTANA] = explota,
        [N0_CAJA_GRUPO] = amanece, [N0_CAJA_BISEL] = se_ha_colgado, [N0_CAJA_CHAPA] = engullido, [N0_CAJA_MAR] = de_las_profundidades,
        [N0_CAJA_SURCO] = a_todo_volumen, [N0_CAJA_CARTELA] = revienta,
    };
    const bool hay = (unsigned)m->cajas < sizeof(TEMAS) / sizeof(TEMAS[0]) && TEMAS[m->cajas];
    const final_t a = {m, titulo};
    if (cuadro >= 0) TEMAS[hay ? (int)m->cajas : N0_CAJA_SOMBRA](l, &a, cuadro % N0_FINAL_CUADROS);
}
