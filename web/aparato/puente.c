// nitr0S en el navegador: el mismo núcleo y las mismas aplicaciones que lleva el aparato, con
// los datos de muestra del simulador. La página solo le da teclas y le lee el lienzo.
#define guion_ejecutar static no_se_usa
#include "../../firmware/sim/guion.c"
#include "../../firmware/nucleo/portada.h"
#include "../../firmware/nucleo/version.h"
#include "../../firmware/nucleo/mar.h"
#include "../../firmware/nucleo/estampas.h"

#define EXPORTA(n) __attribute__((export_name(n)))
__attribute__((import_module("env"), import_name("avisar"))) void js_avisar(int ms);

static n0_lanzador_t g_l;
static bool g_dormido;

static n0_err_t avisar_en(n0_ctx_t *c, uint32_t ms) {
    (void)c;
    js_avisar((int)ms);
    return N0_OK;
}

// Buscar redes y entrar en una: en el aparato, el bucle hace el trabajo y vuelve a entregar el
// mismo evento. Aquí eso lo pide la página un momento después.
static bool g_recoger;
static n0_evento_t g_ultimo;
static n0_err_t buscar(n0_ctx_t *c) { g_recoger = true; return ALMACEN_FALSO.wifi_buscar(c); }
static n0_err_t conectar(n0_ctx_t *c, const char *red, const char *clave) {
    g_recoger = true;
    return ALMACEN_FALSO.wifi_conectar(c, red, clave);
}

static void texto(n0_entidad_t e, uint16_t tipo, uint16_t campo, const char *s) {
    n0_almacen_fijar(&g_almacen, e, tipo, campo, s, (uint16_t)strlen(s));
}
static void entero8(n0_entidad_t e, uint16_t tipo, uint16_t campo, int64_t t) {
    uint8_t b[8];
    for (int k = 7; k >= 0; k--) { b[k] = (uint8_t)(t & 0xFF); t >>= 8; }
    n0_almacen_fijar(&g_almacen, e, tipo, campo, b, 8);
}

static void sembrar(void) {
    const int64_t ahora = (int64_t)time(NULL), hoy = ahora / 86400;
    static const char *COMPRA[] = {"Leche entera", "Pan de centeno", "Café molido", "Tomates",
                                   "Pilas AAA", "Aceite de oliva", "Naranjas", "Arroz"};
    for (size_t i = 0; i < sizeof(COMPRA) / sizeof(COMPRA[0]); i++)
        texto(n0_almacen_crear(&g_almacen, 10), 10, 1, COMPRA[i]);

    const struct { const char *t; int64_t cuando; bool cada_dia; } RECS[] = {
        {"Creatina", hoy * 86400 + 9 * 3600, true},
        {"Llamar al dentista", hoy * 86400 + 17 * 3600 + 1800, false},
        {"Sacar la basura", hoy * 86400 + 21 * 3600 + 1800, false},
        {"Entregar la práctica", (hoy + 1) * 86400 + 12 * 3600, false},
        {"Comprar el regalo", 0, false}};
    for (size_t i = 0; i < sizeof(RECS) / sizeof(RECS[0]); i++) {
        n0_entidad_t e = n0_almacen_crear(&g_almacen, 12);
        texto(e, 12, 1, RECS[i].t);
        if (RECS[i].cuando) entero8(e, 12, 4, RECS[i].cuando);
        if (RECS[i].cada_dia) n0_almacen_fijar(&g_almacen, e, 12, 5, "\x01", 1);
    }

    // El almacén de mentira da el mismo banco para cualquier hash, y un mazo si empieza por 6 o 7.
    static const char *BANCOS[][3] = {{"Constitución, título I", "tai", "1"},
                                      {"Redes, direccionamiento IP", "tai", "2"},
                                      {"Psicología del aprendizaje", "psicologia", "3"},
                                      {"Vocabulario de inglés, unidad 4", "tarjetas", "6"},
                                      {"Fechas de la Constitución", "tarjetas", "7"}};
    for (size_t i = 0; i < sizeof(BANCOS) / sizeof(BANCOS[0]); i++) {
        n0_entidad_t e = n0_almacen_crear(&g_almacen, 20);
        char h[65];
        memset(h, BANCOS[i][2][0], 64);
        h[64] = 0;
        texto(e, 20, 2, BANCOS[i][0]);
        texto(e, 20, 3, BANCOS[i][1]);
        texto(e, 20, 1, h);
    }

    static const struct { const char *t; int hace_min; } NOTAS[] = {
        {"Ideas para el cumpleaños\n\nReservar mesa en el sitio nuevo de la plaza. Mirar si hay algo en el teatro ese "
         "fin de semana.", 25},
        {"Cosas para el viaje\nLa cámara, el cargador y una linterna", 26 * 60},
        {"Libros pendientes\nEl infinito en un junco", 5 * 1440}};
    for (size_t i = 0; i < sizeof(NOTAS) / sizeof(NOTAS[0]); i++) {
        n0_entidad_t e = n0_almacen_crear(&g_almacen, 13);
        texto(e, 13, 1, NOTAS[i].t);
        entero8(e, 13, 2, ahora - NOTAS[i].hace_min * 60);
    }

    n0_entidad_t e = n0_almacen_crear(&g_almacen, 50);
    texto(e, 50, 1, "5555555555555555555555555555555555555555555555555555555555555555");
    n0_almacen_fijar(&g_almacen, e, 50, 2, "\0\0\0\x04", 4);

    // El formato es el de servidor/internal/tiempo/prevision.go. Sin hora de elaboración no pone que
    // sea de AEMET, y no lo es: está inventado.
    static const struct { uint8_t c; int8_t max, min; uint8_t prob, mm, viento, tarde; } D[] = {
        {4, 13, 6, 60, 12, 18, 2}, {1, 15, 4, 5, 0, 9, 1},  {8, 11, 7, 95, 0, 42, 8}, {7, 2, -3, 80, 0, 25, 3},
        {9, 19, 8, 5, 0, 14, 0},   {0, 16, 2, 0, 0, 12, 0}, {3, 9, -1, 10, 0, 4, 0}};
    static uint8_t b[400], det[9 + 16];
    const uint8_t cab[14] = {1, 0, (uint8_t)(hoy >> 8), (uint8_t)hoy, 7, 19, 7, 'G', 'r', 'a', 'n', 'a', 'd', 'a'};
    memcpy(b, cab, 14);
    det[0] = 1, det[1] = cab[2], det[2] = cab[3], det[7] = 2, det[8] = 4;
    uint16_t w = 14;
    for (int i = 0; i < 7; i++) {
        const uint8_t d[12] = {D[i].c, (uint8_t)D[i].max, (uint8_t)D[i].min, D[i].prob, 0, D[i].mm,
                               D[i].viento, 72, 505 >> 8, 505 & 255, 1081 >> 8, 1081 & 255};
        memcpy(b + w, d, 12);
        w = (uint16_t)(w + 12);
        const uint8_t medios[4] = {i == 2 ? 5 : D[i].c, (uint8_t)(D[i].prob * 3 / 4), D[i].tarde, D[i].prob};
        if (i < 4) memcpy(det + 9 + 4 * i, medios, 4);
    }
    for (int i = 0; i < 19; i++) {
        static const int CURVA[8] = {2, 1, 0, 5, 9, 10, 6, 4};
        const int h = i % 8, m = D[i / 8].min, r = D[i / 8].max - m;
        b[w++] = h == 7 ? 0 : h % 3 == 2 ? 1 : D[i / 8].c;
        b[w++] = (uint8_t)(m + r * CURVA[h] / 10);
        b[w++] = (uint8_t)(D[i / 8].prob * (h % 4) / 3);
    }
    e = n0_almacen_crear(&g_almacen, 40);
    n0_almacen_fijar(&g_almacen, e, 40, 2, "\0\x09", 2);
    n0_almacen_fijar(&g_almacen, e, 40, 3, "\0\x51", 2);
    entero8(e, 40, 4, ahora - 600);
    n0_almacen_fijar(&g_almacen, e, 40, 6, "\x01", 1);
    n0_almacen_fijar(&g_almacen, e, 40, 7, det, sizeof(det));
    n0_almacen_fijar(&g_almacen, e, 40, 5, b, w);
    n0_almacen_fijar(&g_almacen, e, 40, 1, "\x01", 1);

    // El horario, el mismo todos los días para que siempre haya algo que ver.
    static const cosa_t DIA[] = {{480, 510, "Desayuno", ""},
                                 {540, 630, "Psicología del aprendizaje", "Aula 3"},
                                 {660, 780, "Estadística", "Aula 12"},
                                 {840, 900, "Comida", ""},
                                 {960, 1080, "Biblioteca", "Repasar redes"},
                                 {1110, 1170, "Inglés", "Escuela de idiomas"},
                                 {1200, 1260, "Piscina", ""},
                                 {1320, 1380, "Leer", ""}};
    static uint8_t sem[2048] = {1, 0, 0, 7};
    w = 4;
    for (uint16_t i = 0; i < 7; i++) w = dia_a_bytes(sem, w, i, DIA, 8);
    e = n0_almacen_crear(&g_almacen, 70);
    n0_almacen_fijar(&g_almacen, e, 70, 1, sem, w);

    static const struct { int d, mas; uint16_t ini, fin; const char *que, *donde; } C[] = {
        {-9, 0, 540, 600, "Dentista", ""},       {-4, 0, 1080, 1140, "Peluquería", ""},
        {0, 0, 600, 690, "Examen de Estadística", "Aula magna"},
        {0, 0, 1020, 0xFFFF, "Recoger el paquete", ""},
        {0, 0, 1230, 1380, "Cena", "Casa Paco"}, {3, 2, 1080, 720, "Inmersión en Cabo de Gata", "San José"},
        {8, 0, 0xFFFF, 0xFFFF, "Cumpleaños de Paola", ""}, {12, 0, 1020, 1080, "Revisión del coche", ""}};
    static uint8_t cal[2048];
    const int64_t desde = hoy - 45, hasta = hoy + 300;
    const uint8_t ccab[5] = {1, (uint8_t)(desde >> 8), (uint8_t)desde, (uint8_t)(hasta >> 8), (uint8_t)hasta};
    memcpy(cal, ccab, 5);
    w = 5;
    for (size_t i = 0; i < sizeof(C) / sizeof(C[0]); i++) {
        const int64_t d = hoy + C[i].d;
        const size_t nt = strlen(C[i].que), nl = strlen(C[i].donde);
        const uint8_t k[9] = {(uint8_t)(d >> 8), (uint8_t)d, (uint8_t)C[i].mas, (uint8_t)(C[i].ini >> 8),
                              (uint8_t)C[i].ini, (uint8_t)(C[i].fin >> 8), (uint8_t)C[i].fin, (uint8_t)nt, (uint8_t)nl};
        memcpy(cal + w, k, 9);
        memcpy(cal + w + 9, C[i].que, nt);
        memcpy(cal + w + 9 + nt, C[i].donde, nl);
        w = (uint16_t)(w + 9 + nt + nl);
    }
    e = n0_almacen_crear(&g_almacen, 80);
    n0_almacen_fijar(&g_almacen, e, 80, 1, cal, w);
}

EXPORTA("lienzo") uint8_t *lienzo(void) { return g_bits; }

EXPORTA("arrancar") int arrancar(int tema) {
    g_gustos_falsos[N0_GUSTO_TEMA] = tema;
    n0_almacen_init(&g_almacen, g_log, sizeof(g_log), 0xD0, dueno, g_valores, sizeof(g_valores));
    n0_almacen_activar(&g_almacen);
    sembrar();
    n0_almacen_formato_instante(formato_instante_local);
    n0_almacen_reloj(ahora_s_local, desfase_local);
    n0_fusion_ordenar(&g_almacen.fus);
    static n0_servicios_t sv;
    sv = componer();
    sv.tablero_hora = hora_del_guion;
    sv.tests_plan = plan_del_guion;
    sv.avisar_en = avisar_en;
    sv.wifi_buscar = buscar;
    sv.wifi_conectar = conectar;
    n0_diario_cargar(NULL, 0, NULL);  // al cambiar de tema se arranca otra vez
    sembrar_pomodoros();
    sembrar_diario();
    n0_lanzador_init(&g_l, &sv, ahora_us);
    memset(&g_contab, 0, sizeof(g_contab));
    n0_arbitro_init(&g_arbitro, &g_contab, ahora_us);
    n0_lanzador_arbitro(&g_l, &g_arbitro);
    n0_arbitro_despertar(&g_arbitro, N0_DESPERTAR_BOTON);
    return n0_registrar_apps(&g_l);
}

EXPORTA("pintar") void pintar(void) {
    n0_lienzo_t lz;
    const n0_maqueta_t *m = n0_tema(g_gustos_falsos[N0_GUSTO_TEMA]);
    n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
    if (g_dormido) {
        static n0_trozo_fila_t filas[N0_HOJA_FILAS_TOTAL];
        if (!n0_pintar_apagado(&g_l, &lz, m, NITR0S_VERSION, filas)) n0_portada(&lz, NITR0S_VERSION, "APAGADO", m);
        return;
    }
    n0_apps_fijar_fpp(&g_l, n0_filas_por_pagina(&n0_maqueta_densa, ALTO));
    n0_apps_fijar_caja(&g_l, &n0_maqueta_densa, ANCHO, ALTO);
    n0_pintar(&g_l, &lz, m);
}

// Una de las seis teclas, corta o larga, con el mapa de fábrica. En el inicio, atrás duerme; y
// dormido, cualquiera despierta.
// Devuelve 1 si hay que llamar a recoger() dentro de un momento.
EXPORTA("tecla") int tecla(int cual, int larga, int veces) {
    n0_teclas_t t;
    n0_teclas_defecto(&t);
    if (g_dormido) { g_dormido = false; return 0; }
    const uint8_t a = larga && t.larga[cual] != N0_ACT__MAX ? t.larga[cual] : t.corta[cual];
    if (a == N0_ACT__MAX) return 0;
    if (n0_activa(&g_l) < 0 && a == N0_ACT_ATRAS && !g_l.error_pendiente) { g_dormido = true; return 0; }
    g_ultimo = (n0_evento_t){N0_EV_ACCION, a, (uint8_t)(veces > 0 ? veces : 1), 0};
    g_recoger = false;
    n0_evento(&g_l, &g_ultimo);
    return g_recoger;
}
EXPORTA("recoger") void recoger(void) {
    n0_evento(&g_l, &g_ultimo);
    g_recoger = false;
}
EXPORTA("encendido") void encendido(void) { g_dormido = !g_dormido; }
EXPORTA("dormido") int dormido(void) { return g_dormido; }
EXPORTA("plazo") void plazo(void) {
    const n0_evento_t ev = {N0_EV_PLAZO, 0, 0, 0};
    n0_evento(&g_l, &ev);
}
EXPORTA("tema") void tema(int t) { g_gustos_falsos[N0_GUSTO_TEMA] = t; }
EXPORTA("tema_puesto") int tema_puesto(void) { return g_gustos_falsos[N0_GUSTO_TEMA]; }
EXPORTA("apagado") void apagado(int trozos) { g_gustos_falsos[N0_GUSTO_APAGADO] = trozos; }
// Vuelve al inicio y abre la app número `i` del registro; con -1 se queda en el inicio.
EXPORTA("abrir") void abrir(int i) {
    g_dormido = false;
    while (n0_activa(&g_l) >= 0) n0_cerrar(&g_l);
    if (i >= 0 && i < n0_apps_n()) n0_abrir(&g_l, n0_apps_app(i)->id, true);
}
EXPORTA("activa") int activa(void) { return n0_activa(&g_l); }
EXPORTA("nombre") const char *nombre(int i) { return i >= 0 && i < n0_apps_n() ? n0_apps_app(i)->id : ""; }

// El aviso de un recordatorio, con el texto que haya en el buzón: una estampa de su animación o,
// con -1, el cartel. Devuelve cuántas tiene en ese tema.
static char g_buzon[64];
EXPORTA("aviso") int aviso(int t, int cuadro, int minutos) {
    static n0_alarma_t q;
    n0_lienzo_t lz;
    const n0_maqueta_t *m = n0_tema(t);
    snprintf(q.hora, sizeof(q.hora), "%02d:%02d", minutos / 60 % 24, minutos % 60);
    snprintf(q.texto, sizeof(q.texto), "%s", g_buzon);
    n0_lienzo_init(&lz, g_bits, ANCHO, ALTO);
    if (cuadro < 0) n0_alarma_cartel(&lz, m, &q, 1, 1, q.hora);
    else n0_alarma_cuadro(&lz, m, cuadro, &q, 1, 1, q.hora);
    return n0_alarma_cuadros(m);
}

// Lo que se escribe en la página llega a la lista como llegaría del panel: una entidad nueva en el
// mismo almacén. El texto, en UTF-8, se deja antes en buzon().
EXPORTA("buzon") char *buzon(void) { return g_buzon; }
static void avisa_datos(void) {
    n0_fusion_ordenar(&g_almacen.fus);
    const n0_evento_t ev = {N0_EV_DATOS_CAMBIADOS, 0, 0, 0};
    n0_evento(&g_l, &ev);
}
EXPORTA("anadir_compra") int anadir_compra(void) {
    g_buzon[sizeof(g_buzon) - 1] = 0;
    const n0_entidad_t e = n0_almacen_crear(&g_almacen, 10);
    texto(e, 10, 1, g_buzon);
    avisa_datos();
    return (int)e.seq;
}

// Los artículos se cambian y se quitan por número: el contador con el que nació cada uno.
static const n0_ent_t *articulo(int numero) {
    for (int i = 0; i < g_almacen.fus.n; i++) {
        const n0_ent_t *e = &g_almacen.fus.ents[i];
        if (e->tipo == 10 && (int)e->id.seq == numero && n0_ent_viva(&g_almacen.fus, e)) return e;
    }
    return NULL;
}
EXPORTA("compra_cambiar") void compra_cambiar(int numero) {
    const n0_ent_t *e = articulo(numero);
    if (!e) return;
    texto(e->id, 10, 1, g_buzon);
    avisa_datos();
}
EXPORTA("compra_quitar") void compra_quitar(int numero) {
    const n0_ent_t *e = articulo(numero);
    if (!e) return;
    n0_almacen_borrar(&g_almacen, e->id, 10);
    avisa_datos();
}

// El Pomodoro: 1 si acaba de terminar y hay que enseñarlo.
EXPORTA("pomodoro") int pomodoro(void) {
    n0_pomo_t *p = n0_pomo();
    n0_pomo_foto_t f;
    if (p->d.estado != N0_POMO_CORRIENDO) return 0;
    n0_pomo_foto(p, (int64_t)time(NULL), &f);
    if (!f.terminado || p->avisado) return 0;
    p->avisado = true;
    return n0_apps_pomodoro_delante(&g_l);
}

// --- La noche, en movimiento -------------------------------------------------
//
// La pantalla de apagado de Abisal con el agua viva. Los dibujos son los del aparato; aquí solo
// se mueven. `t` son décimas de segundo.
static uint8_t g_noche[sizeof(g_bits)], g_cielo[sizeof(g_bits)];
static int32_t sen(int32_t g) {  // de grados a -1000…1000, sin tabla
    g %= 360;
    if (g < 0) g += 360;
    const int32_t s = g >= 180 ? -1 : 1, x = g % 180, q = x * (180 - x);
    return s * 4000 * q / (40500 - q);
}
static void luz(uint8_t *b, int32_t x, int32_t y) {
    if (x >= 0 && x < ANCHO && y >= 0 && y < ALTO) b[y * 60 + (x >> 3)] &= (uint8_t)~(0x80 >> (x & 7));
}
static bool hay(const n0_estampa_t *e, int32_t x, int32_t y) {
    return n0_estampa_bits(e)[y * ((e->w + 7) / 8) + (x >> 3)] >> (7 - (x & 7)) & 1;
}
EXPORTA("noche") uint8_t *noche(int t) {
    enum { AGUA = 268 };
    static bool hecho;
    if (!hecho) {
        n0_lienzo_t lz;
        n0_lienzo_init(&lz, g_cielo, ANCHO, ALTO);  // que además lo limpia
        memset(g_cielo, 0xFF, sizeof(g_cielo));
        n0_mar_via_lactea(&lz, AGUA - 16, 214, N0_PAPEL);
        hecho = true;
    }
    memcpy(g_noche, g_cielo, sizeof(g_noche));
    // Una fugaz cada once segundos.
    const int32_t f = t % 110;
    if (f < 7)
        for (int32_t k = 0; k < 26; k++) {
            const int32_t n = t / 110 * 131 % 300, x = 60 + n + f * 22 - k, y = 30 + n % 50 + (f * 22 - k) * 2 / 5;
            if (y < AGUA - 14 && k < 26 - f * 2) luz(g_noche, x, y);
        }
    for (int32_t x = 0; x < ANCHO; x++) {
        const int32_t y = AGUA + (sen(x * 2 + t * 5) * 3 + sen(x * 5 - t * 7) * 2) / 1000;
        luz(g_noche, x, y);
        luz(g_noche, x, y + 1);
    }
    // La ballena nada: la cabeza casi quieta, y el lomo y la aleta cada vez más.
    const n0_estampa_t *e = &n0_estampa_ballena_noche;
    const int32_t sube = sen(t * 3) * 3 / 1000;
    for (int32_t x = 0; x < e->w; x++) {
        const int32_t lomo = sen(t * 6 - x * 2 / 5) * (x * 9 / e->w) / 1000;
        for (int32_t y = 0; y < e->h; y++) {
            if (!hay(e, x, y)) continue;
            const int32_t aleta = y > 190 && x > 150 ? sen(t * 6 - 60) * (y - 190) / 14 / 1000 : 0;
            luz(g_noche, 34 + x, 292 + y + sube + lomo + aleta);
        }
    }
    // El buceador patalea en el sitio y sus burbujas suben y se pierden a la altura del lomo.
    const n0_estampa_t *b = &n0_estampa_buceador;
    const int32_t by = 524 + sen(t * 4) * 4 / 1000;
    for (int32_t y = 0; y < b->h; y++)
        for (int32_t x = 0; x < b->w; x++)
            if (hay(b, x, y)) luz(g_noche, 46 + x, by + y + (x < 10 ? sen(t * 24 + x * 9) * 2 / 1000 : 0));
    for (int32_t k = 0; k < 7; k++) { 
        const int32_t v = (t * 2 + k * 20) % 140, y = by - 8 - v, r = 1 + v / 90;
        if (y < AGUA + 8) continue;
        const int32_t x = 70 + sen(v * 7 + k * 50) * (2 + v / 60) / 1000;
        for (int32_t dy = -r; dy <= r; dy++)
            for (int32_t dx = -r; dx <= r; dx++) {
                const int32_t d = dx * dx + dy * dy;
                if (d <= r * r + 1 && d >= (r - 1) * (r - 1)) luz(g_noche, x + dx, y + dy);
            }
    }
    return g_noche;
}
