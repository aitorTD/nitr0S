// Pruebas del núcleo. Sin marco de pruebas: una función por propiedad y un
// contador, que en C es más honesto que arrastrar una dependencia.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../nucleo/lectura.h"
#include "../nucleo/alarma.h"
#include "../nucleo/aviso.h"
#include "../nucleo/final.h"
#include "../nucleo/almacen.h"
#include "../nucleo/diario.h"
#include "../nucleo/repetir.h"
#include "../nucleo/panel.h"
#include "../sim/muestras.h"
#include "../nucleo/arbitro.h"
#include "../nucleo/repasos.h"
#include "../nucleo/sinc.h"
#include "../nucleo/novedad.h"
#include "../nucleo/lanzador.h"
#include "../apps/capturas.h"
#include "../apps/cambios.h"
#include "../apps/registro.h"
#include "../apps/completar.h"
#include "../nucleo/render.h"
#include "../nucleo/portada.h"
#include "../nucleo/prensado.h"
#include "../nucleo/cielo.h"
#include "../nucleo/iconos.h"
#include "../nucleo/teclado.h"
#include "../nucleo/banco.h"
#include "../nucleo/edicion.h"
#include "../nucleo/ventana.h"

static int fallos = 0;
static int hechas = 0;

// El mensaje va siempre, así que `...` nunca queda vacío y no hace falta el
// `##__VA_ARGS__` de GNU: esto es C11 a secas y pasa -pedantic.
#define COMPRUEBA(cond, ...)                                \
    do {                                                    \
        hechas++;                                           \
        if (!(cond)) {                                      \
            fallos++;                                       \
            printf("  FALLO %s:%d: ", __FILE__, __LINE__);  \
            printf(__VA_ARGS__);                            \
            printf("\n");                                   \
        }                                                   \
    } while (0)

extern const n0_fuente_t n0_fuente_cuerpo;
extern const n0_maqueta_t n0_maqueta_densa;

// --- El árbol de vista exige lo que la sección 13 del brief pide -------------

static void barra_minima(n0_vista_t *v, int16_t p) {
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, "Elegir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static void test_validacion(void) {
    n0_vista_t v;

    // Un estado vacío SIN "qué hacer" no es un estado vacío diseñado.
    n0_vista_init(&v);
    int16_t p = n0_pantalla(&v, "Compra");
    n0_vacio(&v, p, "No hay nada.", NULL);
    barra_minima(&v, p);
    COMPRUEBA(n0_vista_validar(&v) == N0_VISTA_VACIO_SIN_SALIDA,
              "un vacío sin 'qué hacer' tiene que rechazarse");

    // Con el "qué hacer", pasa.
    n0_vista_init(&v);
    p = n0_pantalla(&v, "Compra");
    n0_vacio(&v, p, "No hay nada.", "Añade algo desde la consola.");
    barra_minima(&v, p);
    COMPRUEBA(n0_vista_validar(&v) == N0_VISTA_OK, "con 'qué hacer' debe valer");

    // Un error sin salida, igual.
    n0_vista_init(&v);
    p = n0_pantalla(&v, "Sincronizar");
    n0_error(&v, p, "NET-01", "No se pudo conectar.", NULL);
    barra_minima(&v, p);
    COMPRUEBA(n0_vista_validar(&v) == N0_VISTA_ERROR_SIN_SALIDA,
              "un error sin 'qué puede hacer el usuario' tiene que rechazarse");

    // Ninguna pantalla puede presentar cero acciones posibles.
    n0_vista_init(&v);
    p = n0_pantalla(&v, "Compra");
    n0_lista(&v, p, 0, 0, 1, N0_LISTA_ABRE);
    COMPRUEBA(n0_vista_validar(&v) == N0_VISTA_SIN_ACCIONES,
              "una pantalla sin acciones tiene que rechazarse");

    // Siempre hay vuelta atrás.
    n0_vista_init(&v);
    p = n0_pantalla(&v, "Compra");
    int16_t b = n0_barra(&v, p);
    n0_accion(&v, b, N0_ACT_ELEGIR, "Elegir");
    COMPRUEBA(n0_vista_validar(&v) == N0_VISTA_SIN_VUELTA,
              "una pantalla sin vuelta atrás tiene que rechazarse");

    // El árbol tiene tope, y pasarse se detecta en vez de corromper memoria.
    n0_vista_init(&v);
    p = n0_pantalla(&v, "Compra");
    int16_t l = n0_lista(&v, p, 0, 0, 1, N0_LISTA_ABRE);
    for (int i = 0; i < N0_MAX_NODOS + 10; i++) n0_fila(&v, l, "x", NULL, N0_MARCA_NINGUNA);
    COMPRUEBA(v.desbordado, "pasarse del tope tiene que marcarse");
    COMPRUEBA(v.n <= N0_MAX_NODOS, "nunca se escriben más de N0_MAX_NODOS nodos, hay %d", v.n);
    COMPRUEBA(n0_vista_validar(&v) == N0_VISTA_DESBORDADA, "un árbol desbordado no vale");
}

// --- UTF-8: el español lo necesita ------------------------------------------

static void test_utf8(void) {
    uint32_t cp;
    COMPRUEBA(n0_utf8("a", &cp) == 1 && cp == 'a', "ASCII");
    COMPRUEBA(n0_utf8("ñ", &cp) == 2 && cp == 0xF1, "ñ son dos bytes, salió U+%04X", cp);
    COMPRUEBA(n0_utf8("¿", &cp) == 2 && cp == 0xBF, "¿");
    COMPRUEBA(n0_utf8("€", &cp) == 3 && cp == 0x20AC, "tres bytes");
    COMPRUEBA(n0_utf8("", &cp) == 0, "fin de cadena");
    // Un byte inválido no puede tumbar una pantalla.
    const char roto[] = {(char)0xFF, 'a', 0};
    COMPRUEBA(n0_utf8(roto, &cp) == 1 && cp == 0xFFFD, "byte inválido da el sustituto");

    // Y los acentos miden, es decir: hay glifo, no se caen en silencio.
    COMPRUEBA(n0_texto_ancho(&n0_fuente_cuerpo, "Plátanos") > n0_texto_ancho(&n0_fuente_cuerpo, "Pltanos"),
              "la tilde tiene que ocupar");
    COMPRUEBA(n0_texto_ancho(&n0_fuente_cuerpo, "¿Añoño?") > 0, "cobertura del español");
}

// --- El lienzo ---------------------------------------------------------------

static void test_lienzo(void) {
    static uint8_t bits[(64 / 8) * 32];
    n0_lienzo_t l;
    n0_lienzo_init(&l, bits, 64, 32);

    COMPRUEBA(n0_leer(&l, 0, 0) == N0_PAPEL, "empieza en papel");
    n0_punto(&l, 3, 4, N0_TINTA);
    COMPRUEBA(n0_leer(&l, 3, 4) == N0_TINTA, "un punto se pinta");
    COMPRUEBA(n0_leer(&l, 4, 4) == N0_PAPEL, "y no mancha al vecino");

    // Fuera del lienzo no escribe ni revienta.
    n0_punto(&l, -1, -1, N0_TINTA);
    n0_punto(&l, 1000, 1000, N0_TINTA);
    COMPRUEBA(n0_leer(&l, 1000, 1000) == 0, "fuera del lienzo se ignora");

    // Invertir dos veces es la identidad: es el acuse de recibo, y tiene que
    // poder deshacerse sin dejar rastro.
    n0_rect_t r = {0, 0, 16, 8};
    n0_rect_lleno(&l, (n0_rect_t){2, 2, 5, 3}, N0_TINTA);
    uint8_t antes[(64 / 8) * 32];
    memcpy(antes, bits, sizeof(bits));
    n0_invertir(&l, r);
    COMPRUEBA(memcmp(antes, bits, sizeof(bits)) != 0, "invertir cambia algo");
    n0_invertir(&l, r);
    COMPRUEBA(memcmp(antes, bits, sizeof(bits)) == 0, "invertir dos veces es la identidad");

    // El recorte impide que una fila pinte fuera de su sitio.
    n0_limpiar(&l);
    n0_recorte(&l, (n0_rect_t){10, 10, 5, 5});
    n0_rect_lleno(&l, (n0_rect_t){0, 0, 64, 32}, N0_TINTA);
    n0_sin_recorte(&l);
    COMPRUEBA(n0_leer(&l, 12, 12) == N0_TINTA, "dentro del recorte sí");
    COMPRUEBA(n0_leer(&l, 0, 0) == N0_PAPEL, "fuera del recorte no");
    COMPRUEBA(n0_leer(&l, 15, 15) == N0_PAPEL, "el borde del recorte es exclusivo");
}

// --- Las maquetas -------------------------------------------------------------

static void test_maquetas(void) {
    static uint8_t bits[(N0_PANEL_ANCHO / 8) * N0_PANEL_ALTO];
    n0_lienzo_t l;
    n0_vista_t v;

    for (int i = 0; i < N0_TEMAS; i++) {
        const n0_maqueta_t *m = n0_tema(i);
        int16_t fpp = n0_filas_por_pagina(m, N0_PANEL_ALTO);
        COMPRUEBA(fpp > 0, "la maqueta %s no deja ni una fila", m->nombre);

        // Lo que la maqueta dice que cabe tiene que caber de verdad: el cuerpo
        // no puede desbordar por debajo de la barra de acciones.
        int16_t y_cab = m->margen_y;
        int16_t y_cuerpo = (int16_t)(y_cab + m->alto_cabecera);
        int16_t fin = (int16_t)(N0_PANEL_ALTO - m->margen_y - m->alto_barra);
        COMPRUEBA(y_cuerpo + m->alto_rotulo + fpp * m->alto_fila <= fin,
                  "la maqueta %s dice %d filas pero se sale (%d > %d)",
                  m->nombre, fpp, y_cuerpo + m->alto_rotulo + fpp * m->alto_fila, fin);

        // Y una pantalla llena se pinta sin que el renderizador la rechace.
        n0_vista_init(&v);
        int16_t p = n0_pantalla(&v, "Compra");
        int16_t li = n0_lista(&v, p, 1, 0, 3, N0_LISTA_ABRE);
        for (int k = 0; k < fpp; k++) n0_fila(&v, li, "Aceite de oliva virgen extra", "el de 5 L", N0_MARCA_HECHO);
        barra_minima(&v, p);
        n0_lienzo_init(&l, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        COMPRUEBA(n0_render(&l, &v, m) == N0_VISTA_OK, "la maqueta %s no pinta", m->nombre);
    }
}


// MOVER EL CURSOR TIENE QUE CAMBIAR UNA FRANJA ESTRECHA, Y ESTO ES UNA PRUEBA
// DE RENDIMIENTO DISFRAZADA DE PRUEBA DE DIBUJO.
//
// En el aparato, el cristal va montado girado: una COLUMNA del lienzo es una
// puerta del panel, y lo que cuesta un refresco escala con el ANCHO de lo que
// cambia. El firmware mira qué columnas de byte han cambiado y, si caben en
// una franja estrecha, refresca solo esa franja (ver que_cambio en nitr0s.c).
//
// Mientras la selección se acusó invirtiendo la fila entera, ese mecanismo no
// se activaba NUNCA al navegar: bajar una fila cambiaba las 60 columnas y
// costaba un refresco de pantalla completa, 607 ms por pulsación. Eso era «la
// lentitud al navegar».
//
// Así que lo que de verdad hay que sostener no es «la cuña se pinta», que es
// un detalle de gusto, sino «mover el cursor cambia poca anchura». Eso es lo
// que mide esto, contando columnas de byte distintas entre dos pintados que
// solo se diferencian en qué fila está elegida.
#define COLS_BYTE_LIENZO (N0_PANEL_ANCHO / 8)

static void pintar_lista_con_sel(uint8_t *bits, const n0_maqueta_t *m, int16_t sel) {
    n0_vista_t v;
    n0_lienzo_t l;
    static const char *const cosas[] = {"Leche entera", "Pan de centeno", "Pilas AAA",
                                        "Bolsas de basura", "Café molido", "Champú"};
    n0_vista_init(&v);
    int16_t p = n0_pantalla(&v, "Compra");
    int16_t li = n0_lista(&v, p, sel, 0, 1, N0_LISTA_ABRE);
    for (int k = 0; k < 6; k++)
        n0_fila(&v, li, cosas[k], NULL, k == 0 ? N0_MARCA_HECHO : N0_MARCA_NINGUNA);
    barra_minima(&v, p);
    memset(bits, 0, (size_t)COLS_BYTE_LIENZO * N0_PANEL_ALTO);
    n0_lienzo_init(&l, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_render(&l, &v, m);
}

static int columnas_distintas(const uint8_t *a, const uint8_t *b) {
    int n = 0;
    for (int c = 0; c < COLS_BYTE_LIENZO; c++) {
        for (int y = 0; y < N0_PANEL_ALTO; y++) {
            size_t i = (size_t)y * COLS_BYTE_LIENZO + (size_t)c;
            if (a[i] != b[i]) { n++; break; }
        }
    }
    return n;
}

// Tope en columnas de byte. Tres son 24 px de los 480 del ancho: el 5%. La
// cuña ocupa dos y queda una de holgura para que mover el acuse un píxel no
// rompa la prueba.
#define COLS_AL_MOVER 3

static void test_mover_el_cursor_cambia_poca_anchura(void) {
    static uint8_t antes[COLS_BYTE_LIENZO * N0_PANEL_ALTO];
    static uint8_t despues[COLS_BYTE_LIENZO * N0_PANEL_ALTO];

    for (int i = 0; i < N0_TEMAS; i++) {
        const n0_maqueta_t *m = n0_tema(i);
        pintar_lista_con_sel(antes, m, 1);
        pintar_lista_con_sel(despues, m, 2);
        int n = columnas_distintas(antes, despues);
        COMPRUEBA(n > 0, "la maqueta %s pinta igual con el cursor en otra fila", m->nombre);
        COMPRUEBA(n <= COLS_AL_MOVER,
                  "en la maqueta %s bajar una fila cambia %d columnas de byte (%d px): "
                  "con más de %d el aparato refresca la pantalla entera en cada pulsación",
                  m->nombre, n, n * 8, COLS_AL_MOVER);
    }
}

// --- El lanzador: aquí viven los invariantes ---------------------------------

static uint64_t g_reloj_us;
static uint64_t reloj_falso(void) { return g_reloj_us; }

static n0_err_t ok_arrancar(n0_ctx_t *c, bool frio) { (void)c; (void)frio; return N0_OK; }
static n0_err_t ok_pintar(n0_ctx_t *c, n0_vista_t *v) {
    (void)c;
    int16_t p = n0_pantalla(v, "Buena");
    int16_t l = n0_lista(v, p, 0, 0, 1, N0_LISTA_ABRE);
    n0_fila(v, l, "una fila", NULL, N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, "Elegir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}
static const n0_app_t APP_BUENA = {1, "buena", "Buena", N0_CAP_STORE,
                                   ok_arrancar, NULL, NULL, NULL, NULL, ok_pintar, NULL, NULL, false};

static n0_err_t falla_evento(n0_ctx_t *c, const n0_evento_t *e) {
    (void)c; (void)e; return N0_ERR_ESTADO;
}
static const n0_app_t APP_FALLONA = {1, "fallona", "Fallona", 0,
                                     ok_arrancar, falla_evento, NULL, NULL, NULL, ok_pintar, NULL, NULL, false};

// Esta se pasa del presupuesto sin devolver error: el lanzador tiene que
// tratarla igual que a una que falla.
static n0_err_t lenta_evento(n0_ctx_t *c, const n0_evento_t *e) {
    (void)c; (void)e;
    g_reloj_us += N0_PRESUP_EVENTO_US + 1000;
    return N0_OK;
}
static const n0_app_t APP_LENTA = {1, "lenta", "Lenta", 0,
                                   ok_arrancar, lenta_evento, NULL, NULL, NULL, ok_pintar, NULL, NULL, false};

// Y esta devuelve un árbol inválido: un vacío sin "qué hacer".
static n0_err_t mal_pintar(n0_ctx_t *c, n0_vista_t *v) {
    (void)c;
    int16_t p = n0_pantalla(v, "Mala");
    n0_vacio(v, p, "No hay nada.", NULL);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}
static const n0_app_t APP_MAL_ARBOL = {1, "malarbol", "Mal árbol", 0,
                                       ok_arrancar, NULL, NULL, NULL, NULL, mal_pintar, NULL, NULL, false};

static char g_arena_t[4096];

static void test_carga(void) {
    n0_lanzador_t l;
    n0_lanzador_init(&l, NULL, reloj_falso);

    COMPRUEBA(n0_cargar(&l, &APP_BUENA, g_arena_t, sizeof(g_arena_t)) == N0_CARGA_OK,
              "una app correcta se carga");

    // api_required fuera de rango: se RECHAZA al cargar, no al llamar.
    n0_app_t vieja = APP_BUENA;
    vieja.id = "vieja";
    vieja.api_required = N0_API_VERSION + 1;
    COMPRUEBA(n0_cargar(&l, &vieja, g_arena_t, sizeof(g_arena_t)) == N0_CARGA_API_FUERA_DE_RANGO,
              "api_required fuera de rango tiene que rechazarse al cargar");

    // Una capacidad desconocida NO se ignora: ignorarla la concedería en
    // silencio como "ninguna" y el fallo saldría en el aparato.
    n0_app_t rara = APP_BUENA;
    rara.id = "rara";
    rara.capacidades = 1u << 20;
    COMPRUEBA(n0_cargar(&l, &rara, g_arena_t, sizeof(g_arena_t)) == N0_CARGA_CAP_DESCONOCIDA,
              "una capacidad desconocida tiene que rechazarse");

    n0_app_t muda = APP_BUENA;
    muda.id = "muda";
    muda.pintar = NULL;
    COMPRUEBA(n0_cargar(&l, &muda, g_arena_t, sizeof(g_arena_t)) == N0_CARGA_SIN_PINTAR,
              "una app sin pintar no se carga");
}

static void test_cuarentena(void) {
    static char ar[2][2048];
    n0_lanzador_t l;
    n0_lanzador_init(&l, NULL, reloj_falso);
    n0_cargar(&l, &APP_FALLONA, ar[0], sizeof(ar[0]));
    n0_cargar(&l, &APP_BUENA, ar[1], sizeof(ar[1]));

    n0_evento_t ev = {N0_EV_ACCION, N0_ACT_ELEGIR, 1, 0};
    for (int i = 0; i < N0_CUARENTENA; i++) {
        COMPRUEBA(n0_abrir(&l, "fallona", true) == N0_OK, "la app abre");
        COMPRUEBA(n0_evento(&l, &ev) != N0_OK, "y falla");
        COMPRUEBA(n0_activa(&l) < 0, "un fallo deja la app, no la mantiene");
    }
    COMPRUEBA(n0_abrir(&l, "fallona", true) != N0_OK,
              "dos fallos seguidos la dejan en cuarentena");

    // Y la cuarentena de una NO toca a las demás.
    COMPRUEBA(n0_abrir(&l, "buena", true) == N0_OK,
              "la cuarentena de una app no afecta a las otras");
}

// Ajustes puede fallar, pero no se bloquea: desde ahí se pone la versión que lo arregle.
static void test_ajustes_no_se_bloquea(void) {
    static char ar[2048];
    static n0_app_t ajustes;
    ajustes = APP_FALLONA;
    ajustes.id = "estado";
    n0_lanzador_t l;
    n0_lanzador_init(&l, NULL, reloj_falso);
    n0_cargar(&l, &ajustes, ar, sizeof(ar));
    const n0_evento_t ev = {N0_EV_ACCION, N0_ACT_ELEGIR, 1, 0};
    for (int i = 0; i < 5; i++)
        COMPRUEBA(n0_abrir(&l, "estado", true) == N0_OK && n0_evento(&l, &ev) != N0_OK && n0_activa(&l) < 0, "a la %d ya no abre", i);
}

static void test_plazo_es_un_fallo(void) {
    static char ar[2048];
    n0_lanzador_t l;
    n0_lanzador_init(&l, NULL, reloj_falso);
    n0_cargar(&l, &APP_LENTA, ar, sizeof(ar));
    g_reloj_us = 1000;
    COMPRUEBA(n0_abrir(&l, "lenta", true) == N0_OK, "abre bien");
    n0_evento_t ev = {N0_EV_ACCION, N0_ACT_ELEGIR, 1, 0};
    COMPRUEBA(n0_evento(&l, &ev) == N0_ERR_PLAZO,
              "pasarse del presupuesto sin devolver error cuenta como fallo");
    COMPRUEBA(n0_activa(&l) < 0, "y la app se abandona igual");
}

static void test_siempre_se_pinta_algo(void) {
    static uint8_t bits[(N0_PANEL_ANCHO / 8) * N0_PANEL_ALTO];
    static char ar[2048];
    n0_lienzo_t lz;
    n0_lanzador_t l;
    n0_lanzador_init(&l, NULL, reloj_falso);
    n0_cargar(&l, &APP_MAL_ARBOL, ar, sizeof(ar));
    n0_abrir(&l, "malarbol", true);

    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_pintar(&l, &lz, n0_tema(0));
    // Un árbol inválido no deja la pantalla en blanco: se pinta el error.
    int tinta = 0;
    for (int16_t y = 0; y < N0_PANEL_ALTO && tinta == 0; y++)
        for (int16_t x = 0; x < N0_PANEL_ANCHO; x++)
            if (n0_leer(&lz, x, y)) { tinta = 1; break; }
    COMPRUEBA(tinta, "nunca se devuelve un lienzo sin pintar");
    COMPRUEBA(n0_activa(&l) < 0, "y la app culpable se abandona");

    // Con la pila vacía también se pinta algo.
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_pintar(&l, &lz, n0_tema(0));
    tinta = 0;
    for (int16_t y = 0; y < N0_PANEL_ALTO && tinta == 0; y++)
        for (int16_t x = 0; x < N0_PANEL_ANCHO; x++)
            if (n0_leer(&lz, x, y)) { tinta = 1; break; }
    COMPRUEBA(tinta, "con la pila vacía se pinta la pantalla de error");
}

static void test_desenrollar_siempre_gana(void) {
    static char ar[2048];
    n0_lanzador_t l;
    n0_lanzador_init(&l, NULL, reloj_falso);
    n0_cargar(&l, &APP_BUENA, ar, sizeof(ar));
    // Con el árbitro conectado: los cerrojos de la app son del sistema.
    static n0_contabilidad_t cont;
    static n0_arbitro_t arb;
    memset(&cont, 0, sizeof(cont));
    n0_arbitro_init(&arb, &cont, reloj_falso);
    n0_lanzador_arbitro(&l, &arb);
    n0_arbitro_despertar(&arb, N0_DESPERTAR_BOTON);

    for (int i = 0; i < 3; i++) n0_abrir(&l, "buena", true);
    COMPRUEBA(l.n_pila == 3, "la pila crece");
    n0_cerrojo_pedir(&arb, "buena", 10000);
    n0_cerrojo_pedir(&arb, "buena", 10000);
    COMPRUEBA(n0_cerrojos_vivos(&arb) == 2, "la app tiene dos cerrojos pedidos");

    n0_desenrollar(&l);
    // El invariante que manda sobre todos: siempre se puede volver a dormir.
    COMPRUEBA(l.n_pila == 0, "desenrollar vacía la pila sin preguntar");
    COMPRUEBA(n0_cerrojos_vivos(&arb) == 0,
              "y le quita los cerrojos: un fallo de app NUNCA debe impedir dormir");
    COMPRUEBA(n0_arbitro_evaluar(&arb) != N0_SEGUIR, "y el árbitro ya puede dormir");
}

static void test_una_app_que_falla_no_retiene_vigilia(void) {
    static char ar[2048];
    static n0_contabilidad_t cont;
    static n0_arbitro_t arb;
    n0_lanzador_t l;
    memset(&cont, 0, sizeof(cont));
    n0_arbitro_init(&arb, &cont, reloj_falso);
    n0_lanzador_init(&l, NULL, reloj_falso);
    n0_lanzador_arbitro(&l, &arb);
    n0_cargar(&l, &APP_FALLONA, ar, sizeof(ar));
    n0_arbitro_despertar(&arb, N0_DESPERTAR_BOTON);

    n0_abrir(&l, "fallona", true);
    n0_cerrojo_pedir(&arb, "fallona", 30000);
    COMPRUEBA(n0_arbitro_evaluar(&arb) == N0_SEGUIR, "con el cerrojo pedido, se sigue despierto");

    n0_evento_t ev = {N0_EV_ACCION, N0_ACT_ELEGIR, 1, 0};
    COMPRUEBA(n0_evento(&l, &ev) != N0_OK, "la app falla");
    COMPRUEBA(n0_cerrojos_vivos(&arb) == 0,
              "y al abandonarla se le quita el cerrojo, sin esperar a que caduque");
    COMPRUEBA(n0_arbitro_evaluar(&arb) == N0_DORMIR_PROFUNDO,
              "así que el sistema puede dormir enseguida");
}

static void test_arena_es_del_sistema(void) {
    static char ar[64];
    n0_lanzador_t l;
    n0_lanzador_init(&l, NULL, reloj_falso);
    n0_cargar(&l, &APP_BUENA, ar, sizeof(ar));
    n0_ctx_t *c = &l.ctx[0];
    COMPRUEBA(n0_reservar(c, 32) != NULL, "cabe");
    COMPRUEBA(n0_reservar(c, 1000) == NULL, "no cabe y se dice, no se desborda");
    n0_abrir(&l, "buena", true);
    n0_cerrar(&l);
    COMPRUEBA(c->arena_usada == 0, "al abandonar la app, el sistema tira su arena entera");
}


// --- El almacén --------------------------------------------------------------

static n0_dueno_t dueno_prueba(uint16_t t) {
    (void)t;
    return N0_DUENO_COMPARTIDO;
}

static void test_almacen(void) {
    static uint8_t log[8192], val_a[8192], val_b[8192], val_c[8192];
    n0_almacen_t a;
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val_a, sizeof(val_a));

    n0_entidad_t e = n0_almacen_crear(&a, 10);
    COMPRUEBA(e.creador == 0xD0 && e.seq == 1, "el identificador es (creador, seq)");
    COMPRUEBA(n0_almacen_fijar(&a, e, 10, 1, "leche", 5) == N0_OK, "se escribe el texto");

    const n0_ent_t *ent = n0_fusion_entidad(&a.fus, e);
    COMPRUEBA(ent != NULL, "la entidad existe tras emitir");
    const n0_campo_t *t = n0_ent_campo(ent, 1);
    COMPRUEBA(t && t->version == 1, "la primera escritura de un campo es la versión 1");

    // Las ediciones sucesivas suben la versión, o la segunda no ganaría.
    n0_almacen_fijar(&a, e, 10, 1, "leche entera", 12);
    n0_almacen_fijar(&a, e, 10, 1, "leche desnatada", 15);
    ent = n0_fusion_entidad(&a.fus, e);
    t = n0_ent_campo(ent, 1);
    COMPRUEBA(t && t->version == 3, "tres escrituras llegan a la versión 3, salió %d",
              t ? (int)t->version : -1);
    uint16_t nv = 0;
    const uint8_t *vv = n0_ent_valor(&a.fus, ent, 1, &nv);
    COMPRUEBA(vv && nv == 15 && memcmp(vv, "leche desnatada", 15) == 0, "y queda la última");

    // Recargar el registro tiene que dar el mismo estado, y reconstruir los
    // contadores: si el lamport quedara por detrás, se reutilizaría y la
    // idempotencia se rompería en silencio.
    uint64_t lam = a.lamport, seq = a.creator_seq;
    n0_almacen_t b;
    static uint8_t log2[8192];
    n0_almacen_init(&b, log2, sizeof(log2), 0xD0, dueno_prueba, val_b, sizeof(val_b));
    size_t valido = n0_almacen_cargar(&b, log, a.n);
    COMPRUEBA(valido == a.n, "el registro entero es válido al recargar");
    COMPRUEBA(b.lamport == lam, "el lamport se reconstruye del registro (%llu vs %llu)",
              (unsigned long long)b.lamport, (unsigned long long)lam);
    COMPRUEBA(b.creator_seq == seq, "y el contador de creación también");
    const n0_ent_t *ent2 = n0_fusion_entidad(&b.fus, e);
    const n0_campo_t *t2 = ent2 ? n0_ent_campo(ent2, 1) : NULL;
    COMPRUEBA(t2 && t2->version == 3, "y el estado fusionado es el mismo");

    // Un registro truncado a mitad no se interpreta a medias.
    static uint8_t log3[8192];
    n0_almacen_t c;
    n0_almacen_init(&c, log3, sizeof(log3), 0xD0, dueno_prueba, val_c, sizeof(val_c));
    size_t v3 = n0_almacen_cargar(&c, log, a.n - 3);
    COMPRUEBA(v3 < a.n, "un registro cortado da un prefijo más corto");
    COMPRUEBA(v3 % 1 == 0 && c.fus.n >= 1, "y lo que queda sigue siendo usable");
}

static void test_almacen_lleno(void) {
    // Un registro diminuto: cabe una operación y poco más.
    static uint8_t log[140], val_a[4096];
    n0_almacen_t a;
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val_a, sizeof(val_a));

    n0_entidad_t e = n0_almacen_crear(&a, 10);
    COMPRUEBA(e.seq == 1, "la primera cabe");
    size_t antes = a.n;
    uint64_t lam_antes = a.lamport;

    n0_err_t r = N0_OK;
    for (int i = 0; i < 20 && r == N0_OK; i++) r = n0_almacen_fijar(&a, e, 10, 1, "xxxxxxxxxx", 10);
    COMPRUEBA(r == N0_ERR_CUOTA, "al llenarse se devuelve cuota agotada, salió %s", n0_err_codigo(r));
    COMPRUEBA(a.n <= sizeof(log), "nunca se escribe más allá del final del registro");
    COMPRUEBA(a.n >= antes, "lo que ya estaba escrito no se toca");
    COMPRUEBA(a.lleno, "y queda marcado como lleno");
    (void)lam_antes;

    // Y el registro sigue siendo legible entero: no hay escritura a medias.
    int ops = 0;
    size_t valido = n0_op_recuperar(log, a.n, &ops, NULL);
    COMPRUEBA(valido == a.n, "el registro sigue íntegro tras llenarse (%zu de %zu)", valido, a.n);
}

static void test_recibidas_no_entran_en_el_registro_propio(void) {
    static uint8_t log[4096], val_a[4096];
    static uint8_t ajenas[4096];
    n0_almacen_t a;
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val_a, sizeof(val_a));

    // Una operación de la consola, como la que llegaría del servidor.
    n0_op_t op;
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = N0_OP_FIJAR;
    op.autor = 0xC0;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.lamport = 7;
    op.tipo_entidad = 10;
    op.entidad = (n0_entidad_t){0xC0, 1};
    op.campo = 1;
    op.version_campo = 1;
    op.n_valor = 3;
    memcpy(op.valor, "pan", 3);
    size_t n = n0_op_codificar(ajenas, sizeof(ajenas), &op);

    size_t propio_antes = a.n;
    n0_almacen_recibir(&a, ajenas, n);
    COMPRUEBA(a.n == propio_antes,
              "lo que viene del servidor se fusiona pero NO entra en el registro de salida");
    COMPRUEBA(n0_fusion_entidad(&a.fus, op.entidad) != NULL, "pero sí está en el estado");
    // Y el lamport del aparato no se contamina con el del otro lado.
    COMPRUEBA(a.lamport == 0, "el lamport del aparato es suyo, no del servidor");
}


// Lo que el gancho recibe son BYTES, y esto está aquí porque ya se confundió
// con el número de operaciones. El aparato guardó los 28 primeros bytes de un
// lote de 28 operaciones, al arrancar eso era un marco cortado, y dio la
// región entera por ilegible y la borró: guardaba y tiraba en el mismo viaje.
// La prueba antigua pasaba porque usaba UNA operación, y con una sola los dos
// números se parecen lo bastante como para no cantar.
static size_t g_gancho_n;
static int g_gancho_veces;
static uint8_t g_gancho_copia[4096];

static void gancho_de_prueba(const uint8_t *log, size_t n) {
    g_gancho_veces++;
    g_gancho_n = n;
    if (n <= sizeof(g_gancho_copia)) memcpy(g_gancho_copia, log, n);
}

static void test_lo_recibido_se_pasa_al_gancho_en_bytes(void) {
    static uint8_t log[4096], val_a[4096];
    static uint8_t ajenas[4096];
    n0_almacen_t a;
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val_a, sizeof(val_a));

    // Cinco operaciones del servidor, que es lo que de verdad llega.
    const char *palabras[5] = {"pan", "leche", "huevos", "arroz", "sal"};
    size_t n = 0;
    for (int i = 0; i < 5; i++) {
        n0_op_t op;
        memset(&op, 0, sizeof(op));
        op.schema = N0_OP_SCHEMA;
        op.kind = N0_OP_FIJAR;
        op.autor = 0xC0;
        op.autor_tipo = N0_AUTOR_CONSOLA;
        op.lamport = (uint64_t)(i + 1);
        op.tipo_entidad = 10;
        op.entidad = (n0_entidad_t){0xC0, (uint32_t)(i + 1)};
        op.campo = 1;
        op.version_campo = 1;
        op.n_valor = (uint16_t)strlen(palabras[i]);
        memcpy(op.valor, palabras[i], op.n_valor);
        n += n0_op_codificar(ajenas + n, sizeof(ajenas) - n, &op);
    }
    COMPRUEBA(n > 5, "cinco operaciones ocupan más de cinco bytes (%zu)", n);

    // Y detrás, cola SIN ESTRENAR: así es como sale de la flash.
    memset(ajenas + n, 0xFF, 64);

    g_gancho_n = 0;
    g_gancho_veces = 0;
    n0_almacen_al_recibir(gancho_de_prueba);
    size_t devuelto = n0_almacen_recibir(&a, ajenas, n + 64);
    n0_almacen_al_recibir(NULL);

    COMPRUEBA(g_gancho_veces == 1, "el gancho se llama una vez, y se llamó %d", g_gancho_veces);
    COMPRUEBA(devuelto == n, "recibir devuelve el prefijo EN BYTES: %zu, y son %zu", devuelto, n);
    COMPRUEBA(g_gancho_n == n, "al gancho le llegan BYTES (%zu), no operaciones (5)", g_gancho_n);
    COMPRUEBA(memcmp(g_gancho_copia, ajenas, n) == 0,
              "y le llegan tal cual vinieron, con sus marcos");

    // Y lo que le llegó al gancho se puede volver a aplicar: es lo que hace el
    // aparato al arrancar con lo que tenía guardado.
    static uint8_t log_b[4096], val_b[4096];
    n0_almacen_t b;
    n0_almacen_init(&b, log_b, sizeof(log_b), 0xD0, dueno_prueba, val_b, sizeof(val_b));
    size_t otra = n0_almacen_recibir(&b, g_gancho_copia, g_gancho_n);
    COMPRUEBA(otra == n, "al rearrancar se vuelve a leer entero (%zu de %zu)", otra, n);
    for (int i = 0; i < 5; i++) {
        n0_entidad_t e = {0xC0, (uint32_t)(i + 1)};
        COMPRUEBA(n0_fusion_entidad(&b.fus, e) != NULL,
                  "la entidad %d sobrevivió al apagón", i + 1);
    }
    COMPRUEBA(n0_sinc_tope_lamport(g_gancho_copia, g_gancho_n, 0xD0) == 5,
              "y la marca de agua sale del propio registro guardado");
}

// --- Presupuesto de memoria --------------------------------------------------
//
// Esto existe porque ya pasó: el estado fusionado guardaba un valor de 4 KB en
// línea por campo y ocupaba 3,6 MB, imposible en un ESP32-S3 de 512 KB. Lo
// encontró un segfault en las pruebas, no una revisión. Un tope comprobado
// impide que vuelva a colarse.
// La fusión va en PSRAM, que son 8 MB; el lanzador y la vista, en la RAM interna.
#define PRESUP_FUSION (256 * 1024)
#define PRESUP_LANZADOR (8 * 1024)
#define PRESUP_VISTA (16 * 1024)

static void test_presupuesto_de_memoria(void) {
    COMPRUEBA(sizeof(n0_fusion_t) <= PRESUP_FUSION,
              "el estado fusionado ocupa %zu bytes y el tope son %d",
              sizeof(n0_fusion_t), PRESUP_FUSION);
    COMPRUEBA(sizeof(n0_lanzador_t) <= PRESUP_LANZADOR,
              "el lanzador ocupa %zu bytes y el tope son %d",
              sizeof(n0_lanzador_t), PRESUP_LANZADOR);
    COMPRUEBA(sizeof(n0_vista_t) <= PRESUP_VISTA,
              "el árbol de vista ocupa %zu bytes y el tope son %d",
              sizeof(n0_vista_t), PRESUP_VISTA);
    printf("  memoria: fusión %zu B, lanzador %zu B, vista %zu B, framebuffer %d B\n",
           sizeof(n0_fusion_t), sizeof(n0_lanzador_t), sizeof(n0_vista_t), (N0_PANEL_ANCHO / 8) * N0_PANEL_ALTO);
}


// --- El sobre y el HMAC ------------------------------------------------------

static void test_sha256_vectores(void) {
    uint8_t o[32];
    // FIPS 180-4: sha256("abc")
    static const uint8_t esp_abc[32] = {
        0xba,0x78,0x16,0xbf,0x8f,0x01,0xcf,0xea,0x41,0x41,0x40,0xde,0x5d,0xae,0x22,0x23,
        0xb0,0x03,0x61,0xa3,0x96,0x17,0x7a,0x9c,0xb4,0x10,0xff,0x61,0xf2,0x00,0x15,0xad};
    n0_sha256((const uint8_t *)"abc", 3, o);
    COMPRUEBA(memcmp(o, esp_abc, 32) == 0, "sha256(\"abc\") contra el vector de FIPS 180-4");

    // RFC 4231 caso 2
    static const uint8_t esp_hmac[32] = {
        0x5b,0xdc,0xc1,0x46,0xbf,0x60,0x75,0x4e,0x6a,0x04,0x24,0x26,0x08,0x95,0x75,0xc7,
        0x5a,0x00,0x3f,0x08,0x9d,0x27,0x39,0x83,0x9d,0xec,0x58,0xb9,0x64,0xec,0x38,0x43};
    n0_hmac_sha256((const uint8_t *)"Jefe", 4,
                   (const uint8_t *)"what do ya want for nothing?", 28, o);
    COMPRUEBA(memcmp(o, esp_hmac, 32) == 0, "hmac-sha256 contra el vector de RFC 4231");
}

static void test_sobre(void) {
    static uint8_t buf[4096];
    const uint8_t secreto[] = "secreto-del-aparato";
    const uint8_t ops[] = {1, 2, 3, 4, 5};

    n0_sobre_t s = {N0_PROTO_VERSION, 2001, 0xD0, N0_AUTOR_APARATO, 7, 1, 42};
    size_t n = n0_sobre_empaquetar(buf, sizeof(buf), &s, ops, sizeof(ops),
                                   secreto, sizeof(secreto) - 1);
    COMPRUEBA(n == 47 + sizeof(ops) + 32, "el sobre mide cabecera + ops + hmac, salió %zu", n);
    COMPRUEBA(memcmp(buf, "nitr0Sop", 8) == 0, "lleva el magic");

    n0_sobre_t r;
    const uint8_t *o = NULL;
    size_t n_o = 0;
    COMPRUEBA(n0_sobre_desempaquetar(buf, n, &r, &o, &n_o, secreto, sizeof(secreto) - 1) == N0_SOBRE_OK,
              "se verifica con el secreto correcto");
    COMPRUEBA(r.dataset == 2001 && r.emisor == 0xD0 && r.sobre_seq == 7 && r.confirmado_hasta == 42,
              "y los campos vuelven intactos");
    COMPRUEBA(n_o == sizeof(ops) && memcmp(o, ops, n_o) == 0, "y las operaciones también");

    // Con otro secreto, no.
    COMPRUEBA(n0_sobre_desempaquetar(buf, n, &r, &o, &n_o, (const uint8_t *)"otro", 4) == N0_SOBRE_FIRMA,
              "con otro secreto la firma no cuadra");

    // Y tocar CUALQUIER byte del cuerpo invalida la firma: eso es lo que hace
    // que el HMAC sirva de autenticador cuando el TLS termina en otro sitio.
    for (size_t i = 0; i < n - 32; i++) {
        buf[i] ^= 0x01;
        n0_sobre_err_t e = n0_sobre_desempaquetar(buf, n, &r, &o, &n_o, secreto, sizeof(secreto) - 1);
        buf[i] ^= 0x01;
        if (e == N0_SOBRE_OK) {
            COMPRUEBA(0, "tocar el byte %zu del cuerpo no invalidó la firma", i);
            break;
        }
    }
    COMPRUEBA(1, "tocar cualquier byte del cuerpo invalida la firma");
}


// El mapa de teclas. Lo que se comprueba aquí es UNA cosa y es la importante:
// que no se puede guardar un mapa con el que no se pueda manejar el aparato.
// Todo lo demás —qué tecla hace qué— es gusto del dueño; esto no.
// SINCRONIZAR no la ve ninguna app: la atiende el lanzador antes de repartir.
// Esto se comprueba desde los dos sitios donde puede llegar, que son los dos
// únicos estados del shell: con la pila vacía —pantalla de inicio— y con una
// app encima.
static int g_sinc_pedidas;
static const n0_evento_t *g_ultimo_a_la_app;
static int g_calibradas, g_calibradas_al_sincronizar;
static n0_err_t sinc_falsa(n0_ctx_t *c) {
    (void)c;
    g_sinc_pedidas++;
    g_calibradas_al_sincronizar = g_calibradas;
    return N0_OK;
}
static n0_err_t apunta_evento(n0_ctx_t *c, const n0_evento_t *ev) {
    (void)c;
    g_ultimo_a_la_app = ev;
    return N0_OK;
}
static const n0_app_t APP_ESCUCHA = {1, "escucha", "Escucha", 0,
                                     ok_arrancar, apunta_evento, NULL, NULL, NULL,
                                     ok_pintar, NULL, NULL, false};

static void test_sincronizar_es_del_shell(void) {
    static n0_servicios_t sv;
    memset(&sv, 0, sizeof(sv));
    sv.sync_forzar = sinc_falsa;

    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    COMPRUEBA(n0_cargar(&l, &APP_ESCUCHA, g_arena_t, sizeof(g_arena_t)) == N0_CARGA_OK,
              "la app de escucha no se carga");

    n0_evento_t ev = {.tipo = N0_EV_ACCION, .accion = N0_ACT_SINCRONIZAR, .repeat = 1};

    // Desde la pantalla de inicio, que es donde el lanzador no tenía contexto
    // con el que pedir un servicio y por eso no podía hacer esto.
    g_sinc_pedidas = 0;
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK, "sincronizar desde el inicio falla");
    COMPRUEBA(g_sinc_pedidas == 1, "desde el inicio no llegó a pedirse la sincronización");

    // Y desde dentro de una app, sin que la app se entere.
    COMPRUEBA(n0_abrir(&l, "escucha", true) == N0_OK, "no abre la app de escucha");
    g_ultimo_a_la_app = NULL;
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK, "sincronizar dentro de una app falla");
    COMPRUEBA(g_sinc_pedidas == 2, "dentro de una app no llegó a pedirse la sincronización");
    COMPRUEBA(g_ultimo_a_la_app == NULL, "la app vio una acción que no es suya");

    // Lo demás sí le llega, que es lo que distingue «el shell se la queda» de
    // «el shell se lo come todo».
    n0_evento_t otro = {.tipo = N0_EV_ACCION, .accion = N0_ACT_ELEGIR, .repeat = 1};
    COMPRUEBA(n0_evento(&l, &otro) == N0_OK, "elegir falla");
    COMPRUEBA(g_ultimo_a_la_app != NULL, "la app no vio una acción que sí es suya");

    // Y sin servicio detrás no se cuelga: dice que no se puede y ya.
    n0_lanzador_t solo;
    n0_lanzador_init(&solo, NULL, reloj_falso);
    COMPRUEBA(n0_evento(&solo, &ev) == N0_ERR_ESTADO,
              "sin servicios, sincronizar debería decir que no se puede");
}

// Poner a punto son DOS cosas, y la que importa de verdad es que la segunda
// se haga aunque la primera falle: sin red, la pantalla se calibra igual. Un
// aparato que no hace nada porque una de las dos mitades no se puede es peor
// que uno que hace la mitad que sí.
static n0_err_t calibra_falsa(n0_ctx_t *c) {
    (void)c;
    g_calibradas++;
    return N0_OK;
}
static n0_err_t sinc_que_falla(n0_ctx_t *c) {
    (void)c;
    g_sinc_pedidas++;
    return N0_ERR_ESTADO;
}

static void test_poner_a_punto_hace_las_dos(void) {
    static n0_servicios_t sv;
    memset(&sv, 0, sizeof(sv));
    sv.sync_forzar = sinc_falsa;
    sv.pantalla_calibrar = calibra_falsa;

    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    n0_evento_t ev = {.tipo = N0_EV_ACCION, .accion = N0_ACT_PONER_A_PUNTO, .repeat = 1};

    g_sinc_pedidas = 0;
    g_calibradas = 0;
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK, "poner a punto falla");
    COMPRUEBA(g_sinc_pedidas == 1, "poner a punto no sincronizó");
    COMPRUEBA(g_calibradas == 1, "poner a punto no calibró");
    COMPRUEBA(g_calibradas_al_sincronizar == 1, "al sincronizar aún no se sabía que había que calibrar");

    // Sin red: se calibra IGUAL, y el error que sale es el de la red.
    sv.sync_forzar = sinc_que_falla;
    g_sinc_pedidas = 0;
    g_calibradas = 0;
    COMPRUEBA(n0_evento(&l, &ev) == N0_ERR_ESTADO, "sin red debería decir que algo falló");
    COMPRUEBA(g_sinc_pedidas == 1, "sin red ni siquiera se intentó sincronizar");
    COMPRUEBA(g_calibradas == 1, "sin red se saltó la calibración, que no depende de la red");
}

// --- Leer: partir palabras y componer páginas --------------------------------

static void silabas_de(const char *pal, const char *espera) {
    uint8_t c[16];
    char sale[80];
    int n = n0_silabas(pal, (int)strlen(pal), c, 16), k = 0, j = 0;
    for (int i = 0; pal[i]; i++) {
        if (k < n && c[k] == i) { sale[j++] = '-'; k++; }
        sale[j++] = pal[i];
    }
    sale[j] = 0;
    COMPRUEBA(strcmp(sale, espera) == 0, "«%s» se parte «%s» y era «%s»", pal, sale, espera);
}

static void test_silabas(void) {
    silabas_de("ventana", "ven-tana");        // «-na» no: dos letras al otro lado
    silabas_de("desconcertados", "des-con-cer-ta-dos");
    silabas_de("extraordinaria", "ex-traor-di-na-ria");
    silabas_de("perro", "pe-rro");
    silabas_de("carretera", "ca-rre-tera");
    silabas_de("muchachos", "mu-cha-chos");
    silabas_de("inexplicable", "inex-pli-ca-ble");
    silabas_de("península,", "pe-nín-sula,");
    silabas_de("—¡hablaban!", "—¡ha-bla-ban!");
    silabas_de("casa", "casa");
    silabas_de("teórico-práctico", "teórico-práctico");
    silabas_de("https://ejemplo.es/libro", "https://ejemplo.es/libro");
    silabas_de("ESTADOS", "ESTADOS");
}

// Un libro inventado, con palabras de largos variados, párrafos, títulos y algún
// carácter de varios bytes. Siempre el mismo.
static char g_texto_libro[24000];
static uint32_t hacer_libro(void) {
    static const char *const P[] = {
        "la", "ventana", "resplandecía", "sobre", "el", "océano", "inexplicablemente", "tranquilo,",
        "y", "nadie", "—dijo—", "«nunca»", "había", "contemplado", "aquellas", "circunstancias.",
        "Desembarcaron", "a", "“oscuras”", "junto", "al", "contramaestre;"};
    uint32_t n = 0, s = 1;
    n += (uint32_t)sprintf(g_texto_libro, "\x0c\x01" "Uno\n");
    while (n < sizeof(g_texto_libro) - 200) {
        s = s * 1103515245u + 12345u;
        uint32_t k = (s >> 16) & 1023;
        n += (uint32_t)sprintf(g_texto_libro + n, "%s", P[k % 22]);
        if (k < 40) n += (uint32_t)sprintf(g_texto_libro + n, "\n");
        else if (k < 44) n += (uint32_t)sprintf(g_texto_libro + n, "\n\x0c\x01" "Capítulo siguiente\n");
        else if (k < 48) n += (uint32_t)sprintf(g_texto_libro + n, "\n* * *\n");
        else n += (uint32_t)sprintf(g_texto_libro + n, " ");
    }
    n += (uint32_t)sprintf(g_texto_libro + n, "Fin.\n");
    return n;
}

static void test_paginas_de_libro(void) {
    uint32_t total = hacer_libro();
    static uint8_t bits[480 / 8 * 800];
    n0_lienzo_t l;
    n0_lienzo_init(&l, bits, 480, 800);
    for (int letra = 0; letra < N0_LETRAS; letra++) {
        uint32_t p = 0;
        int paginas = 0;
        while (p < total && paginas < 200) {
            uint32_t n = n0_lectura_pagina(NULL, letra, 480, 800, g_texto_libro + p);
            uint32_t m = n0_lectura_pagina(&l, letra, 480, 800, g_texto_libro + p);
            COMPRUEBA(n == m, "letra %d: medir da %u y pintar %u", letra, (unsigned)n, (unsigned)m);
            COMPRUEBA(n > 0, "letra %d: una página que no avanza en %u", letra, (unsigned)p);
            if (n == 0) return;
            COMPRUEBA((g_texto_libro[p + n] & 0xC0) != 0x80, "página cortada en media letra");
            // El trozo que tiene la app en memoria tiene que dar para una página.
            COMPRUEBA(n < 1500, "letra %d: una página de %u bytes", letra, (unsigned)n);
            p += n;
            paginas++;
        }
        COMPRUEBA(p == total, "letra %d: se acaba en %u de %u", letra, (unsigned)p, (unsigned)total);
    }
    // Una palabra más ancha que la pantalla no puede clavar el libro.
    static char larga[2000];
    memset(larga, 'm', sizeof(larga) - 1);
    COMPRUEBA(n0_lectura_pagina(&l, 3, 480, 800, larga) > 100, "una palabra larguísima no avanza");
    COMPRUEBA(n0_lectura_pagina(&l, 1, 480, 800, "") == 0, "de la nada no sale nada");
    COMPRUEBA(n0_lectura_pagina(&l, 1, 480, 800, "\n \n") == 3, "los blancos del final sobran");
}

// --- La app, leyendo ----------------------------------------------------------

static uint32_t g_lee_total, g_lee_marca;
static int g_lee_letra;
// Lo que se le pide a la plataforma mientras se PINTA. Tiene que ser nada: en el
// aparato cada una de estas llamadas puede ser un viaje a la tarjeta y pintar
// tiene 10 ms (APP-04, 22-12-2026).
static bool g_lee_pintando;
static n0_lanzador_t *g_lee_l;         // con esto puesto, la tarjeta va lenta
static uint32_t g_lee_tarjeta_us;
static int g_lee_al_pintar;
static n0_err_t lee_portada(n0_ctx_t *c, const char *id, uint8_t *bits, int16_t w, int16_t h) {
    (void)c; (void)id;
    if (g_lee_pintando) g_lee_al_pintar++;
    memset(bits, 0, (size_t)((w + 7) / 8 * h));
    return N0_OK;
}

static n0_err_t lee_info(n0_ctx_t *c, int i, n0_libro_t *out) {
    (void)c; (void)i;
    memset(out, 0, sizeof(*out));
    snprintf(out->id, sizeof(out->id), "l");
    snprintf(out->titulo, sizeof(out->titulo), "L");
    out->bytes = g_lee_total;
    out->portada = true;
    out->leido = g_lee_marca;
    return N0_OK;
}
static n0_err_t lee_n(n0_ctx_t *c, int *n) { (void)c; *n = 1; return N0_OK; }
static n0_err_t lee_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf, uint32_t tope,
                          uint32_t *puestos) {
    (void)c; (void)id;
    if (g_lee_pintando) g_lee_al_pintar++;
    if (g_lee_l) {
        g_reloj_us += g_lee_tarjeta_us;
        g_lee_l->us_ajenos += g_lee_tarjeta_us;
    }
    uint32_t n = 0;
    while (n < tope && desde + n < g_lee_total) { buf[n] = g_texto_libro[desde + n]; n++; }
    if (desde + n < g_lee_total) {
        while (n && (buf[n - 1] & 0xC0) == 0x80) n--;
        if (n && (buf[n - 1] & 0x80)) n--;
    }
    *puestos = n;
    return N0_OK;
}
static n0_err_t lee_marcar(n0_ctx_t *c, const char *id, uint32_t p) {
    (void)c; (void)id; g_lee_marca = p; return N0_OK;
}
static n0_err_t lee_letra(n0_ctx_t *c, int *letra, bool poner) {
    (void)c;
    if (poner) g_lee_letra = *letra; else *letra = g_lee_letra;
    return N0_OK;
}

static void test_leer_un_libro(void) {
    g_lee_total = hacer_libro();
    g_lee_letra = 1;
    n0_servicios_t sv = {0};
    sv.libros_n = lee_n;
    sv.libros_info = lee_info;
    sv.libros_texto = lee_texto;
    sv.libros_marcar = lee_marcar;
    sv.libros_letra = lee_letra;
    sv.libros_portada = lee_portada;
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    n0_registrar_apps(&l);
    n0_apps_fijar_caja(&l, n0_tema(0), 480, 800);
    static uint8_t bits[480 / 8 * 800];
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, bits, 480, 800);
#define TECLA(a) do { n0_evento_t e_ = {N0_EV_ACCION, (a), 0, 0}; \
        COMPRUEBA(n0_evento(&l, &e_) == N0_OK, "una tecla falla leyendo"); \
        g_lee_pintando = true; n0_pintar(&l, &lz, n0_tema(0)); g_lee_pintando = false; } while (0)

    // Adelante hasta el final y atrás hasta el principio, por los mismos sitios.
    g_lee_marca = 0;
    COMPRUEBA(n0_abrir(&l, "libros", true) == N0_OK, "no abre");
    TECLA(N0_ACT_ELEGIR);
    static uint32_t paso[300];
    int n = 0;
    for (; n < 299; n++) {
        paso[n] = g_lee_marca;
        TECLA(N0_ACT_DERECHA);
        if (n > 0 && g_lee_marca == paso[n]) break;
    }
    COMPRUEBA(n > 15 && n < 299, "el libro tiene %d páginas", n);
    for (int k = n; k > n - 15; k--) {
        COMPRUEBA(g_lee_marca == paso[k], "atrás cae en %u y era %u", (unsigned)g_lee_marca,
                  (unsigned)paso[k]);
        TECLA(N0_ACT_IZQUIERDA);
    }

    // CERRAR Y VOLVER A ABRIR POR LA MITAD. Atrás tiene que ir a la página de antes:
    // iba al principio del libro.
    TECLA(N0_ACT_ATRAS);
    COMPRUEBA(n0_activa(&l) >= 0, "atrás, leyendo, se sale de la app");
    TECLA(N0_ACT_ELEGIR);
    uint32_t antes = g_lee_marca;
    int vueltas = 0;
    while (g_lee_marca > 0 && vueltas < 300) {
        antes = g_lee_marca;
        TECLA(N0_ACT_IZQUIERDA);
        vueltas++;
        COMPRUEBA(g_lee_marca < antes, "atrás no retrocede de %u", (unsigned)antes);
        COMPRUEBA(antes - g_lee_marca < 1500, "atrás se salta texto: de %u a %u", (unsigned)antes,
                  (unsigned)g_lee_marca);
        if (g_lee_marca >= antes) break;
        // Y adelante otra vez no se deja nada sin enseñar.
        uint32_t aqui = g_lee_marca;
        uint32_t fin = aqui + n0_lectura_pagina(NULL, 1, 480, 800, g_texto_libro + aqui);
        COMPRUEBA(fin >= antes, "entre %u y %u hay texto que no se ve", (unsigned)fin,
                  (unsigned)antes);
    }
    COMPRUEBA(vueltas > 5 && g_lee_marca == 0, "no se llega al principio (%d páginas)", vueltas);

    // La letra: cambia, se guarda, tiene topes y no mueve de sitio.
    TECLA(N0_ACT_DERECHA);
    uint32_t aqui = g_lee_marca;
    TECLA(N0_ACT_ELEGIR);
    TECLA(N0_ACT_SIGUIENTE);
    TECLA(N0_ACT_DERECHA);
    TECLA(N0_ACT_DERECHA);
    COMPRUEBA(g_lee_letra == 3 && g_lee_marca == aqui, "letra %d", g_lee_letra);
    TECLA(N0_ACT_ATRAS);  // cierra el menú, no el libro
    TECLA(N0_ACT_DERECHA);
    COMPRUEBA(g_lee_marca > aqui, "tras cambiar la letra no se pasa página");
    TECLA(N0_ACT_ATRAS_LARGO);
    COMPRUEBA(n0_activa(&l) < 0, "mantener atrás no lleva al inicio");
    COMPRUEBA(g_lee_al_pintar == 0, "pintar fue %d veces a la tarjeta", g_lee_al_pintar);

    // El rato que se espera a la tarjeta no es de la app; el suyo, sí.
    g_lee_marca = 0;
    COMPRUEBA(n0_abrir(&l, "libros", true) == N0_OK, "no reabre");
    n0_evento_t ev = {N0_EV_ACCION, N0_ACT_ELEGIR, 0, 0};
    g_lee_l = &l;
    g_lee_tarjeta_us = 400000;
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK, "una tarjeta lenta cierra el libro");
    g_lee_l = NULL;
    COMPRUEBA(n0_activa(&l) >= 0, "una tarjeta lenta cierra la app");
#undef TECLA
}

// --- Abrir un libro que todavía no está convertido ---------------------------
//
// Un .epub de la tarjeta tarda segundos en volverse texto, y un manejador de
// evento tiene 50 ms. Si la app intenta convertirlo dentro, el lanzador le da
// APP-04 y la pantalla dice que la app ha fallado aunque el libro se haya
// convertido perfectamente. Pasó, con el aparato delante.
//
// Lo que esta prueba fija es el trato: la app PIDE y vuelve sin error. Quien
// tenga el bucle lo hará fuera del plazo y volverá a entregar el evento.
static int g_preparar_pedidas;
static bool g_libro_listo;
static char g_preparado[N0_LIBRO_ID];

static n0_err_t libros_n_falso(n0_ctx_t *c, int *n) {
    (void)c;
    *n = 1;
    return N0_OK;
}

static n0_err_t libros_info_falso(n0_ctx_t *c, int i, n0_libro_t *out) {
    (void)c;
    if (i != 0) return N0_ERR_NO_ENCONTRADO;
    memset(out, 0, sizeof(*out));
    snprintf(out->id, sizeof(out->id), "unlibro");
    snprintf(out->titulo, sizeof(out->titulo), "Un libro");
    out->bytes = 0;  // sin convertir: todavía no se sabe cuánto texto tiene
    return N0_OK;
}

static n0_err_t libros_texto_falso(n0_ctx_t *c, const char *id, uint32_t desde, char *buf,
                                   uint32_t tope, uint32_t *puestos) {
    (void)c;
    (void)id;
    (void)desde;
    if (!g_libro_listo) return N0_ERR_ESTADO;  // «todavía no, pídelo»
    const char *t = "Habia una vez.";
    uint32_t n = (uint32_t)strlen(t);
    if (n > tope) n = tope;
    memcpy(buf, t, n);
    *puestos = n;
    return N0_OK;
}

static n0_err_t libros_preparar_falso(n0_ctx_t *c, const char *id) {
    (void)c;
    g_preparar_pedidas++;
    snprintf(g_preparado, sizeof(g_preparado), "%s", id ? id : "");
    return N0_OK;
}

static void test_libro_sin_convertir_se_pide(void) {
    static n0_servicios_t sv;
    memset(&sv, 0, sizeof(sv));
    sv.libros_n = libros_n_falso;
    sv.libros_info = libros_info_falso;
    sv.libros_texto = libros_texto_falso;
    sv.libros_preparar = libros_preparar_falso;

    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    COMPRUEBA(n0_registrar_apps(&l) > 0, "no se cargó ninguna app");
    COMPRUEBA(n0_abrir(&l, "libros", true) == N0_OK, "no se pudo abrir la app de libros");

    g_preparar_pedidas = 0;
    g_libro_listo = false;
    g_preparado[0] = 0;

    n0_evento_t ev = {.tipo = N0_EV_ACCION, .accion = N0_ACT_ELEGIR, .repeat = 1};
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK,
              "abrir un libro sin convertir no puede devolver error: solo se pide prepararlo");
    COMPRUEBA(g_preparar_pedidas == 1, "no se pidió preparar el libro");
    COMPRUEBA(strcmp(g_preparado, "unlibro") == 0, "se pidió preparar otro libro");

    // Y una vez preparado, el MISMO evento abre el libro. Es lo que hace el
    // bucle del aparato después de convertir.
    g_libro_listo = true;
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK, "con el libro ya convertido debería abrirse");
    COMPRUEBA(g_preparar_pedidas == 1, "no hacía falta volver a pedir la conversión");
}

static void test_teclas(void) {
    n0_teclas_t t;
    n0_teclas_defecto(&t);

    n0_accion_t falta = N0_ACT__MAX;
    COMPRUEBA(n0_teclas_utilizable(&t, &falta), "el mapa de fábrica no es utilizable");

    // El mapa de fábrica es el que eligió el autor con el aparato en la mano.
    // El eje fino va en las LATERALES, que es por donde ya se sostiene el aparato,
    // y el salto grande en la fila de abajo, que obliga a bajar el pulgar.
    COMPRUEBA(t.corta[N0_TECLA_LAT_IZQ] == N0_ACT_IZQUIERDA, "la lateral izquierda no retrocede");
    COMPRUEBA(t.corta[N0_TECLA_LAT_DER] == N0_ACT_DERECHA, "la lateral derecha no avanza");
    COMPRUEBA(t.corta[N0_TECLA_INF_1] == N0_ACT_ATRAS, "inferior 1 no vuelve");
    COMPRUEBA(t.larga[N0_TECLA_INF_1] == N0_ACT_ATRAS_LARGO, "inferior 1 larga no es larga");
    COMPRUEBA(t.corta[N0_TECLA_INF_2] == N0_ACT_ELEGIR, "inferior 2 no elige");
    COMPRUEBA(t.larga[N0_TECLA_INF_2] == N0_ACT_ELEGIR_LARGO, "inferior 2 larga no es larga");
    COMPRUEBA(t.corta[N0_TECLA_INF_3] == N0_ACT_ANTERIOR, "inferior 3 no salta atrás");
    COMPRUEBA(t.corta[N0_TECLA_INF_4] == N0_ACT_SIGUIENTE, "inferior 4 no salta adelante");
    // Las cuatro direcciones repiten al mantenerlas, o bajar una lista larga
    // es un suplicio.
    COMPRUEBA(t.larga[N0_TECLA_LAT_IZQ] == t.corta[N0_TECLA_LAT_IZQ], "la lateral izquierda no repite");
    COMPRUEBA(t.larga[N0_TECLA_LAT_DER] == t.corta[N0_TECLA_LAT_DER], "la lateral derecha no repite");
    COMPRUEBA(t.larga[N0_TECLA_INF_3] == t.corta[N0_TECLA_INF_3], "inferior 3 no repite");
    COMPRUEBA(t.larga[N0_TECLA_INF_4] == t.corta[N0_TECLA_INF_4], "inferior 4 no repite");

    // LAS CUATRO DIRECCIONES ESTÁN, Y CADA UNA UNA VEZ. Es lo que el teclado
    // necesita para moverse por la rejilla sin modos, y lo que se perdería sin
    // darse cuenta si alguien reorganiza el mapa.
    for (n0_accion_t d = N0_ACT_SIGUIENTE; d <= N0_ACT_ATRAS; d++) {
        int veces = 0;
        for (int i = 0; i < N0_TECLA__MAX; i++)
            if (t.corta[i] == (uint8_t)d) veces++;
        COMPRUEBA(veces == 1, "la acción %s no está exactamente una vez", n0_accion_str(d));
    }
    for (int i = 0; i < N0_TECLA__MAX; i++)
        COMPRUEBA(t.corta[i] != N0_ACT__MAX, "la tecla %d nace sin uso", i);

    // Y de fábrica, LAS DOS LATERALES a la vez ponen el aparato a punto.
    // Están ahí porque el autor lo pidió así el 20-12-2026, después de
    // haber estado tres días en las del pulgar. El precio está escrito en
    // teclas.c: izquierda y derecha tardan 80 ms en vez de 30 en responder,
    // porque mientras pueden ser media combinación hay que esperar a la otra.
    COMPRUEBA(t.combo[0].a == N0_TECLA_LAT_IZQ && t.combo[0].b == N0_TECLA_LAT_DER,
              "la combinación de fábrica no son las dos laterales");
    COMPRUEBA(t.combo[0].accion == N0_ACT_PONER_A_PUNTO,
              "la combinación de fábrica no pone el aparato a punto");
    // Y NINGUNA MÁS. La de apagar se quitó cuando se comprobó que el botón de
    // encendido se lee: un repuesto que nadie necesita es algo que algún día
    // se pulsa sin querer, y lo que apaga el aparato no puede ser eso.
    for (int i = 1; i < N0_COMBOS_MAX; i++)
        COMPRUEBA(t.combo[i].a == t.combo[i].b, "la combinación %d nace ocupada", i);

    // Quitar cada una de las cuatro imprescindibles tiene que cerrar la puerta,
    // y tiene que DECIR cuál falta: el aviso de la pantalla sale de ahí.
    const n0_accion_t CUATRO[] = {N0_ACT_ELEGIR, N0_ACT_ATRAS, N0_ACT_SIGUIENTE,
                                  N0_ACT_ANTERIOR};
    for (unsigned k = 0; k < 4; k++) {
        n0_teclas_defecto(&t);
        for (int i = 0; i < N0_TECLA__MAX; i++) {
            if (t.corta[i] == (uint8_t)CUATRO[k]) t.corta[i] = N0_ACT__MAX;
            if (t.larga[i] == (uint8_t)CUATRO[k]) t.larga[i] = N0_ACT__MAX;
        }
        falta = N0_ACT__MAX;
        COMPRUEBA(!n0_teclas_utilizable(&t, &falta),
                  "sin «%s» el mapa se da por bueno", n0_accion_str(CUATRO[k]));
        COMPRUEBA(falta == CUATRO[k], "dice que falta «%s» y falta «%s»",
                  n0_accion_str(falta), n0_accion_str(CUATRO[k]));
    }

    // Una COMBINACIÓN también cuenta: si «atrás» solo está en una combinación,
    // el mapa sigue siendo utilizable, porque se puede salir.
    n0_teclas_defecto(&t);
    for (int i = 0; i < N0_TECLA__MAX; i++) {
        if (t.corta[i] == N0_ACT_ATRAS) t.corta[i] = N0_ACT__MAX;
        if (t.larga[i] == N0_ACT_ATRAS) t.larga[i] = N0_ACT__MAX;
    }
    COMPRUEBA(!n0_teclas_utilizable(&t, NULL), "debería faltar atrás antes de la combinación");
    t.combo[0].a = N0_TECLA_LAT_IZQ;
    t.combo[0].b = N0_TECLA_LAT_DER;
    t.combo[0].accion = N0_ACT_ATRAS;
    COMPRUEBA(n0_teclas_utilizable(&t, NULL), "una combinación no cuenta como salida");

    // Y una combinación VACÍA —las dos teclas iguales— no cuenta, aunque lleve
    // acción. Es el hueco sin usar que tiene el editor, y si contara se podría
    // guardar un mapa sin salida creyendo que la tiene.
    n0_teclas_defecto(&t);
    for (int i = 0; i < N0_TECLA__MAX; i++) {
        if (t.corta[i] == N0_ACT_ELEGIR) t.corta[i] = N0_ACT__MAX;
        if (t.larga[i] == N0_ACT_ELEGIR) t.larga[i] = N0_ACT__MAX;
    }
    t.combo[1].a = N0_TECLA_INF_1;
    t.combo[1].b = N0_TECLA_INF_1;
    t.combo[1].accion = N0_ACT_ELEGIR;
    COMPRUEBA(!n0_teclas_utilizable(&t, NULL), "una combinación vacía cuenta como salida");

    // Los nombres existen para las once acciones y para las seis teclas: el
    // editor los pinta y una cadena nula ahí sería una pantalla rota.
    for (int a = 0; a < N0_ACT__MAX; a++)
        COMPRUEBA(n0_accion_str((n0_accion_t)a) && n0_accion_str((n0_accion_t)a)[0],
                  "la acción %d no tiene nombre", a);
    for (int k = 0; k < N0_TECLA__MAX; k++)
        COMPRUEBA(n0_tecla_str((n0_tecla_t)k) && n0_tecla_str((n0_tecla_t)k)[0],
                  "la tecla %d no tiene nombre", k);
}

// --- Acabado: ningún texto se sale del panel ---------------------------------
//
// Las pantallas de "no hay nada" y de error llevan FRASES, no etiquetas, y en
// 480 px de ancho no caben de una línea. Antes se pintaban centradas a su
// ancho natural, o sea saliéndose por los dos lados a la vez: "Añade cosas
// desde la consola de la Pi" aparecía cortada al principio Y al final.
//
// Se comprueba en las pantallas que son solo texto. En una lista no valdría:
// la barra de selección invertida pinta hasta el borde a propósito.
static void test_el_texto_no_se_sale(void) {
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    static const char *SOLO_TEXTO[] = {"vacia", "error", "sin-reloj"};
    n0_lienzo_t l;
    n0_vista_t v;
    for (int mi = 0; mi < N0_TEMAS; mi++) {
        // Sin relieve: aquí cualquier punto en el margen es un fallo.
        n0_maqueta_t lisa = *n0_tema(mi);
        lisa.fondo = 0;
        const n0_maqueta_t *m = &lisa;
        // Los que dibujan un marco o una estampa en el margen no se pueden mirar así.
        if (m->cajas >= N0_CAJA_BISEL || m->cajas == N0_CAJA_VENTANA) continue;
        for (int si = 0; si < n0_n_muestras; si++) {
            int interesa = 0;
            for (size_t k = 0; k < sizeof(SOLO_TEXTO) / sizeof(SOLO_TEXTO[0]); k++)
                if (strcmp(n0_muestras[si].nombre, SOLO_TEXTO[k]) == 0) interesa = 1;
            if (!interesa) continue;

            n0_muestras[si].construir(&v);
            n0_lienzo_init(&l, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
            COMPRUEBA(n0_render(&l, &v, m) == N0_VISTA_OK, "%s/%s no se pudo pintar",
                      m->nombre, n0_muestras[si].nombre);
            int fuera = 0;
            for (int16_t y = 0; y < N0_PANEL_ALTO; y++) {
                // Las reglas de la cabecera y del pie van a sangre a propósito.
                int16_t corrida = 0;
                while (corrida < N0_PANEL_ANCHO && n0_leer(&l, corrida, y)) corrida++;
                if (corrida == N0_PANEL_ANCHO) continue;
                // La cabecera de nitr0S es una banda negra a sangre: ahí lo que se sale es blanco.
                // Y la sombra de sus cajas grandes asoma 2 px por la derecha, que no es texto.
                const int16_t cab = m->margen_y;
                const bool nitro = m->cabeza == N0_CABEZA_MARCA;
                const int fondo = nitro && y >= cab && y < cab + m->alto_cabecera - 8;
                for (int16_t x = 0; x < m->margen_x; x++) {
                    if (n0_leer(&l, x, y) != fondo) fuera++;
                    if (nitro && !fondo && x >= m->margen_x - 2) continue;
                    if (n0_leer(&l, (int16_t)(N0_PANEL_ANCHO - 1 - x), y) != fondo) fuera++;
                }
            }
            COMPRUEBA(fuera == 0, "%s/%s pinta %d píxeles en el margen: algo se sale",
                      m->nombre, n0_muestras[si].nombre, fuera);
        }
    }
}

// --- Acabado: ninguna etiqueta de botón puede salir recortada -----------------
//
// Una etiqueta a medias no dice qué hace el botón, y en un aparato cuyo único
// canal de respuesta es la pantalla eso es un defecto, no un detalle. Esto
// convierte una revisión visual —mirar una captura y ver "Sincroni…"— en algo
// que la compilación caza sola.
//
// Se miden las pantallas DE VERDAD, cada una con las acciones que ella tiene:
// una etiqueta larga cabe de sobra en una barra de dos botones y no cabe en una
// de cuatro, así que medirlas todas contra el peor caso daría falsos fallos.
static void test_etiquetas_caben(void) {
    n0_vista_t v;
    for (int mi = 0; mi < N0_TEMAS; mi++) {
        const n0_maqueta_t *m = n0_tema(mi);
        for (int si = 0; si < n0_n_muestras; si++) {
            n0_muestras[si].construir(&v);
            // Cada barra se mide con las acciones que ella tiene: primero se
            // cuentan, luego se comprueba cada etiqueta contra ese hueco.
            for (int16_t i = 0; i < v.n; i++) {
                if (v.nodos[i].tipo != N0_NODO_BARRA) continue;
                int n_acc = 0;
                for (int16_t j = v.nodos[i].hijo; j >= 0; j = v.nodos[j].hermano)
                    if (v.nodos[j].tipo == N0_NODO_ACCION) n_acc++;
                for (int16_t j = v.nodos[i].hijo; j >= 0; j = v.nodos[j].hermano) {
                    if (v.nodos[j].tipo != N0_NODO_ACCION) continue;
                    const char *et = v.nodos[j].a;
                    COMPRUEBA(n0_etiqueta_cabe(m, N0_PANEL_ANCHO, n_acc, et),
                              "la etiqueta \"%s\" se recorta en %s/%s (%d acciones)",
                              et ? et : "(nula)", m->nombre, n0_muestras[si].nombre, n_acc);
                }
            }
        }
    }
}


// --- Los iconos tienen el mismo grosor en todas las direcciones --------------
//
// Esto fija el arreglo del 16-12-2026. Antes el trazo se pintaba dos veces, la
// segunda desplazada SOLO en x: una línea vertical salía de dos píxeles y una
// horizontal seguía siendo de uno. El dibujo tenía unos lados gordos y otros
// finos, y eso era la mitad de «los iconos son de poca calidad».
//
// Se mide sobre el icono de tareas, que empieza por una caja: se cuenta el
// grosor del lado de arriba (horizontal) y el del lado de la izquierda
// (vertical) y tienen que ser el mismo número.
static int16_t grosor_vertical(const n0_lienzo_t *l, int16_t x, int16_t y) {
    int16_t n = 0;
    while (y + n < l->alto && n0_leer(l, x, (int16_t)(y + n))) n++;
    return n;
}

static int16_t grosor_horizontal(const n0_lienzo_t *l, int16_t x, int16_t y) {
    int16_t n = 0;
    while (x + n < l->ancho && n0_leer(l, (int16_t)(x + n), y)) n++;
    return n;
}

static void test_los_iconos_tienen_un_grosor_solo(void) {
    enum { LADO = 48 };
    static uint8_t bits[(LADO / 8) * LADO];
    n0_lienzo_t l;
    n0_lienzo_init(&l, bits, LADO, LADO);
    n0_limpiar(&l);
    n0_icono(&l, "tareas", (n0_rect_t){0, 0, LADO, LADO}, N0_TINTA);

    // El primer píxel de tinta bajando por el centro: el lado de arriba.
    int16_t cx = LADO / 2, y = 0;
    while (y < LADO && !n0_leer(&l, cx, y)) y++;
    COMPRUEBA(y < LADO, "el icono de tareas no pintó nada en la columna del centro");
    int16_t arriba = grosor_vertical(&l, cx, y);

    // El primer píxel de tinta yendo hacia la derecha por el centro: el lado
    // de la izquierda.
    int16_t cy = LADO / 2, x = 0;
    while (x < LADO && !n0_leer(&l, x, cy)) x++;
    COMPRUEBA(x < LADO, "el icono de tareas no pintó nada en la fila del centro");
    int16_t izquierda = grosor_horizontal(&l, x, cy);

    COMPRUEBA(arriba == izquierda,
              "el trazo horizontal mide %d y el vertical %d: el grosor no puede "
              "depender de la dirección", arriba, izquierda);
    COMPRUEBA(arriba == 2, "el trazo tenía que medir 2 px y mide %d", arriba);
}

// Un cielo sin nombre sale como «Nublado», y uno sin dibujo, como una app cualquiera: ninguno de los
// dos falla, así que se mira.
static void test_cada_cielo_es_distinto(void) {
    enum { LADO = 48, OCTETOS = LADO / 8 * LADO };
    static uint8_t bits[2][N0_FINO__N + 1][OCTETOS];
    for (int f = 0; f <= N0_FINO__N; f++) {
        for (int noche = 0; noche < 2; noche++) {
            n0_lienzo_t l;
            n0_lienzo_init(&l, bits[noche][f], LADO, LADO);
            n0_limpiar(&l);
            n0_icono(&l, f < N0_FINO__N ? n0_cielo_icono((uint8_t)f, noche) : "", (n0_rect_t){0, 0, LADO, LADO}, N0_TINTA);
            for (int g = 0; g < f; g++)
                COMPRUEBA(memcmp(bits[noche][f], bits[noche][g], OCTETOS), "los cielos %d y %d tienen el mismo dibujo", g, f);
        }
        for (int g = 0; g < f && f < N0_FINO__N; g++)
            COMPRUEBA(strcmp(n0_cielo_nombre((uint8_t)f), n0_cielo_nombre((uint8_t)g)), "los cielos %d y %d se llaman igual", g, f);
        // De noche no se pinta un sol: los que lo llevan tienen otro dibujo.
        const bool sol = f == N0_FINO_DESPEJADO || f == N0_FINO_INTERVALOS || f == N0_FINO_CHUBASCOS || f == N0_FINO_CALIMA;
        COMPRUEBA(!memcmp(bits[0][f], bits[1][f], OCTETOS) == !sol, "el cielo %d no tiene de noche el dibujo que le toca", f);
    }
}

// --- La pantalla principal enseña las ocho del diseño ------------------------
//
// El orden de la tabla del registro ES la posición de cada icono en la
// rejilla, así que si se mueve una línea se mueve un icono. Esta prueba fija
// cuáles son y en qué orden, para que mover una sea una decisión y no un
// descuido.
static void test_las_ocho_apps_del_diseno(void) {
    // Ocho eran las del diseño original; «libros» es la novena y estrena la
    // tercera fila de la rejilla. El orden de esta lista es el orden de la
    // pantalla de inicio, y por eso se comprueba: mover una app de sitio le
    // cambia el botón a quien ya se lo sabe.
    static const char *ESPERADAS[14] = {
        "tests", "listas", "tareas", "noticias", "horario",
        "clima", "estado", "pomodoro", "libros", "calendario",
        "tienda", "tarjetas", "notas", "estadisticas",
    };
    const int N = (int)(sizeof(ESPERADAS) / sizeof(ESPERADAS[0]));
    n0_lanzador_t l;
    n0_lanzador_init(&l, &N0_SERVICIOS_ALMACEN, NULL);
    int n = n0_registrar_apps(&l);
    COMPRUEBA(n == N, "tenían que cargarse las %d apps, se cargaron %d", N, n);
    COMPRUEBA(n0_apps_n() == N, "n0_apps_n() dice %d", n0_apps_n());
    for (int i = 0; i < n && i < N; i++) {
        COMPRUEBA(strcmp(l.apps[i].app->id, ESPERADAS[i]) == 0,
                  "la app %d tenía que ser %s y es %s", i, ESPERADAS[i], l.apps[i].app->id);
    }
    // N0_MAX_APPS tiene que dar para todas: si no, la última se cae en
    // silencio y la rejilla enseña una menos sin que nadie lo pida.
    COMPRUEBA(N0_MAX_APPS >= N, "N0_MAX_APPS es %d y hacen falta %d", N0_MAX_APPS, N);
}

// --- Pomodoro -------------------------------------------------------------------

#define LUNES 20808  // 21-12-2026
static n0_err_t hora_de_prueba(n0_ctx_t *c, n0_tablero_hora_t *out);
static int64_t g_ahora_s;

static void test_pomodoro_un_ciclo(void) {
    n0_pomo_t p;
    n0_pomo_foto_t f;
    n0_pomo_init(&p);
    int64_t t = (int64_t)LUNES * 86400 + 9 * 3600;
    n0_pomo_foto(&p, t, &f);
    COMPRUEBA(f.minutos == 25 && f.queda_mil == 1000 && f.cambia_en_s == -1, "listo: %d min", f.minutos);

    n0_pomo_pulsar(&p, t, 0);
    n0_pomo_foto(&p, t, &f);
    COMPRUEBA(f.minutos == 25 && f.cambia_en_s == 60, "al empezar: %d, cambia en %d", f.minutos, (int)f.cambia_en_s);
    n0_pomo_foto(&p, t + 60, &f);
    COMPRUEBA(f.minutos == 24 && f.queda_mil == 960, "al minuto: %d min, %d", f.minutos, f.queda_mil);
    n0_pomo_foto(&p, t + 1499, &f);
    COMPRUEBA(f.minutos == 1 && f.cambia_en_s == 1 && !f.terminado, "un segundo antes: %d", f.minutos);

    // Una pausa de una hora no gasta tiempo.
    n0_pomo_pulsar(&p, t + 600, 0);
    n0_pomo_foto(&p, t + 4200, &f);
    COMPRUEBA(f.minutos == 15 && f.estado == N0_POMO_PAUSA && f.cambia_en_s == -1, "en pausa: %d", f.minutos);
    COMPRUEBA(!n0_pomo_contando(&p, t + 4200), "en pausa no cuenta: el aparato puede dormir");
    n0_pomo_pulsar(&p, t + 4200, 0);

    // Se cumple, sigue contando, y lo de más se apunta.
    n0_pomo_foto(&p, t + 5100, &f);
    COMPRUEBA(f.terminado && f.minutos == 0 && f.cambia_en_s == 60, "cumplido: %d", f.minutos);
    n0_pomo_foto(&p, t + 5290, &f);
    COMPRUEBA(f.terminado && f.minutos == 3 && n0_pomo_contando(&p, t + 5290), "de más: %d", f.minutos);
    n0_pomo_pulsar(&p, t + 5290, 0);
    COMPRUEBA(p.d.fase == N0_POMO_CORTO && p.d.estado == N0_POMO_LISTO && p.d.bloque == 1,
              "después va el descanso, sin empezar");
    n0_pomo_suma_t s = n0_pomo_un_dia(&p, LUNES);
    COMPRUEBA(s.conc_s == 1690 && s.bloques == 1 && s.desc_s == 0, "apuntado: %u s", (unsigned)s.conc_s);

    // El descanso, igual; y al cuarto bloque, el largo.
    t += 6000;
    for (int k = 1; k < 4; k++) {
        n0_pomo_pulsar(&p, t, 0);
        n0_pomo_pulsar(&p, t += 330, 0);
        COMPRUEBA(p.d.fase == N0_POMO_CONCENTRACION, "tras el descanso, a concentrarse");
        n0_pomo_pulsar(&p, t, 0);
        n0_pomo_pulsar(&p, t += 1500, 0);
    }
    COMPRUEBA(p.d.fase == N0_POMO_LARGO && p.d.bloque == 4, "al cuarto, el largo (fase %d)", p.d.fase);
    n0_pomo_pulsar(&p, t, 0);
    n0_pomo_pulsar(&p, t += 900, 0);
    COMPRUEBA(p.d.fase == N0_POMO_CONCENTRACION && p.d.bloque == 0, "y vuelta a empezar");
    s = n0_pomo_un_dia(&p, LUNES);
    COMPRUEBA(s.bloques == 4 && s.conc_s == 1690 + 4500 && s.desc_s == 990 + 900, "el día: %u, %u, %u",
              s.bloques, (unsigned)s.conc_s, (unsigned)s.desc_s);
}

static void test_pomodoro_saltar_y_olvidar(void) {
    n0_pomo_t p;
    n0_pomo_init(&p);
    int64_t t = (int64_t)LUNES * 86400 + 9 * 3600;
    // Saltarse uno a medias: el tiempo se apunta y el bloque no.
    n0_pomo_pulsar(&p, t, 0);
    n0_pomo_terminar(&p, t + 600, 0);
    COMPRUEBA(p.d.total.conc_s == 600 && p.d.total.bloques == 0 && p.d.fase == N0_POMO_CORTO, "saltado");
    // Saltarse un descanso sin haberlo empezado no apunta nada.
    n0_pomo_terminar(&p, t + 600, 0);
    COMPRUEBA(p.d.total.desc_s == 0 && p.d.fase == N0_POMO_CONCENTRACION && p.d.bloque == 1, "descanso saltado");
    // Reiniciar vuelve al principio del mismo.
    n0_pomo_pulsar(&p, t + 700, 0);
    n0_pomo_reiniciar(&p, t + 820, 0);
    COMPRUEBA(p.d.total.conc_s == 720 && p.d.fase == N0_POMO_CONCENTRACION && p.d.estado == N0_POMO_LISTO, "reinicio");
    // Olvidado toda la noche: se cuenta una hora de más y se deja dormir al aparato.
    n0_pomo_pulsar(&p, t + 1000, 0);
    n0_pomo_foto_t f;
    n0_pomo_foto(&p, t + 40000, &f);
    COMPRUEBA(f.terminado && f.minutos == 60 && f.cambia_en_s == -1, "olvidado: +%d", f.minutos);
    COMPRUEBA(!n0_pomo_contando(&p, t + 40000), "con el tope alcanzado ya no se cuenta");
    n0_pomo_pulsar(&p, t + 40000, 0);
    COMPRUEBA(p.d.total.conc_s == 720 + 1500 + 3600, "olvidado: %u s", (unsigned)p.d.total.conc_s);
    // Al día siguiente se empieza por el bloque uno.
    COMPRUEBA(p.d.bloque == 2, "bloque %d", p.d.bloque);
    n0_pomo_al_dia(&p, t + 40000, 0);
    COMPRUEBA(p.d.bloque == 2, "el mismo día no se toca");
    n0_pomo_al_dia(&p, t + 86400, 0);
    COMPRUEBA(p.d.bloque == 0 && p.d.fase == N0_POMO_CONCENTRACION, "otro día, ciclo nuevo");
    // Un reloj corregido hacia atrás no da tiempos negativos.
    n0_pomo_pulsar(&p, t, 0);
    n0_pomo_foto(&p, t - 500, &f);
    COMPRUEBA(f.minutos == 25, "reloj hacia atrás: %d", f.minutos);
}

static void test_pomodoro_guardar(void) {
    n0_pomo_t p, q;
    n0_pomo_init(&p);
    int64_t t = (int64_t)LUNES * 86400 + 9 * 3600;
    n0_pomo_pulsar(&p, t, 0);
    COMPRUEBA(p.sucio, "empezar hay que guardarlo");
    // Un reinicio a mitad: sigue por donde iba.
    COMPRUEBA(n0_pomo_cargar(&q, &p.d, sizeof(p.d), t + 600, 0), "no cargó");
    n0_pomo_foto_t f;
    n0_pomo_foto(&q, t + 600, &f);
    COMPRUEBA(f.minutos == 15 && f.estado == N0_POMO_CORRIENDO, "tras reiniciar: %d", f.minutos);
    // Cumplido con el aparato apagado: vale lo previsto, no las horas de después.
    n0_pomo_cargar(&q, &p.d, sizeof(p.d), t + 9000, 0);
    COMPRUEBA(q.d.total.conc_s == 1500 && q.d.total.bloques == 1 && q.d.fase == N0_POMO_CORTO && q.sucio,
              "cumplido apagado: %u s", (unsigned)q.d.total.conc_s);
    // Apagar pausa.
    n0_pomo_al_apagar(&p, t + 300, 0);
    n0_pomo_foto(&p, t + 90000, &f);
    COMPRUEBA(f.minutos == 20 && f.estado == N0_POMO_PAUSA, "apagado a los 5 min: %d", f.minutos);
    // Y lo que no cuadra se rechaza sin dejar nada a medias.
    n0_pomo_datos_t malo = p.d;
    malo.aj[N0_POMO_AJ_CONCENTRACION] = 0;
    COMPRUEBA(!n0_pomo_cargar(&q, &malo, sizeof(malo), t, 0) && q.d.aj[0] == 25, "ajuste imposible");
    malo = p.d;
    malo.version = 9;
    COMPRUEBA(!n0_pomo_cargar(&q, &malo, sizeof(malo), t, 0), "versión de otro");
    COMPRUEBA(!n0_pomo_cargar(&q, &p.d, 12, t, 0), "a medias");
    for (int i = 0; i < 300; i++) n0_pomo_ajustar(&p, N0_POMO_AJ_CONCENTRACION, 1);
    COMPRUEBA(p.d.aj[0] == 120, "el tope de concentración es %d", p.d.aj[0]);
}

static void test_pomodoro_cuentas(void) {
    n0_pomo_t p;
    n0_pomo_init(&p);
    // Un bloque diario durante 400 días: los días viejos se van, el total no.
    for (int d = LUNES - 399; d <= LUNES; d++) {
        n0_pomo_pulsar(&p, (int64_t)d * 86400 + 3600, 0);
        n0_pomo_terminar(&p, (int64_t)d * 86400 + 3600 + 1500, 0);
        n0_pomo_ciclo_nuevo(&p, 0, 0);
    }
    COMPRUEBA(p.d.total.bloques == 400 && p.d.total.conc_s == 600000, "total %u", p.d.total.bloques);
    COMPRUEBA(n0_pomo_entre(&p, LUNES - 6, LUNES).bloques == 7, "una semana");
    COMPRUEBA(n0_pomo_entre(&p, LUNES - 500, LUNES).bloques == N0_POMO_DIAS, "los días que caben");
    int32_t dic = n0_pomo_mes_de(LUNES);
    COMPRUEBA(dic == LUNES - 20, "el 1 de diciembre es %d", (int)dic);
    COMPRUEBA(n0_pomo_un_mes(&p, dic).bloques == 21, "diciembre: %u", n0_pomo_un_mes(&p, dic).bloques);
    COMPRUEBA(n0_pomo_un_mes(&p, n0_pomo_mes_de(dic - 1)).bloques == 30, "noviembre");
    COMPRUEBA(n0_pomo_mes_de(dic + 31) == dic + 31, "enero empieza 31 días después");
    COMPRUEBA(n0_pomo_racha(&p, LUNES) == N0_POMO_DIAS, "racha %d", n0_pomo_racha(&p, LUNES));
    COMPRUEBA(n0_pomo_racha(&p, LUNES + 1) == N0_POMO_DIAS, "por la mañana no se pierde");
    COMPRUEBA(n0_pomo_racha(&p, LUNES + 2) == 0, "un día en blanco la corta");
    // El día es el de AQUÍ: las 23:30 UTC del lunes ya son martes en Madrid.
    n0_pomo_init(&p);
    n0_pomo_pulsar(&p, (int64_t)LUNES * 86400 + 84600, 3600);
    n0_pomo_terminar(&p, (int64_t)LUNES * 86400 + 86100, 3600);
    COMPRUEBA(n0_pomo_un_dia(&p, LUNES + 1).bloques == 1 && n0_pomo_un_dia(&p, LUNES).bloques == 0, "hora local");
}

// La app: cualquier botón vale con el tiempo cumplido, atrás incluido; y se puede cerrar
// sin que deje de contar.
static void test_pomodoro_app(void) {
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.tablero_hora = hora_de_prueba;
    n0_pomo_init(n0_pomo());
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    g_ahora_s = 0;
    COMPRUEBA(n0_abrir(&l, "pomodoro", true) == N0_OK, "no abre");
    n0_pintar(&l, &lz, n0_tema(0));
    COMPRUEBA(!l.error_pendiente, "sin hora falla");
    n0_evento_t elegir = {N0_EV_ACCION, N0_ACT_ELEGIR, 0, 0}, atras = {N0_EV_ACCION, N0_ACT_ATRAS, 0, 0};
    n0_evento(&l, &elegir);
    COMPRUEBA(n0_pomo()->d.estado == N0_POMO_LISTO, "sin hora no puede empezar");

    g_ahora_s = (int64_t)LUNES * 86400 + 36000;
    n0_evento(&l, &elegir);
    COMPRUEBA(n0_pomo()->d.estado == N0_POMO_CORRIENDO, "elegir empieza");
    n0_evento(&l, &atras);
    COMPRUEBA(n0_activa(&l) < 0 && n0_pomo()->d.estado == N0_POMO_CORRIENDO, "salir no lo para");
    n0_pintar(&l, &lz, n0_tema(0));
    bool dice = false;
    for (int i = 0; i < n0_ultima_vista()->n; i++) {
        const char *a = n0_ultima_vista()->nodos[i].a;
        if (a && strcmp(a, "25 min") == 0) dice = true;
    }
    COMPRUEBA(dice, "el inicio no dice cuánto queda");

    // Se acaba con otra app delante: el Pomodoro se pone encima y luego se vuelve a ella.
    g_ahora_s += 1510;
    n0_abrir(&l, "clima", true);
    COMPRUEBA(n0_apps_pomodoro_delante(&l) && n0_apps_pomodoro_activo(&l), "no se puso delante");
    n0_pintar(&l, &lz, n0_tema(0));
    n0_evento(&l, &atras);
    COMPRUEBA(n0_apps_pomodoro_activo(&l), "con el tiempo cumplido, atrás es un botón más");
    COMPRUEBA(n0_pomo()->d.fase == N0_POMO_CORTO && n0_pomo()->d.estado == N0_POMO_LISTO, "y pasa al descanso");
    n0_evento(&l, &atras);
    COMPRUEBA(n0_activa(&l) >= 0 && strcmp(l.apps[n0_activa(&l)].app->id, "clima") == 0, "no volvió a la de antes");

    // Todas las pantallas, con todas las maquetas y en los dos extremos de los ajustes.
    n0_cerrar(&l);
    n0_abrir(&l, "pomodoro", true);
    for (int extremo = -200; extremo <= 200; extremo += 400) {
        for (int i = 0; i < N0_POMO_AJ__N; i++) n0_pomo_ajustar(n0_pomo(), (n0_pomo_ajuste_t)i, extremo);
        const uint8_t PASOS[] = {N0_ACT_ELEGIR, N0_ACT_ELEGIR, N0_ACT_ANTERIOR, N0_ACT_DERECHA, N0_ACT_DERECHA,
                                 N0_ACT_DERECHA, N0_ACT_ATRAS, N0_ACT_SIGUIENTE, N0_ACT_SIGUIENTE, N0_ACT_DERECHA,
                                 N0_ACT_ATRAS, N0_ACT_ATRAS_LARGO};
        for (size_t i = 0; i < sizeof(PASOS); i++) {
            n0_evento_t ev = {N0_EV_ACCION, PASOS[i], 1, 0};
            n0_evento(&l, &ev);
            for (int k = 0; k < N0_TEMAS; k++) n0_pintar(&l, &lz, n0_tema(k));
            COMPRUEBA(!l.error_pendiente && n0_apps_pomodoro_activo(&l), "falló en el paso %d", (int)i);
        }
    }
    for (int t = 0; t < N0_TEMAS; t++)
        for (int k = 0; k < N0_FINAL_CUADROS; k++) {
            n0_final_cuadro(&lz, n0_tema(t), k, "Fin del descanso");
            n0_final_cuadro(&lz, n0_tema(t), k, "Concentración");
        }
    n0_desenrollar(&l);
    n0_pomo_init(n0_pomo());
}

// --- Tareas: los recordatorios, y SOLO los recordatorios --------------------
//
// Esta es la prueba del fallo que había debajo de la app que faltaba. El
// servicio de listas recibía el conjunto de datos y lo tiraba, así que
// cualquier app que pidiera recordatorios recibía artículos de la compra. Con
// una sola app con lista eso no se notaba NUNCA: la única que preguntaba era
// la que acertaba por casualidad.
//
// Se monta el almacén de verdad —no el falso— con un artículo y un
// recordatorio dentro, y se comprueba que cada app ve lo suyo. Si alguien
// vuelve a cablear un tipo a mano en el almacén, esto se cae aquí y no en la
// pantalla del aparato tres semanas después.
static void pintar_la_de_arriba(n0_lanzador_t *l) {
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_pintar(l, &lz, n0_tema(0));
}

// Busca una fila por su texto principal y devuelve su secundario, o una marca
// de que no está. Se mira el ÁRBOL y no los píxeles: lo que se afirma es qué
// datos llegaron a la vista, que es lo que decide la app.
static const char *en_fila(n0_lanzador_t *l, const char *t);
static void ir_a(n0_lanzador_t *l, const char *t);
static const n0_nodo_t *fila_con_texto(const n0_vista_t *v, const char *texto) {
    for (int i = 0; i < v->n; i++) {
        const n0_nodo_t *nd = &v->nodos[i];
        if (nd->tipo == N0_NODO_FILA && nd->a && strcmp(nd->a, texto) == 0) return nd;
    }
    return NULL;
}

// La etiqueta de una acción de la barra, que es lo que la pantalla PROMETE que
// hace cada tecla. Comprobarla no es comprobar la decoración: una barra que
// dice «Marcar» cuando la tecla deshace es una mentira, y en un aparato sin
// nada escrito en los botones la barra es lo único que hay.
static const n0_nodo_t *accion_con_etiqueta(const n0_vista_t *v, const char *texto) {
    for (int i = 0; i < v->n; i++) {
        const n0_nodo_t *nd = &v->nodos[i];
        if (nd->tipo == N0_NODO_ACCION && nd->a && strcmp(nd->a, texto) == 0) return nd;
    }
    return NULL;
}

// Un formateador de prueba: fija y sin husos, porque lo que se comprueba aquí
// es el camino —ocho bytes, decodificados, entregados a la plataforma— y no la
// aritmética del calendario, que es de quien instale el de verdad.
static int64_t g_ultimo_instante;

static void formato_de_prueba(int64_t t, char *buf, int cap) {
    g_ultimo_instante = t;
    const char *fijo = "hoy 09:00";
    int i = 0;
    while (fijo[i] && i + 1 < cap) { buf[i] = fijo[i]; i++; }
    buf[i] = 0;
}

// Y uno que no sabe: deja el buffer vacío, que es como se dice «no tengo con
// qué». La fila tiene que quedarse sin segunda línea, no con una en blanco.
static void formato_que_no_sabe(int64_t t, char *buf, int cap) {
    (void)t;
    (void)cap;
    buf[0] = 0;
}

static void poner_instante(n0_almacen_t *a, n0_entidad_t e, uint16_t tipo, int64_t t) {
    uint8_t b[8];
    for (int i = 7; i >= 0; i--) { b[i] = (uint8_t)(t & 0xFF); t >>= 8; }
    n0_almacen_fijar(a, e, tipo, 4, b, 8);
}

// Los dos conjuntos de bancos: mismo tipo de entidad, distinta categoría.
//
// Lo que se comprueba aquí es que separar «Test TAI» de «Test Psicología» lo
// hace EL ALMACÉN y no la app, porque una app que se olvide de filtrar enseña
// los de la carrera dentro de las oposiciones y nadie se entera hasta que lo ve
// en la pantalla.
static void test_los_bancos_salen_por_su_puerta(void) {
    static uint8_t log[16384], valores[16384];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);

    // Tres bancos (tipo 20): uno de cada categoría y uno SIN categoría, que es
    // como quedó cualquier banco publicado antes de que las categorías
    // existieran. El campo 1 es el hash, el 2 el nombre y el 3 la categoría,
    // que es lo que emite la consola al publicar.
    const char *hash_tai =
        "1111111111111111111111111111111111111111111111111111111111111111";
    n0_entidad_t b1 = n0_almacen_crear(&al, 20);
    n0_almacen_fijar(&al, b1, 20, 1, hash_tai, 64);
    n0_almacen_fijar(&al, b1, 20, 2, "Organizacion del Estado", 23);
    n0_almacen_fijar(&al, b1, 20, 3, "tai", 3);

    n0_entidad_t b2 = n0_almacen_crear(&al, 20);
    n0_almacen_fijar(&al, b2, 20, 1,
                     "2222222222222222222222222222222222222222222222222222222222222222", 64);
    n0_almacen_fijar(&al, b2, 20, 2, "Psicometria", 11);
    n0_almacen_fijar(&al, b2, 20, 3, "psicologia", 10);

    n0_entidad_t b3 = n0_almacen_crear(&al, 20);
    n0_almacen_fijar(&al, b3, 20, 1,
                     "3333333333333333333333333333333333333333333333333333333333333333", 64);
    n0_almacen_fijar(&al, b3, 20, 2, "Banco viejo sin categoria", 25);

    n0_ctx_t ctx = {"prueba", N0_CAP_STORE, &N0_SERVICIOS_ALMACEN, NULL, NULL, 0, 0, NULL};

    // --- 1003: sólo los de TAI ---
    void *it = NULL;
    n0_err_t e = N0_SERVICIOS_ALMACEN.lista_abrir(&ctx, 1003u, &it);
    COMPRUEBA(e == N0_OK, "abrir los bancos de TAI dio %s", n0_err_codigo(e));
    int n = 0;
    char visto[64] = {0};
    char punt[80] = {0};
    for (;;) {
        const char *t = NULL, *sec = NULL;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        if (N0_SERVICIOS_ALMACEN.lista_siguiente(&ctx, it, &t, &sec, &id, &m) != N0_OK) break;
        n++;
        if (t) snprintf(visto, sizeof(visto), "%s", t);
        if (sec) snprintf(punt, sizeof(punt), "%s", sec);
    }
    N0_SERVICIOS_ALMACEN.lista_cerrar(&ctx, it);
    COMPRUEBA(n == 1, "en TAI tenia que haber un banco, hay %d", n);
    COMPRUEBA(strcmp(visto, "Organizacion del Estado") == 0,
              "el nombre del banco sale del campo 2, no del 1: llego \"%s\"", visto);
    // El puntero ENTERO. Con el buffer de 32 bytes de antes llegaba cortado por
    // la mitad, y un hash cortado no da error: da un 404 al bajarselo.
    COMPRUEBA(strcmp(punt, hash_tai) == 0,
              "el hash tenia que llegar entero (64 caracteres), llego \"%s\"", punt);

    // --- 1004: sólo los de Psicología ---
    it = NULL;
    e = N0_SERVICIOS_ALMACEN.lista_abrir(&ctx, 1004u, &it);
    COMPRUEBA(e == N0_OK, "abrir los bancos de Psicologia dio %s", n0_err_codigo(e));
    n = 0;
    visto[0] = 0;
    for (;;) {
        const char *t = NULL;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        if (N0_SERVICIOS_ALMACEN.lista_siguiente(&ctx, it, &t, NULL, &id, &m) != N0_OK) break;
        n++;
        if (t) snprintf(visto, sizeof(visto), "%s", t);
    }
    N0_SERVICIOS_ALMACEN.lista_cerrar(&ctx, it);
    COMPRUEBA(n == 1, "en Psicologia tenia que haber un banco, hay %d", n);
    COMPRUEBA(strcmp(visto, "Psicometria") == 0,
              "en Psicologia salio \"%s\"", visto);

    // El banco sin categoría no está en NINGUNA de las dos, y eso es lo
    // correcto: no es «de las dos», es de ninguna, y enseñarlo en ambas seria
    // inventarse un dato que nadie puso.

    // --- Y el aparato no escribe sobre un banco ---
    //
    // Si lo hiciera, la regla de fusion «gana el dispositivo» le daria la razon
    // a el, y una pregunta corregida en el panel se perderia en silencio en el
    // lado que manda.
    n0_id_t id1 = {b1.creador, b1.seq};
    e = N0_SERVICIOS_ALMACEN.marcar(&ctx, 1003u, id1, true);
    COMPRUEBA(e == N0_ERR_SIN_CAP, "marcar un banco tenia que fallar, dio %s", n0_err_codigo(e));
    e = N0_SERVICIOS_ALMACEN.crear(&ctx, 1003u, "inventado", NULL);
    COMPRUEBA(e == N0_ERR_SIN_CAP, "crear un banco tenia que fallar, dio %s", n0_err_codigo(e));
    e = N0_SERVICIOS_ALMACEN.texto_fijar(&ctx, 1003u, id1, "otro nombre");
    COMPRUEBA(e == N0_ERR_SIN_CAP,
              "renombrar un banco tenia que fallar, dio %s", n0_err_codigo(e));
}

static int banco_cuantas(const char *j, size_t n) { return n0_banco_recorrer(j, n, NULL, NULL); }

// --- El lector del JSON del banco -------------------------------------------
//
// Este lector no es un lector de JSON: es el que entiende EXACTAMENTE la forma
// que el validador del servidor garantiza. Las pruebas van por eso en dos
// direcciones. Una, que lo que el validador deja pasar se lee entero y bien,
// incluidos los escapes, que es lo que distingue leer de copiar bytes. Y dos,
// que lo que no tiene esa forma devuelve cero preguntas en vez de media
// pregunta: en una aplicación de tests, una pregunta mal leída se responde mal
// y se apunta como fallada, o sea que el fallo del lector acaba en el historial
// de estudio de alguien.
static void test_el_lector_del_banco_lee_un_banco(void) {
    static const char j[] =
        "{\"bank_id\":\"tai-01\",\"nombre\":\"Constitucion, titulo I\",\"preguntas\":["
        "{\"question_id\":1,\"enunciado\":\"Cuantos titulos tiene\","
        "\"opciones\":[\"Nueve\",\"Diez\",\"Once\"],\"correcta\":1},"
        "{\"question_id\":2,\"enunciado\":\"Y cuantos articulos\","
        "\"opciones\":[\"169\",\"169\"],\"correcta\":null}"
        "]}";
    size_t n = sizeof(j) - 1;

    COMPRUEBA(banco_cuantas(j, n) == 2, "tenian que salir 2 preguntas, salieron %d",
              banco_cuantas(j, n));

    n0_banco_pregunta_t p;
    COMPRUEBA(n0_banco_pregunta(j, n, 0, &p), "la pregunta 0 no se leyo");
    COMPRUEBA(p.question_id == 1u, "question_id leido: %llu", (unsigned long long)p.question_id);
    COMPRUEBA(strcmp(p.enunciado, "Cuantos titulos tiene") == 0, "enunciado: «%s»", p.enunciado);
    COMPRUEBA(p.n_opciones == 3, "opciones: %u", (unsigned)p.n_opciones);
    COMPRUEBA(strcmp(p.opciones[2], "Once") == 0, "opcion 2: «%s»", p.opciones[2]);
    COMPRUEBA(p.correcta == 1, "correcta: %d", (int)p.correcta);
    COMPRUEBA(!p.recortado, "no tenia que estar recortada");

    // La segunda se lee empezando otra vez desde el principio del buffer, que es
    // justo lo que se quiere probar: el lector no guarda dónde se quedó.
    COMPRUEBA(n0_banco_pregunta(j, n, 1, &p), "la pregunta 1 no se leyo");
    COMPRUEBA(p.question_id == 2u, "question_id leido: %llu", (unsigned long long)p.question_id);
    // `"correcta": null` es legal en el esquema: hay bancos de repaso sin
    // respuesta buena, que se enseñan pero no se corrigen.
    COMPRUEBA(p.correcta == -1, "sin correcta tenia que dar -1, dio %d", (int)p.correcta);
    COMPRUEBA(!p.recortado, "null no es un recorte");

    COMPRUEBA(!n0_banco_pregunta(j, n, 2, &p), "la pregunta 2 no existe y salio");
}

static void test_el_lector_del_banco_entiende_los_escapes(void) {
    // Una comilla, una barra, un salto y un acento escritos como escapes. Nadie
    // los escribe así a mano, pero cualquier herramienta que genere el JSON
    // escapa de más, y entonces el fallo no se ve en el formulario: se ve en la
    // pantalla del aparato.
    static const char j[] =
        "{\"preguntas\":["
        "{\"enunciado\":\"Dijo \\\"no\\\" y a\\u00f1adi\\u00f3 algo\","
        "\"opciones\":[\"a\\\\b\",\"dos\\nlineas\"],\"correcta\":0}"
        "]}";
    size_t n = sizeof(j) - 1;

    n0_banco_pregunta_t p;
    COMPRUEBA(n0_banco_pregunta(j, n, 0, &p), "no se leyo la pregunta con escapes");
    COMPRUEBA(strcmp(p.enunciado, "Dijo \"no\" y añadió algo") == 0,
              "enunciado con escapes: «%s»", p.enunciado);
    COMPRUEBA(strcmp(p.opciones[0], "a\\b") == 0, "opcion 0: «%s»", p.opciones[0]);
    COMPRUEBA(strcmp(p.opciones[1], "dos\nlineas") == 0, "opcion 1: «%s»", p.opciones[1]);
    COMPRUEBA(!p.recortado, "nada de esto es un recorte");
}

static void test_una_llave_en_el_enunciado_no_descuadra_el_banco(void) {
    // El salto de valores cuenta llaves para pasar de largo las claves que no
    // interesan. Si contase también las de dentro de las cadenas, un enunciado
    // de informática —que los hay— dejaría el banco entero ilegible.
    static const char j[] =
        "{\"extra\":{\"a\":\"}}}\"},\"preguntas\":["
        "{\"enunciado\":\"Que imprime printf(\\\"{%d}\\\", 1)\","
        "\"opciones\":[\"{1}\",\"1\"],\"correcta\":0}"
        "]}";
    size_t n = sizeof(j) - 1;

    COMPRUEBA(banco_cuantas(j, n) == 1, "con llaves dentro salieron %d preguntas",
              banco_cuantas(j, n));
    n0_banco_pregunta_t p;
    COMPRUEBA(n0_banco_pregunta(j, n, 0, &p), "no se leyo la pregunta con llaves");
    COMPRUEBA(strcmp(p.enunciado, "Que imprime printf(\"{%d}\", 1)") == 0,
              "enunciado: «%s»", p.enunciado);
    COMPRUEBA(strcmp(p.opciones[0], "{1}") == 0, "opcion 0: «%s»", p.opciones[0]);
}

static void test_el_lector_del_banco_avisa_cuando_recorta(void) {
    // Tres recortes distintos, y los tres tienen que AVISAR. Un dato recortado
    // en silencio no es un dato incompleto: es una respuesta cambiada.
    static char j[N0_BANCO_MAX_ENUNCIADO + 512];
    int w = snprintf(j, sizeof(j), "{\"preguntas\":[{\"enunciado\":\"");
    for (int k = 0; k < N0_BANCO_MAX_ENUNCIADO + 40; k++) j[w++] = 'a';
    w += snprintf(j + w, sizeof(j) - (size_t)w, "\",\"opciones\":[\"si\",\"no\"],\"correcta\":0}]}");
    n0_banco_pregunta_t p;
    COMPRUEBA(n0_banco_pregunta(j, (size_t)w, 0, &p), "no se leyo la pregunta larga");
    COMPRUEBA(p.recortado, "un enunciado de %d bytes tenia que avisar", N0_BANCO_MAX_ENUNCIADO + 40);
    COMPRUEBA(strlen(p.enunciado) < N0_BANCO_MAX_ENUNCIADO,
              "el enunciado recortado mide %zu y el tope es %d",
              strlen(p.enunciado), N0_BANCO_MAX_ENUNCIADO);

    // Más opciones de las que el aparato enseña: se queda con las que caben,
    // pero avisa, porque la buena puede ser una de las que no salen.
    static const char muchas[] =
        "{\"preguntas\":[{\"enunciado\":\"Cual\",\"opciones\":"
        "[\"1\",\"2\",\"3\",\"4\",\"5\",\"6\",\"7\",\"8\"],\"correcta\":0}]}";
    COMPRUEBA(n0_banco_pregunta(muchas, sizeof(muchas) - 1, 0, &p), "no se leyeron las ocho");
    COMPRUEBA(p.n_opciones == N0_BANCO_MAX_OPCIONES, "se quedo con %u opciones",
              (unsigned)p.n_opciones);
    COMPRUEBA(p.recortado, "ocho opciones en un hueco de seis tenia que avisar");

    // Una correcta que apunta fuera no se puede corregir, así que vale lo mismo
    // que no traerla, y también avisa: el banco está mal, no la pregunta.
    static const char fuera[] =
        "{\"preguntas\":[{\"enunciado\":\"Cual\",\"opciones\":[\"a\",\"b\"],\"correcta\":7}]}";
    COMPRUEBA(n0_banco_pregunta(fuera, sizeof(fuera) - 1, 0, &p), "no se leyo la de correcta 7");
    COMPRUEBA(p.correcta == -1, "correcta fuera de rango dio %d", (int)p.correcta);
    COMPRUEBA(p.recortado, "una correcta fuera de rango tenia que avisar");
}

static void test_un_banco_roto_no_da_preguntas_a_medias(void) {
    struct {
        const char *j;
        const char *que;
    } rotos[] = {
        {"", "vacio"},
        {"no soy json", "ni siquiera empieza"},
        {"{\"nombre\":\"x\"}", "sin lista de preguntas"},
        {"{\"preguntas\":[]}", "lista vacia"},
        {"{\"preguntas\":[{\"enunciado\":\"sin cerrar}]}", "cadena sin cerrar"},
        {"{\"preguntas\":[{\"enunciado\":\"a\",\"opciones\":[\"b\"]", "objeto sin cerrar"},
        {"{\"preguntas\":[{\"enunciado\":\"a\\q\"}]}", "escape que no existe"},
        {"{\"preguntas\":[{\"correcta\":-1}]}", "numero negativo"},
        {"{\"preguntas\":[{\"correcta\":1.5}]}", "numero con decimales"},
    };
    for (size_t k = 0; k < sizeof(rotos) / sizeof(rotos[0]); k++) {
        int c = banco_cuantas(rotos[k].j, strlen(rotos[k].j));
        COMPRUEBA(c == 0, "«%s» tenia que dar 0 preguntas, dio %d", rotos[k].que, c);
        n0_banco_pregunta_t p;
        COMPRUEBA(!n0_banco_pregunta(rotos[k].j, strlen(rotos[k].j), 0, &p),
                  "«%s» tenia que no dar pregunta 0", rotos[k].que);
    }
}

static void test_tareas_no_ensena_la_compra(void) {
    static uint8_t log[16384], valores[16384];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);

    // Un artículo (tipo 10) y dos recordatorios (tipo 12), uno con hora y otro
    // sin: un recordatorio sin hora es válido, se escribe así desde la consola.
    n0_entidad_t art = n0_almacen_crear(&al, 10);
    n0_almacen_fijar(&al, art, 10, 1, "leche", 5);
    n0_entidad_t r1 = n0_almacen_crear(&al, 12);
    n0_almacen_fijar(&al, r1, 12, 1, "Llamar al medico", 16);
    // El `cuando` son OCHO BYTES big-endian de segundos Unix, que es como lo
    // escriben la consola y el agente. No es texto, y creerlo texto ponia
    // cuatro caracteres de basura con pinta de dato en la pantalla.
    poner_instante(&al, r1, 12, 1766000000);
    n0_almacen_formato_instante(formato_de_prueba);
    g_ultimo_instante = 0;
    n0_entidad_t r2 = n0_almacen_crear(&al, 12);
    n0_almacen_fijar(&al, r2, 12, 1, "Sacar la basura", 15);

    n0_lanzador_t l;
    n0_lanzador_init(&l, &N0_SERVICIOS_ALMACEN, NULL);
    n0_registrar_apps(&l);

    // --- Tareas ---
    n0_err_t e = n0_abrir(&l, "tareas", true);
    COMPRUEBA(e == N0_OK, "abrir Tareas dio %s", n0_err_codigo(e));
    pintar_la_de_arriba(&l);
    const n0_vista_t *v = n0_ultima_vista();
    COMPRUEBA(!v->desbordado, "la vista de Tareas se desbordo");
    const n0_nodo_t *f = fila_con_texto(v, "Llamar al medico");
    COMPRUEBA(f != NULL, "Tareas no ensena el recordatorio que hay en el almacen");
    COMPRUEBA(f && f->b && strcmp(f->b, "hoy 09:00") == 0,
              "el recordatorio tenia que llevar su hora de secundaria, lleva \"%s\"",
              f && f->b ? f->b : "(nada)");
    COMPRUEBA(g_ultimo_instante == 1766000000,
              "los ocho bytes no se decodificaron bien: llego %lld",
              (long long)g_ultimo_instante);
    const n0_nodo_t *f2 = fila_con_texto(v, "Sacar la basura");
    COMPRUEBA(f2 != NULL, "falta el recordatorio sin hora");
    COMPRUEBA(f2 && f2->b == NULL,
              "un recordatorio sin hora tiene que llegar SIN secundario, no con uno vacio");
    COMPRUEBA(fila_con_texto(v, "leche") == NULL,
              "Tareas esta ensenando la lista de la compra: el conjunto de datos se ignora");
    n0_cerrar(&l);

    // --- Compra, el mismo almacén, el otro conjunto ---
    e = n0_abrir(&l, "listas", true);
    COMPRUEBA(e == N0_OK, "abrir Compra dio %s", n0_err_codigo(e));
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    COMPRUEBA(fila_con_texto(v, "leche") != NULL, "Compra no ensena su propio articulo");
    COMPRUEBA(fila_con_texto(v, "Llamar al medico") == NULL,
              "Compra esta ensenando recordatorios");
    n0_cerrar(&l);

    // --- Marcar escribe sobre la entidad correcta y con su tipo ---
    n0_abrir(&l, "tareas", true);
    pintar_la_de_arriba(&l);
    n0_evento_t ev = {N0_EV_ACCION, N0_ACT_ELEGIR, 1, 0};
    e = n0_evento(&l, &ev);
    COMPRUEBA(e == N0_OK, "marcar en Tareas dio %s", n0_err_codigo(e));
    const n0_ent_t *ent = n0_fusion_entidad(&al.fus, r1);
    COMPRUEBA(ent && ent->tipo == 12,
              "la operacion de marcar escribio sobre un tipo que no es el del recordatorio");
    uint16_t nh = 0;
    const uint8_t *h = ent ? n0_ent_valor(&al.fus, ent, 2, &nh) : NULL;
    COMPRUEBA(h && nh == 1 && h[0] == 1, "el recordatorio no quedo marcado como hecho");
    n0_cerrar(&l);

    // --- Un conjunto que nadie ha declarado no devuelve «lo de siempre» ---
    n0_ctx_t falso = {"prueba", N0_CAP_STORE, &N0_SERVICIOS_ALMACEN, NULL, NULL, 0, 0, NULL};
    void *it = NULL;
    e = N0_SERVICIOS_ALMACEN.lista_abrir(&falso, 9999u, &it);
    COMPRUEBA(e == N0_ERR_NO_ENCONTRADO,
              "un conjunto de datos desconocido tenia que fallar, dio %s", n0_err_codigo(e));
    n0_id_t id = {0, 0};
    e = N0_SERVICIOS_ALMACEN.marcar(&falso, 9999u, id, true);
    COMPRUEBA(e == N0_ERR_NO_ENCONTRADO,
              "marcar en un conjunto desconocido tenia que fallar, dio %s", n0_err_codigo(e));

    // --- Sin quien sepa escribir la hora, no se escribe ninguna ---
    //
    // Es el caso del aparato de hoy: el ESP32 no tiene reloj de pared fiable
    // ni huso, y una hora corrida dos husos en un recordatorio es peor que no
    // tener hora. La fila sigue estando; lo que no esta es la segunda linea.
    n0_almacen_formato_instante(formato_que_no_sabe);
    n0_abrir(&l, "tareas", true);
    // El recordatorio se marcó hecho más arriba, así que vive en Completados.
    // Se llega manteniendo atrás, y sin saber qué día es no hay Próximos por medio.
    { n0_evento_t ir = {N0_EV_ACCION, N0_ACT_ATRAS_LARGO, 1, 0}; n0_evento(&l, &ir); }
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    const n0_nodo_t *sin = fila_con_texto(v, "Llamar al medico");
    COMPRUEBA(sin != NULL, "el recordatorio tiene que seguir saliendo sin hora");
    COMPRUEBA(sin && sin->b == NULL,
              "sin formateador la fila no puede llevar segunda linea, lleva \"%s\"",
              sin && sin->b ? sin->b : "(nada)");
    n0_cerrar(&l);

    n0_almacen_formato_instante(NULL);
    n0_almacen_activar(NULL);
}

// El estado vacío de Tareas nombra los DOS sitios desde los que se escriben,
// porque los dos existen y porque un estado vacío que no dice qué hacer es
// justo lo que el núcleo rechaza.
// --- La app Test y sus dos puertas ------------------------------------------
//
// Lo que se comprueba aquí es que la app NO mezcla las dos cosas que se
// repasan. Es la misma propiedad que en Tareas y Compra y se comprueba por lo
// mismo: el filtro lo hace el almacén, pero una app puede pedirle el conjunto
// equivocado, y eso no se ve hasta tener los test de la carrera dentro de las
// oposiciones en la pantalla.
//
// Y se comprueba el camino entero —puerta, banco, pregunta, nota— porque cada
// escalón depende de datos que vienen de un sitio distinto: la puerta del
// conjunto, el banco del registro, la pregunta del canal de contenido.
static const char BANCO_DE_PRUEBA[] =
    "{\"nombre\":\"Prueba\",\"preguntas\":["
    "{\"question_id\":1,\"enunciado\":\"Cuantos titulos tiene la Constitucion\","
    "\"opciones\":[\"Nueve\",\"Diez\",\"Once\"],\"correcta\":1},"
    "{\"question_id\":2,\"enunciado\":\"Cuantos bits tiene una direccion IPv6\","
    "\"opciones\":[\"32\",\"64\",\"128\"],\"correcta\":2}"
    "]}";

static n0_err_t banco_bytes_de_prueba(n0_ctx_t *c, const char *hash64, const char **datos,
                                      size_t *n) {
    (void)c;
    // El hash que no empieza por 'a' no está bajado: hace falta un banco de
    // cada clase para comprobar que la fila sin contenido se distingue y no se
    // puede abrir.
    if (!hash64 || hash64[0] != 'a') return N0_ERR_NO_ENCONTRADO;
    *datos = BANCO_DE_PRUEBA;
    if (n) *n = sizeof(BANCO_DE_PRUEBA) - 1;
    return N0_OK;
}

static uint32_t g_gusto_p;
static n0_err_t gusto_p(n0_ctx_t *c, uint32_t *v, bool guardar) {
    (void)c;
    if (guardar) g_gusto_p = *v;
    else *v = g_gusto_p;
    return guardar || g_gusto_p ? N0_OK : N0_ERR_NO_ENCONTRADO;
}

static const n0_nodo_t *nodo_de(n0_nodo_tipo_t t, int cual);
static void accion_de_prueba(n0_lanzador_t *l, n0_accion_t a) {
    n0_evento_t ev = {N0_EV_ACCION, (uint8_t)a, 0, 0};
    n0_evento(l, &ev);
}

static void poner_banco(n0_almacen_t *al, const char *nombre, const char *categoria,
                        const char *hash) {
    n0_entidad_t e = n0_almacen_crear(al, 20);
    n0_almacen_fijar(al, e, 20, 2, nombre, (uint16_t)strlen(nombre));
    n0_almacen_fijar(al, e, 20, 3, categoria, (uint16_t)strlen(categoria));
    n0_almacen_fijar(al, e, 20, 1, hash, (uint16_t)strlen(hash));
}

// --- Noticias ------------------------------------------------------------------

static char g_edicion[4096];
static size_t g_edicion_n;

static void edicion_empezar(void) {
    g_edicion_n = (size_t)snprintf(g_edicion, sizeof(g_edicion), "nitr0s-noticias 1\n");
}

static void edicion_poner(unsigned id, const char *t, const char *d, const char *x) {
    g_edicion_n += (size_t)snprintf(g_edicion + g_edicion_n, sizeof(g_edicion) - g_edicion_n,
                                    "%u %zu %zu %zu\n%s%s%s\n", id, strlen(t), strlen(d), strlen(x),
                                    t, d, x);
}

static n0_err_t edicion_bytes(n0_ctx_t *c, const char *hash64, const char **datos, size_t *n) {
    (void)c;
    if (!hash64 || hash64[0] != 'e') return N0_ERR_NO_ENCONTRADO;
    *datos = g_edicion;
    *n = g_edicion_n;
    return N0_OK;
}

static void test_edicion(void) {
    n0_noticia_t ns[4];
    edicion_empezar();
    COMPRUEBA(n0_edicion_leer(g_edicion, g_edicion_n, ns, 4) == 0, "una edición vacía es cero noticias");
    edicion_poner(7, "Uno", "hoy", "a\n9 9 9 9\nb");
    edicion_poner(8, "Dos", "ayer", "c");
    COMPRUEBA(n0_edicion_leer(g_edicion, g_edicion_n, ns, 4) == 2, "tenían que ser dos");
    COMPRUEBA(ns[1].id == 8 && ns[1].n_texto == 1 && g_edicion[ns[1].texto] == 'c',
              "la segunda no cae en su sitio");
    COMPRUEBA(n0_edicion_leer(g_edicion, g_edicion_n, ns, 1) == 1, "el tope se respeta");
    // Cortada por donde sea —menos justo entre dos noticias, que es una edición más
    // corta y bien hecha— no se entiende, y nunca se lee fuera.
    size_t entre = ns[0].texto + ns[0].n_texto + 1;
    for (size_t k = 0; k < g_edicion_n; k++) {
        char *copia = malloc(k ? k : 1);
        memcpy(copia, g_edicion, k);
        int r = n0_edicion_leer(copia, k, ns, 4);
        COMPRUEBA(r == (k == 18 ? 0 : k == entre ? 1 : -1), "cortada a %zu dio %d", k, r);
        free(copia);
    }
    static const char *const MALAS[] = {"nitr0s-noticias 2\n", "nitr0s-noticias 1\n1 1 1\n",
                                        "nitr0s-noticias 1\n1 1 1 4294967295\nabc\n",
                                        "nitr0s-noticias 1\n1 1 1 99999999999999999999\nabc\n",
                                        "nitr0s-noticias 1\n1 1 1 1\nabcd\n"};
    for (size_t i = 0; i < sizeof(MALAS) / sizeof(MALAS[0]); i++)
        COMPRUEBA(n0_edicion_leer(MALAS[i], strlen(MALAS[i]), ns, 4) == -1, "la mala %zu ha colado", i);
}

static void test_noticias_se_leen_y_se_marcan(void) {
    static uint8_t log[16384], valores[16384];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);
    static char largo[2600];
    snprintf(largo, sizeof(largo), "\x01Larga\nhoy\n");
    while (strlen(largo) < 2300) strcat(largo, "Esto es una frase que ocupa sitio. ");
    edicion_empezar();
    edicion_poner(1, "Larga", "hoy", largo);
    edicion_poner(2, "Corta", "hoy", "\x01Corta\nhoy\nNada.");
    edicion_poner(3, "Otra", "ayer", "\x01Otra\nayer\nNada.");

    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.banco_bytes = edicion_bytes;
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);

    // Sin edición: se dice, y no es un error.
    COMPRUEBA(n0_abrir(&l, "noticias", true) == N0_OK, "no se abre sin noticias");
    pintar_la_de_arriba(&l);
    n0_cerrar(&l);

    static const char H[] = "eeee111111111111111111111111111111111111111111111111111111111111";
    n0_entidad_t e = n0_almacen_crear(&al, 50);
    n0_almacen_fijar(&al, e, 50, 1, H, 64);
    COMPRUEBA(n0_abrir(&l, "noticias", true) == N0_OK, "no se abre con noticias");
    n0_apps_fijar_caja(&l, n0_tema(0), N0_PANEL_ANCHO, N0_PANEL_ALTO);
    pintar_la_de_arriba(&l);
    const n0_vista_t *v = n0_ultima_vista();
    const n0_nodo_t *f = fila_con_texto(v, "Larga");
    COMPRUEBA(f && f->marca == N0_MARCA_NINGUNA, "la larga tenía que estar sin leer");

    COMPRUEBA(f && f->c && !strncmp(f->c, "Esto es una frase", 17) && strlen(f->c) < 180 &&
                  f->c[strlen(f->c) - 1] != 'o',
              "el resumen es «%s»", f && f->c ? f->c : "");

    // Abrirla no la marca: tiene más de una página.
    uint32_t ids[8];
    int n = 8;
    n0_ctx_t c = {"noticias", N0_CAP_STORE, &sv, NULL, NULL, 0, 0, NULL};
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(sv.noticias_leidas(&c, ids, &n, false) == N0_OK && n == 0, "marcada sin leerla");
    // El titular y la fecha van en la cabeza de la primera página, y no otra vez en el texto.
    const n0_nodo_t *t = nodo_de(N0_NODO_LECTURA, 0);
    COMPRUEBA(t && t->c && !strcmp(t->c, "Larga") && !strcmp(t->d, "hoy") && !strncmp(t->a, "Esto", 4),
              "la primera página empieza por «%.12s»", t ? t->a : "");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    t = nodo_de(N0_NODO_LECTURA, 0);
    COMPRUEBA(t && !t->c, "la segunda página repite la cabeza");
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);  // y de la primera no se pasa hacia atrás
    pintar_la_de_arriba(&l);
    t = nodo_de(N0_NODO_LECTURA, 0);
    COMPRUEBA(t && t->c && !strncmp(t->a, "Esto", 4), "no vuelve a la primera");
    // Hasta el final. Al enseñar la última página queda apuntada.
    int pasos = 0;
    while (n == 0 && pasos < 20) {
        accion_de_prueba(&l, N0_ACT_DERECHA);
        n = 8;
        sv.noticias_leidas(&c, ids, &n, false);
        pasos++;
    }
    COMPRUEBA(n == 1 && ids[0] == 1 && pasos >= 1, "leída hasta el final: %d apuntadas, %d pasos", n, pasos);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Corta") == NULL, "se cerró antes de leer la última página");
    // Una más y vuelve a la lista, con la leída al final y el cursor en la siguiente.
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    f = fila_con_texto(v, "Larga");
    COMPRUEBA(f && f->marca == N0_MARCA_HECHO && f->hermano < 0, "la leída tenía que ir la última");
    // Una de una página se marca al abrirla, y atrás vuelve a la lista sin salir.
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    pintar_la_de_arriba(&l);
    f = fila_con_texto(n0_ultima_vista(), "Corta");
    COMPRUEBA(f && f->marca == N0_MARCA_HECHO, "la corta tenía que quedar leída");

    // LA EDICIÓN DE MAÑANA: la que ya no está desaparece de las leídas al apuntar otra.
    edicion_empezar();
    edicion_poner(2, "Corta", "hoy", "\x01Corta\nhoy\nNada.");
    edicion_poner(9, "Nueva", "hoy", "\x01Nueva\nhoy\nNada.");
    n0_almacen_fijar(&al, e, 50, 1, "eeee2222222222222222222222222222222222222222222222222222222222", 62);
    n0_evento_t ev = {N0_EV_DATOS_CAMBIADOS, 0, 0, 0};
    n0_evento(&l, &ev);
    pintar_la_de_arriba(&l);
    f = fila_con_texto(n0_ultima_vista(), "Nueva");
    COMPRUEBA(f && f->marca == N0_MARCA_NINGUNA, "la nueva nace sin leer");
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    n = 8;
    sv.noticias_leidas(&c, ids, &n, false);
    COMPRUEBA(n == 2 && ids[0] == 2 && ids[1] == 9, "leídas: %d (%u, %u)", n, ids[0], ids[1]);

    // UN TEXTO QUE NO EMPIEZA COMO SE ESPERA se enseña entero y sin cabeza.
    edicion_empezar();
    edicion_poner(20, "Rara", "hoy", "Otra cosa.");
    edicion_poner(21, "Vacía", "hoy", "\x01Vacía\nhoy");
    edicion_poner(22, "Justa", "hoy", "\x01Justa\nhoy\n");
    n0_almacen_fijar(&al, e, 50, 1, "eeee3333333333333333333333333333333333333333333333333333333333", 62);
    n0_evento(&l, &ev);
    static const char *const RARAS[] = {"Rara", "Vacía", "Justa"};
    for (int i = 0; i < 3; i++) {
        ir_a(&l, RARAS[i]);
        accion_de_prueba(&l, N0_ACT_ELEGIR);
        pintar_la_de_arriba(&l);
        t = nodo_de(N0_NODO_LECTURA, 0);
        COMPRUEBA(t && t->a[0] && !t->c, "«%s» no se enseña entera", RARAS[i]);
        accion_de_prueba(&l, N0_ACT_ATRAS);
    }
    n0_almacen_activar(NULL);
}

// Un año de campos que se reescriben, en un almacén en el que solo caben unos días.
static void test_lo_que_se_reescribe_no_llena_nada(void) {
    static uint8_t log[1 << 20], valores[2048], v2[2048], sal[4096];
    static n0_almacen_t pi, al, al2;
    static uint8_t vp[1 << 16];
    n0_almacen_init(&pi, log, sizeof(log), 1, dueno_prueba, vp, sizeof(vp));
    n0_entidad_t compra = n0_almacen_crear(&pi, 10), ed = n0_almacen_crear(&pi, 50);
    n0_almacen_fijar(&pi, compra, 10, 1, "Leche entera", 12);
    char h[65];
    for (int d = 0; d < 365; d++) {
        for (int k = 0; k < 64; k++) h[k] = "0123456789abcdef"[(d * 7 + k * (d + 3) + k / 5) & 15];
        n0_almacen_fijar(&pi, ed, 50, 1, h, 64);
    }
    n0_almacen_init(&al, sal, sizeof(sal), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_recibir(&al, log, pi.n);
    COMPRUEBA(!al.fus.desbordado, "un año de ediciones ha llenado el almacén de valores");
    uint16_t n = 0;
    const uint8_t *x = n0_ent_valor(&al.fus, n0_fusion_entidad(&al.fus, compra), 1, &n);
    COMPRUEBA(n == 12 && x && memcmp(x, "Leche entera", 12) == 0, "se ha estropeado otro valor");
    x = n0_ent_valor(&al.fus, n0_fusion_entidad(&al.fus, ed), 1, &n);
    COMPRUEBA(n == 64 && x && memcmp(x, h, 64) == 0, "la edición no es la última");

    // Y el registro, compactado, dice lo mismo y sigue por el mismo sitio.
    uint64_t tope = n0_sinc_tope_lamport(log, pi.n, 0xD0);
    size_t queda = n0_almacen_compactar(&al, N0_REG_ENTRADA, log, pi.n, NULL, 0, false);
    COMPRUEBA(queda < 1000 && queda < pi.n, "compactado ocupa %zu de %zu", queda, pi.n);
    COMPRUEBA(n0_sinc_tope_lamport(log, queda, 0xD0) == tope, "se ha perdido la marca de agua");
    n0_almacen_init(&al2, sal, sizeof(sal), 0xD0, dueno_prueba, v2, sizeof(v2));
    COMPRUEBA(n0_almacen_recibir(&al2, log, queda) == queda, "el compactado no se lee entero");
    x = n0_ent_valor(&al2.fus, n0_fusion_entidad(&al2.fus, ed), 1, &n);
    COMPRUEBA(al2.fus.n == 2 && n == 64 && x && memcmp(x, h, 64) == 0, "compactar ha cambiado el estado");
    COMPRUEBA(n0_almacen_compactar(&al2, N0_REG_ENTRADA, log, queda, NULL, 0, false) == queda, "compactar dos veces quita algo más");
}

// EL APARATO PIERDE SU REGISTRO, como al volver del firmware de fábrica. La Pi descarta por
// repetido todo lo que use un número ya visto; conciliar tiene que dejar los dos lados
// diciendo lo mismo, sin mezclar lo de antes con lo de después.
static size_t la_pi_guarda(uint8_t *pi, size_t n_pi, const uint8_t *log, size_t n) {
    static n0_op_t a, b;
    size_t k = 0, kb = 0;
    for (size_t off = 0; off < n; off += k) {
        if (n0_op_decodificar(log + off, n - off, &a, &k) != N0_DEC_OK) break;
        size_t sitio = n_pi;
        bool esta = false;
        for (size_t p = 0; p < n_pi; p += kb) {
            n0_op_decodificar(pi + p, n_pi - p, &b, &kb);
            esta = esta || b.lamport == a.lamport;
            if (b.lamport > a.lamport) {
                sitio = p;
                break;
            }
        }
        if (esta) continue;
        memmove(pi + sitio + k, pi + sitio, n_pi - sitio);
        memcpy(pi + sitio, log + off, k);
        n_pi += k;
    }
    return n_pi;
}

static const char *campo_de(n0_almacen_t *a, n0_entidad_t e, uint16_t campo) {
    static char t[4][40];
    static int i;
    char *out = t[i++ & 3];
    const n0_ent_t *x = n0_fusion_entidad(&a->fus, e);
    uint16_t n = 0;
    const uint8_t *v = x && n0_ent_viva(&a->fus, x) ? n0_ent_valor(&a->fus, x, campo, &n) : NULL;
    snprintf(out, 40, "%.*s", v ? (int)n : 1, v ? (const char *)v : "-");
    return out;
}

static void test_perder_el_registro_no_pierde_lo_tachado(void) {
    enum { YO_SOY = 208, CAP = 16384 };
    static uint8_t ent[CAP], pi[CAP], suyo[CAP], b[6][CAP], v[6][CAP];
    static n0_almacen_t web, antes, ahora, nuevo, otra, todo;
    static n0_concilia_t tmp;
    // La consola escribe cinco cosas; el aparato, dos, y tacha y destacha.
    n0_almacen_init(&web, ent, CAP, 1, dueno_prueba, v[0], CAP);
    n0_entidad_t w[5];
    for (int i = 0; i < 5; i++) {
        w[i] = n0_almacen_crear(&web, 10);
        n0_almacen_fijar(&web, w[i], 10, 1, "cosa", 4);
    }
    n0_almacen_init(&antes, b[1], CAP, YO_SOY, dueno_prueba, v[1], CAP);
    n0_almacen_recibir(&antes, ent, web.n);
    n0_entidad_t pan = n0_almacen_crear(&antes, 10);
    n0_almacen_fijar(&antes, pan, 10, 1, "Pan", 3);
    n0_almacen_fijar(&antes, w[0], 10, 2, "1", 1);
    n0_almacen_fijar(&antes, w[0], 10, 2, "0", 1);
    n0_almacen_fijar(&antes, w[1], 10, 2, "1", 1);
    size_t n_pi = la_pi_guarda(pi, 0, antes.log, antes.n);

    // Sin nada perdido no hay nada que mandar, y queda lo mismo.
    size_t asentado = 0;
    memcpy(suyo, pi, n_pi);
    n0_almacen_init(&nuevo, b[2], CAP, YO_SOY, dueno_prueba, v[2], CAP);
    COMPRUEBA(n0_almacen_conciliar(&nuevo, &antes, suyo, n_pi, ent, web.n, &tmp, &asentado) == 0 &&
              nuevo.n == asentado && nuevo.lamport == antes.lamport && nuevo.creator_seq == 1, "conciliar sin motivo cambia algo");

    // Se pierde. Crea otra cosa —con el número del pan—, tacha tres, y tanto que ya pasa de
    // los números viejos: parte se guarda y parte no.
    n0_almacen_init(&ahora, b[3], CAP, YO_SOY, dueno_prueba, v[3], CAP);
    n0_almacen_recibir(&ahora, ent, web.n);
    n0_entidad_t te = n0_almacen_crear(&ahora, 10);
    COMPRUEBA(n0_entidad_igual(te, pan), "la prueba no prueba nada");
    n0_almacen_fijar(&ahora, te, 10, 1, "Té", 3);
    n0_almacen_fijar(&ahora, w[0], 10, 2, "1", 1);
    n0_almacen_fijar(&ahora, w[2], 10, 2, "1", 1);
    n0_almacen_borrar(&ahora, w[3], 10);
    n0_almacen_fijar(&ahora, w[4], 10, 2, "1", 1);
    n0_almacen_fijar(&ahora, te, 10, 2, "1", 1);
    // Y la consola cambia después una de ellas: eso manda.
    n0_almacen_recibir(&web, ahora.log, ahora.n);
    size_t era = web.n;
    n0_almacen_fijar(&web, w[4], 10, 2, "0", 1);
    n0_almacen_recibir(&ahora, ent + era, web.n - era);

    n_pi = la_pi_guarda(pi, n_pi, ahora.log, ahora.n);
    n0_almacen_init(&todo, b[4], CAP, 1, dueno_prueba, v[4], CAP);
    n0_almacen_recibir(&todo, ent, web.n);
    n0_almacen_recibir(&todo, pi, n_pi);
    COMPRUEBA(strcmp(campo_de(&todo, w[2], 2), "1") != 0, "la Pi no ha descartado nada: la prueba no prueba nada");

    memcpy(suyo, pi, n_pi);
    n0_almacen_init(&nuevo, b[2], CAP, YO_SOY, dueno_prueba, v[2], CAP);
    int van = n0_almacen_conciliar(&nuevo, &ahora, suyo, n_pi, ent, web.n, &tmp, &asentado);
    COMPRUEBA(van > 0 && nuevo.n > asentado, "manda %d", van);
    n_pi = la_pi_guarda(pi, n_pi, nuevo.log + asentado, nuevo.n - asentado);
    n0_almacen_init(&todo, b[4], CAP, 1, dueno_prueba, v[4], CAP);
    n0_almacen_recibir(&todo, ent, web.n);
    n0_almacen_recibir(&todo, pi, n_pi);
    n0_entidad_t te2 = {YO_SOY, 2};
    n0_almacen_t *lados[] = {&nuevo, &todo};
    for (int i = 0; i < 2; i++) {
        n0_almacen_t *a = lados[i];
        COMPRUEBA(!strcmp(campo_de(a, w[0], 2), "1") && !strcmp(campo_de(a, w[1], 2), "1") && !strcmp(campo_de(a, w[2], 2), "1"),
                  "lado %d: lo tachado sale %s %s %s", i, campo_de(a, w[0], 2), campo_de(a, w[1], 2), campo_de(a, w[2], 2));
        COMPRUEBA(!strcmp(campo_de(a, w[3], 1), "-") && !strcmp(campo_de(a, w[4], 2), "0"), "lado %d: lo borrado, o lo que cambió la consola", i);
        COMPRUEBA(!strcmp(campo_de(a, pan, 1), "Pan") && !strcmp(campo_de(a, te2, 1), "Té") && !strcmp(campo_de(a, te2, 2), "1"),
                  "lado %d: el pan es %s y el té %s", i, campo_de(a, pan, 1), campo_de(a, te2, 1));
    }

    // Repetirlo no manda nada más, y lo que se tache después ya llega.
    memcpy(suyo, pi, n_pi);
    n0_almacen_init(&otra, b[5], CAP, YO_SOY, dueno_prueba, v[5], CAP);
    COMPRUEBA(n0_almacen_conciliar(&otra, &nuevo, suyo, n_pi, ent, web.n, &tmp, &asentado) == 0, "conciliar dos veces manda algo");
    n0_almacen_fijar(&otra, w[2], 10, 2, "0", 1);
    n0_almacen_recibir(&todo, pi, la_pi_guarda(pi, n_pi, otra.log, otra.n));
    COMPRUEBA(!strcmp(campo_de(&todo, w[2], 2), "0"), "lo siguiente tampoco llega");
}

// DOS AÑOS DE LISTA DE LA COMPRA con los registros del tamaño de verdad. El aparato y la Pi
// crean, marcan y borran cosas del otro; cada tanto se compacta como lo hace el aparato, y
// se corta la corriente en cada uno de los huecos. Lo que se ve tiene que ser siempre lo
// mismo que dice un testigo que no olvida nada.
#define YO 0xD0u
#define LA_PI 1u
typedef struct {
    uint8_t sal[0x14000], ent[0x1c000];
    size_t ns, ne;
} flash_t;

static void vivos(const n0_almacen_t *a, char *out, size_t cap) {
    // En orden de identidad: olvidar no tiene por qué conservar el de llegada.
    static uint8_t visto[N0_MAX_ENTIDADES];
    memset(visto, 0, sizeof(visto));
    size_t w = 0;
    out[0] = 0;
    for (;;) {
        int m = -1;
        for (int i = 0; i < a->fus.n; i++) {
            const n0_ent_t *e = &a->fus.ents[i];
            if (visto[i] || !n0_ent_viva(&a->fus, e)) continue;
            if (m < 0 || e->id.creador < a->fus.ents[m].id.creador ||
                (e->id.creador == a->fus.ents[m].id.creador && e->id.seq < a->fus.ents[m].id.seq)) m = i;
        }
        if (m < 0) return;
        visto[m] = 1;
        const n0_ent_t *e = &a->fus.ents[m];
        uint16_t nt = 0, nh = 0;
        const uint8_t *t = n0_ent_valor(&a->fus, e, 1, &nt), *h = n0_ent_valor(&a->fus, e, 2, &nh);
        w += (size_t)snprintf(out + w, cap - w, "%u.%u %.*s %d\n", (unsigned)e->id.creador, (unsigned)e->id.seq,
                              (int)nt, t ? (const char *)t : "", h && nh ? h[0] : -1);
    }
}

static uint8_t g_al_log[0x14000], g_al_val[64 * 1024];
static size_t arrancar_de(n0_almacen_t *a, const flash_t *f) {
    n0_almacen_init(a, g_al_log, sizeof(g_al_log), YO, dueno_prueba, g_al_val, sizeof(g_al_val));
    size_t n = n0_almacen_cargar(a, f->sal, f->ns);
    n0_almacen_recibir(a, f->ent, f->ne);
    return n;
}

static void test_los_registros_no_se_llenan(void) {
    static uint8_t log_pi[1 << 20], val_pi[1 << 17], tmp[0x14000];
    static n0_almacen_t pi, al, corte;
    static flash_t f, g;
    static char esta[32768], era[32768];
    memset(&f, 0, sizeof(f));
    n0_almacen_init(&pi, log_pi, sizeof(log_pi), LA_PI, dueno_prueba, val_pi, sizeof(val_pi));
    n0_almacen_init(&al, g_al_log, sizeof(g_al_log), YO, dueno_prueba, g_al_val, sizeof(g_al_val));
    uint32_t az = 12345;
    int compactadas = 0, max_ents = 0, malas = 0, repes = 0, perdidas = 0;
    uint64_t lam_ant = 0, seq_ant = 0, marca_pi = 0;
    size_t pico_s = 0, pico_e = 0, marca_al = 0;
    int ajenas = 0;
    for (int dia = 0; dia < 730; dia++) {
        // Lo del día, repartido entre los dos.
        for (int k = 0; k < 7; k++) {
            az = az * 1103515245u + 12345u;
            n0_almacen_t *q = (az >> 16) & 1 ? &al : &pi;
            const int que = (int)((az >> 18) % 4);
            char txt[40];
            snprintf(txt, sizeof(txt), "Cosa del dia %d numero %d", dia, k);
            if (que == 0 || q->fus.n == 0) {
                n0_entidad_t e = n0_almacen_crear(q, 10);
                COMPRUEBA(e.seq, "no cabe una cosa más el día %d", dia);
                n0_almacen_fijar(q, e, 10, 1, txt, (uint16_t)strlen(txt));
            } else {
                // Cualquiera, propia o ajena; con más de 20 vivas, se borra.
                const n0_ent_t *e = &q->fus.ents[(az >> 8) % (uint32_t)q->fus.n];
                if (n0_ent_borrada(&q->fus, e)) continue;
                n0_entidad_t id = e->id;
                uint8_t h = (uint8_t)(az >> 30);
                h &= 1;
                n0_err_t r = que == 1 ? n0_almacen_fijar(q, id, 10, 2, &h, 1) : n0_almacen_borrar(q, id, 10);
                COMPRUEBA(r == N0_OK, "no se puede escribir el día %d", dia);
            }
        }
        if (al.lamport < lam_ant || al.creator_seq < seq_ant) repes++;
        lam_ant = al.lamport;
        seq_ant = al.creator_seq;
        memcpy(f.sal, al.log, al.n);
        f.ns = al.n;
        if (dia % 3) continue;

        // Sincronizar: cada uno se queda con lo del otro. `pi` no guarda lo recibido en su
        // registro, así que el suyo es justo la cadena de salida del servidor.
        n0_fusion_aplicar_log(&pi.fus, al.log + marca_al, al.n - marca_al);
        marca_al = al.n;
        const size_t nuevo = pi.n - (size_t)marca_pi;
        COMPRUEBA(f.ne + nuevo <= sizeof(f.ent), "la región de entrada se ha llenado el día %d", dia);
        memcpy(f.ent + f.ne, pi.log + marca_pi, nuevo);
        n0_almacen_recibir(&al, pi.log + marca_pi, nuevo);
        f.ne += nuevo;
        marca_pi = pi.n;
        if (al.fus.n > max_ents) max_ents = al.fus.n;
        if (al.n > pico_s) pico_s = al.n;
        if (f.ne > pico_e) pico_e = f.ne;

        // El testigo no compacta nada; solo suelta lo borrado de su tabla, que tampoco es
        // infinita. Lo que diga su registro sigue entero.
        for (int i = pi.fus.n - 1; i >= 0; i--) {
            const n0_ent_t *e = &pi.fus.ents[i];
            if (!n0_ent_borrada(&pi.fus, e)) continue;
            const n0_campo_t *c = n0_ent_campo(e, N0_CAMPO_BORRADO);
            if (c->autor == YO && e->id.creador == LA_PI) ajenas++;
            n0_fusion_olvidar(&pi.fus, e->id);
        }
        // Los dos dicen lo mismo.
        vivos(&pi, era, sizeof(era));
        vivos(&al, esta, sizeof(esta));
        if (strcmp(esta, era)) malas++;
        if (al.n < 12 * 1024) continue;

        // --- Compactar como lo hace el aparato, y cortar la corriente en cada paso ---
        compactadas++;
        const uint64_t tope = n0_sinc_tope_lamport(f.ent, f.ne, YO);
#define CORTE(paso) do { \
            arrancar_de(&corte, &g); \
            vivos(&corte, esta, sizeof(esta)); \
            COMPRUEBA(!strcmp(esta, era), "un corte en «%s» cambia lo que hay (día %d)", paso, dia); \
            COMPRUEBA(corte.lamport == lam_ant && corte.creator_seq == seq_ant, \
                      "un corte en «%s» retrasa los contadores", paso); \
        } while (0)
        n0_almacen_t *viva = &al;
        memcpy(tmp, al.log, al.n);
        size_t n_sal = al.n;
        // `arrancar_de` usa el buffer de `al`: aquí se trabaja con la copia y se repone.
        f.ne = n0_almacen_compactar(viva, N0_REG_ENTRADA, f.ent, f.ne, tmp, n_sal, true);
        static uint8_t copia[0x14000];
        memcpy(copia, tmp, n_sal);
        size_t q = n0_almacen_compactar(viva, N0_REG_SALIDA, copia, n_sal, f.ent, f.ne, true);
        COMPRUEBA(f.ne + q <= sizeof(f.ent), "la copia no cabe");
        memcpy(f.ent + f.ne, copia, q);
        f.ne += q;
        COMPRUEBA(n0_sinc_tope_lamport(f.ent, f.ne, YO) == tope, "se ha movido la marca del servidor");
        static uint8_t val_viva[sizeof(g_al_val)];
        memcpy(val_viva, g_al_val, sizeof(val_viva));
        memcpy(&g, &f, sizeof(g));
        CORTE("la copia está puesta y el de salida es el viejo");
        g.ns = 0;
        CORTE("el de salida está borrado");
        g.ns = n0_op_recuperar(copia, q / 2, NULL, NULL);
        memcpy(g.sal, copia, g.ns);
        CORTE("el de salida está a medias");
        memcpy(f.sal, copia, q);
        f.ns = q;
        memcpy(&g, &f, sizeof(g));
        CORTE("el de salida está escrito");
        memcpy(g_al_log, copia, q);
        memcpy(g_al_val, val_viva, sizeof(val_viva));
        al.n = marca_al = q;
        f.ne = n0_almacen_compactar(&al, N0_REG_ENTRADA, f.ent, f.ne, al.log, al.n, true);
        memcpy(val_viva, g_al_val, sizeof(val_viva));
        memcpy(&g, &f, sizeof(g));
        CORTE("la copia está quitada");
        // Y perdiendo entera la de entrada: se baja otra vez todo lo de la Pi.
        // Vale mientras no se hayan borrado aquí más cosas suyas que lápidas se guardan.
        g.ne = 0;
        arrancar_de(&corte, &g);
        n0_almacen_recibir(&corte, pi.log, pi.n);
        vivos(&corte, esta, sizeof(esta));
        if (ajenas <= N0_LAPIDAS_AJENAS) perdidas++;
        COMPRUEBA(ajenas > N0_LAPIDAS_AJENAS || !strcmp(esta, era), "perder la entrada resucita o pierde algo (día %d)", dia);
        memcpy(g_al_log, f.sal, f.ns);
        memcpy(g_al_val, val_viva, sizeof(val_viva));
        vivos(&al, esta, sizeof(esta));
        COMPRUEBA(!strcmp(esta, era), "compactar cambia lo que se ve (día %d)", dia);
#undef CORTE
    }
    COMPRUEBA(malas == 0 && repes == 0, "%d desacuerdos con la Pi, %d contadores atrás", malas, repes);
    COMPRUEBA(!al.fus.desbordado && !pi.fus.desbordado && compactadas >= 5 && perdidas >= 3, "%d compactadas", compactadas);
    printf("  dos años de compra: %d compactadas, %d entidades como mucho, picos de %zu y %zu bytes\n",
           compactadas, max_ents, pico_s, pico_e);
}

// Las letras del lector se apoyan en la misma línea y llegan a la misma altura. A un
// bit, un píxel de diferencia se ve como un renglón que baila.
static void test_letra_de_leer_alineada(void) {
    static const struct { const char *letras; bool arriba; } G[] = {
        {"acemnorsuvxz", true}, {"ABDEHIKLMNORSTUVXZ", true},
        {"abcdehiklmnorstuvxzABDEHIKLMNORSTUVXZ", false}};
    for (int t = 0; t < N0_LETRAS; t++) {
        const n0_letras_t *f = n0_fuente_abrir(n0_letra(t));
        for (size_t g = 0; g < 3; g++) {
            int quiere = 999;
            for (const char *p = G[g].letras; *p; p++)
                for (int i = 0; i < f->n; i++) {
                    if (f->glifos[i].cp != (unsigned char)*p) continue;
                    int y = f->glifos[i].yo + (G[g].arriba ? 0 : f->glifos[i].h);
                    if (quiere == 999) quiere = y;
                    COMPRUEBA(y == quiere, "letra %d: la «%c» está en %d y las demás en %d", t, *p, y, quiere);
                }
        }
    }
}

static void test_test_entra_por_dos_puertas(void) {
    static uint8_t log[16384], valores[16384];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);

    static const char H_TAI[] =
        "aaaa111111111111111111111111111111111111111111111111111111111111";
    static const char H_SIN[] =
        "bbbb222222222222222222222222222222222222222222222222222222222222";
    static const char H_PSI[] =
        "aaaa333333333333333333333333333333333333333333333333333333333333";
    poner_banco(&al, "Constitucion", "tai", H_TAI);
    poner_banco(&al, "Redes", "tai", H_SIN);
    poner_banco(&al, "Aprendizaje", "psicologia", H_PSI);

    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.banco_bytes = banco_bytes_de_prueba;
    sv.tests_gusto = gusto_p;
    g_gusto_p = 20;  // veinte, sin modo examen
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);

    n0_err_t e = n0_abrir(&l, "tests", true);
    COMPRUEBA(e == N0_OK, "abrir Test dio %s", n0_err_codigo(e));
    pintar_la_de_arriba(&l);
    const n0_vista_t *v = n0_ultima_vista();
    COMPRUEBA(!v->desbordado, "la vista de las puertas se desbordo");

    // 1. LA PRIMERA PANTALLA SON LAS DOS PUERTAS, con cuántos bancos hay
    // detrás de cada una: ese número es lo que decide por dónde entrar, así
    // que tiene que estar antes de entrar y no una pantalla más adentro.
    const n0_nodo_t *tai = fila_con_texto(v, "Test TAI");
    const n0_nodo_t *psi = fila_con_texto(v, "Test Psicología");
    COMPRUEBA(tai != NULL, "falta la puerta de Test TAI");
    COMPRUEBA(psi != NULL, "falta la puerta de Test Psicología");
    COMPRUEBA(tai && tai->b && strcmp(tai->b, "2 bancos de preguntas") == 0,
              "TAI tenia que decir «2 bancos de preguntas», dice «%s»", tai && tai->b ? tai->b : "(nada)");
    COMPRUEBA(psi && psi->b && strcmp(psi->b, "1 banco de preguntas") == 0,
              "Psicología tenia que decir «1 banco», dice «%s»",
              psi && psi->b ? psi->b : "(nada)");
    // Ningún banco se enseña todavía: esta pantalla es de materias.
    COMPRUEBA(fila_con_texto(v, "Constitucion") == NULL,
              "la pantalla de puertas esta ensenando bancos");

    // 2. POR LA PUERTA DE TAI SOLO SALEN LOS DE TAI.
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    COMPRUEBA(fila_con_texto(v, "Constitucion") != NULL, "falta el banco de TAI");
    COMPRUEBA(fila_con_texto(v, "Redes") != NULL, "falta el segundo banco de TAI");
    COMPRUEBA(fila_con_texto(v, "Aprendizaje") == NULL,
              "Test TAI esta ensenando los bancos de Psicología");

    // Y se distingue lo que está bajado de lo que no, que no es lo mismo:
    // uno se abre y el otro hay que sincronizarlo.
    const n0_nodo_t *con = fila_con_texto(v, "Constitucion");
    const n0_nodo_t *sin = fila_con_texto(v, "Redes");
    COMPRUEBA(con && con->b && strcmp(con->b, "2 preguntas") == 0,
              "el banco bajado tenia que decir cuantas preguntas trae, dice «%s»",
              con && con->b ? con->b : "(nada)");
    COMPRUEBA(sin && sin->b && strcmp(sin->b, "Sin descargar") == 0,
              "el banco sin contenido tenia que decirlo, dice «%s»",
              sin && sin->b ? sin->b : "(nada)");
    COMPRUEBA(sin && sin->marca == N0_MARCA_SIN_ENTREGAR,
              "el banco sin bajar tenia que llevar la marca de «aun no esta aqui»");

    // 3. MANTENER ATRÁS SUBE UN NIVEL Y NO CIERRA LA APP. Es lo que hace que
    // equivocarse de materia cueste una pulsacion y no salir y volver a
    // entrar, y solo funciona si la app le pide esa tecla al shell.
    accion_de_prueba(&l, N0_ACT_ATRAS_LARGO);
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    COMPRUEBA(fila_con_texto(v, "Test Psicología") != NULL,
              "mantener atras tenia que volver a las puertas, no cerrar la app");

    // 4. LA OTRA PUERTA, Y UNA SESIÓN ENTERA.
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    COMPRUEBA(fila_con_texto(v, "Aprendizaje") != NULL, "falta el banco de Psicología");
    COMPRUEBA(fila_con_texto(v, "Constitucion") == NULL,
              "Test Psicología esta ensenando los bancos de TAI");

    accion_de_prueba(&l, N0_ACT_ELEGIR);  // cuántas y cómo
    pintar_la_de_arriba(&l);
    const n0_nodo_t *cuantas = fila_con_texto(n0_ultima_vista(), "Preguntas");
    COMPRUEBA(cuantas && !strcmp(cuantas->b, "Todas (2)"), "dice «%s»", cuantas ? cuantas->b : "?");
    accion_de_prueba(&l, N0_ACT_ATRAS);  // la corta vuelve a los bancos, no sale
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Aprendizaje") != NULL, "atrás no vuelve a los bancos");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ELEGIR);  // empezar
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    const n0_nodo_t *pregunta = NULL;
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_PREGUNTA) pregunta = &v->nodos[i];
    COMPRUEBA(pregunta != NULL, "no salio la pregunta");
    COMPRUEBA(pregunta && pregunta->a &&
                  strcmp(pregunta->a, "Cuantos titulos tiene la Constitucion") == 0,
              "el enunciado no viene del banco: «%s»",
              pregunta && pregunta->a ? pregunta->a : "(nada)");
    COMPRUEBA(fila_con_texto(v, "Once") != NULL, "falta una opcion del banco");

    // Se contesta bien la primera (la «b», indice 1) y mal la segunda.
    // Sin modo examen, cada una se corrige al contestarla.
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *pc = nodo_de(N0_NODO_PREGUNTA, 0), *op = fila_con_texto(n0_ultima_vista(), "Diez");
    COMPRUEBA(pc && pc->marca == N0_MARCA_HECHO && pc->b, "un acierto lleva el visto");
    COMPRUEBA(op && op->marca == N0_MARCA_HECHO, "y la buena también");
    accion_de_prueba(&l, N0_ACT_DERECHA);  // moverse no se lleva la solución
    pintar_la_de_arriba(&l);
    pc = nodo_de(N0_NODO_PREGUNTA, 0);
    COMPRUEBA(pc && pc->b && pc->b[0], "una tecla de moverse ha pasado de pregunta");
    accion_de_prueba(&l, N0_ACT_ELEGIR);  // siguiente
    accion_de_prueba(&l, N0_ACT_ELEGIR);  // mal
    pintar_la_de_arriba(&l);
    pc = nodo_de(N0_NODO_PREGUNTA, 0);
    COMPRUEBA(pc && pc->marca == N0_MARCA_MAL, "un fallo lleva la cruz");
    op = fila_con_texto(n0_ultima_vista(), "32");
    COMPRUEBA(op && op->marca == N0_MARCA_MAL, "la elegida, con la cruz");
    op = fila_con_texto(n0_ultima_vista(), "128");
    COMPRUEBA(op && op->marca == N0_MARCA_HECHO, "y la buena, con el visto");
    accion_de_prueba(&l, N0_ACT_ELEGIR);  // a la nota
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    const n0_nodo_t *nota = nodo_de(N0_NODO_NOTA, 0);
    COMPRUEBA(!strcmp(en_fila(&l, "Aciertos"), "1 de 2"), "no salio la pantalla de resultado");
    COMPRUEBA(nota && nota->sel == 50 && strcmp(nota->a, "50") == 0,
              "una de dos tenia que ser el 50%%, dice «%s»", nota ? nota->a : "(nada)");

    n0_cerrar(&l);
}

// UN BANCO DE 97 PREGUNTAS SALE ENTERO, salteado y sin repetir. Antes salían siempre las 32
// primeras y las demás no se veían nunca.
static char g_banco97[16384];
static n0_err_t banco97(n0_ctx_t *c, const char *h, const char **datos, size_t *n) {
    (void)c;
    (void)h;
    *datos = g_banco97;
    *n = strlen(g_banco97);
    return N0_OK;
}
static n0_err_t hora_97(n0_ctx_t *c, n0_tablero_hora_t *out) {
    (void)c;
    out->ahora_s = 1766440000;
    return N0_OK;
}

static n0_respuesta_t g_resp[128];
static int g_n_resp;
static bool g_resp_llena;
static n0_err_t respuesta_p(n0_ctx_t *c, const n0_respuesta_t *r) {
    (void)c;
    if (g_resp_llena || g_n_resp == 128) return N0_ERR_SIN_CAP;
    g_resp[g_n_resp++] = *r;
    return N0_OK;
}

static void test_repaso_codificado(void) {
    // Los mismos bytes que lee servidor/internal/repasos en su prueba.
    static const n0_respuesta_t R[3] = {
        {.question_id = 1001, .bank_id = 7, .tardo_ms = 4200, .elegida = 1, .acierto = true},
        {.question_id = 1002, .bank_id = 7, .tardo_ms = 99999, .elegida = 1},
        {.question_id = 1002, .bank_id = 7, .elegida = 1, .examen = true},
    };
    uint8_t b[3 * N0_REPASO_BYTES], leido[sizeof(b) + 1];
    size_t n = 0;
    for (int i = 0; i < 3; i++)
        n += n0_repaso_codificar(b + n, sizeof(b) - n, &R[i], 0xD0, 5u + (uint64_t)i,
                                 i < 2 ? 5 : 7, i < 2 ? 1764300000 + i : 0);
    COMPRUEBA(n == sizeof(b), "ocupan %zu y no %zu", n, sizeof(b));
    if (getenv("ESCRIBIR_REPASOS")) {
        FILE *w = fopen("pruebas/datos/repasos.bin", "wb");
        if (w) { fwrite(b, 1, n, w); fclose(w); }
    }
    FILE *f = fopen("pruebas/datos/repasos.bin", "rb");
    size_t k = f ? fread(leido, 1, sizeof(leido), f) : 0;
    if (f) fclose(f);
    COMPRUEBA(k == n && !memcmp(b, leido, n), "no son los bytes de pruebas/datos/repasos.bin");
    COMPRUEBA(n0_repaso_codificar(b, N0_REPASO_BYTES - 1, &R[0], 0xD0, 1, 1, 0) == 0, "no cabe y escribe");

    static n0_op_t op;
    const uint8_t *segundo = leido + N0_REPASO_BYTES;
    COMPRUEBA(n0_op_decodificar(segundo, N0_REPASO_BYTES, &op, &k) == N0_DEC_OK && op.lamport == 6 &&
              n0_repaso_numero(segundo, 0xD0) == 6, "el número no es el de la operación");
    uint64_t q = 0;
    bool bien = true;
    int64_t s = 1;
    COMPRUEBA(n0_repaso_leer(leido, 0xD0, &q, &bien, &s) && q == 1001 && bien && s == 1764300000, "no se relee");
    COMPRUEBA(n0_repaso_leer(leido + 2 * N0_REPASO_BYTES, 0xD0, &q, &bien, &s) && q == 1002 && !bien && s == 0,
              "el que no tiene hora se relee con una");
    COMPRUEBA(n0_repaso_numero(segundo, 0xD1) == 0, "da por propio el de otro aparato");
    leido[N0_REPASO_BYTES + 70] ^= 1;
    COMPRUEBA(n0_repaso_numero(segundo, 0xD0) == 0, "da por bueno uno roto");
}

static uint16_t g_pc_nivel;
static n0_err_t bat_p(n0_ctx_t *c, int *pct, int *mv, bool *cargando) {
    (void)c; *pct = 72; *mv = 3900; *cargando = false; return N0_OK;
}
static n0_err_t hist_p(n0_ctx_t *c, n0_bateria_historia_t *o) {
    (void)c; memset(o, 0, sizeof(*o));
    o->niveles[N0_NIVELES - 1] = g_pc_nivel;
    o->fin_local_s = 1766404800; o->gasto_dia[N0_ENCENDIDO] = -1; o->gasto_dia[N0_APAGADO] = 6; return N0_OK;
}

// Ajustes > Batería: se abre con lo más vacío y lo más lleno que hay, y Atrás vuelve.
static void test_pantalla_de_bateria(void) {
    static n0_servicios_t sv;
    memset(&sv, 0, sizeof(sv));
    sv.bateria = bat_p;
    sv.bateria_historia = hist_p;
    static n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    static const uint16_t NIVELES[] = {0, 73, 101 | N0_NIVEL_CABLE, 101 | N0_NIVEL_CABLE | N0_NIVEL_APAGADO, 1 | N0_NIVEL_APAGADO};
    static const char *const PUNTOS[] = {"00", "49", "e5", "u5", "g1"};
    for (size_t i = 0; i < sizeof(NIVELES) / sizeof(NIVELES[0]); i++) {
        g_pc_nivel = NIVELES[i];
        COMPRUEBA(n0_abrir(&l, "estado", true) == N0_OK, "no abre Ajustes");
        ir_a(&l, "Batería");
        accion_de_prueba(&l, N0_ACT_ELEGIR);
        pintar_la_de_arriba(&l);
        const n0_nodo_t *b = nodo_de(N0_NODO_BATERIA, 0);
        COMPRUEBA(b && !strcmp(b->a, "72") && strlen(b->b) == 2 * 13 && !strcmp(b->b + 24, PUNTOS[i]),
                  "no enseña la batería");
        const n0_nodo_t *k = nodo_de(N0_NODO_KV, 0), *q = nodo_de(N0_NODO_KV, 1);
        COMPRUEBA(k && q && !strcmp(k->b, "Calculando") && !strcmp(q->a, "Consumo apagado") && !strcmp(q->b, "0,6 % al día"),
                  "no dice los dos consumos");
        accion_de_prueba(&l, N0_ACT_ATRAS);
        pintar_la_de_arriba(&l);
        COMPRUEBA(n0_activa(&l) >= 0 && fila_con_texto(n0_ultima_vista(), "Batería"), "Atrás no vuelve a Ajustes");
        n0_cerrar(&l);
    }
}

// Encendido se va un 8 % al día; apagado, un 0,5 %. Tienen que salir los dos, se mezclen como se mezclen.
static void test_autonomia_apagado(void) {
    static const struct { const char *que; bool lo_dice, parte; int dias, on_h, cambios; } CASOS[] = {
        {"cuatro días seguidos apagado", true, true, 7, 0, 0},
        {"lo mismo, con muestras de las de antes", false, true, 7, 0, 0},
        {"ocho horas apagado cada noche", true, true, 10, 16, 1},
        {"encendido y apagado cuatro veces al día", true, true, 10, 12, 4},
        {"y si el medidor no da las partes de un 1 %, más a ojo", true, false, 10, 16, 1},
    };
    for (size_t k = 0; k < sizeof(CASOS) / sizeof(CASOS[0]); k++) {
        n0_autonomia_t a = {0};
        n0_niveles_t r = {0};
        const int64_t t0 = 1766000000;
        double nivel = 100;
        bool antes = false;
        int apuntadas = 0;
        n0_autonomia_mira(&a, &(n0_nivel_t){.hora_s = t0 - 60, .pct = 100, .cable = true});
        for (int min = 0; min < CASOS[k].dias * 1440; min++) {
            const int h = min / 60;
            const bool off = CASOS[k].cambios ? h % (24 / CASOS[k].cambios) >= CASOS[k].on_h / CASOS[k].cambios
                                              : h >= 36 && h < 36 + 96;
            nivel -= (off ? 0.5 : 8.0) / 1440;
            // Encendido se mira cada diez minutos; apagado, al apagar, a las siete y al encender.
            const bool toca = off != antes || (off ? min % 1440 == 420 : min % 10 == 0);
            if (toca && (CASOS[k].lo_dice || !off)) {
                const n0_nivel_t m = {.hora_s = t0 + (int64_t)min * 60, .pct = (uint8_t)nivel,
                                      .parte = CASOS[k].parte ? (uint8_t)((nivel - (int)nivel) * 256) : 0,
                                      .apagado = off && CASOS[k].lo_dice};
                n0_niveles_apunta(&r, &m);
                apuntadas += n0_autonomia_mira(&a, &m);
            }
            antes = off;
        }
        const int on = n0_autonomia_gasto_dia(&a, N0_ENCENDIDO), off = n0_autonomia_gasto_dia(&a, N0_APAGADO);
        const int quedan = n0_autonomia_horas(&a), deben = (int)(nivel / 8 * 24), pasa = CASOS[k].parte ? 2 : 12;
        COMPRUEBA(abs(on - 80) <= pasa && abs(off - 5) <= (CASOS[k].parte ? 1 : 10) && abs(quedan - deben) <= deben * pasa / 80 + 3,
                  "%s: %d encendido, %d apagado, quedan %d h de %d", CASOS[k].que, on, off, quedan, deben);
        COMPRUEBA(apuntadas <= CASOS[k].dias * 34, "%s: apunta %d", CASOS[k].que, apuntadas);
        uint16_t o[N0_NIVELES];
        n0_niveles_en_orden(&r, o);
        bool dice = false;
        for (int i = 0; i < N0_NIVELES; i++) dice |= (o[i] & N0_NIVEL_APAGADO) != 0;
        COMPRUEBA(dice, "%s: la gráfica no lo dice", CASOS[k].que);
    }

    // Se carga apagado, sin que nadie mire: es otra carga, y mientras tanto vale lo de la anterior.
    n0_autonomia_t a = {0};
    n0_nivel_t m = {.hora_s = 1766000000, .pct = 90};
    n0_autonomia_mira(&a, &m);
    for (int i = 0; i < 20; i++) {
        m.hora_s += 2 * 3600;
        m.pct--;
        n0_autonomia_mira(&a, &m);
    }
    m.apagado = true;
    n0_autonomia_mira(&a, &m);
    m = (n0_nivel_t){.hora_s = m.hora_s + 4 * 3600, .pct = 85};
    COMPRUEBA(n0_autonomia_mira(&a, &m) && n0_autonomia_gasto_dia(&a, N0_ENCENDIDO) == 120 && !a.va[1].s &&
              n0_autonomia_horas(&a) == 170, "cargarlo apagado: %d h", n0_autonomia_horas(&a));
}

static void test_autonomia(void) {
    n0_autonomia_t a = {0};
    n0_nivel_t m = {.hora_s = 1764300000, .pct = 100, .cable = true};
    const int64_t h = 3600;
    COMPRUEBA(n0_autonomia_mira(&a, &m), "la primera no se guarda");
    m.hora_s += 60;
    COMPRUEBA(!n0_autonomia_mira(&a, &m), "se guarda una por minuto");
    // Se desenchufa: se guarda ya. Diez horas al 100 no cuentan: se mide desde que baja.
    m.cable = false;
    COMPRUEBA(n0_autonomia_mira(&a, &m), "desenchufar no se guarda");
    int guardadas = 0;
    for (int i = 0; i < 600; i++) { m.hora_s += 60; guardadas += n0_autonomia_mira(&a, &m); }
    COMPRUEBA(guardadas == 10, "en diez horas quieto, %d", guardadas);
    // Un 1 % cada hora. A los cuatro no se atreve; a los diez quedan 90 horas.
    for (int i = 1; i <= 10; i++) {
        m.hora_s += h;
        m.pct = (uint8_t)(100 - i);
        n0_autonomia_mira(&a, &m);
        if (i == 4) COMPRUEBA(n0_autonomia_horas(&a) == -1, "se atreve con un 4 %%");
    }
    COMPRUEBA(n0_autonomia_gasto_dia(&a, N0_ENCENDIDO) == 240 && n0_autonomia_gasto_dia(&a, N0_APAGADO) == -1,
              "gasta %d", n0_autonomia_gasto_dia(&a, N0_ENCENDIDO));
    COMPRUEBA(n0_autonomia_horas(&a) == 90, "quedan %d h", n0_autonomia_horas(&a));
    // El medidor bailando entre dos valores no llena la tarjeta ni cambia la cuenta.
    guardadas = 0;
    for (int i = 0; i < 9; i++) {
        m.hora_s += 60;
        m.pct = (uint8_t)(90 + i % 2);
        guardadas += n0_autonomia_mira(&a, &m);
    }
    COMPRUEBA(guardadas == 0 && n0_autonomia_horas(&a) == 90, "%d y %d", guardadas, n0_autonomia_horas(&a));
    // Sin hora, nada. Con el reloj hacia atrás o el cable puesto, se empieza de nuevo.
    m.hora_s = 0;
    COMPRUEBA(!n0_autonomia_mira(&a, &m) && n0_autonomia_horas(&a) == 90, "sin hora cambia algo");
    m.hora_s = 1764300000;
    m.pct = 85;
    // El ritmo es el de la carga que acaba, hasta que la nueva dé para saberlo.
    COMPRUEBA(n0_autonomia_mira(&a, &m) && !a.va[0].s && n0_autonomia_horas(&a) == 85, "el reloj atrás no reinicia");
    m.cargando = true;
    n0_autonomia_mira(&a, &m);
    COMPRUEBA(n0_autonomia_horas(&a) == -1 && n0_autonomia_gasto_dia(&a, N0_ENCENDIDO) == 240,
              "cargando dice cuánto queda, o se olvida del ritmo");

    // La rueda de la gráfica.
    static n0_niveles_t r;
    uint16_t o[N0_NIVELES];
    memset(&r, 0, sizeof(r));
    const int64_t t0 = 1764300000 / N0_NIVELES_S * N0_NIVELES_S;
#define APUNTA(s, p, c) n0_niveles_apunta(&r, &(n0_nivel_t){.hora_s = (s), .pct = (uint8_t)(p), .cable = (c)})
    APUNTA(0, 50, false);
    COMPRUEBA(r.ultimo == 0, "sin hora apunta");
    for (int i = 0; i < 400; i++) APUNTA(t0 + (int64_t)i * N0_NIVELES_S, i % 100, i % 2);
    APUNTA(t0 + 402LL * N0_NIVELES_S, 100, true);  // tres horas y pico dormido
    n0_niveles_en_orden(&r, o);
    COMPRUEBA(o[N0_NIVELES - 1] == (101 | N0_NIVEL_CABLE) && !o[N0_NIVELES - 2] && !o[N0_NIVELES - 3] &&
              o[N0_NIVELES - 4] == (100 | N0_NIVEL_CABLE) && o[0] == (402 - 167) % 100 + 1 + N0_NIVEL_CABLE,
              "la rueda no gira bien: %d %d %d", o[N0_NIVELES - 1], o[N0_NIVELES - 4], o[0]);
    APUNTA(t0 + 400LL * N0_NIVELES_S, 7, false);  // el reloj, un poco atrás
    n0_niveles_en_orden(&r, o);
    COMPRUEBA(o[N0_NIVELES - 3] == 8 && o[N0_NIVELES - 1], "el reloj atrás borra lo nuevo");
    APUNTA(t0, 60, false);  // y mucho: otro reloj
    n0_niveles_en_orden(&r, o);
    COMPRUEBA(o[N0_NIVELES - 1] == 61 && !o[0] && !o[N0_NIVELES - 2], "no empieza de nuevo");
    // Doce horas sin saber nada es una noche; más, es que estaba apagado.
    APUNTA(t0 + 6 * N0_NIVELES_S, 59, false);
    APUNTA(t0 + 13 * N0_NIVELES_S, 58, false);
#undef APUNTA
    n0_niveles_en_orden(&r, o);
    COMPRUEBA(o[N0_NIVELES - 14] == 61 && o[N0_NIVELES - 8] == (60 | N0_NIVEL_APAGADO) && o[N0_NIVELES - 1] == 59,
              "no reconoce que estaba apagado");

    // Los bytes que lee servidor/internal/bateria: un día y pico gastando y luego el cable.
    uint8_t b[4 * N0_REPASO_BYTES], leido[sizeof(b)];
    for (int i = 0; i < 4; i++) {
        const uint32_t k = (uint32_t)i;
        const n0_nivel_t x = {
            .hora_s = 1764300000 + i * 12 * h, .pct = (uint8_t)(i < 3 ? 80 - 5 * i : 71),
            .mv = (uint16_t)(4000 - 20 * i), .cargando = i == 3, .cable = i == 3,
            .ms_despierto = 1000000 + k * 600000, .ms_radio = k * 30000, .pintados = 7 + k * 50,
            .despertares = k * 9, .forzados = 1, .parte = (uint8_t)(i * 64), .apagado = i == 2};
        n0_nivel_codificar(b + i * N0_REPASO_BYTES, N0_REPASO_BYTES, &x, 0xD0, 20u + k);
        COMPRUEBA(n0_repaso_numero(b + i * N0_REPASO_BYTES, 0xD0) == 20u + k, "sin número");
        n0_nivel_t y;
        COMPRUEBA(n0_nivel_leer(b + i * N0_REPASO_BYTES, 0xD0, &y) && y.hora_s == x.hora_s && y.pct == x.pct &&
                  y.parte == x.parte && y.mv == x.mv && y.cable == x.cable && y.cargando == x.cargando &&
                  y.apagado == x.apagado && !y.estimado, "no se relee");
    }
    if (getenv("ESCRIBIR_REPASOS")) {
        FILE *w = fopen("pruebas/datos/muestras.bin", "wb");
        if (w) { fwrite(b, 1, sizeof(b), w); fclose(w); }
    }
    FILE *f = fopen("pruebas/datos/muestras.bin", "rb");
    size_t n = f ? fread(leido, 1, sizeof(leido), f) : 0;
    if (f) fclose(f);
    COMPRUEBA(n == sizeof(b) && !memcmp(b, leido, n), "no son los bytes de pruebas/datos/muestras.bin");
}

static struct {
    int http, n;
    const char *cuerpo;
    uint64_t seq[4];
} g_ev;
static int post_ev(void *ctx, const char *ruta, const uint8_t *cuerpo, size_t n, uint8_t *resp,
                   size_t cap, size_t *n_resp, int *http) {
    (void)ctx; (void)cap;
    COMPRUEBA(!strcmp(ruta, "/v1/sync/events"), "va a %s", ruta);
    n0_sobre_t s;
    const uint8_t *ops;
    size_t k;
    COMPRUEBA(n0_sobre_desempaquetar(cuerpo, n, &s, &ops, &k, (const uint8_t *)"clave", 5) == N0_SOBRE_OK &&
              s.n_ops == 3 && k == 3 * N0_REPASO_BYTES, "el sobre no lleva los tres");
    if (g_ev.n < 4) g_ev.seq[g_ev.n] = s.sobre_seq;
    // El contador perdido se arregla solo a la segunda.
    const bool conflicto = g_ev.http == 409 && g_ev.n > 0;
    g_ev.n++;
    *http = conflicto ? 200 : g_ev.http;
    const char *c = conflicto ? "{\"accepted\":3,\"new\":3}" : g_ev.cuerpo;
    *n_resp = strlen(c);
    memcpy(resp, c, *n_resp);
    return 0;
}

static void test_subir_repasos(void) {
    uint8_t b[3 * N0_REPASO_BYTES];
    const n0_respuesta_t r = {.question_id = 1};
    for (size_t i = 0; i < 3; i++)
        n0_repaso_codificar(b + i * N0_REPASO_BYTES, N0_REPASO_BYTES, &r, 0xD0, i + 1, 1, 0);
    static const struct { int http; const char *cuerpo; n0_sinc_res_t sale; int veces; } C[] = {
        {200, "{\"accepted\":3,\"new\":0}", N0_SINC_OK, 1},
        {200, "<html>Acepta las condiciones</html>", N0_SINC_RESPUESTA_MALA, 1},
        {404, "", N0_SINC_RECHAZADO, 1},
        {401, "{}", N0_SINC_NO_AUTORIZADO, 1},
        {409, "{\"last_envelope_seq\":500}", N0_SINC_OK, 2},
    };
    const n0_transporte_t t = {.post = post_ev};
    for (size_t i = 0; i < sizeof(C) / sizeof(C[0]); i++) {
        n0_sinc_t s;
        n0_sinc_init(&s, 0xD0, 1, (const uint8_t *)"clave", 5);
        g_ev.http = C[i].http; g_ev.cuerpo = C[i].cuerpo; g_ev.n = 0;
        n0_sinc_res_t sale = n0_sinc_eventos(&s, b, sizeof(b), &t);
        COMPRUEBA(sale == C[i].sale && g_ev.n == C[i].veces, "con HTTP %d: %s, %d viajes",
                  C[i].http, n0_sinc_str(sale), g_ev.n);
        if (C[i].http == 409) COMPRUEBA(g_ev.seq[1] == 501, "reintenta con %d", (int)g_ev.seq[1]);
    }
}

static void test_un_banco_grande_sale_entero(void) {
    static uint8_t log[4096], valores[4096];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);
    poner_banco(&al, "Grande", "tai", "cccc444444444444444444444444444444444444444444444444444444444444");
    size_t w = (size_t)snprintf(g_banco97, sizeof(g_banco97), "{\"bank_id\":44,\"nombre\":\"G\",\"preguntas\":[");
    // Buena la «b»; las múltiplos de diez, sin solución.
    for (int i = 0; i < 97; i++)
        w += (size_t)snprintf(g_banco97 + w, sizeof(g_banco97) - w,
                              "%s{\"question_id\":%d,\"enunciado\":\"%d\",\"opciones\":[\"a\",\"b\"],\"correcta\":%s}",
                              i ? "," : "", i, i, i % 10 ? "1" : "null");
    snprintf(g_banco97 + w, sizeof(g_banco97) - w, "]}");
    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.banco_bytes = banco97;
    sv.tablero_hora = hora_97;
    sv.tests_gusto = gusto_p;
    sv.test_respuesta = respuesta_p;
    g_gusto_p = 20 | 1u << 17;  // al azar
    static n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    COMPRUEBA(n0_abrir(&l, "tests", true) == N0_OK, "abrir Test");
    accion_de_prueba(&l, N0_ACT_ELEGIR);

    // Las cantidades dan la vuelta por todas y vuelven a veinte; y el modo examen, puesto.
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);  // de «Empezar» a «Preguntas»
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    static const char *const CICLO[] = {"30 de 97", "50 de 97", "Todas (97)", "5 de 97", "10 de 97", "20 de 97"};
    for (int i = 0; i < 6; i++) {
        accion_de_prueba(&l, N0_ACT_ELEGIR);
        pintar_la_de_arriba(&l);
        const n0_nodo_t *f = fila_con_texto(n0_ultima_vista(), "Preguntas");
        COMPRUEBA(f && !strcmp(f->b, CICLO[i]), "la cantidad %d es «%s»", i, f ? f->b : "?");
    }
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ATRAS);

    int veces[97] = {0}, seguidas = 0, antes = -5;
    for (int sesion = 0; sesion < 5; sesion++) {
        accion_de_prueba(&l, N0_ACT_ELEGIR);
        accion_de_prueba(&l, N0_ACT_ELEGIR);  // empezar
        int n = 0, fallos = 0, puntuan = 0, puestas[20];
        g_n_resp = 0;
        g_resp_llena = sesion == 4;
        for (;; n++) {
            pintar_la_de_arriba(&l);
            const n0_nodo_t *p = nodo_de(N0_NODO_PREGUNTA, 0);
            if (!p || n >= 20) break;
            int q = atoi(p->a);
            COMPRUEBA(!p->b, "en examen no se corrige");
            for (int k = 0; k < n; k++) COMPRUEBA(puestas[k] != q, "la %d, dos veces en la sesión", q);
            veces[q]++;
            seguidas += q == antes + 1;
            antes = q;
            puestas[n] = q;
            if (q % 10) puntuan++;
            if (q % 10 && n % 3) fallos++;
            else accion_de_prueba(&l, N0_ACT_DERECHA);  // la «b»
            accion_de_prueba(&l, N0_ACT_ELEGIR);
        }
        COMPRUEBA(n == 20, "la sesión %d ha sido de %d preguntas", sesion, n);
        // Se guarda una por pregunta con solución, y si no se puede se dice.
        const char *falta = en_fila(&l, "Sin guardar");
        if (g_resp_llena) {
            char pone[24];
            snprintf(pone, sizeof(pone), "%d", puntuan);
            COMPRUEBA(!strcmp(falta, pone), "no avisa: %s", falta);
        } else {
            COMPRUEBA(*falta == '?' && g_n_resp == puntuan, "guardadas %d de %d", g_n_resp, puntuan);
        }
        for (int k = 0, j = 0; k < n && j < g_n_resp; k++) {
            if (!(puestas[k] % 10)) continue;
            const n0_respuesta_t *r = &g_resp[j];
            COMPRUEBA((int)r->question_id == puestas[k] && r->bank_id == 44 && r->examen &&
                      r->primera == (j == 0) && r->acierto == !(k % 3) && r->elegida == !(k % 3),
                      "la respuesta %d no es la que se dio", j);
            j++;
        }
        const int nota = 100 * (puntuan - fallos) / puntuan;
        const n0_nodo_t *f = nodo_de(N0_NODO_NOTA, 0);
        COMPRUEBA(f && f->sel == nota && atoi(f->a) == nota, "nota %s y no %d", f ? f->a : "?", nota);
        // Los fallos, uno a uno y con la buena señalada.
        int vistos = 0;
        for (int k = 0; k < n; k++) {
            if (!(puestas[k] % 10) || !(k % 3)) continue;
            accion_de_prueba(&l, N0_ACT_ELEGIR);
            pintar_la_de_arriba(&l);
            const n0_nodo_t *p = nodo_de(N0_NODO_PREGUNTA, 0);
            COMPRUEBA(p && atoi(p->a) == puestas[k] && p->sel == 1, "el fallo %d no es el suyo", vistos);
            vistos++;
        }
        COMPRUEBA(vistos == fallos, "%d fallos repasados de %d", vistos, fallos);
        accion_de_prueba(&l, N0_ACT_ELEGIR);  // acabar: a la nota
        accion_de_prueba(&l, N0_ACT_ATRAS_LARGO);  // y a los bancos
    }
    int mal = 0;
    for (int i = 0; i < 97; i++) mal += veces[i] == 0;
    COMPRUEBA(mal == 0, "%d preguntas no han salido", mal);
    COMPRUEBA(g_gusto_p == (20u | 1u << 16 | 1u << 17), "no se guarda lo elegido: %x", (unsigned)g_gusto_p);
    COMPRUEBA(seguidas < 20, "salen en el orden del banco");
    n0_cerrar(&l);
    n0_almacen_activar(NULL);
}

// --- El planificador -----------------------------------------------------------

static n0_plan_t g_plan_t[256];
static n0_plan_tabla_t g_plan;
static int64_t g_ahora_plan;
#define DIA_S 86400
#define T0_PLAN 1764331200LL  // un día cualquiera a las 12:00 UTC

static void test_planificador(void) {
    memset(g_plan_t, 0, sizeof(g_plan_t));
    g_plan = (n0_plan_tabla_t){g_plan_t, 256, 0};
    const uint16_t d = n0_plan_dia(T0_PLAN);
    COMPRUEBA(n0_plan_dia(T0_PLAN + 13 * 3600) == d && n0_plan_dia(T0_PLAN + 14 * 3600) == d + 1,
              "el día no cambia a las 02:00 UTC");
    COMPRUEBA(!n0_plan_de(&g_plan, 7) && !n0_plan_de(NULL, 7), "sabe de una que no se ha contestado");

    // Acertada siempre el día que toca: 1, 6, 15, 38...
    static const uint16_t PASOS[] = {1, 6, 15, 38, 95, 238, 365, 365};
    uint16_t dia = d;
    for (size_t i = 0; i < sizeof(PASOS) / sizeof(PASOS[0]); i++) {
        const int64_t s = T0_PLAN + (int64_t)(dia - d) * DIA_S;
        n0_plan_apunta(&g_plan, 7, true, s);
        const n0_plan_t *q = n0_plan_de(&g_plan, 7);
        COMPRUEBA(q && q->intervalo == PASOS[i] && q->vence == dia + PASOS[i], "repaso %zu: a %d días", i,
                  q ? q->intervalo : -1);
        n0_plan_apunta(&g_plan, 7, true, s + 60);  // otra vez el mismo día: no la aleja
        COMPRUEBA(n0_plan_de(&g_plan, 7)->vence == dia + PASOS[i], "repetirla el mismo día la aleja");
        dia = (uint16_t)(dia + PASOS[i]);
    }
    // Un fallo la trae a mañana y la hace más difícil; acertarla luego hoy la quita de los fallos.
    const int64_t s = T0_PLAN + (int64_t)(dia - d) * DIA_S;
    n0_plan_apunta(&g_plan, 7, false, s);
    const n0_plan_t *q = n0_plan_de(&g_plan, 7);
    COMPRUEBA(q->mal && q->fallos == 1 && q->vence == dia + 1 && q->facilidad == 2300, "un fallo no la trae");
    n0_plan_apunta(&g_plan, 7, true, s);
    COMPRUEBA(!q->mal && q->fallos == 1 && q->vence == dia + 1, "acertarla después no la quita de los fallos");
    for (int i = 0; i < 200; i++) n0_plan_apunta(&g_plan, 7, false, s);
    COMPRUEBA(q->facilidad == 1300 && q->fallos == 127, "se pasa de los topes");
    // Sin hora no se inventan fechas.
    n0_plan_apunta(&g_plan, 8, true, 0);
    q = n0_plan_de(&g_plan, 8);
    COMPRUEBA(q && q->vence == 0 && q->intervalo == 0, "sin hora pone fecha");
    // Llena, dice que no y sigue encontrando las demás. El 0 es un id como otro.
    int caben = 2;
    for (uint64_t id = 100; id < 400; id++) caben += n0_plan_apunta(&g_plan, id, true, T0_PLAN);
    COMPRUEBA(caben == 192 && n0_plan_de(&g_plan, 8) && n0_plan_de(&g_plan, 289) && !n0_plan_de(&g_plan, 290) &&
              !n0_plan_de(&g_plan, 0), "llena, caben %d", caben);
}

static const n0_plan_tabla_t *plan_p(n0_ctx_t *c) { (void)c; return &g_plan; }
static n0_err_t hora_plan(n0_ctx_t *c, n0_tablero_hora_t *o) { (void)c; o->ahora_s = g_ahora_plan; return N0_OK; }
static n0_err_t respuesta_plan(n0_ctx_t *c, const n0_respuesta_t *r) {
    (void)c;
    return n0_plan_apunta(&g_plan, r->question_id, r->acierto, g_ahora_plan) ? N0_OK : N0_ERR_SIN_CAP;
}

// Hace un test entero y deja en `salen` qué preguntas han sido. Falla las que son múltiplo de `falla`.
static int un_test(n0_lanzador_t *l, int falla, int *salen) {
    int n = 0;
    accion_de_prueba(l, N0_ACT_ELEGIR);  // empezar
    for (;; n++) {
        pintar_la_de_arriba(l);
        const n0_nodo_t *p = nodo_de(N0_NODO_PREGUNTA, 0);
        if (!p || n == 97) return n;
        salen[n] = atoi(p->a);
        if (salen[n] % falla) accion_de_prueba(l, N0_ACT_DERECHA);
        accion_de_prueba(l, N0_ACT_ELEGIR);  // contestar
        accion_de_prueba(l, N0_ACT_ELEGIR);  // siguiente
    }
}

static const char *en_fila(n0_lanzador_t *l, const char *t) {
    pintar_la_de_arriba(l);
    const n0_vista_t *v = n0_ultima_vista();
    const n0_nodo_t *f = fila_con_texto(v, t);
    for (int i = 0; i < v->n && !f; i++)  // o un dato de los de una tarjeta
        if (v->nodos[i].tipo == N0_NODO_KV && !strcmp(v->nodos[i].a, t)) f = &v->nodos[i];
    return f && f->b ? f->b : "?";
}

// Baja en una lista hasta la fila que se llama así: por el nombre y no contando, que las
// filas cambian de sitio.
static void ir_a(n0_lanzador_t *l, const char *t) {
    for (int k = 0; k < 20; k++) {
        pintar_la_de_arriba(l);
        const n0_vista_t *v = n0_ultima_vista();
        for (int i = 0; i < v->n; i++) {
            if (v->nodos[i].tipo != N0_NODO_LISTA) continue;
            int16_t h = v->nodos[i].hijo;
            for (int16_t s = v->nodos[i].sel; s > 0 && h >= 0; s--) h = v->nodos[h].hermano;
            if (h >= 0 && !strcmp(v->nodos[h].a, t)) return;
        }
        accion_de_prueba(l, N0_ACT_DERECHA);
    }
    COMPRUEBA(false, "no hay ninguna fila «%s»", t);
}

// El banco de 97 de la prueba anterior, unos días seguidos.
static void test_los_repasos_salen_cuando_tocan(void) {
    static uint8_t log[4096], valores[4096];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);
    poner_banco(&al, "Grande", "tai", "cccc444444444444444444444444444444444444444444444444444444444444");
    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.banco_bytes = banco97;
    sv.tablero_hora = hora_plan;
    sv.tests_gusto = gusto_p;
    sv.test_respuesta = respuesta_plan;
    sv.tests_plan = plan_p;
    memset(g_plan_t, 0, sizeof(g_plan_t));
    g_plan = (n0_plan_tabla_t){g_plan_t, 256, 0};
    g_gusto_p = 20;
    g_ahora_plan = T0_PLAN;
    static n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    COMPRUEBA(n0_abrir(&l, "tests", true) == N0_OK, "abrir Test");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(en_fila(&l, "Grande"), "97 preguntas"), "sin estrenar dice «%s»", en_fila(&l, "Grande"));

    // Día 1: todo nuevo, y ninguna de las que no traen solución.
    int uno[97], dos[97], tres[97];
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(en_fila(&l, "Repasar"), "Pendientes"), "dice «%s»", en_fila(&l, "Repasar"));
    int n = un_test(&l, 3, uno), fallos = 0;
    COMPRUEBA(n == 20, "salen %d", n);
    for (int i = 0; i < n; i++) {
        COMPRUEBA(uno[i] % 10, "sale la %d, que no trae solución", uno[i]);
        fallos += uno[i] % 3 == 0;
    }
    COMPRUEBA(fallos > 0 && fallos < 20, "la prueba necesita de las dos: %d", fallos);
    COMPRUEBA(!strcmp(en_fila(&l, "Para mañana"), "20"), "mañana %s", en_fila(&l, "Para mañana"));
    COMPRUEBA(!strcmp(en_fila(&l, "Preguntas vistas"), "20 de 97"), "%s", en_fila(&l, "Preguntas vistas"));
    accion_de_prueba(&l, N0_ACT_ATRAS_LARGO);

    // Solo fallos: justo esos. Acertados, dejan de estarlo y la opción desaparece.
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    for (int i = 0; i < 3; i++) accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    char pone[24];
    snprintf(pone, sizeof(pone), "Fallos (%d)", fallos);
    COMPRUEBA(!strcmp(en_fila(&l, "Repasar"), pone), "dice «%s»", en_fila(&l, "Repasar"));
    for (int i = 0; i < 3; i++) accion_de_prueba(&l, N0_ACT_DERECHA);
    n = un_test(&l, 1000, dos);
    COMPRUEBA(n == fallos, "de %d fallos salen %d", fallos, n);
    for (int i = 0; i < n; i++) {
        int k = 0;
        while (k < 20 && uno[k] != dos[i]) k++;
        COMPRUEBA(k < 20 && dos[i] % 3 == 0, "la %d no se había fallado", dos[i]);
    }
    accion_de_prueba(&l, N0_ACT_ATRAS_LARGO);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(en_fila(&l, "Repasar"), "Pendientes"), "sin fallos sigue «%s»", en_fila(&l, "Repasar"));
    accion_de_prueba(&l, N0_ACT_ATRAS);

    // Día 2: tocan las veinte de ayer, también las falladas. En un test de treinta, van
    // primero y lo demás es nuevo.
    g_ahora_plan += DIA_S;
    accion_de_prueba(&l, N0_ACT_ATRAS_LARGO);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(en_fila(&l, "Grande"), "20 para hoy"), "dice «%s»", en_fila(&l, "Grande"));
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);  // treinta
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_DERECHA);
    n = un_test(&l, 1000, tres);
    COMPRUEBA(n == 30, "salen %d", n);
    for (int i = 0; i < n; i++) {
        int k = 0;
        while (k < 20 && uno[k] != tres[i]) k++;
        COMPRUEBA((k < 20) == (i < 20), "la %d (%d) no está en su sitio", i, tres[i]);
        for (k = 0; k < i; k++) COMPRUEBA(tres[k] != tres[i], "la %d, dos veces", tres[i]);
    }
    // Mañana vuelven las diez nuevas y las que se fallaron el primer día.
    snprintf(pone, sizeof(pone), "%d", 10 + fallos);
    COMPRUEBA(!strcmp(en_fila(&l, "Para mañana"), pone), "mañana %s y no %s", en_fila(&l, "Para mañana"), pone);
    n0_cerrar(&l);
    n0_almacen_activar(NULL);
}

// El rótulo de una lista lo pinta TAMBIÉN el aparato, no solo el móvil.
//
// Las apps llevaban declarándolo desde que se arregló lo de «Artículos»
// escrito a mano en el armazón, y el renderizador del aparato lo tiraba: la
// pantalla de inicio encabezaba sus bloques con un cuadradito y una palabra en
// versalitas y las de las apps no encabezaban nada. Esto fija que se pinta,
// comprobando los PÍXELES y no el árbol: lo que estaba mal no era el dato, que
// ya llegaba, era que nadie lo dibujaba.
static void test_una_lista_pinta_su_rotulo(void) {
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    n0_lienzo_t lz;
    n0_vista_t v;

    // La misma lista dos veces, con rótulo y sin él. Si el rótulo se pinta,
    // la de arriba tiene tinta donde la otra no la tiene.
    long con = 0, sin = 0;
    for (int paso = 0; paso < 2; paso++) {
        n0_vista_init(&v);
        int16_t p = n0_pantalla(&v, "Prueba");
        int16_t l = n0_lista(&v, p, 0, 0, 1, N0_LISTA_ABRE);
        if (paso == 0) n0_lista_rotulo(&v, l, "BANCOS");
        n0_fila(&v, l, "Una fila", NULL, N0_MARCA_NINGUNA);
        int16_t b = n0_barra(&v, p);
        n0_accion(&v, b, N0_ACT_ATRAS, "Atrás");
        n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        COMPRUEBA(n0_render(&lz, &v, n0_tema(0)) == N0_VISTA_OK,
                  "la lista con rotulo no se pudo pintar");
        long tinta = 0;
        for (size_t i = 0; i < sizeof(bits); i++)
            for (int k = 0; k < 8; k++)
                if (bits[i] & (1u << k)) tinta++;
        if (paso == 0) con = tinta; else sin = tinta;
    }
    COMPRUEBA(con > sin, "el rotulo de la lista no se pinto: %ld puntos con el y %ld sin el",
              con, sin);
}

static void test_tareas_vacia_dice_que_hacer(void) {
    static uint8_t log[4096], valores[4096];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD1, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);

    n0_lanzador_t l;
    n0_lanzador_init(&l, &N0_SERVICIOS_ALMACEN, NULL);
    n0_registrar_apps(&l);
    n0_abrir(&l, "tareas", true);
    pintar_la_de_arriba(&l);
    const n0_vista_t *v = n0_ultima_vista();

    bool vacio = false, dice_que_hacer = false, tiene_atras = false;
    for (int i = 0; i < v->n; i++) {
        const n0_nodo_t *nd = &v->nodos[i];
        if (nd->tipo == N0_NODO_VACIO) {
            vacio = true;
            dice_que_hacer = nd->c != NULL && nd->c[0] != 0;
        }
        if (nd->tipo == N0_NODO_ACCION && nd->accion == N0_ACT_ATRAS) tiene_atras = true;
    }
    COMPRUEBA(vacio, "Tareas sin datos tenia que pintar un estado vacio");
    COMPRUEBA(dice_que_hacer, "el estado vacio de Tareas no dice que hacer");
    COMPRUEBA(tiene_atras, "no se puede volver atras desde Tareas vacia");
    COMPRUEBA(!v->desbordado, "la vista de Tareas vacia se desbordo");

    n0_almacen_activar(NULL);
}

// Las operaciones PROPIAS que vuelven del servidor adelantan los contadores.
//
// Lo encontró el guion del simulador, no una revisión: dos recordatorios
// recién creados aterrizaron encima de dos artículos de la compra y
// desaparecieron de la pantalla. El aparato había vuelto a repartir
// identificadores que ya existían.
//
// El caso real es: el aparato acuña entidades, las sube, y más tarde su
// registro de salida ya no las tiene —se reinstala el firmware, se trunca el
// registro, se restaura un respaldo—. Lo que el aparato sabe de sí mismo
// vuelve entonces del servidor, y si al fusionarlo no mira lo que era suyo, el
// siguiente `crear` pisa una entidad que ya existe. No falla: fusiona. Por eso
// no se veía.
static void test_lo_propio_que_vuelve_adelanta_los_contadores(void) {
    static uint8_t log_a[4096], val_a[4096];
    static uint8_t log_b[4096], val_b[4096];

    // Un aparato con historia: acuña dos entidades y las deja en su registro.
    n0_almacen_t viejo;
    n0_almacen_init(&viejo, log_a, sizeof(log_a), 0xD0, dueno_prueba, val_a, sizeof(val_a));
    n0_entidad_t e1 = n0_almacen_crear(&viejo, 10);
    n0_almacen_fijar(&viejo, e1, 10, 1, "leche", 5);
    n0_entidad_t e2 = n0_almacen_crear(&viejo, 10);
    n0_almacen_fijar(&viejo, e2, 10, 1, "pan", 3);
    COMPRUEBA(e2.seq == 2, "el aparato tenia que haber repartido ya el seq 2");

    // El mismo aparato, sin su registro: ese es el caso que importa.
    n0_almacen_t nuevo;
    n0_almacen_init(&nuevo, log_b, sizeof(log_b), 0xD0, dueno_prueba, val_b, sizeof(val_b));
    COMPRUEBA(nuevo.creator_seq == 0, "arranca sin saber nada de si mismo");

    // Y el servidor le devuelve lo suyo.
    n0_almacen_recibir(&nuevo, log_a, viejo.n);
    COMPRUEBA(nuevo.creator_seq >= 2,
              "tras recibir lo propio, el contador de creacion tenia que ir por 2 o mas, va por %llu",
              (unsigned long long)nuevo.creator_seq);
    COMPRUEBA(nuevo.lamport >= viejo.lamport,
              "y el lamport propio tampoco puede quedarse por detras (%llu vs %llu)",
              (unsigned long long)nuevo.lamport, (unsigned long long)viejo.lamport);

    // Lo que de verdad se comprueba: la entidad siguiente es NUEVA, no una que
    // ya estaba. Si el contador no se hubiera adelantado, esto devolveria
    // D0-1, que es «leche», y el texto de abajo se escribiria encima.
    n0_entidad_t e3 = n0_almacen_crear(&nuevo, 12);
    COMPRUEBA(!n0_entidad_igual(e3, e1) && !n0_entidad_igual(e3, e2),
              "el aparato ha vuelto a repartir un identificador que ya existia (seq %llu)",
              (unsigned long long)e3.seq);
    n0_almacen_fijar(&nuevo, e3, 12, 1, "Llamar al medico", 16);

    const n0_ent_t *vieja = n0_fusion_entidad(&nuevo.fus, e1);
    uint16_t nt = 0;
    const uint8_t *t = vieja ? n0_ent_valor(&nuevo.fus, vieja, 1, &nt) : NULL;
    COMPRUEBA(t && nt == 5 && memcmp(t, "leche", 5) == 0,
              "la entidad que ya estaba ha quedado pisada por la nueva");
    COMPRUEBA(vieja && vieja->tipo == 10, "y encima habria cambiado de tipo");
}

// Cargar el registro ENCIMA DE SÍ MISMO, que es como lo hace el aparato: la
// región de flash se vuelca sobre el propio buffer del almacén y se carga de
// ahí, para no pagar un segundo buffer de 80 KB con la radio encendida.
//
// Lo que se comprueba no es que «no pete»: es que carga EXACTAMENTE lo mismo
// que cargando desde un buffer aparte, cola rota incluida.
static void test_cargar_en_el_mismo_sitio(void) {
    static uint8_t log_o[4096], val_o[4096];
    n0_almacen_t origen;
    n0_almacen_init(&origen, log_o, sizeof(log_o), 0xD0, dueno_prueba, val_o, sizeof(val_o));
    n0_entidad_t e1 = n0_almacen_crear(&origen, 10);
    n0_almacen_fijar(&origen, e1, 10, 1, "leche", 5);
    n0_entidad_t e2 = n0_almacen_crear(&origen, 10);
    n0_almacen_fijar(&origen, e2, 10, 1, "pan", 3);
    size_t buenos = origen.n;
    COMPRUEBA(buenos > 0, "el registro de origen tenia que tener algo");

    // La región tal y como sale de la flash: los bytes buenos y detrás un
    // marco a medio escribir, que es lo que deja un corte de corriente, y
    // después el 0xFF del borrado.
    static uint8_t region[2048];
    memset(region, 0xFF, sizeof(region));
    memcpy(region, log_o, buenos);
    region[buenos] = 0x4E;  // basta con que no sea un marco entero
    region[buenos + 1] = 0x30;

    // A: desde un buffer aparte, que es como se hacía hasta ahora.
    static uint8_t log_a[2048], val_a[4096];
    n0_almacen_t a;
    n0_almacen_init(&a, log_a, sizeof(log_a), 0xD0, dueno_prueba, val_a, sizeof(val_a));
    size_t va = n0_almacen_cargar(&a, region, sizeof(region));

    // B: encima de sí mismo. El registro ES la región.
    static uint8_t region_b[2048], val_b[4096];
    memcpy(region_b, region, sizeof(region));
    n0_almacen_t b;
    n0_almacen_init(&b, region_b, sizeof(region_b), 0xD0, dueno_prueba, val_b, sizeof(val_b));
    size_t vb = n0_almacen_cargar(&b, region_b, sizeof(region_b));

    COMPRUEBA(va == buenos, "cargando aparte salieron %zu bytes buenos y eran %zu", va, buenos);
    COMPRUEBA(vb == va, "cargar en el mismo sitio dio %zu bytes y aparte %zu", vb, va);
    COMPRUEBA(b.n == a.n && b.fus.n == a.fus.n,
              "no quedó el mismo estado: %zu/%d frente a %zu/%d",
              b.n, b.fus.n, a.n, a.fus.n);
    COMPRUEBA(memcmp(b.log, a.log, a.n) == 0, "los bytes cargados no son los mismos");
    COMPRUEBA(b.lamport == a.lamport && b.creator_seq == a.creator_seq,
              "los contadores no se reconstruyeron igual");

    // Y el contenido se lee de verdad, no es solo que cuadren los tamaños.
    const n0_ent_t *ent = n0_fusion_entidad(&b.fus, e1);
    uint16_t nt = 0;
    const uint8_t *t = ent ? n0_ent_valor(&b.fus, ent, 1, &nt) : NULL;
    COMPRUEBA(t && nt == 5 && memcmp(t, "leche", 5) == 0,
              "cargando en el mismo sitio se perdió el texto de la primera entidad");

    // Y el aparato puede seguir escribiendo donde lo dejó, sin pisar nada.
    n0_entidad_t e3 = n0_almacen_crear(&b, 10);
    COMPRUEBA(!n0_entidad_igual(e3, e1) && !n0_entidad_igual(e3, e2),
              "tras cargar en el mismo sitio volvió a repartir un identificador usado");
}

// Un registro más grande que el buffer de radio se sube A TROZOS, no se queda
// sin subir.
//
// Es el fallo que encontró el compilador del aparato: con los buffers a 96 KB
// el sobre siempre cabía y esto no se notaba, pero en el S3 esos dos buffers no
// entran en la RAM, y con uno pequeño el aparato habría dejado de sincronizar
// en cuanto el registro pasara del buffer. Sin decir nada.
static void test_el_registro_grande_se_sube_a_trozos(void) {
    static uint8_t log[32 * 1024], val[32 * 1024];
    n0_almacen_t a;
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val, sizeof(val));

    // Bastantes operaciones para pasarse de sobra de un buffer pequeño.
    for (int i = 0; i < 300; i++) {
        n0_entidad_t e = n0_almacen_crear(&a, 10);
        char texto[32];
        snprintf(texto, sizeof(texto), "cosa numero %d", i);
        n0_almacen_fijar(&a, e, 10, 1, texto, (uint16_t)strlen(texto));
    }
    COMPRUEBA(a.n > 4096, "el registro de la prueba se quedó corto: %zu bytes", a.n);

    static uint8_t secreto[32];
    memset(secreto, 0xAB, sizeof(secreto));
    n0_sinc_t si;
    n0_sinc_init(&si, 0xD0, 2001, secreto, sizeof(secreto));

    // Un buffer DELIBERADAMENTE pequeño: más chico que lo pendiente.
    static uint8_t sobre[2048];

    int vueltas = 0;
    size_t subido_antes = 0;
    while (si.enviado_bytes < a.n && vueltas < 100) {
        size_t n = n0_sinc_preparar(&si, &a, sobre, sizeof(sobre));
        COMPRUEBA(n > 0, "la vuelta %d no pudo preparar sobre con %zu pendientes",
                  vueltas, a.n - si.enviado_bytes);
        COMPRUEBA(n <= sizeof(sobre), "el sobre se salió del buffer: %zu", n);

        // El sobre tiene que ser válido y sus operaciones, completas: un corte
        // a mitad de una operación haría que el servidor rechazara el lote
        // entero, y eso se vería como «no sincroniza» sin más pista.
        n0_sobre_t ds;
        const uint8_t *ops = NULL;
        size_t n_ops = 0;
        COMPRUEBA(n0_sobre_desempaquetar(sobre, n, &ds, &ops, &n_ops, secreto,
                                         sizeof(secreto)) == N0_SOBRE_OK,
                  "el sobre de la vuelta %d no se pudo verificar", vueltas);
        int enteras = 0;
        COMPRUEBA(n0_op_recuperar(ops, n_ops, &enteras, NULL) == n_ops,
                  "la vuelta %d cortó una operación por la mitad", vueltas);
        COMPRUEBA((uint32_t)enteras == ds.n_ops,
                  "la cabecera dice %u operaciones y vienen %d", ds.n_ops, enteras);

        // Y avanza: si no, esto sería un bucle infinito contra el servidor.
        COMPRUEBA(si.ultimo_envio > subido_antes,
                  "la vuelta %d no avanzó la marca (%zu)", vueltas, si.ultimo_envio);
        subido_antes = si.ultimo_envio;

        // El servidor lo acepta.
        si.enviado_bytes = si.ultimo_envio;
        vueltas++;
    }

    COMPRUEBA(si.enviado_bytes == a.n,
              "quedaron %zu bytes sin subir tras %d vueltas",
              a.n - si.enviado_bytes, vueltas);
    COMPRUEBA(vueltas > 1, "con un buffer de 2 KB tenía que haber hecho varias vueltas, hizo %d",
              vueltas);

    // Y con buffer de sobra, de una sola vez: el troceo no puede haber
    // convertido el caso normal en muchas vueltas pequeñas.
    n0_sinc_t si2;
    n0_sinc_init(&si2, 0xD0, 2001, secreto, sizeof(secreto));
    static uint8_t grande[64 * 1024];
    size_t n = n0_sinc_preparar(&si2, &a, grande, sizeof(grande));
    COMPRUEBA(n > 0 && si2.ultimo_envio == a.n,
              "con buffer grande tenía que ir entero en un sobre (cubrió %zu de %zu)",
              si2.ultimo_envio, a.n);
}


// --- El teclado --------------------------------------------------------------

static void test_teclado_se_mueve_y_da_la_vuelta(void) {
    // Celda 0 es la «a». Abajo baja de fila; arriba desde la primera da la
    // vuelta a la última, que es lo que hace que no haya que recorrer la
    // rejilla entera para llegar al espacio.
    COMPRUEBA(n0_teclado_mover(0, N0_ACT_SIGUIENTE, 1) == N0_TECLADO_COLS, "abajo no baja una fila");
    COMPRUEBA(n0_teclado_mover(0, N0_ACT_ANTERIOR, 1) ==
                  (N0_TECLADO_FILAS - 1) * N0_TECLADO_COLS,
              "arriba desde la primera fila no da la vuelta");
    COMPRUEBA(n0_teclado_mover(0, N0_ACT_IZQUIERDA, 1) == N0_TECLADO_COLS - 1,
              "izquierda desde la primera columna no da la vuelta");
    COMPRUEBA(n0_teclado_mover(0, N0_ACT_DERECHA, 3) == 3, "el repeat no mueve tres celdas");

    // LA BARRA ESPACIADORA ES UNA PARADA. Moverse por ella en horizontal
    // celda a celda daría la sensación de cursor pillado.
    const int16_t fila4 = (N0_TECLADO_FILAS - 1) * N0_TECLADO_COLS;
    const int16_t borrar = fila4 + N0_TECLADO_ESPACIO_COLS;
    COMPRUEBA(n0_teclado_mover(fila4 + 3, N0_ACT_DERECHA, 1) == borrar,
              "a la derecha del espacio no está borrar");
    COMPRUEBA(n0_teclado_mover(borrar, N0_ACT_IZQUIERDA, 1) == fila4,
              "a la izquierda de borrar no está el espacio");
    COMPRUEBA(n0_teclado_celda(fila4 + 5)->tipo == N0_CELDA_ESPACIO, "la fila 5 no es el espacio");
    COMPRUEBA(n0_teclado_celda(borrar)->tipo == N0_CELDA_BORRAR, "falta la tecla de borrar");
    COMPRUEBA(n0_teclado_celda(fila4 + 9)->tipo == N0_CELDA_HECHO, "falta la tecla del visto");

    // Bajar desde los números conserva la columna, que es lo que hace que la
    // barra espaciadora se alcance sin apuntar.
    COMPRUEBA(n0_teclado_mover(35, N0_ACT_SIGUIENTE, 1) == fila4 + 5, "bajar no conserva la columna");
}

static void escribe_en(n0_entrada_t *e, uint8_t accion) {
    n0_evento_t ev = {N0_EV_ACCION, accion, 1, 0};
    n0_entrada_evento(e, &ev);
}

static void test_teclado_escribe_tildes_y_mayuscula_inicial(void) {
    n0_entrada_t e;
    n0_entrada_init(&e, "Artículo nuevo", NULL, 24, true);
    // Cursor en la «c»: elegir escribe «C» —primera letra del campo— y
    // mantener escribiría su cara larga.
    e.celda = 2;
    escribe_en(&e, N0_ACT_ELEGIR);
    COMPRUEBA(strcmp(e.texto, "C") == 0, "la primera letra no sale en mayúscula");
    e.celda = 0;  // la «a», cuya cara larga es «A»
    escribe_en(&e, N0_ACT_ELEGIR_LARGO);
    COMPRUEBA(strcmp(e.texto, "CA") == 0, "mantener no escribe la mayúscula");

    // Sin mayúscula inicial —una contraseña de wifi— no se toca nada.
    n0_entrada_t w;
    n0_entrada_init(&w, "Contraseña", NULL, 32, false);
    w.celda = 2;
    escribe_en(&w, N0_ACT_ELEGIR);
    COMPRUEBA(strcmp(w.texto, "c") == 0, "una contraseña no puede empezar en mayúscula sola");
    // Y la cara larga de una consonante es su mayúscula: así se escriben
    // contraseñas sin meter un modo.
    escribe_en(&w, N0_ACT_ELEGIR_LARGO);
    COMPRUEBA(strcmp(w.texto, "cC") == 0, "mantener una consonante no da la mayúscula");

    // LAS VOCALES, que es donde esto estaba roto. Su cara larga era la tilde,
    // y eso dejaba sin forma de escribir A, E, I, O y U mayúsculas: no se
    // nota apuntando lentejas y se nota a la primera contraseña de wifi. Ya
    // no hay tildes en la rejilla —lo pidió el autor el 20-12-2026— y las
    // cinco vocales dan su mayúscula como cualquier otra letra.
    const struct { int16_t celda; const char *da; } CARAS[] = {
        {0, "A"}, {4, "E"}, {8, "I"}, {13, "N"}, {14, "O"}, {20, "U"},
        // Y la eñe, que no es una tilde sino una letra: se queda, en la cara
        // larga del «?», porque «mañana» sí se escribe aquí.
        {29, "ñ"},
    };
    for (unsigned k = 0; k < sizeof(CARAS) / sizeof(CARAS[0]); k++) {
        n0_entrada_t cl;
        n0_entrada_init(&cl, "x", "ya", 24, false);
        cl.celda = CARAS[k].celda;
        escribe_en(&cl, N0_ACT_ELEGIR_LARGO);
        COMPRUEBA(strcmp(cl.texto + 2, CARAS[k].da) == 0,
                  "la celda %d tenía que dar «%s» y dio «%s»", (int)CARAS[k].celda,
                  CARAS[k].da, cl.texto + 2);
    }

    // Y NINGUNA CELDA ESCRIBE UNA TILDE, que es lo que se pidió. Se recorre
    // la rejilla entera en vez de mirar las cinco de antes: así el día que
    // alguien devuelva una á a su sitio, esto lo dice.
    static const char *TILDES[] = {"á", "é", "í", "ó", "ú", "Á", "É", "Í", "Ó", "Ú"};
    for (int16_t i = 0; i < N0_TECLADO_CELDAS; i++) {
        const n0_celda_t *k = n0_teclado_celda(i);
        for (unsigned t = 0; t < sizeof(TILDES) / sizeof(TILDES[0]); t++) {
            COMPRUEBA(!k->car || strcmp(k->car, TILDES[t]) != 0,
                      "la celda %d escribe «%s», y ya no hay tildes", (int)i, TILDES[t]);
            COMPRUEBA(!k->alt || strcmp(k->alt, TILDES[t]) != 0,
                      "la cara larga de la celda %d es «%s», y ya no hay tildes", (int)i,
                      TILDES[t]);
        }
    }
}

static void test_teclado_borra_caracteres_y_no_bytes(void) {
    n0_entrada_t e;
    n0_entrada_init(&e, "x", "Café", 24, true);
    COMPRUEBA(n0_entrada_caracteres(&e) == 4, "la é cuenta como dos caracteres");
    escribe_en(&e, N0_ACT_ATRAS);
    COMPRUEBA(strcmp(e.texto, "Caf") == 0, "borrar parte la é por la mitad");
    COMPRUEBA(e.estado == N0_ENTRADA_ESCRIBIENDO, "borrar no puede cerrar el campo con texto");
}

static void test_teclado_respeta_el_tope(void) {
    n0_entrada_t e;
    n0_entrada_init(&e, "x", NULL, 3, false);
    for (int i = 0; i < 10; i++) {
        e.celda = 0;
        escribe_en(&e, N0_ACT_ELEGIR);
    }
    COMPRUEBA(n0_entrada_caracteres(&e) == 3, "el tope no para de escribir");
    COMPRUEBA(e.n < N0_ENTRADA_MAX, "el texto se salió del buffer");
}

static void test_teclado_cierra_y_cancela(void) {
    // Atrás con el campo vacío cancela: es lo que hace cualquier teléfono y
    // ahorra gastar otra tecla en «cancelar».
    n0_entrada_t e;
    n0_entrada_init(&e, "x", NULL, 24, false);
    escribe_en(&e, N0_ACT_ATRAS);
    COMPRUEBA(e.estado == N0_ENTRADA_CANCELADA, "atrás con el campo vacío no cancela");

    // La celda del visto guarda, igual que mantener atrás.
    n0_entrada_t g;
    n0_entrada_init(&g, "x", "pan", 24, false);
    g.celda = (N0_TECLADO_FILAS - 1) * N0_TECLADO_COLS + 9;
    escribe_en(&g, N0_ACT_ELEGIR);
    COMPRUEBA(g.estado == N0_ENTRADA_HECHA, "el visto no guarda");

    n0_entrada_t h;
    n0_entrada_init(&h, "x", "pan", 24, false);
    escribe_en(&h, N0_ACT_ATRAS_LARGO);
    COMPRUEBA(h.estado == N0_ENTRADA_HECHA, "mantener atrás no guarda");
}

// Lo que hace MANTENER un botón era invisible: estaba en la documentación y
// en ningún sitio del aparato. Ahora sale como segunda línea de su hueco, y
// esto comprueba que de verdad llega al lienzo.
static void test_la_barra_ensena_lo_que_hace_mantener(void) {
    n0_vista_t v;
    n0_vista_init(&v);
    int16_t p = n0_pantalla(&v, "Compra");
    n0_texto(&v, p, "algo", 0, 1);
    int16_t b = n0_barra(&v, p);
    n0_accion(&v, b, N0_ACT_ELEGIR, "Marcar");
    n0_accion(&v, b, N0_ACT_ELEGIR_LARGO, "Añadir");
    n0_accion(&v, b, N0_ACT_ATRAS, "Atrás");

    static uint8_t bits[N0_PANEL_ANCHO * N0_PANEL_ALTO / 8];
    n0_lienzo_t l;
    n0_lienzo_init(&l, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    COMPRUEBA(n0_render(&l, &v, n0_tema(0)) == N0_VISTA_OK, "no se pintó la barra");

    // El hueco de la tecla que elige. Se saca del mapa y no de un número
    // escrito a mano: esta prueba ya se rompió una vez porque la tecla de
    // elegir cambió de sitio, y lo que comprueba no es dónde está.
    n0_teclas_t mapa;
    n0_teclas_defecto(&mapa);
    int hueco = n0_tecla_de_accion(&mapa, N0_ACT_ELEGIR) - (int)N0_TECLA_INF_1;
    COMPRUEBA(hueco >= 0 && hueco < N0_BARRA_HUECOS, "elegir no está en la fila de abajo");
    // Se cuenta la tinta de su mitad de abajo: con una sola línea estaría vacía.
    int16_t ancho = (int16_t)((l.ancho - 2 * n0_tema(0)->margen_x) / N0_BARRA_HUECOS);
    int16_t x0 = (int16_t)(n0_tema(0)->margen_x + hueco * ancho);
    int16_t y0 = (int16_t)(l.alto - n0_tema(0)->margen_y - n0_tema(0)->alto_barra / 2);
    int tinta = 0;
    for (int16_t y = y0; y < l.alto; y++)
        for (int16_t x = x0; x < x0 + ancho; x++)
            if (n0_leer(&l, x, y)) tinta++;
    COMPRUEBA(tinta > 20, "la barra no enseña lo que hace mantener el botón");
}

// La rejilla de inicio se mueve EN DOS DIMENSIONES. Arriba y abajo saltan una
// fila; izquierda y derecha, una celda. Esta prueba existe porque izquierda y
// derecha no estaban: las dos teclas laterales no hacían nada en la pantalla
// de inicio y parecían rotas.
static void test_la_rejilla_de_inicio_se_mueve_en_cruz(void) {
    n0_lanzador_t l;
    n0_lanzador_init(&l, &N0_SERVICIOS_ALMACEN, NULL);
    int n = n0_registrar_apps(&l);
    COMPRUEBA(n > N0_REJILLA_COLS, "hacen falta más de una fila de apps para esto");

    // Desde la primera celda: derecha avanza de una en una.
    for (int i = 1; i < N0_REJILLA_COLS; i++) {
        n0_evento(&l, &(n0_evento_t){.tipo = N0_EV_ACCION, .accion = N0_ACT_DERECHA});
        COMPRUEBA(l.sel_inicio == i, "derecha %d veces deja el cursor en %d", i, l.sel_inicio);
    }
    // Y abajo salta la fila entera, no una celda.
    n0_evento(&l, &(n0_evento_t){.tipo = N0_EV_ACCION, .accion = N0_ACT_SIGUIENTE});
    COMPRUEBA(l.sel_inicio == 2 * N0_REJILLA_COLS - 1,
              "abajo tenía que saltar una fila y dejó el cursor en %d", l.sel_inicio);
    // Arriba vuelve por donde vino, a la MISMA columna.
    n0_evento(&l, &(n0_evento_t){.tipo = N0_EV_ACCION, .accion = N0_ACT_ANTERIOR});
    COMPRUEBA(l.sel_inicio == N0_REJILLA_COLS - 1,
              "arriba tenía que devolver a la columna de antes, y dejó %d", l.sel_inicio);
    // Izquierda deshace la derecha.
    n0_evento(&l, &(n0_evento_t){.tipo = N0_EV_ACCION, .accion = N0_ACT_IZQUIERDA});
    COMPRUEBA(l.sel_inicio == N0_REJILLA_COLS - 2, "izquierda dejó el cursor en %d", l.sel_inicio);

    // Ningún movimiento puede sacar el cursor de las apps que hay. Se prueba a
    // lo bruto: muchas pulsaciones de cada dirección y el cursor siempre dentro.
    const n0_accion_t dirs[4] = {N0_ACT_ANTERIOR, N0_ACT_SIGUIENTE,
                                 N0_ACT_IZQUIERDA, N0_ACT_DERECHA};
    for (int d = 0; d < 4; d++) {
        for (int k = 0; k < 40; k++) {
            n0_evento(&l, &(n0_evento_t){.tipo = N0_EV_ACCION, .accion = dirs[d]});
            COMPRUEBA(l.sel_inicio >= 0 && l.sel_inicio < n,
                      "la dirección %d sacó el cursor a %d con %d apps", d, l.sel_inicio, n);
        }
    }

    // Y la de inicio DECLARA las cuatro, que es lo que la consola web y el
    // validador leen para saber que esas teclas hacen algo.
    n0_lienzo_t lz;
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_pintar(&l, &lz, n0_tema(0));
    const n0_vista_t *v = n0_ultima_vista();
    for (int d = 0; d < 4; d++) {
        bool hay = false;
        for (int i = 0; i < v->n; i++)
            if (v->nodos[i].tipo == N0_NODO_ACCION && v->nodos[i].accion == dirs[d]) hay = true;
        COMPRUEBA(hay, "el inicio no declara la dirección %d", d);
    }
}

// EL TABLERO DICE LA HORA Y CUÁNDO SE SINCRONIZÓ.
//
// Esta prueba existe porque durante meses no lo decía: el aparato tenía la
// hora puesta desde la primera sincronización y la pantalla de inicio seguía
// enseñando "--:--" y "SIN SINCRONIZAR", porque nadie había conectado los
// datos con el tablero. Un hueco marcado es honrado cuando de verdad falta el
// dato; con el dato delante es un fallo.
static n0_tablero_hora_t g_hora_falsa;
static n0_sync_estado_t g_sync_falso;
static n0_err_t tablero_hora_falso(n0_ctx_t *c, n0_tablero_hora_t *out) {
    (void)c;
    *out = g_hora_falsa;
    return N0_OK;
}
static n0_err_t sync_estado_falso(n0_ctx_t *c, n0_sync_estado_t *out) {
    (void)c;
    *out = g_sync_falso;
    return N0_OK;
}

// El tablero de la vista que está en pantalla, o NULL.
static const n0_nodo_t *tablero_de(const n0_vista_t *v, const n0_nodo_t **reloj) {
    const n0_nodo_t *t = NULL;
    if (reloj) *reloj = NULL;
    for (int i = 0; i < v->n; i++) {
        if (v->nodos[i].tipo == N0_NODO_TABLERO) t = &v->nodos[i];
        if (reloj && v->nodos[i].tipo == N0_NODO_RELOJ) *reloj = &v->nodos[i];
    }
    return t;
}

// El clima del tablero. Llega como una entidad más del conjunto —lo escribe la
// Pi, que es la única que puede salir a internet— así que aquí se mete a mano
// como lo metería la sincronización, y se comprueba que el tablero lo lee.
//
// LOS TAMAÑOS SON LA PRUEBA. El servidor escribe el cielo en un byte, los
// grados y la humedad en dos con signo y orden de red, y la hora de la medida
// en ocho. Si alguno cambia a un lado y no al otro, el aparato descarta el
// parte y la pantalla de inicio se queda sin clima sin decir por qué.
static const n0_nodo_t *tiempo_de(const n0_vista_t *v) {
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_TIEMPO) return &v->nodos[i];
    return NULL;
}

static void mete_campo_tiempo(n0_almacen_t *a, uint8_t *buf, size_t cap,
                              n0_entidad_t e, uint64_t lam, uint16_t campo,
                              const uint8_t *val, uint16_t n) {
    n0_op_t op;
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = N0_OP_FIJAR;
    op.autor = 0xC0;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.lamport = lam;
    op.tipo_entidad = 40;
    op.entidad = e;
    op.campo = campo;
    // La versión sube con cada escritura, que es lo que hace la consola de
    // verdad: dejarla fija en 1 haría que reescribir un campo no ganara, y
    // entonces la prueba del bajo cero no probaría nada.
    op.version_campo = lam;
    op.n_valor = n;
    memcpy(op.valor, val, n);
    size_t k = n0_op_codificar(buf, cap, &op);
    n0_almacen_recibir(a, buf, k);
}

// La previsión. EL MISMO VECTOR está en servidor/internal/tiempo/prevision_test.go
// (TestVectorDelAparato): si un lado cambia el formato, falla el otro.
static const uint8_t PREVISION[] = {
    1, 4, 0x51, 0x49, 2, 9, 7, 'G', 'r', 'a', 'n', 'a', 'd', 'a',
    5, 13, 3, 85, 0, 43, 18, 60, 0x01, 0xF5, 0x04, 0x39,
    0, 0, 0xFC, 255, 0, 0, 7, 255, 0x01, 0xF5, 0x04, 0x3A,
    2, 1, 1, 2, 4, 5, 2, 7, 8, 2, 10, 11, 2, 13, 14, 2, 16, 17, 2, 19, 20, 0, 22, 0,
    7, 0xFE, 255};
// Y lo que la acompaña: elaborada el 22 a las 9:03:07 en Granada, los litros solo del primer día,
// y las mitades de los dos. La mañana del 22 ya había pasado.
static const uint8_t DETALLE[] = {1, 0x51, 0x49, 0x6B, 0x2A, 0x2E, 0xBB, 1, 2, 255, 255, 5, 85, 3, 5, 0, 255};

static n0_err_t hora_de_prueba(n0_ctx_t *c, n0_tablero_hora_t *out);
static int64_t g_ahora_s;

static const n0_nodo_t *nodo_de(n0_nodo_tipo_t t, int cual) {
    const n0_vista_t *v = n0_ultima_vista();
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == t && cual-- == 0) return &v->nodos[i];
    return NULL;
}

static bool dice(const n0_nodo_t *n, const char *a, const char *b, const char *c) {
    return n && n->a && n->b && !strcmp(n->a, a) && !strcmp(n->b, b) && (!c || (n->c && !strcmp(n->c, c)));
}

static void test_la_prevision(void) {
    static n0_prevision_t p;
    COMPRUEBA(n0_prevision_leer(PREVISION, sizeof(PREVISION), &p), "no la entiende");
    COMPRUEBA(p.desfase_s == 3600 && p.primer == 20809 && p.n_dias == 2 && p.n_tramos == 9 &&
                  !strcmp(p.ciudad, "Granada"), "la cabecera sale mal");
    const n0_clima_dia_t *d = &p.dias[0];
    COMPRUEBA(d->cielo == N0_FINO_LLUVIA && d->max == 13 && d->min == 3 && d->prob == 85 &&
                  d->litros == 43 && d->viento == 18 && d->humedad == 60 && d->amanece == 501 &&
                  d->anochece == 1081, "el primer día sale mal");
    COMPRUEBA(p.dias[1].min == -4 && p.tramos[8].grados == -2, "bajo cero pierde el signo");
    COMPRUEBA(p.elaborada_s == 0 && p.n_litros == 2 && p.n_mitades == 0, "sin detalle se inventa algo");
    // El detalle, entero o nada: y si es de otra previsión, tampoco.
    static n0_prevision_t con;
    con = p;
    COMPRUEBA(n0_detalle_leer(DETALLE, sizeof(DETALLE), &con), "no entiende el detalle");
    COMPRUEBA(con.elaborada_s == 1797926587 && con.n_litros == 1 && con.n_mitades == 2 &&
                  con.mitades[0][0].cielo == N0_CLIMA_SIN_DATO && con.mitades[0][1].cielo == N0_FINO_LLUVIA &&
                  con.mitades[0][1].prob == 85 && con.mitades[1][0].cielo == N0_FINO_NIEBLA &&
                  con.mitades[1][1].prob == N0_CLIMA_SIN_DATO, "el detalle sale mal");
    for (size_t n = 0; n <= sizeof(DETALLE); n++) {
        uint8_t *justo = malloc(n + 1);
        memcpy(justo, DETALLE, n);
        if (n == sizeof(DETALLE)) justo[2]++;
        con = p;
        COMPRUEBA(!n0_detalle_leer(justo, n, &con) && !memcmp(&con, &p, sizeof(p)), "acepta un detalle de %d bytes", (int)n);
        free(justo);
    }
    static uint8_t pasa[9 + 3 * 4] = {1, 0x51, 0x49, 0, 0, 0, 1, 1, 3};
    COMPRUEBA(!n0_detalle_leer(pasa, sizeof(pasa), &con), "acepta más mitades que días");
    pasa[7] = 3, pasa[8] = 0;
    COMPRUEBA(!n0_detalle_leer(pasa, 9, &con), "acepta más litros que días");
    // Cortada por cualquier sitio, o con algo de más, no es una previsión.
    for (size_t n = 0; n < sizeof(PREVISION); n++) {
        uint8_t *justo = malloc(n + 1);  // en su sitio exacto, para que ASAN vea si se pasa
        memcpy(justo, PREVISION, n);
        COMPRUEBA(!n0_prevision_leer(justo, n, &p) && p.n_dias == 0, "con %d bytes la acepta", (int)n);
        free(justo);
    }
    static uint8_t mas[sizeof(PREVISION) + 1];
    memcpy(mas, PREVISION, sizeof(PREVISION));
    COMPRUEBA(!n0_prevision_leer(mas, sizeof(mas), &p), "acepta un byte de más");

    int dd, mm;
    n0_dia_civil(20809, &dd, &mm);
    COMPRUEBA(dd == 22 && mm == 12 && n0_dia_semana(20809) == 2, "el 22-12-2026 fue martes");
    n0_dia_civil(21243, &dd, &mm);
    COMPRUEBA(dd == 29 && mm == 2, "el bisiesto da %d/%d", dd, mm);
}

static void test_la_app_del_clima(void) {
    static uint8_t log[8192], val_a[8192], buf[512];
    static n0_almacen_t a;
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val_a, sizeof(val_a));
    n0_almacen_activar(&a);
    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.tablero_hora = hora_de_prueba;
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);

    // Las 20:30 del 22, hora de Granada.
    const int64_t MEDIDO = 20809LL * 86400 + 19 * 3600 + 1800;
    g_ahora_s = MEDIDO + 600;
    COMPRUEBA(n0_abrir(&l, "clima", true) == N0_OK, "no se abre sin datos");
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_VACIO, 0), "sin parte tenía que decir que no ha llegado");
    n0_cerrar(&l);

    n0_entidad_t e = {0xC0, 1};
    uint8_t medido[8];
    for (int i = 0; i < 8; i++) medido[i] = (uint8_t)((uint64_t)MEDIDO >> (56 - 8 * i));
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 1, 2, (const uint8_t *)"\0\x09", 2);
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 2, 4, medido, 8);
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 3, 1, (const uint8_t *)"\0", 1);
    // Una Pi sin actualizar: hay medida y no hay semana.
    COMPRUEBA(n0_abrir(&l, "clima", true) == N0_OK, "no se abre sin semana");
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_VACIO, 0), "sin semana tenía que decirlo");
    n0_cerrar(&l);

    mete_campo_tiempo(&a, buf, sizeof(buf), e, 4, 5, PREVISION, sizeof(PREVISION));
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 5, 6, (const uint8_t *)"\0", 1);
    COMPRUEBA(n0_abrir(&l, "clima", true) == N0_OK, "no se abre con todo");
    pintar_la_de_arriba(&l);
    const n0_nodo_t *n = nodo_de(N0_NODO_CLIMA, 0);
    COMPRUEBA(dice(n, "9°", "Despejado", "cielo-luna"), "hoy tenía que ser lo de ahora, de noche");
    COMPRUEBA(n && !strcmp(n->d, "Hoy · Martes 22 dic"), "el título es \"%s\"", n ? n->d : "");
    COMPRUEBA(dice(nodo_de(N0_NODO_TRAMO, 0), "YA", "19°", NULL), "las horas no empiezan ahora");
    COMPRUEBA(dice(nodo_de(N0_NODO_TRAMO, 2), "00 H", "-2°", "cielo-nieve"), "no siguen en mañana");
    COMPRUEBA(dice(nodo_de(N0_NODO_DIA, 1), "MIÉ 23", "0°", "tiempo-sol") ||
                  dice(nodo_de(N0_NODO_DIA, 1), "Mié 23", "0°", "tiempo-sol"), "el miércoles sale mal");

    COMPRUEBA(dice(nodo_de(N0_NODO_KV, 0), "DATOS", "20:30", ""), "no dice de cuándo es la medida");
    COMPRUEBA(dice(nodo_de(N0_NODO_KV, 4), "Cantidad", "4,3 mm", NULL), "los litros de hoy salen mal");

    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CLIMA, 0);
    COMPRUEBA(n && n->sel == 1, "derecha no pasa al día siguiente");
    accion_de_prueba(&l, N0_ACT_DERECHA);  // no hay más: da la vuelta
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CLIMA, 0);
    COMPRUEBA(n && n->sel == 0, "tras el último día no va el primero");
    accion_de_prueba(&l, N0_ACT_ANTERIOR);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CLIMA, 0);
    COMPRUEBA(n && n->sel == 1 && dice(n, "0°", "Despejado", "tiempo-sol"), "mañana sale mal");
    COMPRUEBA(n && !strcmp(n->d, "Mañana · Miércoles 23 dic"), "el título es \"%s\"", n ? n->d : "");
    COMPRUEBA(dice(nodo_de(N0_NODO_TRAMO, 0), "00 H", "-2°", NULL) && !nodo_de(N0_NODO_TRAMO, 1),
              "sin detalle, mañana son las horas que haya");
    COMPRUEBA(dice(nodo_de(N0_NODO_KV, 4), "Cantidad", "0,0 mm", NULL), "sin detalle, los litros son los que vienen");

    // Con el detalle, que es lo que manda una Pi con AEMET.
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 6, 7, DETALLE, sizeof(DETALLE));
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(dice(nodo_de(N0_NODO_KV, 0), "AEMET", "09:03", ""), "no dice quién la hizo ni cuándo");
    COMPRUEBA(dice(nodo_de(N0_NODO_KV, 4), "Cantidad", "4,3 mm", NULL), "los litros de hoy se pierden");
    COMPRUEBA(dice(nodo_de(N0_NODO_TRAMO, 0), "YA", "19°", NULL) && nodo_de(N0_NODO_TRAMO, 0)->modo == 0,
              "hoy, con horas, no salen");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    COMPRUEBA(dice(nodo_de(N0_NODO_KV, 4), "Cantidad", "—", NULL), "unos litros que no se saben no son cero");
    n = nodo_de(N0_NODO_TRAMO, 0);
    COMPRUEBA(dice(n, "Mañana", "Niebla", "cielo-niebla") && n->pagina == 5 && n->modo == 1, "la mañana sale mal");
    n = nodo_de(N0_NODO_TRAMO, 1);
    COMPRUEBA(dice(n, "Tarde", "Despejado", "tiempo-sol") && n->pagina == -1 && !nodo_de(N0_NODO_TRAMO, 2), "la tarde sale mal");

    // Pasa la medianoche con la app abierta: el 22 desaparece.
    g_ahora_s = MEDIDO + 5 * 3600;
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CLIMA, 0);
    COMPRUEBA(n && !strcmp(n->d, "Hoy · Miércoles 23 dic") && !nodo_de(N0_NODO_DIA, 1),
              "a la una el título es \"%s\"", n ? n->d : "");
    COMPRUEBA(dice(nodo_de(N0_NODO_KV, 0), "AEMET", "22 dic", ""), "la de ayer tenía que decir el día");
    COMPRUEBA(dice(nodo_de(N0_NODO_TRAMO, 0), "Mañana", "Niebla", NULL) && nodo_de(N0_NODO_TRAMO, 1), "de hoy quedaban las mitades");
    g_ahora_s = MEDIDO + 17 * 3600;
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(dice(nodo_de(N0_NODO_TRAMO, 0), "Tarde", "Despejado", NULL) && !nodo_de(N0_NODO_TRAMO, 1), "la mañana ya ha pasado");
    // Y sin hora de fiar, hoy es el día de la medida.
    g_ahora_s = 0;
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_DIA, 1), "sin hora tenían que salir los dos días");
    g_ahora_s = MEDIDO + 9 * 86400;
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_VACIO, 0), "pasada la semana tenía que pedir sincronizar");

    // La portada usa el cielo fino, con su noche.
    n0_cerrar(&l);
    g_ahora_s = MEDIDO + 600;
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_TIEMPO, 0);
    COMPRUEBA(dice(n, "9°", "DESPEJADO", "cielo-luna"), "la portada no pone la luna");
    n0_almacen_activar(NULL);
}

// --- Horario ----------------------------------------------------------------
//
// EL MISMO VECTOR está en servidor/internal/horario/horario_test.go (TestVectorDelAparato):
// si un lado cambia el formato, falla el otro. Miércoles: clase; jueves: física. El
// miércoles 30 de diciembre de 2026, además, médico y leer; y el viernes 1, libre.
static const uint8_t HORARIO_SEMANA[] = {
    0x01, 0x00, 0x00, 0x07, 0x00, 0x00, 0x00, 0x00, 0x01, 0x00, 0x00, 0x02, 0x01, 0x02, 0x1c, 0x02,
    0x94, 0x05, 0x06, 0x43, 0x6c, 0x61, 0x73, 0x65, 0x41, 0x75, 0x6c, 0x61, 0x20, 0x33, 0x00, 0x03,
    0x01, 0x02, 0x58, 0x02, 0xd0, 0x07, 0x00, 0x46, 0xc3, 0xad, 0x73, 0x69, 0x63, 0x61, 0x00, 0x04,
    0x00, 0x00, 0x05, 0x00, 0x00, 0x06, 0x00};
static const uint8_t HORARIO_DIAS[] = {
    0x01, 0x51, 0x6a, 0x02, 0x51, 0x51, 0x03, 0x02, 0x1c, 0x02, 0x76, 0x05, 0x06, 0x43, 0x6c, 0x61,
    0x73, 0x65, 0x41, 0x75, 0x6c, 0x61, 0x20, 0x33, 0x02, 0x76, 0x02, 0xbc, 0x07, 0x00, 0x4d, 0xc3,
    0xa9, 0x64, 0x69, 0x63, 0x6f, 0x05, 0x82, 0x05, 0xa0, 0x04, 0x00, 0x4c, 0x65, 0x65, 0x72, 0x51,
    0x53, 0x00};
#define HORARIO_MIE 0x5151

static void test_horario_formato(void) {
    static n0_horario_dia_t d;
    COMPRUEBA(n0_horario_leer(HORARIO_SEMANA, sizeof(HORARIO_SEMANA), 2, &d) && d.n == 1, "falta el miércoles");
    COMPRUEBA(d.b[0].ini == 540 && d.b[0].fin == 660 && !strcmp(d.b[0].titulo, "Clase") &&
                  !strcmp(d.b[0].lugar, "Aula 3"), "la clase sale mal");
    COMPRUEBA(n0_horario_leer(HORARIO_SEMANA, sizeof(HORARIO_SEMANA), 6, &d) && d.n == 0, "el domingo está, vacío");
    COMPRUEBA(!n0_horario_leer(HORARIO_SEMANA, sizeof(HORARIO_SEMANA), 7, &d), "hay un octavo día");
    COMPRUEBA(n0_horario_leer(HORARIO_DIAS, sizeof(HORARIO_DIAS), HORARIO_MIE, &d) && d.n == 3, "faltan cosas hoy");
    COMPRUEBA(d.b[2].fin == 1440 && !strcmp(d.b[1].titulo, "Médico") && !d.b[1].lugar[0], "hoy sale mal");
    COMPRUEBA(n0_horario_leer(HORARIO_DIAS, sizeof(HORARIO_DIAS), HORARIO_MIE + 2, &d) && d.n == 0, "el 1 es libre");
    COMPRUEBA(!n0_horario_leer(HORARIO_DIAS, sizeof(HORARIO_DIAS), HORARIO_MIE + 1, &d), "el 31 es de la semana");
    COMPRUEBA(n0_horario_hasta(HORARIO_DIAS, sizeof(HORARIO_DIAS)) == HORARIO_MIE + 25, "hasta sale mal");

    n0_horario_leer(HORARIO_DIAS, sizeof(HORARIO_DIAS), HORARIO_MIE, &d);
    COMPRUEBA(n0_horario_ahora(&d, 539) == -1 && n0_horario_ahora(&d, 540) == 0 && n0_horario_ahora(&d, 629) == 0 &&
                  n0_horario_ahora(&d, 630) == 1 && n0_horario_ahora(&d, 700) == -1 && n0_horario_ahora(&d, 1439) == 2,
              "ahora falla en los bordes");
    COMPRUEBA(n0_horario_luego(&d, 540) == 1 && n0_horario_luego(&d, 630) == 2 && n0_horario_luego(&d, 1410) == -1,
              "luego falla en los bordes");

    // Cortado por cualquier sitio, o con un byte cambiado, no se lee fuera ni a medias.
    for (size_t n = 0; n < sizeof(HORARIO_DIAS); n++) {
        uint8_t *corto = malloc(n ? n : 1);
        memcpy(corto, HORARIO_DIAS, n);
        COMPRUEBA(!n0_horario_leer(corto, n, HORARIO_MIE, &d) && d.n == 0, "cortado a %d ha valido", (int)n);
        free(corto);
    }
    for (size_t i = 0; i < sizeof(HORARIO_DIAS); i++) {
        uint8_t *roto = malloc(sizeof(HORARIO_DIAS));
        for (int x = 0; x < 256; x++) {
            memcpy(roto, HORARIO_DIAS, sizeof(HORARIO_DIAS));
            roto[i] = (uint8_t)x;
            if (n0_horario_leer(roto, sizeof(HORARIO_DIAS), HORARIO_MIE, &d))
                for (int k = 0; k < d.n; k++)
                    COMPRUEBA(d.b[k].ini < d.b[k].fin && d.b[k].fin <= 1440, "horas imposibles con el byte %d", (int)i);
        }
        free(roto);
    }
}

static void mete_campo_de(n0_almacen_t *a, uint16_t tipo, uint64_t lam, uint16_t campo, const uint8_t *val, uint16_t n) {
    static uint8_t buf[8192];
    static n0_op_t op;
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = N0_OP_FIJAR;
    op.autor = 1;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.lamport = lam;
    op.tipo_entidad = tipo;
    op.entidad = (n0_entidad_t){1, tipo};
    op.campo = campo;
    op.version_campo = lam;
    op.n_valor = n;
    memcpy(op.valor, val, n);
    n0_almacen_recibir(a, buf, n0_op_codificar(buf, sizeof(buf), &op));
}

static void test_horario_app(void) {
    static n0_almacen_t a;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    static uint8_t log[8192], valores[4096];
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&a);
    sv = N0_SERVICIOS_ALMACEN;
    sv.tablero_hora = hora_de_prueba;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);

    // Sin hora y sin horario se dice qué falta, y no se cae.
    g_ahora_s = 0;
    COMPRUEBA(n0_abrir(&l, "horario", true) == N0_OK, "no se abre sin hora");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *n = nodo_de(N0_NODO_VACIO, 0);
    COMPRUEBA(n && !strcmp(n->a, "Sin fecha"),
              "sin hora tenía que decirlo");
    g_ahora_s = (int64_t)HORARIO_MIE * 86400 + 600 * 60;  // las 10:00
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_VACIO, 0) && !nodo_de(N0_NODO_HORARIO, 0), "sin horario tenía que decirlo");
    n0_cerrar(&l);

    mete_campo_de(&a, 70, 1, 1, HORARIO_SEMANA, sizeof(HORARIO_SEMANA));
    mete_campo_de(&a, 70, 2, 2, HORARIO_DIAS, sizeof(HORARIO_DIAS));
    COMPRUEBA(n0_abrir(&l, "horario", true) == N0_OK, "no se abre");
    pintar_la_de_arriba(&l);
    COMPRUEBA(dice(nodo_de(N0_NODO_AHORA, 0), "Clase", "09:00-10:30 · Aula 3", "QUEDAN 30 MIN"), "ahora sale mal");
    COMPRUEBA(nodo_de(N0_NODO_BLOQUE, 2) && !nodo_de(N0_NODO_BLOQUE, 3), "hoy son tres cosas");

    // Avanza sola, sin pulsar nada.
    g_ahora_s += 100 * 60;
    pintar_la_de_arriba(&l);
    COMPRUEBA(dice(nodo_de(N0_NODO_AHORA, 0), "Libre", "Hasta las 23:30", "11 H 50"), "el hueco sale mal");

    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!nodo_de(N0_NODO_AHORA, 0) && dice(nodo_de(N0_NODO_BLOQUE, 0), "Física", "10:00-12:00", ""),
              "mañana es el jueves de la semana tipo");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_VACIO, 0), "el viernes es libre");

    // Antes del lunes de esta semana va el último día que cuenta la Pi, y al revés. Con las
    // semanas igual.
    for (int i = 0; i < 5; i++) accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_HORARIO, 0);
    COMPRUEBA(n && !strcmp(n->a, "Domingo 24 ene"), "el último día es \"%s\"", n ? n->a : "");
    accion_de_prueba(&l, N0_ACT_SIGUIENTE);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_HORARIO, 0);
    COMPRUEBA(n && strstr(n->a, "3 ene"), "tras la última semana va la primera, y es \"%s\"", n ? n->a : "");
    accion_de_prueba(&l, N0_ACT_ANTERIOR);
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_HORARIO, 0);
    COMPRUEBA(n && strstr(n->a, "28 dic"), "tras el último día va el primero, y es \"%s\"", n ? n->a : "");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_SEMANA, 0), "OK tenía que enseñar la semana");
    accion_de_prueba(&l, N0_ACT_ATRAS);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_HORARIO, 0);
    COMPRUEBA(n && !strcmp(n->a, "Hoy · Miércoles 30 dic"), "de la semana se vuelve a hoy, y es \"%s\"", n ? n->a : "");

    // Pasa la medianoche con la app abierta.
    g_ahora_s = (int64_t)(HORARIO_MIE + 1) * 86400 + 60;
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_HORARIO, 0);
    COMPRUEBA(n && !strcmp(n->a, "Hoy · Jueves 31 dic"), "tras las doce el título es \"%s\"", n ? n->a : "");
    n0_cerrar(&l);
    g_ahora_s = 0;
    n0_almacen_activar(NULL);
}

// --- Lo que se repite -------------------------------------------------------------
//
// Los mismos casos que servidor/internal/repetir/repetir_test.go: si el aparato y la Pi no
// echan la misma cuenta, completar algo en los dos deja dos horas distintas.

// La hora de Madrid, sin tablas: cambia el último domingo de marzo y el de octubre, a la
// una de la madrugada UTC.
static int32_t desfase_madrid(int64_t s) {
    int d;
    const int32_t mes = n0_mes_de((int32_t)(s / 86400), &d);
    int64_t cambio[2];
    for (int i = 0; i < 2; i++) {
        const int32_t u = n0_mes_dia(mes / 12 * 12 + (i ? 9 : 2), 31);
        cambio[i] = (int64_t)(u - n0_dia_semana(u)) * 86400 + 3600;
    }
    return s >= cambio[0] && s < cambio[1] ? 7200 : 3600;
}

static int64_t en_madrid(int a, int m, int d, int hh, int mm) {
    const int64_t pared = (int64_t)n0_mes_dia(a * 12 + m - 1, d) * 86400 + hh * 3600 + mm * 60;
    return pared - desfase_madrid(pared - 3600);
}

static void test_repetir(void) {
    static const struct {
        uint8_t modo, dia;
        int c[5], a[5], l[5];
    } CASOS[] = {
        {1, 0, {2026, 12, 24, 9, 0}, {2026, 12, 24, 9, 5}, {2026, 12, 25, 9, 0}},
        {1, 0, {2026, 12, 24, 9, 0}, {2026, 12, 24, 8, 0}, {2026, 12, 25, 9, 0}},   // antes de su hora
        {1, 0, {2026, 12, 20, 9, 0}, {2026, 12, 24, 10, 0}, {2026, 12, 25, 9, 0}},  // olvidado
        {1, 0, {2026, 12, 20, 9, 0}, {2026, 12, 24, 8, 0}, {2026, 12, 24, 9, 0}},
        {1, 0, {2027, 3, 27, 9, 0}, {2027, 3, 27, 9, 1}, {2027, 3, 28, 9, 0}},  // cambia la hora
        {1, 0, {2027, 10, 30, 9, 0}, {2027, 10, 30, 9, 1}, {2027, 10, 31, 9, 0}},
        {2, 0, {2026, 12, 24, 20, 30}, {2026, 12, 24, 21, 0}, {2026, 12, 31, 20, 30}},
        {2, 0, {2026, 10, 22, 20, 30}, {2026, 12, 24, 21, 0}, {2026, 12, 31, 20, 30}},
        {3, 31, {2027, 1, 31, 8, 0}, {2027, 1, 31, 8, 1}, {2027, 2, 28, 8, 0}},
        {3, 31, {2027, 2, 28, 8, 0}, {2027, 2, 28, 8, 1}, {2027, 3, 31, 8, 0}},  // vuelve al 31
        {3, 0, {2026, 12, 5, 8, 0}, {2026, 12, 24, 8, 1}, {2027, 1, 5, 8, 0}},
        {3, 0, {2025, 1, 5, 8, 0}, {2026, 12, 24, 8, 1}, {2027, 1, 5, 8, 0}},
        {3, 29, {2028, 1, 29, 8, 0}, {2028, 1, 29, 8, 1}, {2028, 2, 29, 8, 0}},  // bisiesto
    };
#define EN(x) en_madrid((x)[0], (x)[1], (x)[2], (x)[3], (x)[4])
    for (size_t i = 0; i < sizeof(CASOS) / sizeof(CASOS[0]); i++) {
        const int64_t t = n0_repite_siguiente(CASOS[i].modo, CASOS[i].dia, EN(CASOS[i].c), EN(CASOS[i].a), desfase_madrid);
        COMPRUEBA(t == EN(CASOS[i].l), "el caso %d se va %lld s", (int)i, (long long)(t - EN(CASOS[i].l)));
    }
#undef EN
    COMPRUEBA(n0_repite_siguiente(0, 0, 5, 100, NULL) == 5 && n0_repite_siguiente(9, 0, 5, 100, NULL) == 5,
              "lo que no se repite no se mueve");
    COMPRUEBA(!n0_repite_nombre(0) && !n0_repite_nombre(9) && !strcmp(n0_repite_nombre(2), "cada semana"), "nombres");
    // Con una hora absurda acaba, y pronto.
    n0_repite_siguiente(1, 0, -5000000000, 1798000000, NULL);
    n0_repite_siguiente(3, 77, 0, 1798000000, NULL);
}

static int64_t reloj_de_repetir(void) { return 1798000000; }
static void formato_de_repetir(int64_t t, char *out, int cap) { snprintf(out, (size_t)cap, "%lld", (long long)t); }

static int64_t cuando_de(const n0_almacen_t *a, n0_id_t id) {
    uint16_t n = 0;
    const n0_ent_t *e = n0_fusion_entidad(&a->fus, (n0_entidad_t){id.creador, id.seq});
    const uint8_t *b = e ? n0_ent_valor(&a->fus, e, 4, &n) : NULL;
    int64_t t = 0;
    for (int i = 0; b && i < 8 && n == 8; i++) t = t << 8 | b[i];
    return t;
}

static void test_completar_lo_que_se_repite(void) {
    static n0_almacen_t a;
    static uint8_t log[8192], valores[4096];
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&a);
    n0_almacen_reloj(reloj_de_repetir, NULL);
    n0_almacen_formato_instante(formato_de_repetir);
    const int64_t ERA = 1798000000 - 600;
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)((uint64_t)ERA >> (56 - 8 * i));
    n0_entidad_t e = n0_almacen_crear(&a, 12);
    n0_almacen_fijar(&a, e, 12, 1, "Pastilla", 8);
    n0_almacen_fijar(&a, e, 12, 4, b, 8);
    n0_almacen_fijar(&a, e, 12, 5, "\x01", 1);

    n0_ctx_t c;
    memset(&c, 0, sizeof(c));
    c.capacidades = N0_CAP_STORE;
    const n0_id_t id = {e.creador, e.seq};
    const n0_servicios_t *sv = &N0_SERVICIOS_ALMACEN;
    COMPRUEBA(sv->marcar(&c, 1002u, id, true) == N0_OK && cuando_de(&a, id) == ERA + 86400,
              "al completarlo toca a las %lld", (long long)cuando_de(&a, id));
    void *it = NULL;
    const char *t = NULL, *s = NULL;
    n0_id_t x;
    uint8_t marca = 9;
    char espera[40];
    snprintf(espera, sizeof(espera), "%lld\ncada día", (long long)ERA + 86400);
    COMPRUEBA(sv->lista_abrir(&c, 1002u, &it) == N0_OK && sv->lista_siguiente(&c, it, &t, &s, &x, &marca) == N0_OK,
              "no se puede leer");
    COMPRUEBA(marca == N0_MARCA_NINGUNA && s && !strcmp(s, espera), "sigue pendiente, y dice \"%s\"", s ? s : "");
    sv->lista_cerrar(&c, it);
    // Deshacerlo en su margen le devuelve la hora; desmarcarlo otra vez no hace nada raro.
    sv->marcar(&c, 1002u, id, false);
    COMPRUEBA(cuando_de(&a, id) == ERA, "al deshacer queda en %lld", (long long)cuando_de(&a, id));
    sv->marcar(&c, 1002u, id, false);
    COMPRUEBA(cuando_de(&a, id) == ERA, "deshacer dos veces lo mueve");
    // Sin repetición, se completa como siempre.
    n0_almacen_fijar(&a, e, 12, 5, "", 0);
    sv->marcar(&c, 1002u, id, true);
    uint16_t n = 0;
    const uint8_t *h = n0_ent_valor(&a.fus, n0_fusion_entidad(&a.fus, e), 2, &n);
    COMPRUEBA(cuando_de(&a, id) == ERA && h && n == 1 && h[0] == 1, "sin repetirse tenía que quedar hecho");
    n0_almacen_reloj(NULL, NULL);
    n0_almacen_formato_instante(NULL);
    n0_almacen_activar(NULL);
}

// --- Calendario -------------------------------------------------------------------
//
// EL MISMO VECTOR está en servidor/internal/calendario/calendario_test.go: vacaciones del 28
// al 2, el 30 un examen de 10 a 12 y médico a las 17, y un viaje del 3 a las 18 al 4 a las 12.
static const uint8_t CALENDARIO[] = {
    0x01, 0x51, 0x16, 0x52, 0xbf, 0x51, 0x4f, 0x05, 0xff, 0xff, 0xff, 0xff, 0x10, 0x00, 0x56, 0x61,
    0x63, 0x61, 0x63, 0x69, 0x6f, 0x6e, 0x65, 0x73, 0x20, 0x4d, 0x61, 0x72, 0x74, 0x61, 0x51, 0x51,
    0x00, 0x02, 0x58, 0x02, 0xd0, 0x06, 0x06, 0x45, 0x78, 0x61, 0x6d, 0x65, 0x6e, 0x41, 0x75, 0x6c,
    0x61, 0x20, 0x33, 0x51, 0x51, 0x00, 0x03, 0xfc, 0xff, 0xff, 0x07, 0x00, 0x4d, 0xc3, 0xa9, 0x64,
    0x69, 0x63, 0x6f, 0x51, 0x55, 0x01, 0x04, 0x38, 0x02, 0xd0, 0x05, 0x00, 0x56, 0x69, 0x61, 0x6a,
    0x65};

static void test_calendario_formato(void) {
    // Los meses, contra la otra cuenta de días que tiene el núcleo.
    for (int32_t d = 0; d < 60000; d++) {
        int dd, mm, k;
        n0_dia_civil(d, &dd, &mm);
        const int32_t mes = n0_mes_de(d, &k);
        if (dd != k || mm != mes % 12 + 1 || n0_mes_dia(mes, k) != d || k > n0_mes_largo(mes)) {
            COMPRUEBA(false, "el día %d sale %d del mes %d", (int)d, k, (int)mes);
            break;
        }
    }
    COMPRUEBA(n0_mes_de(HORARIO_MIE, NULL) == 2026 * 12 + 11 && n0_mes_largo(2028 * 12 + 1) == 29, "mes o bisiesto");

    static n0_calendario_t c;
    const int32_t dic = HORARIO_MIE - 29;
    memset(&c, 0, sizeof(c));
    COMPRUEBA(n0_calendario_leer(CALENDARIO, sizeof(CALENDARIO), dic, HORARIO_MIE, &c), "no se lee");
    COMPRUEBA(c.n == 3 && c.total == 3 && !strcmp(c.citas[0].titulo, "Vacaciones Marta") && c.citas[0].ini == N0_CAL_SIN_HORA &&
                  !strcmp(c.citas[1].titulo, "Examen") && !strcmp(c.citas[1].lugar, "Aula 3") && c.citas[1].fin == 720 &&
                  !strcmp(c.citas[2].titulo, "Médico") && c.citas[2].fin == N0_CAL_SIN_HORA, "lo del 30 sale mal");
    COMPRUEBA(!c.cuantas[26] && c.cuantas[27] == 1 && c.cuantas[28] == 1 && c.cuantas[29] == 3 && c.cuantas[30] == 1, "los puntos de diciembre");
    COMPRUEBA(c.siguiente == HORARIO_MIE + 4 && c.desde == 0x5116 && c.ultimo == 0x52bf, "el siguiente o la ventana");
    memset(&c, 0, sizeof(c));
    n0_calendario_leer(CALENDARIO, sizeof(CALENDARIO), dic + 31, HORARIO_MIE + 5, &c);
    COMPRUEBA(c.cuantas[0] == 1 && c.cuantas[1] == 1 && c.cuantas[2] == 1 && c.cuantas[3] == 1 && !c.cuantas[4] && c.n == 1 && !c.siguiente,
              "los puntos de enero");

    // Muchos el mismo día, y desordenados: salen los primeros por hora.
    uint8_t m[200] = {1, 0, 0, 0xff, 0xff};
    size_t w = 5;
    for (int i = 0; i < 10; i++, w += 10) {
        const int h = (i * 7 % 10) * 60;
        const uint8_t e[10] = {0x51, 0x51, 0, (uint8_t)(h >> 8), (uint8_t)h, 0xff, 0xff, 1, 0, (uint8_t)('0' + i * 7 % 10)};
        memcpy(m + w, e, 10);
    }
    memset(&c, 0, sizeof(c));
    n0_calendario_leer(m, w, dic, HORARIO_MIE, &c);
    COMPRUEBA(c.n == N0_CAL_CITAS && c.total == 10 && c.cuantas[29] == 10, "caben %d de %d", (int)c.n, (int)c.total);
    for (int i = 0; i < c.n; i++) COMPRUEBA(c.citas[i].titulo[0] == '0' + i, "en el puesto %d está %s", i, c.citas[i].titulo);

    // Cortado por cualquier sitio o con un byte cambiado, no se lee fuera ni a medias.
    for (size_t n = 0; n < sizeof(CALENDARIO); n++) {
        uint8_t *corto = malloc(n ? n : 1);
        memcpy(corto, CALENDARIO, n);
        memset(&c, 0, sizeof(c));
        if (!n0_calendario_leer(corto, n, dic, HORARIO_MIE, &c)) COMPRUEBA(!c.n && !c.ultimo && !c.cuantas[29], "cortado a %d deja algo", (int)n);
        free(corto);
    }
    for (size_t i = 0; i < sizeof(CALENDARIO); i++) {
        uint8_t *roto = malloc(sizeof(CALENDARIO));
        for (int x = 0; x < 256; x++) {
            memcpy(roto, CALENDARIO, sizeof(CALENDARIO));
            roto[i] = (uint8_t)x;
            memset(&c, 0, sizeof(c));
            n0_calendario_leer(roto, sizeof(CALENDARIO), dic, HORARIO_MIE, &c);
            COMPRUEBA(c.n <= N0_CAL_CITAS && c.n <= c.total, "con el byte %d", (int)i);
        }
        free(roto);
    }
}

static void mete_en(n0_almacen_t *a, uint16_t tipo, uint64_t seq, uint16_t campo, const void *val, uint16_t n) {
    static uint8_t buf[8192];
    static n0_op_t op;
    static uint64_t lam = 100;
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = campo ? N0_OP_FIJAR : N0_OP_CREAR;
    op.autor = 1;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.lamport = op.version_campo = ++lam;
    op.tipo_entidad = tipo;
    op.entidad = (n0_entidad_t){1, seq};
    op.campo = campo;
    op.n_valor = n;
    memcpy(op.valor, val, n);
    n0_almacen_recibir(a, buf, n0_op_codificar(buf, sizeof(buf), &op));
}

// Un recordatorio para el instante `t`.
static void mete_aviso(n0_almacen_t *a, uint32_t seq, const char *txt, int64_t t, uint8_t repite) {
    uint8_t cu[8], hecho = 0;
    for (int i = 0; i < 8; i++) cu[i] = (uint8_t)((uint64_t)t >> (56 - 8 * i));
    mete_en(a, 12, seq, 0, "", 0);
    mete_en(a, 12, seq, 1, txt, (uint16_t)strlen(txt));
    mete_en(a, 12, seq, 2, &hecho, 1);
    mete_en(a, 12, seq, 4, cu, 8);
    mete_en(a, 12, seq, 5, &repite, 1);
}

static void test_avisos_y_alarma(void) {
    static n0_almacen_t a;
    static uint8_t log[8192], valores[4096];
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&a);
    n0_almacen_reloj(NULL, NULL);
    const int64_t hoy = (int64_t)HORARIO_MIE * 86400, NUEVE = hoy + 9 * 3600;
    n0_alarma_estado_t e = {0};
    COMPRUEBA(n0_alarma_faltan_s(&e, hoy) == -1 && n0_alarma_mirar(&e, hoy) == N0_ALARMA_NADA, "sin nada, algo suena");

    mete_aviso(&a, 1, "Dentista", NUEVE, N0_REPITE_NO);
    mete_aviso(&a, 2, "Reciclaje", NUEVE - 14 * 86400, N0_REPITE_SEMANA);
    mete_aviso(&a, 3, "Pastilla", NUEVE - 86400 * 3, N0_REPITE_DIA);
    mete_aviso(&a, 4, "Alquiler", NUEVE + 3600, N0_REPITE_MES);

    // En el calendario, cada uno en su día, y el diario en ninguno.
    static n0_calendario_t c;
    memset(&c, 0, sizeof(c));
    const int32_t dic = HORARIO_MIE - 29;
    COMPRUEBA(n0_almacen_calendario_avisos(dic, HORARIO_MIE, &c), "no hay avisos");
    COMPRUEBA(c.n == 3 && c.citas[0].aviso && !strcmp(c.citas[2].titulo, "Alquiler") && c.citas[2].ini == 600 && c.citas[2].repite == N0_REPITE_MES,
              "el día 30 salen %d", c.n);
    COMPRUEBA(c.avisos[15] == 1 && c.avisos[22] == 1 && c.avisos[29] == 3 && !c.avisos[28] && !c.avisos[30] && !c.cuantas[29], "los aros de diciembre");
    COMPRUEBA(c.siguiente == HORARIO_MIE + 7, "el siguiente es el %d", (int)(c.siguiente - HORARIO_MIE));
    memset(&c, 0, sizeof(c));
    n0_almacen_calendario_avisos(dic + 31 + 31, dic + 31 + 31, &c);
    COMPRUEBA(c.avisos[2] == 1 && c.avisos[27] == 1 && !c.avisos[29], "los aros de febrero");

    // Suenan los tres de las nueve juntos, y no antes.
    COMPRUEBA(n0_alarma_faltan_s(&e, NUEVE - 600) == 600, "faltan %d", (int)n0_alarma_faltan_s(&e, NUEVE - 600));
    COMPRUEBA(n0_alarma_mirar(&e, NUEVE - 1) == N0_ALARMA_NADA && !e.hasta_s, "suena antes de hora");
    COMPRUEBA(n0_alarma_mirar(&e, NUEVE) == N0_ALARMA_SUENA && e.hasta_s == NUEVE, "no suena a su hora");
    static n0_alarma_t q[N0_ALARMAS];
    int total = 0;
    COMPRUEBA(n0_almacen_alarmas(e.vista_s, e.hasta_s, q, N0_ALARMAS, &total) == 3 && total == 3 && !strcmp(q[0].hora, "09:00"), "suenan %d", total);
    COMPRUEBA(n0_almacen_alarmas(e.vista_s, e.hasta_s, q, 2, &total) == 2 && total == 3, "con sitio para dos");
    // Se queda puesta sin volver a sonar, y si llega otra se suma.
    for (int64_t t = NUEVE + 1; t < NUEVE + 3600; t += 20)
        COMPRUEBA(n0_alarma_mirar(&e, t) == N0_ALARMA_NADA && e.hasta_s == NUEVE, "vuelve a sonar a los %d s", (int)(t - NUEVE));
    COMPRUEBA(n0_alarma_mirar(&e, NUEVE + 3600) == N0_ALARMA_SUENA, "la de las diez no se suma");
    COMPRUEBA(n0_almacen_alarmas(e.vista_s, e.hasta_s, q, N0_ALARMAS, &total) == 4 && !strcmp(q[3].hora, "10:00"), "a las diez hay %d", total);
    // La de ayer, que nadie quitó, ya no: apagado puede pasarse días puesta.
    n0_alarma_estado_t d = e;
    COMPRUEBA(n0_alarma_mirar(&d, NUEVE + 86400) == N0_ALARMA_SUENA, "la de mañana no suena");
    COMPRUEBA(n0_almacen_alarmas(d.vista_s, d.hasta_s, q, N0_ALARMAS, &total) == 1 && !strcmp(q[0].texto, "Pastilla"), "se juntan %d de dos días", total);
    n0_alarma_quitar(&e);
    COMPRUEBA(n0_alarma_mirar(&e, NUEVE + 3601) == N0_ALARMA_NADA && !e.hasta_s, "vuelve después de quitarla");
    // Sin marcar, el diario vuelve a sonar mañana.
    COMPRUEBA(n0_alarma_faltan_s(&e, NUEVE + 3601) == 86400 - 3601, "mañana");

    // Lo que pasó hace mucho no suena, y lo de hace un momento sí. Sin corriente, casi nada.
    n0_alarma_estado_t f = {.vista_s = NUEVE - 5 * 86400};
    COMPRUEBA(n0_alarma_mirar(&f, NUEVE + 1200) == N0_ALARMA_NADA, "suena veinte minutos tarde");
    f.vista_s = NUEVE - 5 * 86400;
    COMPRUEBA(n0_alarma_mirar(&f, NUEVE + 600) == N0_ALARMA_SUENA, "no suena diez minutos tarde");
    n0_alarma_estado_t g = {0};
    COMPRUEBA(n0_alarma_mirar(&g, NUEVE + 300) == N0_ALARMA_NADA, "recién encendido suena lo de antes");
    // El reloj, hacia atrás: ni se queda muda ni repite.
    n0_alarma_estado_t h = {.vista_s = NUEVE + 7200};
    COMPRUEBA(n0_alarma_mirar(&h, NUEVE - 60) == N0_ALARMA_NADA && n0_alarma_faltan_s(&h, NUEVE - 60) == 60, "el reloj atrás");

    // Hecho en otro sitio, el cartel se va solo.
    COMPRUEBA(n0_alarma_mirar(&h, NUEVE) == N0_ALARMA_SUENA, "no suena");
    const uint8_t si = 1;
    for (uint32_t k = 1; k <= 3; k++) mete_en(&a, 12, k, 2, &si, 1);
    COMPRUEBA(n0_alarma_mirar(&h, NUEVE + 5) == N0_ALARMA_SE_FUE && !h.hasta_s, "se queda sin nada que decir");

    // Los carteles, en todos los temas y con textos imposibles: no se sale nada del lienzo.
    static uint8_t bits[480 / 8 * 800 + 64];
    memset(q, 0, sizeof(q));
    for (int i = 0; i < N0_ALARMAS; i++) {
        snprintf(q[i].hora, sizeof(q[i].hora), "%02d:59", 10 + i);
        memset(q[i].texto, i % 2 ? 'W' : 'a', sizeof(q[i].texto) - 1);
        for (int k = 9; i % 3 && k < 130; k += 9) q[i].texto[k] = ' ';
    }
    for (int t = 0; t < N0_TEMAS; t++)
        for (int n = 1; n <= N0_ALARMAS; n++) {
            n0_lienzo_t l;
            memset(bits + 48000, 0x5a, 64);
            n0_lienzo_init(&l, bits, 480, 800);
            n0_alarma_cartel(&l, n0_tema(t), q, n, n == N0_ALARMAS ? 40 : n, n % 2 ? "23:59" : NULL);
            for (int k = 0; k < n0_alarma_cuadros(n0_tema(t)); k++) n0_alarma_cuadro(&l, n0_tema(t), k, q, n, n, "23:59");
            for (int k = 0; k < 64; k++) COMPRUEBA(bits[48000 + k] == 0x5a, "el tema %d se sale", t);
        }
}

// EL DIARIO: apuntar, publicar y volver a leerlo.
static int64_t g_diario_s;
static int64_t hora_diario(void) { return g_diario_s; }
static uint32_t g_ms;
static uint32_t ms_falsos(n0_ctx_t *c) { (void)c; return g_ms; }

static void test_diario(void) {
    static n0_almacen_t a;
    static uint8_t log[65536], valores[32768];
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&a);
    n0_almacen_reloj(hora_diario, NULL);
    const int32_t hoy = HORARIO_MIE;  // 30-12-2026
    n0_diario_cargar(NULL, 0, NULL);

    // Sin hora no se sabe a qué día va.
    g_diario_s = 0;
    n0_diario_sumar(N0_DIARIO_PAGINAS, 3);
    n0_diario_terminado("Nada");
    COMPRUEBA(!n0_diario_publicar() && n0_diario_total(N0_DIARIO_PAGINAS) == 0 && a.n == 0, "apunta sin hora");

    g_diario_s = (int64_t)hoy * 86400 + 600;
    n0_diario_sumar(N0_DIARIO_LECTURA_S, 600);
    n0_diario_sumar(N0_DIARIO_LECTURA_S, 65000);
    n0_diario_sumar(N0_DIARIO_COMPRA, 1);
    n0_diario_sumar(N0_DIARIO_COMPRA, -3);
    uint32_t v[7];
    n0_diario_serie(N0_DIARIO_LECTURA_S, hoy - 6, 7, v);
    COMPRUEBA(v[6] == 65535 && v[5] == 0, "no cuenta o da la vuelta: %u", (unsigned)v[6]);
    COMPRUEBA(n0_diario_total(N0_DIARIO_COMPRA) == 0, "baja de cero");
    COMPRUEBA(a.n == 0, "escribe en el registro antes de publicar");
    COMPRUEBA(n0_diario_publicar() && !n0_diario_publicar(), "publica dos veces lo mismo");
    const size_t antes = a.n;
    n0_diario_sumar(N0_DIARIO_PAGINAS, 7);
    n0_diario_publicar();
    COMPRUEBA(a.n > antes && a.n - antes < 200, "un día ocupa %u", (unsigned)(a.n - antes));

    // Los terminados: una vez cada uno, y dentro de tres meses otra.
    n0_diario_terminado("Niebla");
    n0_diario_terminado("Niebla");
    n0_diario_publicar();
    n0_diario_terminado("Niebla");
    COMPRUEBA(n0_diario_total(N0_DIARIO_LIBROS) == 1, "el mismo libro cuenta %u veces", (unsigned)n0_diario_total(N0_DIARIO_LIBROS));
    g_diario_s += 3 * 86400;  // ya es enero
    n0_diario_terminado("Niebla");
    n0_diario_terminado("La Regenta");
    n0_terminado_t t[4];
    COMPRUEBA(n0_diario_terminados(0, t, 4) == 2 && !strcmp(t[0].titulo, "La Regenta") && t[1].dia == hoy, "los terminados");
    COMPRUEBA(n0_diario_terminados(1, t, 4) == 1 && !strcmp(t[0].titulo, "Niebla"), "saltándose uno");
    g_diario_s += 90 * 86400;
    n0_diario_terminado("Niebla");
    COMPRUEBA(n0_diario_total(N0_DIARIO_LIBROS) == 3, "releer no cuenta");
    // Más de los que caben por publicar.
    for (int i = 0; i < 10; i++) {
        char q[8];
        snprintf(q, sizeof(q), "L%d", i);
        n0_diario_terminado(q);
    }
    COMPRUEBA(n0_diario_total(N0_DIARIO_LIBROS) == 13, "se pierden libros: %u", (unsigned)n0_diario_total(N0_DIARIO_LIBROS));

    // Si lo de aquí se pierde, sigue por lo publicado; y lo que vuelve de la NVS es lo mismo.
    g_diario_s = (int64_t)hoy * 86400;
    n0_diario_publicar();
    static n0_diario_datos_t copia;
    copia = n0_diario()->d;
    n0_diario_cargar(NULL, 0, NULL);
    n0_diario_sumar(N0_DIARIO_PAGINAS, 1);
    COMPRUEBA(n0_diario_total(N0_DIARIO_PAGINAS) == 8 && n0_diario_total(N0_DIARIO_LECTURA_S) == 65535, "empieza de cero");
    COMPRUEBA(n0_diario_cargar(&copia, sizeof(copia), NULL) && !n0_diario_cargar(&copia, sizeof(copia) - 1, NULL), "carga lo que no es");
    copia.version = 9;
    COMPRUEBA(!n0_diario_cargar(&copia, sizeof(copia), NULL), "carga otra versión");

    // Más días que filas: los viejos se publican solos, y la racha llega a todos.
    g_diario_s = (int64_t)(hoy + 200) * 86400;
    for (int d = 100; d <= 200; d++) n0_diario_sumar_en(hoy + d, N0_DIARIO_NOTICIAS, 2);
    COMPRUEBA(n0_diario_total(N0_DIARIO_NOTICIAS) == 202, "de 101 días quedan %u", (unsigned)n0_diario_total(N0_DIARIO_NOTICIAS));
    COMPRUEBA(n0_diario_racha(N0_DIARIO_NOTICIAS) == 101 && n0_diario_racha(N0_DIARIO_TARJETAS) == 0, "la racha es de %d", n0_diario_racha(N0_DIARIO_NOTICIAS));
    g_diario_s += 86400;
    COMPRUEBA(n0_diario_racha(N0_DIARIO_NOTICIAS) == 101, "la racha se pierde por la mañana");
    g_diario_s += 86400;
    COMPRUEBA(n0_diario_racha(N0_DIARIO_NOTICIAS) == 0, "la racha no se pierde");

    // Con lo del Pomodoro, la primera vez.
    static n0_pomo_t p;
    n0_pomo_init(&p);
    p.d.dias[0] = (n0_pomo_suma_t){.conc_s = 3000, .dia = (uint16_t)(hoy + 201), .bloques = 2};
    n0_diario_cargar(NULL, 0, &p);
    COMPRUEBA(n0_diario_total(N0_DIARIO_ENFOQUE_S) == 3000 && n0_diario_total(N0_DIARIO_SESIONES) == 2, "no hereda el Pomodoro");
    n0_diario_publicar();
    n0_diario_cargar(NULL, 0, &p);
    COMPRUEBA(n0_diario_total(N0_DIARIO_ENFOQUE_S) == 3000, "lo hereda dos veces");

    // LEER UN LIBRO: el tiempo de cada página, y al final está terminado.
    n0_diario_cargar(NULL, 0, NULL);
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    g_lee_total = hacer_libro();
    g_lee_letra = 1;
    g_lee_marca = 0;
    n0_servicios_t sv = N0_SERVICIOS_ALMACEN;
    sv.libros_n = lee_n;
    sv.libros_info = lee_info;
    sv.libros_texto = lee_texto;
    sv.libros_marcar = lee_marcar;
    sv.libros_letra = lee_letra;
    sv.libros_portada = lee_portada;
    sv.ahora_ms = ms_falsos;
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    n0_registrar_apps(&l);
    COMPRUEBA(n0_abrir(&l, "libros", true) == N0_OK, "no abre");
    n0_apps_fijar_caja(&l, n0_tema(0), 480, 800);
#define PULSA(ac) do { n0_evento_t e_ = {N0_EV_ACCION, (ac), 0, 0}; COMPRUEBA(n0_evento(&l, &e_) == N0_OK, "una tecla falla"); } while (0)
    g_ms = 0xFFFFF000u;  // y que el contador dé la vuelta por medio
    PULSA(N0_ACT_ELEGIR);
    for (int i = 0; i < 4; i++) {
        g_ms += 60000;
        PULSA(N0_ACT_DERECHA);
    }
    g_ms += 1000;
    PULSA(N0_ACT_DERECHA);  // buscando
    g_ms += 3600000;
    PULSA(N0_ACT_IZQUIERDA);  // se quedó abierto
    COMPRUEBA(n0_diario_total(N0_DIARIO_LECTURA_S) == 300 && n0_diario_total(N0_DIARIO_PAGINAS) == 4, "lee %u s y %u páginas",
              (unsigned)n0_diario_total(N0_DIARIO_LECTURA_S), (unsigned)n0_diario_total(N0_DIARIO_PAGINAS));
    COMPRUEBA(n0_diario_total(N0_DIARIO_LIBROS) == 0, "terminado a la mitad");
    for (int i = 0; i < 300; i++) PULSA(N0_ACT_DERECHA);
    COMPRUEBA(n0_diario_total(N0_DIARIO_LIBROS) == 1, "no se termina");
    PULSA(N0_ACT_ATRAS);

    // EL APARTADO DE AJUSTES, recorrido entero en todos los temas, con mucho y con nada.
    for (int i = 0; i < 20; i++) {
        char q[64];
        snprintf(q, sizeof(q), "Un libro con un título larguísimo que no cabe %d", i);
        n0_diario_terminado(q);
        n0_diario_sumar(N0_DIARIO_LECTURA_S, 65535);
        n0_diario_sumar(N0_DIARIO_PREGUNTAS, 9999);
    }
    static uint8_t bits[480 / 8 * 800];
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, bits, 480, 800);
    for (int vez = 0; vez < 3; vez++) {
        if (vez == 1) {
            n0_diario_cargar(NULL, 0, NULL);
            n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
        }
        if (vez == 2) g_diario_s = 0;
        n0_desenrollar(&l);
        COMPRUEBA(n0_abrir(&l, "estadisticas", true) == N0_OK, "no abre las estadísticas");
        n0_apps_fijar_fpp(&l, 9);
        static const uint8_t TECLAS[] = {N0_ACT_ELEGIR, N0_ACT_SIGUIENTE, N0_ACT_SIGUIENTE, N0_ACT_SIGUIENTE, N0_ACT_DERECHA, N0_ACT_IZQUIERDA,
                                         N0_ACT_ANTERIOR, N0_ACT_ELEGIR, N0_ACT_ATRAS, N0_ACT_IZQUIERDA, N0_ACT_ELEGIR, N0_ACT_DERECHA,
                                         N0_ACT_SIGUIENTE, N0_ACT_SIGUIENTE, N0_ACT_IZQUIERDA};
        for (size_t k = 0; k < sizeof(TECLAS); k++) {
            for (int tema = 0; tema < N0_TEMAS; tema++) {
                n0_pintar(&l, &lz, n0_tema(tema));
                COMPRUEBA(n0_vista_validar(n0_ultima_vista()) == N0_VISTA_OK && n0_activa(&l) >= 0, "no se pinta tras %u teclas", (unsigned)k);
            }
            if (vez == 2) break;
            PULSA(TECLAS[k]);
        }
    }
#undef PULSA
    n0_almacen_reloj(NULL, NULL);
    n0_diario_cargar(NULL, 0, NULL);
}

static void test_calendario_app(void) {
    static n0_almacen_t a;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    static uint8_t log[8192], valores[4096];
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&a);
    sv = N0_SERVICIOS_ALMACEN;
    sv.tablero_hora = hora_de_prueba;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);

    g_ahora_s = 0;
    COMPRUEBA(n0_abrir(&l, "calendario", true) == N0_OK, "no se abre sin hora");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_VACIO, 0) && !nodo_de(N0_NODO_CALENDARIO, 0), "sin hora tenía que decirlo");
    // Con hora y sin nada de la Pi es un calendario de pared.
    g_ahora_s = (int64_t)HORARIO_MIE * 86400 + 600 * 60;
    pintar_la_de_arriba(&l);
    const n0_nodo_t *n = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(n && !strcmp(n->a, "Diciembre") && !strcmp(n->b, "2026") && !strcmp(n->c, "Hoy · Miércoles 30 dic") &&
                  strlen(n->d) == 31 && n->pagina == 1 && n->sel == 30 && n->modo == 30, "el mes de hoy sale mal");
    accion_de_prueba(&l, N0_ACT_SIGUIENTE);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(n && !strcmp(n->a, "Enero") && !strcmp(n->b, "2027") && n->sel == 6 && n->modo == 0 && n->pagina == 4, "una semana más");
    n0_cerrar(&l);

    mete_campo_de(&a, 80, 1, 1, CALENDARIO, sizeof(CALENDARIO));
    n0_abrir(&l, "calendario", true);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(n && !strcmp(n->d + 26, "01131"), "los puntos son %s", n ? n->d + 26 : "");
    COMPRUEBA(dice(nodo_de(N0_NODO_CITA, 0), "Vacaciones Marta", "TODO EL DÍA", "") && !strcmp(nodo_de(N0_NODO_CITA, 0)->d, "HASTA 2 ENE"), "las vacaciones");
    COMPRUEBA(dice(nodo_de(N0_NODO_CITA, 1), "Examen", "10:00", "Aula 3") && !strcmp(nodo_de(N0_NODO_CITA, 1)->d, "12:00"), "el examen");
    COMPRUEBA(dice(nodo_de(N0_NODO_CITA, 2), "Médico", "17:00", "") && !nodo_de(N0_NODO_CITA, 2)->d[0], "el médico");
    // OK va al siguiente día con algo, y tras el último vuelve a hoy.
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(dice(nodo_de(N0_NODO_CITA, 0), "Viaje", "18:00", "") && !strcmp(nodo_de(N0_NODO_CITA, 0)->d, "HASTA 4 ENE"), "sale el viaje");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    pintar_la_de_arriba(&l);
    COMPRUEBA(dice(nodo_de(N0_NODO_CITA, 0), "Viaje", "HASTA 12:00", ""), "y acaba");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(n && n->sel == 30 && n->modo == 30, "tras el último se vuelve a hoy");
    // Los topes son los de la Pi.
    for (int i = 0; i < 80; i++) accion_de_prueba(&l, N0_ACT_SIGUIENTE);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(n && !strcmp(n->c, "Viernes 31 dic") && !strcmp(n->b, "2027"), "por delante llega al %s", n ? n->c : "");
    for (int i = 0; i < 80; i++) accion_de_prueba(&l, N0_ACT_ANTERIOR);
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(n && !strcmp(n->c, "Domingo 1 nov") && n->pagina == 6, "por detrás llega al %s", n ? n->c : "");
    // Pasa la medianoche con la app abierta.
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    g_ahora_s += 86400;
    pintar_la_de_arriba(&l);
    n = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(n && !strcmp(n->c, "Hoy · Jueves 31 dic"), "tras las doce el título es %s", n ? n->c : "");
    n0_cerrar(&l);
    g_ahora_s = 0;
    n0_almacen_activar(NULL);
}

static void test_el_tablero_dice_el_tiempo(void) {
    static uint8_t log[8192], val_a[8192], buf[512];
    static n0_almacen_t a;
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val_a, sizeof(val_a));
    n0_almacen_activar(&a);

    n0_entidad_t e = {0xC0, 1};
    // 7°, nublado, 81%, medido a las 1797740000.
    const uint8_t grados[2] = {0x00, 0x07};
    const uint8_t humedad[2] = {0x00, 0x51};
    // Los ocho bytes se arman con desplazamientos y no a mano: un dígito mal
    // puesto en una constante hexadecimal da una fecha plausible y la prueba
    // pasaría diciendo una edad falsa.
    const int64_t MEDIDO = 1797740000;
    uint8_t medido[8];
    for (int i = 0; i < 8; i++) medido[i] = (uint8_t)((uint64_t)MEDIDO >> (56 - 8 * i));
    const uint8_t cielo[1] = {1};  // N0_CIELO_NUBE
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 1, 2, grados, 2);
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 2, 3, humedad, 2);
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 3, 4, medido, 8);

    // Sin el cielo NO hay parte: medio dato de clima es peor que ninguno,
    // porque no hay icono que pintar y el hueco marcado deja de salir.
    n0_tiempo_dato_t tp;
    COMPRUEBA(!n0_almacen_tiempo(&tp), "sin cielo no tendría que haber parte");

    mete_campo_tiempo(&a, buf, sizeof(buf), e, 4, 1, cielo, 1);
    COMPRUEBA(n0_almacen_tiempo(&tp), "con los cuatro campos tendría que haber parte");
    COMPRUEBA(tp.grados == 7, "grados %d, deberían ser 7", (int)tp.grados);
    COMPRUEBA(tp.cielo == N0_CIELO_NUBE, "cielo %d, debería ser nube", (int)tp.cielo);
    COMPRUEBA(tp.humedad == 81, "humedad %d, debería ser 81", (int)tp.humedad);
    COMPRUEBA(tp.medido_s == MEDIDO, "medido %lld y debería ser %lld",
              (long long)tp.medido_s, (long long)MEDIDO);

    // Y ahora el tablero, que es donde se ve.
    static n0_servicios_t sv;
    memset(&sv, 0, sizeof(sv));
    sv.tablero_hora = tablero_hora_falso;
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    n0_lienzo_t lz;
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);

    // Dos horas después de la medida.
    memset(&g_hora_falsa, 0, sizeof(g_hora_falsa));
    g_hora_falsa.sinc_min = -1;
    g_hora_falsa.ahora_s = MEDIDO + 2 * 3600;
    n0_pintar(&l, &lz, n0_tema(0));
    const n0_nodo_t *w = tiempo_de(n0_ultima_vista());
    COMPRUEBA(w && w->a && strcmp(w->a, "7°") == 0,
              "la temperatura pone \"%s\"", (w && w->a) ? w->a : "(nada)");
    // A las dos horas el parte SIGUE SIENDO BUENO, así que no lleva edad:
    // «NUBES · HACE 2 H» cada vez enseña a no leer esa línea, y entonces el día
    // que ponga «HACE 3 DÍAS» tampoco se leerá.
    COMPRUEBA(w && w->b && strcmp(w->b, "NUBES") == 0,
              "el cielo pone \"%s\" y a las dos horas tenía que poner solo NUBES",
              (w && w->b) ? w->b : "(nada)");
    COMPRUEBA(w && w->c && strcmp(w->c, "tiempo-nube") == 0,
              "el icono es \"%s\" y tenía que ser el de nube",
              (w && w->c) ? w->c : "(nada)");

    // A las OCHO sí: la Pi pide el clima cada pocos minutos, así que un parte
    // de más de seis horas no es «un poco viejo», es que no hay red.
    g_hora_falsa.ahora_s = MEDIDO + 8 * 3600;
    n0_pintar(&l, &lz, n0_tema(0));
    w = tiempo_de(n0_ultima_vista());
    COMPRUEBA(w && w->b && strstr(w->b, "NUBES") && strstr(w->b, "HACE 8 H"),
              "con ocho horas pone \"%s\" y tenía que avisar de que es viejo",
              (w && w->b) ? w->b : "(nada)");

    // SIN HORA DE FIAR se enseña el clima pero SIN edad. Una edad calculada con
    // un reloj dudoso sería un número con pinta de cierto, y el aparato declara
    // su reloj dudoso cada vez que se va la corriente.
    g_hora_falsa.ahora_s = 0;
    n0_pintar(&l, &lz, n0_tema(0));
    w = tiempo_de(n0_ultima_vista());
    COMPRUEBA(w && w->a && strcmp(w->a, "7°") == 0, "sin reloj la temperatura sigue");
    COMPRUEBA(w && w->b && strcmp(w->b, "NUBES") == 0,
              "sin reloj el cielo va sin edad y pone \"%s\"", (w && w->b) ? w->b : "(nada)");

    // Una medida EN EL FUTURO es un reloj mal puesto, no una profecía.
    g_hora_falsa.ahora_s = MEDIDO - 3600;
    n0_pintar(&l, &lz, n0_tema(0));
    w = tiempo_de(n0_ultima_vista());
    COMPRUEBA(w && w->b && strcmp(w->b, "NUBES") == 0,
              "con la medida en el futuro pone \"%s\" y no tenía que decir ninguna edad",
              (w && w->b) ? w->b : "(nada)");

    // Cada cielo, su dibujo. Son tres y no uno porque el de la app «clima» es un
    // rótulo —sol y nube a la vez, «aquí se mira el tiempo»— y estos son un
    // dato: qué hace ahora. Mezclarlos sería decir dos cosas a la vez.
    g_hora_falsa.ahora_s = MEDIDO;
    const struct { uint8_t v; const char *ico; } cielos[3] = {
        {0, "tiempo-sol"}, {1, "tiempo-nube"}, {2, "tiempo-lluvia"}};
    for (int i = 0; i < 3; i++) {
        const uint8_t uno_cielo[1] = {cielos[i].v};
        mete_campo_tiempo(&a, buf, sizeof(buf), e, (uint64_t)(10 + i), 1, uno_cielo, 1);
        n0_pintar(&l, &lz, n0_tema(0));
        w = tiempo_de(n0_ultima_vista());
        COMPRUEBA(w && w->c && strcmp(w->c, cielos[i].ico) == 0,
                  "el cielo %d trae el icono \"%s\" y tenía que ser \"%s\"",
                  (int)cielos[i].v, (w && w->c) ? w->c : "(nada)", cielos[i].ico);
    }

    // Bajo cero, con su signo. Es lo que un entero sin signo se come callando.
    const uint8_t menos3[2] = {0xFF, 0xFD};
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 20, 2, menos3, 2);
    COMPRUEBA(n0_almacen_tiempo(&tp) && tp.grados == -3,
              "bajo cero da %d y debería dar -3", (int)tp.grados);

    // Y borrado, no hay parte: el hueco marcado vuelve.
    const uint8_t uno[1] = {1};
    mete_campo_tiempo(&a, buf, sizeof(buf), e, 21, N0_CAMPO_BORRADO, uno, 1);
    COMPRUEBA(!n0_almacen_tiempo(&tp), "un parte borrado no es un parte");

    n0_almacen_activar(NULL);
}

static void test_el_tablero_dice_la_hora_y_la_sincronizacion(void) {
    static n0_servicios_t sv;
    memset(&sv, 0, sizeof(sv));
    sv.tablero_hora = tablero_hora_falso;
    sv.sync_estado = sync_estado_falso;

    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    n0_lienzo_t lz;
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);

    // 1. Con hora y recién sincronizado.
    snprintf(g_hora_falsa.hora, sizeof(g_hora_falsa.hora), "20:32");
    snprintf(g_hora_falsa.fecha, sizeof(g_hora_falsa.fecha), "Sábado, 20 dic 2026");
    g_hora_falsa.sinc_min = 3;
    g_sync_falso = N0_SYNC_AL_DIA;
    n0_pintar(&l, &lz, n0_tema(0));
    const n0_nodo_t *reloj = NULL;
    const n0_nodo_t *t = tablero_de(n0_ultima_vista(), &reloj);
    COMPRUEBA(t && reloj, "el inicio no trae tablero y reloj");
    COMPRUEBA(reloj->a && strcmp(reloj->a, "20:32") == 0,
              "el reloj del tablero pone \"%s\"", reloj->a ? reloj->a : "(nada)");
    COMPRUEBA(reloj->c && strstr(reloj->c, "dic") != NULL,
              "la fecha del tablero pone \"%s\"", reloj->c ? reloj->c : "(nada)");
    COMPRUEBA(t->d && strstr(t->d, "SINCRONIZADO") && strstr(t->d, "3 MIN"),
              "el pie pone \"%s\" y tenía que decir al día y hace 3 min",
              t->d ? t->d : "(nada)");

    // 2. Lo que se veía en el aparato: sincronizado hace un minuto pero el
    //    estado dice NUNCA. El pie se queda en el hueco marcado y NO inventa
    //    un «al día» que nadie ha afirmado.
    g_sync_falso = N0_SYNC_NUNCA;
    n0_pintar(&l, &lz, n0_tema(0));
    t = tablero_de(n0_ultima_vista(), NULL);
    COMPRUEBA(t && t->d == NULL, "con NUNCA el pie tenía que quedar vacío y pone \"%s\"",
              (t && t->d) ? t->d : "(nada)");

    // 3. Fallando: se dice que falla y NO se añade el «hace cuánto», que
    //    hablaría de la última buena y se leería como si acabara de ir bien.
    g_sync_falso = N0_SYNC_FALLANDO;
    n0_pintar(&l, &lz, n0_tema(0));
    t = tablero_de(n0_ultima_vista(), NULL);
    COMPRUEBA(t && t->d && strstr(t->d, "ERROR") && !strstr(t->d, "HACE"),
              "fallando el pie pone \"%s\"", (t && t->d) ? t->d : "(nada)");

    // 4. Las escalas del «hace cuánto». La de días salta a las 48 h para que
    //    nunca salga «HACE 1 DÍAS».
    g_sync_falso = N0_SYNC_AL_DIA;
    const struct { int32_t min; const char *dice; } CASOS[] = {
        {0, "AHORA MISMO"}, {1, "HACE 1 MIN"}, {59, "HACE 59 MIN"},
        {60, "HACE 1 H"},   {47 * 60, "HACE 47 H"}, {48 * 60, "HACE 2 DÍAS"},
    };
    for (size_t i = 0; i < sizeof(CASOS) / sizeof(CASOS[0]); i++) {
        g_hora_falsa.sinc_min = CASOS[i].min;
        n0_pintar(&l, &lz, n0_tema(0));
        t = tablero_de(n0_ultima_vista(), NULL);
        COMPRUEBA(t && t->d && strstr(t->d, CASOS[i].dice),
                  "con %d min el pie pone \"%s\" y esperaba \"%s\"", (int)CASOS[i].min,
                  (t && t->d) ? t->d : "(nada)", CASOS[i].dice);
    }

    // 5. SIN EL SERVICIO todo vuelve a ser hueco marcado. Es lo que pasa en el
    //    navegador, que no tiene reloj de aparato, y tiene que seguir pintando.
    memset(&sv, 0, sizeof(sv));
    n0_lanzador_init(&l, &sv, reloj_falso);
    n0_pintar(&l, &lz, n0_tema(0));
    t = tablero_de(n0_ultima_vista(), &reloj);
    COMPRUEBA(t && reloj && reloj->a == NULL && t->d == NULL,
              "sin servicio el tablero tenía que quedarse sin hora y sin pie");
}

// El dibujo de la pila dice cuánto queda. Antes se pintaba llena en cuanto
// hubiera cualquier lectura, así que un 12% salía con la pila a tope.
static int tinta_de_la_pila(int16_t nivel) {
    n0_vista_t v;
    n0_vista_init(&v);
    int16_t t = n0_tablero(&v, "nitr0S", NULL, "x", NULL);
    n0_tablero_nivel(&v, t, nivel, false);
    n0_rejilla(&v, t, "APLICACIONES", NULL, 0);
    n0_celda(&v, 1, "Compra", "listas", NULL, N0_MARCA_NINGUNA);
    int16_t b = n0_barra(&v, t);
    n0_accion(&v, b, N0_ACT_ELEGIR, "Abrir");
    n0_accion(&v, b, N0_ACT_ATRAS, "Dormir");

    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    n0_lienzo_t l;
    n0_lienzo_init(&l, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    if (n0_render(&l, &v, n0_tema(0)) != N0_VISTA_OK) return -1;
    // La esquina de arriba a la derecha, donde va la caja de la pila. En nitr0S va en blanco
    // sobre la banda negra, así que lo dibujado es lo que no es del color del fondo.
    const int fondo = n0_leer(&l, (int16_t)(l.ancho - 1), 0);
    int tinta = 0;
    for (int16_t y = 0; y < 60; y++)
        for (int16_t x = (int16_t)(l.ancho - 50); x < l.ancho; x++)
            if (n0_leer(&l, x, y) != fondo) tinta++;
    return tinta;
}

static void test_la_pila_dibuja_lo_que_queda(void) {
    int vacia = tinta_de_la_pila(-1);   // sin lectura
    int cero = tinta_de_la_pila(0);
    int media = tinta_de_la_pila(50);
    int llena = tinta_de_la_pila(100);
    COMPRUEBA(vacia > 0, "la caja de la pila no se pintó");
    COMPRUEBA(cero == vacia, "con 0%% tenía que salir la caja sola");
    COMPRUEBA(media > cero, "con 50%% no se pintó ninguna barrita");
    COMPRUEBA(llena > media, "la pila llena tenía que llevar más tinta que media");
    // Y un 5% enseña algo: redondear hacia abajo dejaría la pila vacía con el
    // aparato encendido, que se lee como un dibujo roto.
    COMPRUEBA(tinta_de_la_pila(5) > cero, "con un 5%% la pila sale vacía");
}

// EL MODELO DE MOVIMIENTO, EN UNA SOLA PRUEBA.
//
// No hay teclas de arriba y abajo: hay dos ejes y lo que significan lo pone la
// pantalla. En una lista vertical, derecha BAJA una fila e izquierda SUBE una;
// las dos laterales saltan una página entera. Esto estaba al revés y con el
// aparato en la mano no funcionaba: el dedo que recorre una lista es el pulgar,
// que cae en la fila de abajo, no el de las laterales.
static void test_en_una_lista_derecha_es_bajar(void) {
    const int16_t n = 40, fpp = 10;
    COMPRUEBA(n0_mover_sel(0, n, fpp, N0_ACT_DERECHA, 1) == 1, "derecha no baja una fila");
    COMPRUEBA(n0_mover_sel(5, n, fpp, N0_ACT_IZQUIERDA, 1) == 4, "izquierda no sube una fila");
    COMPRUEBA(n0_mover_sel(0, n, fpp, N0_ACT_SIGUIENTE, 1) == fpp,
              "la lateral derecha no salta una página");
    COMPRUEBA(n0_mover_sel(20, n, fpp, N0_ACT_ANTERIOR, 1) == 20 - fpp,
              "la lateral izquierda no salta una página");
    // DA LA VUELTA por los dos extremos, y con varias pulsaciones juntas cuenta todas.
    COMPRUEBA(n0_mover_sel(n - 1, n, fpp, N0_ACT_DERECHA, 1) == 0, "tras la última no va la primera");
    COMPRUEBA(n0_mover_sel(0, n, fpp, N0_ACT_IZQUIERDA, 1) == n - 1, "antes de la primera no va la última");
    COMPRUEBA(n0_mover_sel(n - 2, n, fpp, N0_ACT_DERECHA, 5) == 3, "cinco pulsaciones no son cinco filas");
    COMPRUEBA(n0_mover_sel(1, n, fpp, N0_ACT_IZQUIERDA, 90) == 31, "muchas pulsaciones se pierden");
    COMPRUEBA(n0_mover_sel(34, n, fpp, N0_ACT_SIGUIENTE, 1) == 4, "tras la última página no va la primera");
    COMPRUEBA(n0_mover_sel(4, n, fpp, N0_ACT_ANTERIOR, 1) == 34, "antes de la primera página no va la última");
    // A una página que no está llena, a su última fila.
    COMPRUEBA(n0_mover_sel(18, 23, fpp, N0_ACT_SIGUIENTE, 1) == 22, "la página a medias");
    COMPRUEBA(n0_mover_sel(8, 23, fpp, N0_ACT_ANTERIOR, 1) == 22, "la página a medias, al revés");
    // Si todo cabe en una página, a sus extremos.
    COMPRUEBA(n0_mover_sel(2, 6, fpp, N0_ACT_SIGUIENTE, 1) == 5 && n0_mover_sel(5, 6, fpp, N0_ACT_SIGUIENTE, 1) == 0 &&
                  n0_mover_sel(2, 6, fpp, N0_ACT_ANTERIOR, 1) == 0 && n0_mover_sel(0, 6, fpp, N0_ACT_ANTERIOR, 1) == 5,
              "con una sola página");
    // Vaya como vaya, nunca se sale.
    static const uint8_t CUATRO[] = {N0_ACT_DERECHA, N0_ACT_IZQUIERDA, N0_ACT_SIGUIENTE, N0_ACT_ANTERIOR};
    bool dentro = true;
    for (int16_t t = 1; t <= 25; t++)
        for (int16_t k = 0; k < t; k++)
            for (int16_t veces = 1; veces <= 30; veces++)
                for (int a = 0; a < 4; a++) {
                    const int16_t s = n0_mover_sel(k, t, 7, CUATRO[a], veces), r = n0_rejilla_mover(k, t, CUATRO[a], veces);
                    dentro = dentro && s >= 0 && s < t && r >= 0 && r < t;
                }
    COMPRUEBA(dentro, "se sale de la lista");
    // El inicio, con trece apps en filas de cuatro.
    COMPRUEBA(n0_rejilla_mover(12, 13, N0_ACT_DERECHA, 1) == 0 && n0_rejilla_mover(0, 13, N0_ACT_IZQUIERDA, 1) == 12, "la rejilla no da la vuelta");
    COMPRUEBA(n0_rejilla_mover(12, 13, N0_ACT_SIGUIENTE, 1) == 0 && n0_rejilla_mover(0, 13, N0_ACT_ANTERIOR, 1) == 12, "sus filas no dan la vuelta");
    COMPRUEBA(n0_rejilla_mover(1, 13, N0_ACT_ANTERIOR, 1) == 12 && n0_rejilla_mover(10, 13, N0_ACT_SIGUIENTE, 1) == 12, "sin celda debajo se cae en la última");
    // Una lista vacía no mueve nada ni se va a un índice negativo.
    COMPRUEBA(n0_mover_sel(0, 0, fpp, N0_ACT_DERECHA, 1) == 0, "una lista vacía se movió");

    // Y EL SALTO GRANDE TIENE QUE SER MÁS GRANDE. Es lo que hace que las dos
    // laterales valgan para algo; si alguien iguala los dos ejes, sobran dos
    // teclas y nadie se entera hasta tenerlo en la mano.
    COMPRUEBA(n0_mover_sel(0, n, fpp, N0_ACT_SIGUIENTE, 1) >
                  n0_mover_sel(0, n, fpp, N0_ACT_DERECHA, 1),
              "la lateral no salta más que la fila de abajo");
}

// --- La pantalla de Wifi -----------------------------------------------------
//
// Es la pantalla que elige la red de casa con seis botones, y la única que
// enciende la radio desde una app. Lo que se comprueba aquí es la COSTURA: que
// pide buscar en vez de buscar ella, que recoge el resultado cuando se le
// vuelve a entregar el evento, que no enseña redes con el wifi apagado y que
// la contraseña que se teclea llega entera al servicio y con el nombre de la
// red que se eligió.
//
// Lo que NO se comprueba aquí es la radio: no hay radio en un ordenador. Eso
// es de red.c y se ve en el aparato.
static bool wf_on;
static int wf_n;
static int wf_buscado;
static char wf_apuntada[N0_WIFI_SSID];
static char wf_ssid_pedido[N0_WIFI_SSID];
static char wf_clave_pedida[80];
static int wf_ultimo;

static const struct { const char *ssid; uint8_t fuerza; bool abierta; } WF_REDES[] = {
    {"CasaDeAitor", 3, false},
    {"Biblioteca", 2, true},
};
#define WF_REDES_N ((int)(sizeof(WF_REDES) / sizeof(WF_REDES[0])))

static void wf_reset(bool encendido) {
    wf_on = encendido;
    wf_n = 0;
    wf_buscado = 0;
    wf_ultimo = 0;
    snprintf(wf_apuntada, sizeof(wf_apuntada), "%s", "CasaDeAitor");
    wf_ssid_pedido[0] = 0;
    wf_clave_pedida[0] = 0;
}

static n0_err_t wf_estado(n0_ctx_t *c, n0_wifi_estado_t *out, char *ssid, int16_t cap) {
    (void)c;
    *out = !wf_on ? N0_WIFI_APAGADO : (wf_apuntada[0] ? N0_WIFI_LISTO : N0_WIFI_SIN_RED);
    if (ssid && cap > 0) snprintf(ssid, (size_t)cap, "%s", wf_on ? wf_apuntada : "");
    return N0_OK;
}
static n0_err_t wf_permitir(n0_ctx_t *c, bool si) {
    (void)c;
    wf_on = si;
    if (!si) wf_n = 0;
    return N0_OK;
}
static n0_err_t wf_buscar(n0_ctx_t *c) {
    (void)c;
    wf_buscado++;
    wf_n = wf_on ? WF_REDES_N : 0;  // instantáneo: aquí no hay radio que esperar
    return N0_OK;
}
static n0_err_t wf_cuantas(n0_ctx_t *c, int *n) {
    (void)c;
    *n = wf_n;
    return N0_OK;
}
static n0_err_t wf_info(n0_ctx_t *c, int i, n0_wifi_red_t *out) {
    (void)c;
    if (i < 0 || i >= wf_n) return N0_ERR_ARG;
    memset(out, 0, sizeof(*out));
    snprintf(out->ssid, sizeof(out->ssid), "%s", WF_REDES[i].ssid);
    out->fuerza = WF_REDES[i].fuerza;
    out->abierta = WF_REDES[i].abierta;
    out->guardada = strcmp(WF_REDES[i].ssid, wf_apuntada) == 0;
    return N0_OK;
}
static n0_err_t wf_conectar(n0_ctx_t *c, const char *ssid, const char *clave) {
    (void)c;
    snprintf(wf_ssid_pedido, sizeof(wf_ssid_pedido), "%s", ssid ? ssid : "");
    snprintf(wf_clave_pedida, sizeof(wf_clave_pedida), "%s", clave ? clave : "");
    wf_ultimo = 1;
    snprintf(wf_apuntada, sizeof(wf_apuntada), "%s", ssid ? ssid : "");
    return N0_OK;
}
static n0_err_t wf_ult(n0_ctx_t *c, int *r) {
    (void)c;
    *r = wf_ultimo;
    return N0_OK;
}

static n0_servicios_t wf_servicios(void) {
    n0_servicios_t sv = N0_SERVICIOS_ALMACEN;
    sv.wifi_estado = wf_estado;
    sv.wifi_permitir = wf_permitir;
    sv.wifi_buscar = wf_buscar;
    sv.wifi_n = wf_cuantas;
    sv.wifi_info = wf_info;
    sv.wifi_conectar = wf_conectar;
    sv.wifi_ultimo = wf_ult;
    return sv;
}

static void wf_accion(n0_lanzador_t *l, n0_accion_t a, uint8_t repeat) {
    n0_evento_t ev = {N0_EV_ACCION, (uint8_t)a, repeat, 0};
    n0_evento(l, &ev);
}

// Abre Ajustes y baja hasta la fila de Wifi.
static void wf_hasta_la_fila(n0_lanzador_t *l, n0_servicios_t *sv, uint8_t *log, size_t log_n,
                             uint8_t *val, size_t val_n, n0_almacen_t *al) {
    n0_almacen_init(al, log, log_n, 0xE1, dueno_prueba, val, val_n);
    n0_almacen_activar(al);
    *sv = wf_servicios();
    n0_lanzador_init(l, sv, NULL);
    n0_registrar_apps(l);
    n0_abrir(l, "estado", true);
    ir_a(l, "Wifi");
}

static int wf_olvidos;
static n0_err_t wf_olvidar(n0_ctx_t *c, const char *ssid) {
    (void)c;
    wf_olvidos++;
    if (strcmp(ssid, wf_apuntada) != 0) return N0_ERR_ARG;
    wf_apuntada[0] = 0;
    return N0_OK;
}

// Olvidar pide mantener dos veces, solo vale en una apuntada, y otra tecla es que no.
static void test_olvidar_una_red(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    wf_n = 0;
    wf_on = true;
    wf_olvidos = 0;
    snprintf(wf_apuntada, sizeof(wf_apuntada), "%s", WF_REDES[1].ssid);
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    sv.wifi_olvidar = wf_olvidar;
    wf_accion(&l, N0_ACT_ELEGIR, 1);  // entra y pide buscar
    wf_accion(&l, N0_ACT_ELEGIR, 1);  // recoge la búsqueda, sobre la primera red
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    COMPRUEBA(wf_olvidos == 0, "olvida una que no está apuntada");
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    COMPRUEBA(wf_olvidos == 0, "olvida sin confirmar");
    wf_accion(&l, N0_ACT_ATRAS, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), WF_REDES[1].ssid) != NULL, "atrás se sale en vez de cancelar");
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    COMPRUEBA(wf_olvidos == 0, "atrás no canceló");
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    COMPRUEBA(wf_olvidos == 1 && !wf_apuntada[0], "no la olvida");
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    COMPRUEBA(wf_olvidos == 1, "la olvida dos veces");
    n0_almacen_activar(NULL);
}

static void test_novedad(void) {
    n0_novedad_t n = {0};
    n0_firmware_t f = {.fecha_s = 200, .tamano = 1000};
    bool g;
    memset(f.hash, 'a', 64);
    COMPRUEBA(n0_nov_estado(&n, NULL, 100) == N0_FW_AL_DIA && !n0_nov_toca_bajar(&n, NULL, 100), "sin anuncio");
    COMPRUEBA(!n0_nov_toca_bajar(&n, &f, 200) && n0_nov_estado(&n, &f, 200) == N0_FW_AL_DIA, "ofrece la misma");
    COMPRUEBA(!n0_nov_toca_bajar(&n, &f, 201), "ofrece una más vieja");
    COMPRUEBA(n0_nov_toca_bajar(&n, &f, 100) && n0_nov_estado(&n, &f, 100) == N0_FW_BAJANDO, "no baja la nueva");
    n.bajado = N0_NOV_BLOQUE;
    COMPRUEBA(n0_nov_toca_bajar(&n, &f, 100) && n.bajado == N0_NOV_BLOQUE, "no sigue por donde iba");
    n.entera = true;
    COMPRUEBA(!n0_nov_toca_bajar(&n, &f, 100) && n0_nov_estado(&n, &f, 100) == N0_FW_LISTA, "no la da por lista");
    n0_firmware_t f2 = f;
    f2.hash[0] = 'b';
    f2.fecha_s = 300;
    COMPRUEBA(n0_nov_toca_bajar(&n, &f2, 100) && n.bajado == 0 && !n.entera, "mezcla dos versiones");

    // La que se cuelga siempre: tres arranques y al cuarto, fuera.
    n = (n0_novedad_t){.entera = true};
    memcpy(n.hash, f.hash, sizeof(n.hash));
    n0_nov_a_prueba(&n, 200);
    for (int i = 0; i < N0_NOV_ARRANQUES; i++)
        COMPRUEBA(!n0_nov_arranca(&n, 200, &g) && g, "se rinde al arranque %d", i + 1);
    COMPRUEBA(n0_nov_arranca(&n, 200, &g) && g, "no se rinde nunca");
    COMPRUEBA(!n0_nov_arranca(&n, 100, &g) && !g, "sigue contando en la anterior");
    COMPRUEBA(n0_nov_estado(&n, &f, 100) == N0_FW_NO_FUE && !n0_nov_toca_bajar(&n, &f, 100), "la vuelve a ofrecer");
    COMPRUEBA(n0_nov_toca_bajar(&n, &f2, 100), "por una mala no baja las demás");
    // La que funciona se queda, y luego puede reiniciarse lo que quiera.
    n0_nov_a_prueba(&n, 300);
    n0_nov_arranca(&n, 300, &g);
    COMPRUEBA(n0_nov_sana(&n) && !n0_nov_sana(&n), "no se la da por buena una vez");
    for (int i = 0; i < 9; i++) COMPRUEBA(!n0_nov_arranca(&n, 300, &g) && !g, "sigue a prueba");
    // Puesta otra por el cable a mitad de la prueba.
    n0_nov_a_prueba(&n, 300);
    COMPRUEBA(!n0_nov_arranca(&n, 400, &g) && g && n.prueba == 0, "culpa a la del cable");
}

static void mete_campo_firmware(n0_almacen_t *a, uint64_t lam, uint16_t campo, const void *val, uint16_t k) {
    static uint8_t buf[512];
    static n0_op_t op;
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = N0_OP_FIJAR;
    op.autor = 0xC0;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.lamport = op.version_campo = lam;
    op.tipo_entidad = 60;
    op.entidad = (n0_entidad_t){0xC0, 1};
    op.campo = campo;
    op.n_valor = k;
    memcpy(op.valor, val, k);
    size_t n = n0_op_codificar(buf, sizeof(buf), &op);
    n0_almacen_recibir(a, buf, n);
}

static void test_anuncio_de_firmware(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t a;
    n0_firmware_t f;
    char h[65] = "";
    n0_almacen_init(&a, log, sizeof(log), 0xD0, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&a);
    COMPRUEBA(!n0_almacen_firmware(&f), "hay firmware sin anuncio");
    memset(h, 'c', 64);
    mete_campo_firmware(&a, 1, 2, "1.0.0+abc", 9);
    mete_campo_firmware(&a, 2, 3, "\0\0\0\0\x65\x53\xf1\0", 8);
    mete_campo_firmware(&a, 3, 4, "\0\x18\x17\x60", 4);
    COMPRUEBA(!n0_almacen_firmware(&f), "sin el hash no hay qué bajar");
    h[5] = '/';
    mete_campo_firmware(&a, 4, 1, h, 64);
    COMPRUEBA(!n0_almacen_firmware(&f), "un hash que no lo es va a parar a una ruta");
    h[5] = 'c';
    mete_campo_firmware(&a, 5, 1, h, 64);
    COMPRUEBA(n0_almacen_firmware(&f) && !strcmp(f.hash, h) && !strcmp(f.version, "1.0.0+abc") &&
              f.fecha_s == 0x6553f100 && f.tamano == 0x181760, "no se lee lo anunciado");
    n0_almacen_activar(NULL);
}

static int sin_red_n;
static n0_err_t sin_red(n0_ctx_t *c) { (void)c; sin_red_n++; return N0_ERR_ESTADO; }

// Sincronizar sin red tres veces seguidas y Ajustes sigue abierto.
static void test_sincronizar_sin_red_no_rompe_ajustes(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    sv.sync_forzar = sin_red;
    ir_a(&l, "Sincronizar");
    for (int i = 0; i < 3; i++) wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(n0_activa(&l) >= 0, "sin red, Ajustes se cierra");
    COMPRUEBA(sin_red_n == 3, "se ha pedido %d veces", sin_red_n);
    n0_almacen_activar(NULL);
}

// --- Ajustes > Versión ---
static n0_fw_t g_fw;
static int fw_nueva, fw_anterior;
static n0_err_t fw_estado_p(n0_ctx_t *c, n0_fw_t *o) { (void)c; *o = g_fw; return N0_OK; }
static n0_err_t fw_poner_p(n0_ctx_t *c, bool ant) {
    (void)c;
    if (ant) fw_anterior++; else fw_nueva++;
    return N0_OK;
}

// --- Ajustes > Temas ---
static int g_ver_p[N0_GUSTO__N];
#define g_tema_p g_ver_p[N0_GUSTO_TEMA]
static int ver_p(n0_ctx_t *c, n0_gusto_t cual, int poner) {
    (void)c;
    if (poner >= 0) g_ver_p[cual] = poner;
    return g_ver_p[cual];
}

static void test_los_temas(void) {
    // Las mismas medidas en todos: una app no se entera de en cuál está.
    const n0_maqueta_t *a = n0_tema(0);
    for (int i = 0; i < N0_TEMAS; i++) {
        const n0_maqueta_t *m = n0_tema(i);
        COMPRUEBA(m->margen_x == a->margen_x && m->margen_y == a->margen_y && m->alto_cabecera == a->alto_cabecera &&
                      m->alto_fila == a->alto_fila && m->alto_barra == a->alto_barra &&
                      m->alto_rotulo == a->alto_rotulo && m->sangria_marca == a->sangria_marca,
                  "%s no mide lo mismo que %s", m->nombre, a->nombre);
        COMPRUEBA(m->f_titulo && m->f_fuerte && m->f_cuerpo && m->f_barra && m->f_valor && m->f_reloj &&
                      m->f_contador, "a %s le falta una letra", m->nombre);
        for (int k = 0; k < i; k++) COMPRUEBA(strcmp(m->nombre, n0_tema(k)->nombre), "dos temas se llaman igual");
        n0_lienzo_t lz;
        static uint8_t bits[N0_PANEL_ANCHO * N0_PANEL_ALTO / 8];
        static n0_vista_t v;
        for (int s = 0; s < n0_n_muestras; s++) {
            n0_muestras[s].construir(&v);
            n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
            COMPRUEBA(n0_render(&lz, &v, m) == N0_VISTA_OK, "%s no pinta %s", m->nombre, n0_muestras[s].nombre);
        }
    }
    // Cada tema tiene su portada, y siempre sale igual: al encender se compara con la que
    // quedó puesta para no parpadear. Apagado y encendiendo no se pueden confundir.
    static uint8_t p0[N0_PANEL_ANCHO * N0_PANEL_ALTO / 8], p1[sizeof(p0)], todas[N0_TEMAS][sizeof(p0)];
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, p0, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_portada(&lz, "1.0", "ENCENDIENDO", NULL);
    for (int i = 0; i < N0_TEMAS; i++) {
        n0_lienzo_init(&lz, p1, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_portada(&lz, "1.0", "ENCENDIENDO", n0_tema(i));
        COMPRUEBA((memcmp(p0, p1, sizeof(p0)) == 0) == (i == 0), "la portada de %s", n0_tema(i)->nombre);
        memcpy(todas[i], p1, sizeof(p1));
        for (int k = 0; k < i; k++)
            COMPRUEBA(memcmp(todas[k], p1, sizeof(p1)), "%s y %s tienen la misma portada", n0_tema(i)->nombre, n0_tema(k)->nombre);
        static uint8_t otra[sizeof(p0)];
        n0_lienzo_init(&lz, otra, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_portada(&lz, "1.0", "ENCENDIENDO", n0_tema(i));
        COMPRUEBA(!memcmp(p1, otra, sizeof(otra)), "la portada de %s no sale dos veces igual", n0_tema(i)->nombre);
        n0_lienzo_init(&lz, otra, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_portada(&lz, "1.0", "APAGADO", n0_tema(i));
        COMPRUEBA(memcmp(p1, otra, sizeof(otra)), "en %s no se sabe si está apagado", n0_tema(i)->nombre);
        n0_portada(&lz, NULL, NULL, n0_tema(i));  // sin nada que decir, no se cae
    }
    // Y las apps también cambian: el mismo árbol, un dibujo por tema.
    static n0_vista_t v7;
    for (int cual = 0; cual < 3; cual++) {
        n0_vista_init(&v7);
        const int16_t p = n0_pantalla(&v7, "Prueba");
        if (cual == 0) n0_mes(&v7, p, "Diciembre", "2026", "Hoy", "0010000000000000000000000000000", 1, 30, 23, 0);
        else if (cual == 1) n0_pomodoro(&v7, p, N0_POMO_V_CORRE, 0, "17", "hasta las 18:05", 680, 25);
        else n0_nota(&v7, p, "66", "Constitución", 66);
        const int16_t b = n0_barra(&v7, p);
        n0_accion(&v7, b, N0_ACT_ATRAS, "Atrás");
        for (int i = 0; i < N0_TEMAS; i++) {
            n0_lienzo_init(&lz, todas[i], N0_PANEL_ANCHO, N0_PANEL_ALTO);
            COMPRUEBA(n0_render(&lz, &v7, n0_tema(i)) == N0_VISTA_OK, "%s no pinta la app %d", n0_tema(i)->nombre, cual);
            for (int k = 0; k < i; k++)
                COMPRUEBA(memcmp(todas[k], todas[i], sizeof(p0)), "la app %d es igual en %s y en %s", cual, n0_tema(i)->nombre, n0_tema(k)->nombre);
        }
    }

    // Los planetas: quietos los 22 minutos que dura la vuelta, a cualquier hora en su sitio.
    n0_lienzo_init(&lz, p0, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_cielo_miniatura(&lz, 274, 66, 3, N0_TINTA);
    n0_lienzo_init(&lz, p1, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    n0_cielo_miniatura(&lz, 274, 66, 4, N0_TINTA);
    COMPRUEBA(memcmp(p0, p1, sizeof(p0)) != 0, "los planetas no se mueven");
    for (uint32_t vuelta = 0; vuelta <= 24 * 60 / N0_CIELO_BUCLE; vuelta++) {
        n0_lienzo_init(&lz, p0, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_cielo_miniatura(&lz, 274, 66, vuelta, N0_TINTA);
        n0_cielo_sistema(&lz, 240, 340, 1150, vuelta, NULL, 0, N0_TINTA);
    }
    COMPRUEBA(n0_tema(-1) == a && n0_tema(N0_TEMAS) == a, "un número que no existe es el de fábrica");

    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    n0_cerrar(&l);
    sv.gusto = ver_p;
    n0_abrir(&l, "estado", true);
    ir_a(&l, "Pantalla");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(en_fila(&l, "Temas"), n0_tema(0)->nombre), "no dice cuál está puesto");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_DERECHA);
    COMPRUEBA(g_tema_p == 0, "moverse ya cambia el tema");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(g_tema_p == 1 && !strcmp(en_fila(&l, n0_tema(1)->nombre), "En uso"), "no lo pone");
    COMPRUEBA(n0_almacen_ajuste(N0_AJUSTE_TEMA) == 1, "el panel no se entera del tema");
    for (int i = 0; i < 2; i++) accion_de_prueba(&l, N0_ACT_IZQUIERDA);  // por arriba, al último
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(g_tema_p == N0_TEMAS - 1, "no da la vuelta");
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(en_fila(&l, "Temas"), n0_tema(N0_TEMAS - 1)->nombre), "Atrás no vuelve al menú");
    // Son más de los que caben: la página que se enseña es siempre la del elegido, y SIG la pasa.
    const int16_t fpp = n0_filas_por_pagina(&n0_maqueta_densa, N0_PANEL_ALTO);
    n0_apps_fijar_fpp(&l, fpp);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    for (int i = 0, sel = N0_TEMAS - 1; i <= N0_TEMAS; i++, sel = (sel + 1) % N0_TEMAS) {
        pintar_la_de_arriba(&l);
        const n0_vista_t *vt = n0_ultima_vista();
        const n0_nodo_t *li = NULL;
        for (int k = 0; k < vt->n && !li; k++)
            if (vt->nodos[k].tipo == N0_NODO_LISTA) li = &vt->nodos[k];
        COMPRUEBA(li && li->sel == sel && li->pagina == sel / fpp && li->paginas == (N0_TEMAS + fpp - 1) / fpp, "el tema %d no se ve", sel);
        accion_de_prueba(&l, N0_ACT_DERECHA);
    }
    accion_de_prueba(&l, N0_ACT_ATRAS);

    // Los widgets: OK pone y quita, dos como mucho, y el tercero se queda el sitio del segundo.
    g_ver_p[N0_GUSTO_INICIO] = N0_TROZO_RECORDATORIOS;
    accion_de_prueba(&l, N0_ACT_DERECHA);
    COMPRUEBA(!strcmp(en_fila(&l, "Widgets de inicio"), "Recordatorios"), "no dice qué widget hay");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    for (int i = 0; i < 2; i++) accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(g_ver_p[N0_GUSTO_INICIO] == 0x21, "el segundo widget no va debajo: %x", (unsigned)g_ver_p[N0_GUSTO_INICIO]);
    COMPRUEBA(!strcmp(en_fila(&l, "Horario"), "Abajo") && !strcmp(en_fila(&l, "Recordatorios"), "Arriba"),
              "no dice dónde va cada uno");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(g_ver_p[N0_GUSTO_INICIO] == 0x31, "el tercero no sustituye al segundo");
    for (int i = 0; i < 2; i++) accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(g_ver_p[N0_GUSTO_INICIO] == 3, "quitar el de arriba no sube al otro");
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(g_ver_p[N0_GUSTO_INICIO] == 0, "«Nada» no los quita todos");
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(en_fila(&l, "Pantalla de apagado"), "Logotipo"), "no dice qué queda al apagar");
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(en_fila(&l, "Pantalla"), n0_tema(N0_TEMAS - 1)->nombre), "Atrás no vuelve a Ajustes");
    n0_cerrar(&l);
    n0_almacen_activar(NULL);
}

// El orden de las apps: el número que se guarda, la pantalla que lo cambia y el inicio.
static void test_el_orden_de_las_apps(void) {
    uint8_t o[N0_MAX_APPS], p[N0_MAX_APPS];
    // Todos los órdenes de siete, cada uno una vez, y vuelven al mismo número.
    for (uint32_t v = 0; v < 5040; v++) {
        n0_orden_leer(v, 7, o);
        unsigned vistas = 0;
        for (int k = 0; k < 7; k++) vistas |= 1u << o[k];
        COMPRUEBA(vistas == 127 && n0_orden_escribir(o, 7) == v, "el orden %u no va y vuelve", (unsigned)v);
        // Con dos apps más, las de antes siguen como estaban y las nuevas van al final.
        n0_orden_leer(v, 9, p);
        COMPRUEBA(!memcmp(o, p, 7) && p[7] == 7 && p[8] == 8, "una app nueva descoloca el orden %u", (unsigned)v);
    }
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    sv = N0_SERVICIOS_ALMACEN;
    sv.gusto = ver_p;
    memset(g_ver_p, 0, sizeof(g_ver_p));
    // El peor, con las dieciséis del revés: va en dos gustos y ninguno se sale de 31 bits.
    n0_ctx_t suelto = {"prueba", N0_CAP_STORE, &sv, NULL, NULL, 0, 0, NULL};
    for (int k = 0; k < N0_MAX_APPS; k++) o[k] = (uint8_t)(N0_MAX_APPS - 1 - k);
    n0_orden_gusto_poner(&suelto, n0_orden_escribir(o, N0_MAX_APPS));
    COMPRUEBA(g_ver_p[N0_GUSTO_ORDEN] > 0 && g_ver_p[N0_GUSTO_ORDEN2] > 0, "el orden del revés no cabe");
    n0_orden_leer(n0_orden_gusto(&suelto), N0_MAX_APPS, p);
    COMPRUEBA(!memcmp(o, p, sizeof(o)), "el orden del revés no vuelve");
    // Un número cualquiera, como el de una memoria estropeada, sigue siendo un orden.
    for (uint32_t v = 1; v; v = v * 5 + 3 > v ? v * 5 + 3 : 0) {
        unsigned vistas = 0;
        g_ver_p[N0_GUSTO_ORDEN] = (int)(v & 0x7FFFFFFF);
        g_ver_p[N0_GUSTO_ORDEN2] = (int)(v * 7 & 0x7FFFFFFF);
        n0_orden_leer(n0_orden_gusto(&suelto), N0_MAX_APPS, o);
        for (int k = 0; k < N0_MAX_APPS; k++) vistas |= 1u << o[k];
        COMPRUEBA(vistas == (1u << N0_MAX_APPS) - 1, "con %u falta alguna", (unsigned)v);
    }

    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);
    memset(g_ver_p, 0, sizeof(g_ver_p));
    n0_lanzador_init(&l, &sv, reloj_falso);
    const int n = n0_registrar_apps(&l);
    int ajustes = 0;
    for (int i = 0; i < n; i++) {
        COMPRUEBA(l.apps[i].app == n0_apps_app(i), "la app %d no es la misma en el registro", i);
        if (!strcmp(l.apps[i].app->id, "estado")) ajustes = i;
    }
    // Se entra por donde se entra: el inicio, Ajustes, Pantalla, Aplicaciones.
    for (int i = 0; i < ajustes; i++) accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    ir_a(&l, "Pantalla");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(en_fila(&l, "Aplicaciones de inicio"), "10"), "no dice cuántas hay");
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    // La primera, dos sitios a la derecha: hasta que no se suelta no se guarda.
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_DERECHA);
    COMPRUEBA(g_ver_p[N0_GUSTO_ORDEN] == 0, "se guarda a medias");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    n0_orden_leer(n0_orden_gusto(&suelto), n, o);
    COMPRUEBA(o[0] == 1 && o[1] == 2 && o[2] == 0 && o[3] == 3, "sale %d %d %d %d", o[0], o[1], o[2], o[3]);
    // Una fila abajo y Atrás: se queda donde estaba, y sigue en la pantalla.
    const int antes = g_ver_p[N0_GUSTO_ORDEN];
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_SIGUIENTE);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(g_ver_p[N0_GUSTO_ORDEN] == antes, "cancelar guarda");
    // Mantener OK la quita: el sitio lo coge la siguiente.
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    COMPRUEBA(g_ver_p[N0_GUSTO_APPS] == 1, "tras cancelar, el cursor no está en la de antes: %x", (unsigned)g_ver_p[N0_GUSTO_APPS]);
    // Ajustes no se quita, y se lleva la primera.
    accion_de_prueba(&l, N0_ACT_SIGUIENTE);
    accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!accion_con_etiqueta(n0_ultima_vista(), "Quitar"), "la prueba no está en Ajustes");
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    COMPRUEBA(g_ver_p[N0_GUSTO_APPS] == 1, "Ajustes se puede quitar");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    for (int i = 0; i < 5; i++) accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(en_fila(&l, "Aplicaciones de inicio"), "9"), "no dice cuántas quedan");
    accion_de_prueba(&l, N0_ACT_ATRAS);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    // En el inicio: el cursor va con Ajustes a su sitio nuevo, y lo que se abre es lo que se ve.
    COMPRUEBA(n0_activa(&l) < 0 && l.sel_inicio == 0, "el cursor se queda en %d", l.sel_inicio);
    static const int VAN[] = {-1, 1, 2, 3};
    for (int i = 1; i < 4; i++) {
        accion_de_prueba(&l, N0_ACT_DERECHA);
        accion_de_prueba(&l, N0_ACT_ELEGIR);
        COMPRUEBA(n0_activa(&l) == VAN[i], "en el sitio %d se abre la %d", i, n0_activa(&l));
        n0_cerrar(&l);
        COMPRUEBA(l.sel_inicio == i, "al cerrar, el cursor salta a %d", l.sel_inicio);
    }
    // Con todas quitadas queda Ajustes, y se puede abrir.
    static uint8_t bits[N0_PANEL_ANCHO * N0_PANEL_ALTO / 8];
    n0_lienzo_t lz;
    g_ver_p[N0_GUSTO_APPS] = 0x7FFFFFFF & ~(3 << 11);
    for (int t = 0; t < N0_TEMAS; t++) {
        n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_pintar(&l, &lz, n0_tema(t));
    }
    l.sel_inicio = 0;
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(n0_activa(&l) == ajustes, "quitándolo todo no se llega a Ajustes");
    n0_cerrar(&l);
    memset(g_ver_p, 0, sizeof(g_ver_p));
    g_ver_p[N0_GUSTO_INICIO] = N0_TROZOS_DE_FABRICA;
    n0_almacen_activar(NULL);
}

// Lo que escribe la Pi en un ajuste: así lo hace servidor/internal/ajustes.
static void pon_desde_el_panel(n0_almacen_t *a, uint64_t cual, uint8_t v) {
    static uint64_t lamport = 100;
    static uint8_t buf[512];
    n0_op_t op;
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.autor = 1;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.tipo_entidad = 30;
    op.entidad = (n0_entidad_t){N0_CREADOR_AJUSTES, cual};
    const n0_ent_t *e = n0_fusion_entidad(&a->fus, op.entidad);
    if (!e) {
        op.kind = N0_OP_CREAR;
        op.lamport = ++lamport;
        n0_almacen_recibir(a, buf, n0_op_codificar(buf, sizeof(buf), &op));
        e = n0_fusion_entidad(&a->fus, op.entidad);
    }
    const n0_campo_t *hay = n0_ent_campo(e, 1);
    op.kind = N0_OP_FIJAR;
    op.lamport = ++lamport;
    op.campo = 1;
    op.version_campo = hay ? hay->version + 1 : 1;
    op.n_valor = 1;
    op.valor[0] = v;
    n0_almacen_recibir(a, buf, n0_op_codificar(buf, sizeof(buf), &op));
}

static void test_lo_que_se_cambia_en_el_panel(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);
    sv = N0_SERVICIOS_ALMACEN;
    sv.gusto = ver_p;
    memset(g_ver_p, 0, sizeof(g_ver_p));
    g_ver_p[N0_GUSTO_SINC] = N0_SINC_DE_FABRICA;
    n0_lanzador_init(&l, &sv, NULL);
    COMPRUEBA(n0_registrar_apps(&l) == n0_apps_n(), "no cargan las apps");
    n0_ctx_t *c = &l.propio;

    // De fábrica no hay nada que contar.
    COMPRUEBA(!n0_compartidos_al_dia(&l) && al.n == 0, "de fábrica se escribe algo");
    // Lo que se cambió aquí antes de que hubiera panel que lo supiera, sí, y una vez.
    g_ver_p[N0_GUSTO_TEMA] = 4;
    g_ver_p[N0_GUSTO_APPS] = 1 << 12 | 1 << 7;  // Notas puesta, Pomodoro quitado
    COMPRUEBA(!n0_compartidos_al_dia(&l), "contarlo no cambia nada en pantalla");
    COMPRUEBA(n0_almacen_ajuste(N0_AJUSTE_TEMA) == 4 && n0_almacen_ajuste(N0_AJUSTE_APP + 12) == 1 &&
                  n0_almacen_ajuste(N0_AJUSTE_APP + 7) == 0 && n0_almacen_ajuste(N0_AJUSTE_APP) == -1,
              "no se cuenta lo que había");
    const size_t antes = al.n;
    n0_compartidos_al_dia(&l);
    COMPRUEBA(al.n == antes, "se cuenta dos veces");

    // Lo del panel llega: el tema, una app puesta —al final— y otra quitada.
    pon_desde_el_panel(&al, N0_AJUSTE_TEMA, 6);
    pon_desde_el_panel(&al, N0_AJUSTE_APP + 11, 1);
    pon_desde_el_panel(&al, N0_AJUSTE_APP, 0);
    COMPRUEBA(n0_compartidos_al_dia(&l), "no dice que ha cambiado");
    uint8_t o[N0_MAX_APPS];
    const int n = n0_inicio_leer(c, o);
    COMPRUEBA(g_ver_p[N0_GUSTO_TEMA] == 6 && n0_inicio_tiene(c, 11) && !n0_inicio_tiene(c, 0) && o[n - 1] == 11,
              "lo del panel no se pone");
    COMPRUEBA(al.n == antes, "ponerlo no es escribirlo otra vez");
    COMPRUEBA(!n0_compartidos_al_dia(&l), "la segunda vez no cambia nada");

    // Cambiado aquí después, manda lo de aquí.
    n0_tema_poner(c, 2);
    n0_inicio_poner(c, 0, true);
    COMPRUEBA(al.n > antes && !n0_compartidos_al_dia(&l) && g_ver_p[N0_GUSTO_TEMA] == 2 && n0_inicio_tiene(c, 0),
              "el panel deshace lo del aparato");
    // Lo que este nitr0S no conoce no hace nada: ni temas, ni apps, ni quitar Ajustes.
    pon_desde_el_panel(&al, N0_AJUSTE_TEMA, 200);
    pon_desde_el_panel(&al, N0_AJUSTE_APP + 6, 0);
    pon_desde_el_panel(&al, N0_AJUSTE_APP + 60, 1);
    COMPRUEBA(!n0_compartidos_al_dia(&l) && g_ver_p[N0_GUSTO_TEMA] == 2 && n0_inicio_tiene(c, 6), "se pone lo que no se conoce");

    // Cuándo se sincroniza solo, de uno en uno; y lo que no vale se queda como estaba.
    pon_desde_el_panel(&al, N0_AJUSTE_SINC + N0_SINC_CASA, 0);
    pon_desde_el_panel(&al, N0_AJUSTE_SINC + N0_SINC_HORA, 30);
    n0_compartidos_al_dia(&l);
    COMPRUEBA((uint32_t)g_ver_p[N0_GUSTO_SINC] == n0_sinc_con(N0_SINC_DE_FABRICA, N0_SINC_CASA, 0), "el plan es %x", g_ver_p[N0_GUSTO_SINC]);
    n0_sinc_fijar(c, N0_SINC_SOLA, 0);
    COMPRUEBA(n0_almacen_ajuste(N0_AJUSTE_SINC + N0_SINC_SOLA) == 0, "no se le cuenta al panel");
    memset(g_ver_p, 0, sizeof(g_ver_p));
    n0_almacen_activar(NULL);
}

// --- La App Store y las que vienen con ella ---------------------------------------

static const n0_nodo_t *hay_nodo(n0_nodo_tipo_t t) {
    const n0_vista_t *v = n0_ultima_vista();
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == t) return &v->nodos[i];
    return NULL;
}

// Lo negro que hay en una captura, en tantos por ciento.
static int32_t negro(const uint8_t *d) {
    int32_t n = 0;
    for (int32_t i = 0; i < N0_CAPTURA_ANCHO * N0_CAPTURA_ALTO; i++) n += d[i / 8] >> (7 - i % 8) & 1;
    return n * 100 / (N0_CAPTURA_ANCHO * N0_CAPTURA_ALTO);
}

static void test_la_app_store(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);
    sv = N0_SERVICIOS_ALMACEN;
    sv.gusto = ver_p;
    memset(g_ver_p, 0, sizeof(g_ver_p));
    n0_lanzador_init(&l, &sv, reloj_falso);
    const int n = n0_registrar_apps(&l);
    // Toda la que se puede quitar se explica entera.
    int con_ficha = 0;
    for (int i = 0; i < n; i++) {
        const n0_app_t *a = n0_apps_app(i);
        const n0_ficha_t *f = a->ficha;
        if (!f) {
            COMPRUEBA(!strcmp(a->id, "estado") || a->en_ajustes, "«%s» no tiene ficha", a->id);
            continue;
        }
        con_ficha++;
        COMPRUEBA(f->categoria < N0_CAT__N && f->subtitulo[0] && f->texto[0] && f->novedades[0] && f->version[0] && f->datos[0],
                  "la ficha de «%s» está a medias", a->id);
        const uint8_t *c = n0_captura(a->id);
        COMPRUEBA(c && negro(c) > 0 && negro(c) < 99, "la captura de «%s» falta o no es una pantalla", a->id);
    }

    COMPRUEBA(n0_abrir(&l, "tienda", true) == N0_OK, "no se abre");
    pintar_la_de_arriba(&l);
    // Salen todas una vez, por páginas, y cada una en su categoría.
    static uint8_t bits[N0_PANEL_ANCHO * N0_PANEL_ALTO / 8];
    n0_lienzo_t lz;
    int salen = 0, obtener = 0;
    for (int k = 0; k < con_ficha; k++) {
        pintar_la_de_arriba(&l);
        const n0_nodo_t *li = hay_nodo(N0_NODO_LISTA);
        int16_t f = li->hijo;
        for (int i = 0; i < li->sel; i++) f = n0_ultima_vista()->nodos[f].hermano;
        const char *id = n0_ultima_vista()->nodos[f].d;
        for (int i = 0; i < n; i++)
            if (n0_apps_app(i)->id == id) salen |= 1 << i;
        if (n0_ultima_vista()->nodos[f].marca != N0_MARCA_HECHO) obtener++;
        accion_de_prueba(&l, N0_ACT_ELEGIR);
        for (int t = 0; t < N0_TEMAS; t++) {
            n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
            n0_pintar(&l, &lz, n0_tema(t));
        }
        const n0_nodo_t *fi = hay_nodo(N0_NODO_FICHA);
        COMPRUEBA(fi && fi->d == id, "la ficha no es la de «%s»", id);
        accion_de_prueba(&l, N0_ACT_ATRAS);
        accion_de_prueba(&l, N0_ACT_DERECHA);
    }
    COMPRUEBA(__builtin_popcount((unsigned)salen) == con_ficha && obtener == 2, "salen %x y se obtienen %d", (unsigned)salen, obtener);

    // Tarjetas es la cuarta: obtenerla la pone la última del inicio, y luego se abre encima.
    // La vuelta entera ha dejado la tienda en la primera.
    pintar_la_de_arriba(&l);
    COMPRUEBA(hay_nodo(N0_NODO_LISTA)->sel == 0 && hay_nodo(N0_NODO_LISTA)->pagina == 0, "tras la última app no va la primera");
    accion_de_prueba(&l, N0_ACT_ANTERIOR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(hay_nodo(N0_NODO_LISTA)->pagina == hay_nodo(N0_NODO_LISTA)->paginas - 1, "antes de la primera página no va la última");
    accion_de_prueba(&l, N0_ACT_SIGUIENTE);
    for (int k = 0; k < 3; k++) accion_de_prueba(&l, N0_ACT_DERECHA);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!strcmp(hay_nodo(N0_NODO_FICHA)->d, "tarjetas"), "la cuarta es «%s»", hay_nodo(N0_NODO_FICHA)->d);
    COMPRUEBA(!accion_con_etiqueta(n0_ultima_vista(), "Quitar"), "se quita lo que no está");
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    COMPRUEBA(g_ver_p[N0_GUSTO_APPS] == 0, "se quita lo que no está");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    n0_ctx_t suelto = {"prueba", N0_CAP_STORE, &sv, NULL, NULL, 0, 0, NULL};
    uint8_t o[N0_MAX_APPS];
    COMPRUEBA(n0_inicio_leer(&suelto, o) == 11 && !strcmp(n0_apps_app(o[10])->id, "tarjetas"), "al obtenerla no sale la última");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(l.apps[n0_activa(&l)].app->id, "tarjetas"), "Abrir no abre");
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(l.apps[n0_activa(&l)].app->id, "tienda"), "al salir no se vuelve a la tienda");
    // Test se quita y vuelve: entonces es la última, y las demás no se han movido.
    for (int k = 0; k < 3; k++) accion_de_prueba(&l, N0_ACT_IZQUIERDA);
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    COMPRUEBA(n0_inicio_leer(&suelto, o) == 10 && o[0] == 1, "Test no se quita");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(n0_inicio_leer(&suelto, o) == 11 && o[10] == 0 && o[0] == 1 && o[1] == 2 && o[9] == 11, "Test no vuelve al final");

    // Si la que se abre encima falla, se dice, y al pulsar se sigue en la tienda.
    l.apps[0].fallos_seguidos = 0;
    static char poca[8];
    void *suya = l.ctx[0].arena;
    const size_t cuanta = l.ctx[0].arena_n;
    l.ctx[0].arena = poca;
    l.ctx[0].arena_n = sizeof(poca);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    COMPRUEBA(l.error_pendiente && !strcmp(l.apps[n0_activa(&l)].app->id, "tienda"), "el fallo se lleva la tienda por delante");
    pintar_la_de_arriba(&l);
    COMPRUEBA(hay_nodo(N0_NODO_ERROR), "no se enseña el fallo");
    accion_de_prueba(&l, N0_ACT_ATRAS);
    pintar_la_de_arriba(&l);
    COMPRUEBA(hay_nodo(N0_NODO_FICHA), "al pulsar no se vuelve a la ficha");
    l.ctx[0].arena = suya;
    l.ctx[0].arena_n = cuanta;
    n0_desenrollar(&l);

    // Con las doce, todo lo que lleva el inicio sigue cabiendo encima del pie.
    g_ver_p[N0_GUSTO_APPS] = 3 << 11;
    for (int t = 0; t < N0_TEMAS; t++)
        for (int w = 0; w < 0x60; w++) {
            g_ver_p[N0_GUSTO_INICIO] = w;
            n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
            n0_pintar(&l, &lz, n0_tema(t));
            COMPRUEBA(!n0_ultima_vista()->desbordado, "el inicio %x no cabe en la vista", (unsigned)w);
        }
    memset(g_ver_p, 0, sizeof(g_ver_p));
    g_ver_p[N0_GUSTO_INICIO] = N0_TROZOS_DE_FABRICA;
    n0_almacen_activar(NULL);
}

static char g_mazo[4096];
static n0_err_t mazo_bytes(n0_ctx_t *c, const char *h, const char **d, size_t *n) {
    (void)c;
    (void)h;
    *d = g_mazo;
    *n = strlen(g_mazo);
    return N0_OK;
}

static void test_tarjetas(void) {
    // Con una sola opción cabe el sitio de las seis; con más, cada una lo suyo.
    char largo[701];
    memset(largo, 'x', 700);
    largo[700] = 0;
    n0_banco_pregunta_t q;
    snprintf(g_mazo, sizeof(g_mazo), "{\"bank_id\":7,\"nombre\":\"M\",\"preguntas\":[{\"question_id\":1,\"enunciado\":\"a\",\"opciones\":[\"%s\"],\"correcta\":0}]}", largo);
    COMPRUEBA(n0_banco_pregunta(g_mazo, strlen(g_mazo), 0, &q) && !q.recortado && !strcmp(q.opciones[0], largo), "el reverso se corta en %d",
              (int)strlen(q.opciones[0]));
    snprintf(g_mazo, sizeof(g_mazo), "{\"bank_id\":7,\"nombre\":\"M\",\"preguntas\":[{\"question_id\":1,\"enunciado\":\"a\",\"opciones\":[\"%s\",\"b\"],\"correcta\":0}]}", largo);
    COMPRUEBA(n0_banco_pregunta(g_mazo, strlen(g_mazo), 0, &q) && q.recortado && strlen(q.opciones[0]) == N0_BANCO_MAX_OPCION - 1 && !strcmp(q.opciones[1], "b"),
              "con dos, la primera se queda en %d y la segunda dice «%s»", (int)strlen(q.opciones[0]), q.opciones[1]);

    snprintf(g_mazo, sizeof(g_mazo), "{\"bank_id\":7,\"nombre\":\"M\",\"preguntas\":["
             "{\"question_id\":1,\"enunciado\":\"uno\",\"opciones\":[\"one\"],\"correcta\":0},"
             "{\"question_id\":2,\"enunciado\":\"dos\",\"opciones\":[\"two\"],\"correcta\":0},"
             "{\"question_id\":3,\"enunciado\":\"tres\",\"opciones\":[\"three\"],\"correcta\":0}]}");
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);
    poner_banco(&al, "De Test", "tai", "1111111111111111111111111111111111111111111111111111111111111111");
    poner_banco(&al, "Inglés", "tarjetas", "2222222222222222222222222222222222222222222222222222222222222222");
    sv = N0_SERVICIOS_ALMACEN;
    sv.banco_bytes = mazo_bytes;
    sv.test_respuesta = respuesta_p;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    g_n_resp = 0;
    g_resp_llena = false;
    COMPRUEBA(n0_abrir(&l, "tarjetas", true) == N0_OK, "no se abre");
    COMPRUEBA(!strcmp(en_fila(&l, "Inglés"), "3 nuevas"), "el mazo dice «%s»", en_fila(&l, "Inglés"));
    COMPRUEBA(!fila_con_texto(n0_ultima_vista(), "De Test"), "salen los bancos de Test");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    // La primera no se sabe: vuelve al final, y vuelve hasta que se sabe.
    char primera[32] = "";
    static const int SABE[] = {0, 1, 1, 0, 1};
    for (int k = 0; k < 5; k++) {
        pintar_la_de_arriba(&l);
        const n0_nodo_t *t = hay_nodo(N0_NODO_TARJETA);
        COMPRUEBA(t && !t->b, "en la vuelta %d no está el anverso", k);
        if (!t) break;
        if (!k) snprintf(primera, sizeof(primera), "%s", t->a);
        COMPRUEBA((k == 0 || k > 2) == !strcmp(t->a, primera), "en la vuelta %d sale «%s»", k, t->a);
        accion_de_prueba(&l, SABE[k] ? N0_ACT_SIGUIENTE : N0_ACT_ANTERIOR);  // sin girar no cuenta
        accion_de_prueba(&l, N0_ACT_ELEGIR);
        pintar_la_de_arriba(&l);
        t = hay_nodo(N0_NODO_TARJETA);
        COMPRUEBA(t && t->b && !strcmp(t->b, !strcmp(t->a, "uno") ? "one" : !strcmp(t->a, "dos") ? "two" : "three"), "el reverso no es el suyo");
        accion_de_prueba(&l, SABE[k] ? N0_ACT_SIGUIENTE : N0_ACT_ANTERIOR);
    }
    pintar_la_de_arriba(&l);
    COMPRUEBA(hay_nodo(N0_NODO_NOTA) && !strcmp(hay_nodo(N0_NODO_NOTA)->a, "66"), "la sesión no acaba en 66");
    COMPRUEBA(g_n_resp == 3, "se apuntan %d y son 3: la segunda vuelta no cuenta", g_n_resp);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(n0_activa(&l) < 0, "no se sale");
    n0_almacen_activar(NULL);
}

static void test_notas(void) {
    static uint8_t log[32768], val[16384];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);
    n0_almacen_formato_instante(formato_de_prueba);
    sv = N0_SERVICIOS_ALMACEN;
    n0_ctx_t suelto = {"prueba", N0_CAP_STORE, &sv, NULL, NULL, 0, 0, NULL};
    // Tres, tocadas en otro orden del que se crearon, y una sin hora. La larga, de varias páginas.
    static char larga[1900];
    snprintf(larga, sizeof(larga), "La larga");
    for (int i = 0; strlen(larga) < 1700; i++) snprintf(larga + strlen(larga), sizeof(larga) - strlen(larga), "\nrenglón número %d", i);
    const struct { const char *t; int64_t tocada; } N[] = {{"La vieja\nalgo", 100}, {larga, 300}, {"Sin hora", 0}, {"La de en medio", 200}};
    for (int i = 0; i < 4; i++) {
        n0_entidad_t e = n0_almacen_crear(&al, 13);
        n0_almacen_fijar(&al, e, 13, 1, N[i].t, (uint16_t)strlen(N[i].t));
        uint8_t b[8];
        for (int k = 0; k < 8; k++) b[k] = (uint8_t)((uint64_t)N[i].tocada >> (56 - 8 * k));
        if (N[i].tocada) n0_almacen_fijar(&al, e, 13, 2, b, 8);
    }
    n0_nota_titulo_t ts[8];
    int n = 8;
    COMPRUEBA(sv.notas(&suelto, ts, &n) == N0_OK && n == 4 && !strcmp(ts[0].titulo, "La larga") && !strcmp(ts[1].titulo, "La de en medio") &&
                  !strcmp(ts[2].titulo, "La vieja") && !strcmp(ts[3].titulo, "Sin hora"), "no salen por orden de tocadas");
    COMPRUEBA(ts[0].cuando[0] && !ts[3].cuando[0], "la hora de las notas");
    n = 2;
    COMPRUEBA(sv.notas(&suelto, ts, &n) == N0_OK && n == 2 && !strcmp(ts[1].titulo, "La de en medio"), "con dos sitios no son las dos últimas");
    char corto[8];
    COMPRUEBA(sv.texto_leer(&suelto, 1007u, ts[0].id, corto, sizeof(corto)) != N0_OK || strlen(corto) < sizeof(corto), "texto_leer se sale");

    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    COMPRUEBA(n0_abrir(&l, "notas", true) == N0_OK, "no se abre");
    n0_apps_fijar_fpp(&l, 8);
    n0_apps_fijar_caja(&l, &n0_maqueta_densa, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    // Se lee entera: las páginas juntas son el texto sin el título.
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    static char junto[2000];
    junto[0] = 0;
    int paginas = 1;
    for (int k = 0; k < paginas; k++) {
        pintar_la_de_arriba(&l);
        const n0_nodo_t *t = hay_nodo(N0_NODO_TEXTO);
        paginas = t->paginas;
        COMPRUEBA(t->pagina == k && (k == 0) == (t->b != NULL), "la página %d dice ser la %d", k, t->pagina);
        snprintf(junto + strlen(junto), sizeof(junto) - strlen(junto), "%s", t->a);
        accion_de_prueba(&l, N0_ACT_SIGUIENTE);
    }
    COMPRUEBA(paginas > 2 && !strcmp(junto, larga + strlen("La larga\n")), "la nota no sale entera en %d páginas", paginas);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    // Una nueva desde el teclado, y se le añade otro renglón.
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ATRAS_LARGO);
    pintar_la_de_arriba(&l);
    COMPRUEBA(hay_nodo(N0_NODO_TEXTO) && !strcmp(hay_nodo(N0_NODO_TEXTO)->b, "A"), "la nueva no se abre con su título");
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    accion_de_prueba(&l, N0_ACT_ATRAS_LARGO);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!strcmp(hay_nodo(N0_NODO_TEXTO)->a, "A"), "lo añadido es «%s»", hay_nodo(N0_NODO_TEXTO)->a);
    n = 8;
    sv.notas(&suelto, ts, &n);
    COMPRUEBA(n == 5, "hay %d", n);
    // Borrar pide confirmación, y Atrás es que no.
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    pintar_la_de_arriba(&l);
    COMPRUEBA(hay_nodo(N0_NODO_TEXTO), "«No» no vuelve a la nota");
    accion_de_prueba(&l, N0_ACT_ELEGIR_LARGO);
    accion_de_prueba(&l, N0_ACT_ELEGIR);
    n = 8;
    sv.notas(&suelto, ts, &n);
    COMPRUEBA(n == 4 && !fila_con_texto(n0_ultima_vista(), "A"), "no se borra: hay %d", n);
    accion_de_prueba(&l, N0_ACT_ATRAS);
    COMPRUEBA(n0_activa(&l) < 0, "no se sale");
    n0_almacen_formato_instante(NULL);
    n0_almacen_activar(NULL);
}

static void test_pantalla_de_version(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    g_fw = (n0_fw_t){.estado = N0_FW_LISTA, .esta = "1.0", .nueva = "1.1", .anterior = "0.9"};
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    n0_cerrar(&l);
    sv.fw_estado = fw_estado_p;
    sv.fw_poner = fw_poner_p;
    n0_abrir(&l, "estado", true);
    ir_a(&l, "Versión");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Versión actual") != NULL, "no abre la pantalla");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(fw_nueva == 0, "la pone sin preguntar");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(fw_nueva == 0, "la pone sin corriente");
    g_fw.corriente = true;
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ATRAS, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(fw_nueva == 0, "atrás no quita la pregunta");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(fw_nueva == 1 && fw_anterior == 0, "la pide %d veces", fw_nueva);
    pintar_la_de_arriba(&l);
    n0_evento_t ev = {N0_EV_DATOS_CAMBIADOS, 0, 0, 0};
    n0_evento(&l, &ev);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *nf = fila_con_texto(n0_ultima_vista(), "Actualización");
    COMPRUEBA(nf && nf->b && !strcmp(nf->b, "Error al instalar"), "no dice que no se pudo");
    ir_a(&l, "Versión anterior");
    for (int i = 0; i < 2; i++) wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(fw_anterior == 1 && fw_nueva == 1, "no vuelve a la anterior");
    n0_evento(&l, &ev);
    // Las notas: primero las de la que hay para ponerse, si se saben, y luego las de dentro.
    char dentro[40];
    snprintf(dentro, sizeof(dentro), "%s · %s", n0_cambios[0].version, n0_cambios[0].fecha);
    for (int sabe = 0; sabe < 2; sabe++) {
        if (sabe) mete_campo_firmware(&al, 9, 5, "· Un cambio.\n· Y otro.", 24);
        ir_a(&l, "Notas de la versión");
        wf_accion(&l, N0_ACT_ELEGIR, 1);
        pintar_la_de_arriba(&l);
        const n0_nodo_t *t = hay_nodo(N0_NODO_TEXTO);
        COMPRUEBA(t && !strcmp(t->b, sabe ? "1.1 · Sin instalar" : dentro), "la primera es «%s»", t ? t->b : "");
        COMPRUEBA(t && !strcmp(t->a, sabe ? "· Un cambio.\n· Y otro." : n0_cambios[0].cambios), "las notas son «%s»", t ? t->a : "");
        wf_accion(&l, N0_ACT_IZQUIERDA, 1);
        pintar_la_de_arriba(&l);
        COMPRUEBA(!strncmp(hay_nodo(N0_NODO_TEXTO)->b, "0.9.0 ", 6), "antes de la primera va «%s»", hay_nodo(N0_NODO_TEXTO)->b);
        wf_accion(&l, N0_ACT_ATRAS, 1);
        pintar_la_de_arriba(&l);
        COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Notas de la versión"), "atrás no vuelve a Versión");
    }
    // Cada una cabe en su página, en todos los temas: no hay una segunda.
    for (int k = 0; k < n0_cambios_n; k++)
        for (int t = 0; t < N0_TEMAS; t++)
            COMPRUEBA(strlen(n0_cambios[k].cambios) < N0_FIRMWARE_NOTAS &&
                      n0_texto_pagina(n0_tema(t), N0_PANEL_ANCHO, N0_PANEL_ALTO, dentro, n0_cambios[k].cambios) == strlen(n0_cambios[k].cambios),
                      "las notas de la %s no caben con el tema %d", n0_cambios[k].version, t);
    // Sin nada nuevo no hay nada que elegir.
    g_fw = (n0_fw_t){.estado = N0_FW_AL_DIA, .corriente = true, .esta = "1.0"};
    n0_evento(&l, &ev);
    ir_a(&l, "Versión actual");
    for (int i = 0; i < 3; i++) wf_accion(&l, N0_ACT_ELEGIR, 1);
    ir_a(&l, "Actualización");
    for (int i = 0; i < 3; i++) wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(fw_anterior == 1 && fw_nueva == 1, "pone algo que no hay");
    wf_accion(&l, N0_ACT_ATRAS, 1);
    COMPRUEBA(n0_activa(&l) >= 0, "atrás cierra Ajustes entero");
    n0_almacen_activar(NULL);
}

// LO QUE SE TECLEA EN LA COMPRA SE GUARDA, y esta prueba existe porque el
// autor dijo el 20-12-2026 que no: *«cuando añado un ítem desde el aparato no
// se guarda, mantengo pulsado para guardar y vuelve a la pantalla de inicio»*.
//
// Las dos mitades de esa frase son la misma avería. Mantener atrás es
// «Guardar» según la barra del teclado, pero el lanzador se quedaba con atrás
// y atrás-largo para cerrar la app ANTES de dárselos a nadie, así que lo
// escrito se iba con la app. Se arregló con el gancho retiene_atras (e632816),
// y esto es lo que lo sostiene de punta a punta: por el lanzador, por la app y
// hasta el almacén.
static void tecleado_se_guarda_en(const char *app_id) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    n0_lanzador_t l;
    n0_servicios_t sv = N0_SERVICIOS_ALMACEN;

    n0_almacen_init(&al, log, sizeof(log), 0xC0, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    COMPRUEBA(n0_abrir(&l, app_id, true) == N0_OK, "no abre «%s»", app_id);

    // Mantener «elegir» abre el teclado, que es como se añade.
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    pintar_la_de_arriba(&l);
    bool hay_teclado = false;
    const n0_vista_t *v = n0_ultima_vista();
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_ENTRADA) hay_teclado = true;
    COMPRUEBA(hay_teclado, "mantener elegir en «%s» tenía que abrir el teclado", app_id);

    // «ab»: la primera celda y la segunda. Sale «Ab» porque un artículo es
    // prosa y la entrada pone sola la mayúscula inicial.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);

    // Y mantener atrás, que es lo que la barra llama «Guardar».
    wf_accion(&l, N0_ACT_ATRAS_LARGO, 1);
    // En Tareas sale su ficha, por si lleva fecha: atrás la guarda sin ella.
    if (!strcmp(app_id, "tareas")) wf_accion(&l, N0_ACT_ATRAS, 1);

    COMPRUEBA(n0_activa(&l) >= 0, "guardar cerró «%s»; tenía que quedarse en la lista", app_id);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Ab") != NULL,
              "en «%s» se tecleó «ab» y se mantuvo atrás para guardar, y no está en la lista",
              app_id);

    n0_almacen_activar(NULL);
}

static void test_lo_tecleado_se_guarda(void) {
    tecleado_se_guarda_en("listas");
    tecleado_se_guarda_en("tareas");
}

// --- Completados, y el margen para arrepentirse -----------------------------
//
// Pedido por el autor el 20-12-2026: *«cuando marque algo como hecho debería
// irse a otra lista que sea completados... que cuando se complete haya un
// retardo de 5 segundos por si lo he marcado sin querer»*.
//
// Lo que se comprueba aquí no es que la pantalla se vea bonita, es la cadena
// entera de consecuencias: que marcar escriba EN EL ACTO —el dato no espera
// cinco segundos en memoria—, que la fila siga saliendo mientras dure el
// margen, que la misma tecla lo deshaga, que al cumplirse el plazo desaparezca
// de la lista y aparezca en la otra, y que desde la otra se pueda devolver.
static int mg_pedidos;
static uint32_t mg_ms;

static n0_err_t mg_avisar_en(n0_ctx_t *c, uint32_t ms) {
    (void)c;
    mg_pedidos++;
    mg_ms = ms;
    return N0_OK;
}

static void mg_accion(n0_lanzador_t *l, n0_accion_t a) {
    n0_evento_t ev = {N0_EV_ACCION, (uint8_t)a, 1, 0};
    n0_evento(l, &ev);
}

static void mg_plazo(n0_lanzador_t *l) {
    n0_evento_t ev = {N0_EV_PLAZO, 0, 0, 0};
    n0_evento(l, &ev);
}

static void test_lo_marcado_se_va_a_completados_tras_su_margen(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    n0_lanzador_t l;
    n0_servicios_t sv = N0_SERVICIOS_ALMACEN;
    sv.avisar_en = mg_avisar_en;
    mg_pedidos = 0;
    mg_ms = 0;

    n0_almacen_init(&al, log, sizeof(log), 0xC1, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);

    n0_ctx_t sembrador = {"prueba", N0_CAP_STORE, &sv, NULL, NULL, 0, 0, NULL};
    COMPRUEBA(sv.crear(&sembrador, 1001u, "Leche", NULL) == N0_OK, "no se pudo sembrar");
    COMPRUEBA(sv.crear(&sembrador, 1001u, "Pan", NULL) == N0_OK, "no se pudo sembrar");

    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    COMPRUEBA(n0_abrir(&l, "listas", true) == N0_OK, "no abre la compra");

    // 1. Marcar escribe YA, y la fila se queda a la vista durante su margen.
    mg_accion(&l, N0_ACT_ELEGIR);
    COMPRUEBA(mg_pedidos == 1, "marcar tenía que pedir un plazo, pidió %d", mg_pedidos);
    COMPRUEBA(mg_ms == N0_MARGEN_HECHO_MS, "el margen se pidió de %u ms", (unsigned)mg_ms);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *f = fila_con_texto(n0_ultima_vista(), "Leche");
    COMPRUEBA(f != NULL, "dentro de su margen la fila tiene que seguir en la lista");
    COMPRUEBA(f && f->marca == N0_MARCA_HECHO, "y tiene que verse marcada, que es lo que es");
    COMPRUEBA(accion_con_etiqueta(n0_ultima_vista(), "Deshacer") != NULL,
              "durante el margen la barra tiene que ofrecer deshacerlo");

    // 2. La misma tecla lo deshace.
    mg_accion(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    f = fila_con_texto(n0_ultima_vista(), "Leche");
    COMPRUEBA(f && f->marca != N0_MARCA_HECHO, "deshacer tenía que quitarle la marca");

    // 3. Marcar y dejar correr el plazo: se va de la lista.
    mg_accion(&l, N0_ACT_ELEGIR);
    mg_plazo(&l);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Leche") == NULL,
              "cumplido el margen, lo hecho ya no está en la lista");
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Pan") != NULL,
              "y lo que no se marcó tiene que seguir donde estaba");

    // 4. Está en Completados, y se llega manteniendo atrás.
    mg_accion(&l, N0_ACT_ATRAS_LARGO);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Leche") != NULL,
              "lo completado tiene que estar en Completados");
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Pan") == NULL,
              "y lo pendiente no puede estar en las dos listas a la vez");

    // 5. Desde allí se devuelve a la lista.
    COMPRUEBA(accion_con_etiqueta(n0_ultima_vista(), "Restaurar") != NULL,
              "en Completados elegir tiene que devolver a la lista");
    mg_accion(&l, N0_ACT_ELEGIR);
    mg_accion(&l, N0_ACT_ATRAS_LARGO);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Leche") != NULL,
              "lo devuelto tiene que volver a la lista de pendientes");

    // 6. Y atrás a secas sale de la app, se esté en la lista que se esté. Es
    //    el invariante del brief, y aquí es donde se podría haber roto.
    mg_accion(&l, N0_ACT_ATRAS_LARGO);  // a Completados
    mg_accion(&l, N0_ACT_ATRAS);
    COMPRUEBA(n0_activa(&l) < 0, "desde Completados, atrás tiene que sacar de la app");

    n0_almacen_activar(NULL);
}

// Sin servicio de plazo no hay margen, y lo marcado se va en el acto. Es el
// caso del navegador y del simulador, y tiene que seguir siendo usable: lo que
// no puede pasar es que la fila se quede puesta para siempre fingiendo una
// cuenta atrás que nadie lleva.
static void test_sin_plazo_lo_marcado_se_va_en_el_acto(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    n0_lanzador_t l;
    n0_servicios_t sv = N0_SERVICIOS_ALMACEN;  // sin avisar_en

    n0_almacen_init(&al, log, sizeof(log), 0xC2, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);
    n0_ctx_t sembrador = {"prueba", N0_CAP_STORE, &sv, NULL, NULL, 0, 0, NULL};
    sv.crear(&sembrador, 1001u, "Leche", NULL);

    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    n0_abrir(&l, "listas", true);
    mg_accion(&l, N0_ACT_ELEGIR);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Leche") == NULL,
              "sin plazo que avise, lo marcado se va en el acto y no se queda colgado");
    mg_accion(&l, N0_ACT_ATRAS_LARGO);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Leche") != NULL,
              "y se recupera desde Completados, que es donde fue");

    n0_almacen_activar(NULL);
}

static void test_el_wifi_pide_buscar_y_recoge_el_resultado(void) {
    static uint8_t log[4096], val[4096];
    static n0_almacen_t al;
    n0_lanzador_t l;
    n0_servicios_t sv;
    wf_reset(true);
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);

    // La fila de Wifi existe en Ajustes y dice a qué red va el aparato.
    pintar_la_de_arriba(&l);
    const n0_nodo_t *f = fila_con_texto(n0_ultima_vista(), "Wifi");
    COMPRUEBA(f != NULL, "Ajustes no enseña la fila de Wifi");
    COMPRUEBA(f && f->b && strcmp(f->b, "CasaDeAitor") == 0,
              "la fila de Wifi no dice la red apuntada, dice «%s»", f && f->b ? f->b : "(nada)");

    // Entrar PIDE buscar. No busca: buscar tarda segundos y un manejador de
    // evento tiene cincuenta milisegundos.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(wf_buscado == 1, "entrar en Wifi tenía que pedir buscar una vez, y pidió %d",
              wf_buscado);
    pintar_la_de_arriba(&l);
    bool ocupado = false;
    const n0_vista_t *v = n0_ultima_vista();
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_OCUPADO) ocupado = true;
    COMPRUEBA(ocupado, "mientras se busca hay que decir que se está buscando");
    COMPRUEBA(fila_con_texto(v, "CasaDeAitor") == NULL,
              "no puede haber redes en la pantalla antes de haber buscado");

    // El MISMO evento se vuelve a entregar cuando la búsqueda acaba, que es lo
    // que hace el bucle del aparato. Ahora sí salen las redes.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(wf_buscado == 1, "recoger el resultado volvió a pedir buscar");
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    COMPRUEBA(fila_con_texto(v, "CasaDeAitor") != NULL, "no sale la red que se oyó");
    COMPRUEBA(fila_con_texto(v, "Biblioteca") != NULL, "no sale la segunda red");
    const n0_nodo_t *ap = fila_con_texto(v, "CasaDeAitor");
    COMPRUEBA(ap && ap->b && strstr(ap->b, "Guardada") != NULL,
              "la red apuntada no se distingue de las demás");
    const n0_nodo_t *ab = fila_con_texto(v, "Biblioteca");
    COMPRUEBA(ab && ab->b && strstr(ab->b, "Abierta") != NULL,
              "una red abierta tiene que decirlo: lo que se mande por ahí lo lee cualquiera");

    n0_almacen_activar(NULL);
}

static void test_la_clave_tecleada_llega_entera_con_su_red(void) {
    static uint8_t log[4096], val[4096];
    static n0_almacen_t al;
    n0_lanzador_t l;
    n0_servicios_t sv;
    wf_reset(true);
    snprintf(wf_apuntada, sizeof(wf_apuntada), "%s", "");  // todavía sin red
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    wf_accion(&l, N0_ACT_ELEGIR, 1);  // entra y pide buscar
    wf_accion(&l, N0_ACT_ELEGIR, 1);  // recoge

    // El cursor queda en la primera red. Elegirla abre el teclado, porque
    // pide contraseña.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    const n0_vista_t *v = n0_ultima_vista();
    const n0_nodo_t *ent = NULL;
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_ENTRADA) ent = &v->nodos[i];
    COMPRUEBA(ent != NULL, "elegir una red con clave tenía que abrir el teclado");
    COMPRUEBA(ent && ent->marca == 0,
              "el teclado de una contraseña tiene que ser el de las mayúsculas, no el de las tildes");
    COMPRUEBA(wf_ssid_pedido[0] == 0, "no se puede conectar antes de escribir la clave");

    // Se escribe «AbC» con la rejilla: mantener la «a» da «A» en un campo de
    // contraseña, elegir la «b» da «b», mantener la «c» da «C».
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);                 // celda 0: A
    wf_accion(&l, N0_ACT_DERECHA, 1);                      // celda 1
    wf_accion(&l, N0_ACT_ELEGIR, 1);                       // b
    wf_accion(&l, N0_ACT_DERECHA, 1);                      // celda 2
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);                 // C
    wf_accion(&l, N0_ACT_ATRAS_LARGO, 1);                  // guardar y conectar

    COMPRUEBA(strcmp(wf_ssid_pedido, "CasaDeAitor") == 0,
              "se pidió conectar a «%s» y no a la red elegida", wf_ssid_pedido);
    COMPRUEBA(strcmp(wf_clave_pedida, "AbC") == 0,
              "la clave llegó como «%s» y se tecleó «AbC»", wf_clave_pedida);

    // Y al volver, la pantalla lo dice. El evento se reentrega igual que con
    // la búsqueda.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *b = fila_con_texto(n0_ultima_vista(), "Buscar redes");
    COMPRUEBA(b && b->b && strstr(b->b, "Conectado") != NULL,
              "después de entrar hay que decirlo; dice «%s»", b && b->b ? b->b : "(nada)");

    n0_almacen_activar(NULL);
}

static void test_el_wifi_apagado_no_ensena_redes(void) {
    static uint8_t log[4096], val[4096];
    static n0_almacen_t al;
    n0_lanzador_t l;
    n0_servicios_t sv;
    wf_reset(false);
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    wf_accion(&l, N0_ACT_ELEGIR, 1);  // entra

    COMPRUEBA(wf_buscado == 0, "con el wifi apagado no se puede encender la radio a buscar");
    pintar_la_de_arriba(&l);
    const n0_vista_t *v = n0_ultima_vista();
    const n0_nodo_t *w = fila_con_texto(v, "Wifi");
    COMPRUEBA(w && w->b && strcmp(w->b, "Desactivado") == 0,
              "la pantalla no dice que el wifi está apagado");
    COMPRUEBA(fila_con_texto(v, "Buscar redes") == NULL,
              "con el wifi apagado no se enseña «buscar redes»: no hay con qué");

    // Encenderlo desde ahí busca en el mismo gesto: es a lo que se entró.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(wf_on, "elegir el interruptor no encendió el wifi");
    COMPRUEBA(wf_buscado == 1, "encender el wifi tenía que buscar, y buscó %d veces", wf_buscado);

    n0_almacen_activar(NULL);
}

// NINGUNA APP PUEDE QUEDARSE CON «ATRÁS» PARA SIEMPRE.
//
// Desde el 20-12-2026 una app puede retener atrás mientras tenga un campo de
// texto abierto (retiene_atras, en app.h): sin eso, borrar una letra cerraba
// la app y tiraba lo escrito. Pero «siempre hay vuelta atrás» es del brief y
// no puede depender de que cada app lo haga bien, así que lo comprueba esto
// desde fuera: se abren TODAS las apps, se les da atrás unas cuantas veces y
// al final hay que estar en la pantalla de inicio.
//
// Unas cuantas y no una: el teclado se queda con la primera —borrando— y
// suelta en cuanto el campo está vacío, y el editor de teclas se queda con la
// suya para guardar. Lo que no puede pasar es que no suelte NUNCA.
static void test_nadie_se_queda_con_atras_para_siempre(void) {
    static uint8_t log[4096], val[4096];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xE2, dueno_prueba, val, sizeof(val));
    n0_almacen_activar(&al);

    n0_lanzador_t l;
    n0_lanzador_init(&l, &N0_SERVICIOS_ALMACEN, NULL);
    int n = n0_registrar_apps(&l);
    COMPRUEBA(n > 0, "no se cargó ninguna app");

    for (int i = 0; i < l.n_apps; i++) {
        const char *id = l.apps[i].app->id;
        if (n0_abrir(&l, id, true) != N0_OK) continue;
        // Se intenta dejar la app en su estado más pegajoso: un teclado
        // abierto se consigue manteniendo elegir, que es como se escribe en
        // todas las que escriben.
        n0_evento_t largo = {N0_EV_ACCION, N0_ACT_ELEGIR_LARGO, 1, 0};
        n0_evento(&l, &largo);
        for (int k = 0; k < 6; k++) {
            n0_evento_t atras = {N0_EV_ACCION, (uint8_t)(k % 2 ? N0_ACT_ATRAS_LARGO : N0_ACT_ATRAS),
                                 1, 0};
            n0_evento(&l, &atras);
            if (n0_activa(&l) < 0) break;
        }
        COMPRUEBA(n0_activa(&l) < 0, "«%s» no suelta atrás ni a la sexta: se queda encerrado",
                  id);
        n0_desenrollar(&l);
    }
    n0_almacen_activar(NULL);
}

// --- Las sugerencias del teclado ----------------------------------------------

static int tr_puesto;
static int tr_gusto(n0_ctx_t *c, n0_gusto_t g, int poner) {
    (void)c;
    if (g != N0_GUSTO_TECLADO) return g == N0_GUSTO_INICIO ? 1 : 0;
    if (poner >= 0) tr_puesto = poner;
    return tr_puesto;
}
static void tr_abrir(n0_entrada_t *e, const char *inicial, int16_t tope) {
    static n0_servicios_t sv;
    static n0_ctx_t c = {"prueba", N0_CAP_STORE, &sv, NULL, NULL, 0, 0, NULL};
    sv.gusto = tr_gusto;
    n0_entrada_abrir(&c, e, "x", inicial, tope);
}

// Lleva el cursor a una celda por el camino más corto y la elige. Devuelve las pulsaciones, o -1
// si no se puede llegar.
static int tr_a(n0_entrada_t *e, int celda, uint8_t con) {
    static const uint8_t D[4] = {N0_ACT_ANTERIOR, N0_ACT_SIGUIENTE, N0_ACT_IZQUIERDA, N0_ACT_DERECHA};
    enum { TODAS = N0_TECLADO_CELDAS + N0_PAL_OPCIONES };
    int de[TODAS], cola[TODAS], n = 1;
    uint8_t con_que[TODAS] = {0}, camino[TODAS];
    memset(de, -1, sizeof(de));
    cola[0] = e->celda;
    de[e->celda] = e->celda;
    const int16_t sale = e->celda;
    for (int i = 0; i < n && de[celda] < 0; i++)
        for (int d = 0; d < 4; d++) {
            e->celda = (int16_t)cola[i];
            escribe_en(e, D[d]);
            const int va = e->celda;
            if (de[va] >= 0) continue;
            de[va] = cola[i];
            con_que[va] = D[d];
            cola[n++] = va;
        }
    e->celda = sale;
    if (de[celda] < 0) return -1;
    int k = 0;
    for (int x = celda; x != sale; x = de[x]) camino[k++] = con_que[x];
    for (int i = k - 1; i >= 0; i--) escribe_en(e, camino[i]);
    if (e->celda != celda) return -1;
    escribe_en(e, con);
    return k + 1;
}

static int tr_letra(n0_entrada_t *e, char c) {
    for (int i = 0; i < N0_TECLADO_CELDAS; i++)
        if (n0_teclado_celda((int16_t)i)->car[0] == c) return tr_a(e, i, N0_ACT_ELEGIR);
    return -1;
}

// Escribe como lo haría alguien: letra a letra, sin tildes ni eñes, y la palabra en cuanto sale.
// La primera de la frase puede ir en mayúscula. Devuelve cuánto ha costado, o -1.
static int tr_escribir(n0_entrada_t *e, const char *frase) {
    int n = 0;
    while (*frase) {
        const size_t k = strcspn(frase, " ");
        char w[N0_PAL_MAX];
        memcpy(w, frase, k);
        w[k] = 0;
        frase += k + (frase[k] != 0);
        bool puesta = false;
        for (const char *p = w; !puesta;) {
            for (int i = 0; i < e->nop && !puesta; i++)
                if (!strcmp(e->op[i], w)) {
                    const int va = tr_a(e, N0_TECLADO_CELDAS + i, N0_ACT_ELEGIR);
                    if (va < 0) return -1;
                    n += va;
                    puesta = true;
                }
            if (puesta) break;
            if (!*p) {
                n += tr_letra(e, ' ');
                break;
            }
            // Á es C3 81; la eñe, C3 B1.
            char c = (char)(*p | 0x20);
            if ((unsigned char)*p == 0xC3) {
                const char *q = strchr("\xA1" "a\xA9" "e\xAD" "i\xB3" "o\xBA" "u\xB1n", p[1]);
                if (!q) return -1;
                c = q[1];
                p++;
            }
            p++;
            const int va = tr_letra(e, c);
            if (va < 0) return -1;
            n += va;
        }
    }
    return n;
}

// Qué franja ha cambiado. De esto depende que no quede nada viejo en el cristal, así que lo que
// se comprueba es que la franja envuelve SIEMPRE todo lo distinto.
static void test_ventana(void) {
    static uint8_t b[N0_VENTANA_COLS * N0_PANEL_ALTO], antes[sizeof(b)];
    n0_firmas_t f = {0};
    int16_t x, w;
    memset(b, 0xFF, sizeof(b));
    COMPRUEBA(!n0_firmas_iguales(&f, b), "a cero no se sabe qué hay");
    COMPRUEBA(n0_ventana(&f, b, &x, &w) == N0_CAMBIO_ANCHO && x == 0 && w == N0_PANEL_ANCHO, "la primera vez, entera");
    COMPRUEBA(n0_ventana(&f, b, &x, &w) == N0_CAMBIO_NADA, "lo mismo no se pinta");
    uint32_t azar = 1;
    for (int vez = 0; vez < 400; vez++) {
        memcpy(antes, b, sizeof(b));
        const int puntos = vez % 5;
        for (int k = 0; k < puntos; k++) {
            azar = azar * 1664525u + 1013904223u;
            b[(azar >> 8) % sizeof(b)] ^= (uint8_t)(1u << (azar >> 29));
        }
        int c0 = N0_VENTANA_COLS, c1 = -1;
        for (size_t i = 0; i < sizeof(b); i++)
            if (b[i] != antes[i]) {
                const int c = (int)(i % N0_VENTANA_COLS);
                if (c < c0) c0 = c;
                if (c > c1) c1 = c;
            }
        const n0_cambio_t k = n0_ventana(&f, b, &x, &w);
        if (c1 < 0) {
            COMPRUEBA(k == N0_CAMBIO_NADA, "vez %d: nada", vez);
            continue;
        }
        COMPRUEBA(x == c0 * 8 && w == (c1 - c0 + 1) * 8, "vez %d: %d+%d y era %d..%d", vez, x, w, c0, c1);
        COMPRUEBA(k == (w > N0_VENTANA_MAX ? N0_CAMBIO_ANCHO : N0_CAMBIO_ESTRECHO), "vez %d: %d de ancho", vez, w);
    }
    COMPRUEBA(n0_firmas_iguales(&f, b), "se queda con lo último");
    n0_firmas_olvidar(&f);
    COMPRUEBA(!n0_firmas_iguales(&f, b) && n0_ventana(&f, b, &x, &w) == N0_CAMBIO_ANCHO, "olvidada, entera");
}

// Lo comprimido: tal cual, con los códigos de fábrica y con los suyos. Los dibujos y las letras, que
// son del tercer tipo, los comprueba `prensa.py --mirar` contra lo que hay en crudo/.
static void test_prensado(void) {
    static const char QUE[] = "la palabra, la letra, la palabra";
    enum { N = sizeof(QUE) - 1 };
    static const uint8_t TAL_CUAL[] = {1, 32, 0, 223, 255, 108, 97, 32, 112, 97, 108, 97, 98, 114, 97, 44, 32, 108, 97, 32,
                                       108, 101, 116, 114, 97, 44, 32, 108, 97, 32, 112, 97, 108, 97, 98, 114, 97};
    static const uint8_t DE_FABRICA[] = {203, 73, 84, 40, 72, 204, 73, 76, 42, 74, 212, 81, 200, 73, 84, 200, 73, 45, 129, 178, 160, 162, 0};
    uint8_t a[N + 1];
    COMPRUEBA(n0_inflar(TAL_CUAL, sizeof(TAL_CUAL), a, N) && !memcmp(a, QUE, N), "lo que va tal cual no sale");
    COMPRUEBA(n0_inflar(DE_FABRICA, sizeof(DE_FABRICA), a, N) && !memcmp(a, QUE, N), "lo comprimido no sale");
    COMPRUEBA(!n0_inflar(DE_FABRICA, sizeof(DE_FABRICA), a, N - 1) && !n0_inflar(DE_FABRICA, sizeof(DE_FABRICA), a, N + 1),
              "abre algo que no mide lo que dice");
    for (size_t n = 0; n < sizeof(DE_FABRICA) - 1; n++) COMPRUEBA(!n0_inflar(DE_FABRICA, n, a, N), "con %zu octetos de %zu, lo da por bueno", n, sizeof(DE_FABRICA));
    for (size_t n = 0; n < sizeof(TAL_CUAL); n++) COMPRUEBA(!n0_inflar(TAL_CUAL, n, a, N), "con %zu octetos de %zu, lo da por bueno", n, sizeof(TAL_CUAL));
    // Una letra rota no tira nada: se queda en huecos.
    n0_letras_t abierta = {0, NULL, NULL};
    const n0_fuente_t rota = {20, 15, 3, 60, sizeof(DE_FABRICA), DE_FABRICA, &abierta};
    COMPRUEBA(n0_texto_ancho(&rota, "hola") == 4 * 8 && !abierta.glifos, "una letra que no se abre mide %d", n0_texto_ancho(&rota, "hola"));
}

static void test_diccionario(void) {
    char op[N0_PAL_OPCIONES][N0_PAL_MAX];
    n0_pal_lector_t l;
    int palabras = 0, mal = 0, sin = 0;
    n0_pal_propias_poner("");
    for (int b = 0; b < n0_pal_bloques(); b++) {
        n0_pal_abrir(&l, b);
        while (n0_pal_leer(&l)) {
            const char *w = l.palabra;
            const int k = (int)strlen(w);
            palabras++;
            if (l.uso < 0 || l.uso > 29 || k == 0 || n0_pal_inicio(w, k) != 0) mal++;
            // Buscarla con todas sus letras menos la última: sale, o hay otras más corrientes. Con
            // todas no acaba.
            if (palabras % 16 || k < 7) continue;
            char casi[N0_PAL_MAX];
            strcpy(casi, w);
            int va = k - 1;
            while ((casi[va] & 0xC0) == 0x80) va--;
            casi[va] = 0;
            const int n = n0_pal_buscar(casi, op);
            bool esta = false;
            for (int o = 0; o < n; o++) esta = esta || !strcmp(op[o], w);
            if (!esta && n < N0_PAL_OPCIONES) sin++;
            if (n0_pal_aprender(w)) sin++;  // ya la sabe
        }
    }
    COMPRUEBA(palabras > 30000 && palabras == n0_palabras_n && !mal && !sin, "de %d palabras, %d mal puestas y %d que no se encuentran", palabras, mal, sin);
    COMPRUEBA(n0_pal_inicio("Hola, mañana", 13) == 6 && n0_pal_inicio("Hola ", 5) == 5 && n0_pal_inicio("", 0) == 0 && n0_pal_inicio("4b", 2) == 1 &&
              n0_pal_inicio("€uro", 6) == 3, "no sabe dónde empieza la palabra");
    // La que se ha escrito entera y sin su tilde, la primera; y una ene vale por una eñe, pero al revés no.
    n0_pal_buscar("cancion", op);
    COMPRUEBA(!strcmp(op[0], "canción"), "de «cancion» sale «%s»", op[0]);
    n0_pal_buscar("manan", op);
    COMPRUEBA(!strcmp(op[0], "mañana"), "de «manan» sale «%s»", op[0]);
    for (int i = 0, n = n0_pal_buscar("añ", op); i < n; i++) COMPRUEBA(!strncmp(op[i], "añ", 3), "de «añ» sale «%s»", op[i]);
    COMPRUEBA(n0_pal_buscar("xqz", op) == 0, "de «xqz» sale «%s»", op[0]);
}

static void test_teclado_sugiere(void) {
    static const char *const F[] = {
        "Preguntar en secretaría si la matrícula se puede pagar en dos plazos",
        "Llamar al dentista para cambiar la cita del jueves por la tarde",
        "Repasar el tema cuatro de redes y hacer un test de cincuenta preguntas",
        "La biblioteca cierra a las nueve pero los sábados solo abre por la mañana",
        "Mirar vuelos a Lisboa para el puente de mayo y preguntar precios de hotel",
        "Devolver el libro que me prestó Carlos y pedirle los apuntes de estadística"};
    n0_entrada_t e;
    n0_pal_propias_poner("");
    int con = 0, sin = 0;
    for (int modo = 0; modo < 2; modo++)
        for (unsigned i = 0; i < sizeof(F) / sizeof(F[0]); i++) {
            tr_puesto = modo ? N0_SIN_SUGERENCIAS : 1;  // el 1 era el rápido: también las tiene
            tr_abrir(&e, NULL, 240);
            const int n = tr_escribir(&e, F[i]);
            escribe_en(&e, N0_ACT_ATRAS_LARGO);
            COMPRUEBA(n > 0 && e.estado == N0_ENTRADA_HECHA && (modo || !strcmp(e.texto, F[i])), "sale «%s»", e.texto);
            COMPRUEBA(!modo || e.nop == 0, "sugiere sin que se lo pidan");
            *(modo ? &sin : &con) += n;
        }
    tr_puesto = 0;
    COMPRUEBA(con * 100 < sin * 65, "%d pulsaciones con sugerencias y %d sin ellas", con, sin);

    // Lo que se teclea es lo que se ve: escribir una letra nunca cambia las de antes.
    tr_abrir(&e, NULL, 40);
    tr_letra(&e, 'c');
    COMPRUEBA(!strcmp(e.texto, "C") && e.nop == N0_PAL_OPCIONES && e.op[0][0] == 'C', "con una letra pone «%s» y sugiere «%s»", e.texto, e.op[0]);
    tr_letra(&e, 'a');
    tr_letra(&e, 's');
    COMPRUEBA(!strcmp(e.texto, "Cas"), "va «%s»", e.texto);
    int casa = -1;
    for (int i = 0; i < e.nop; i++) if (!strcmp(e.op[i], "Casa")) casa = i;
    COMPRUEBA(casa >= 0, "«Cas» no sugiere «Casa»");
    if (casa < 0) return;
    // Elegida, trae su espacio. Borrar vuelve a lo que había.
    tr_a(&e, N0_TECLADO_CELDAS + casa, N0_ACT_ELEGIR);
    COMPRUEBA(!strcmp(e.texto, "Casa "), "puesta queda «%s»", e.texto);
    escribe_en(&e, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(e.texto, "Cas"), "borrar la deja en «%s»", e.texto);
    escribe_en(&e, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(e.texto, "Ca"), "y otra vez en «%s»", e.texto);
    // Un signo se pega a ella, el espacio que ya está no se repite, y detrás de un punto no se sugiere nada.
    tr_letra(&e, 's');
    for (casa = 0; casa < e.nop && strcmp(e.op[casa], "Casa");) casa++;
    tr_a(&e, N0_TECLADO_CELDAS + casa, N0_ACT_ELEGIR);
    tr_letra(&e, ' ');
    COMPRUEBA(!strcmp(e.texto, "Casa "), "el espacio se repite: «%s»", e.texto);
    escribe_en(&e, N0_ACT_ATRAS);
    COMPRUEBA(!strcmp(e.texto, "Casa"), "borrar el espacio deja «%s»", e.texto);
    tr_letra(&e, ' ');
    COMPRUEBA(e.nop == N0_PAL_OPCIONES && !strcmp(e.op[0], "de"), "detrás de una palabra sugiere %d", e.nop);
    tr_a(&e, N0_TECLADO_CELDAS, N0_ACT_ELEGIR);
    tr_letra(&e, '.');
    COMPRUEBA(!strcmp(e.texto, "Casa de. ") && e.nop == 0 && e.celda < N0_TECLADO_CELDAS, "el punto deja «%s» y %d sugeridas", e.texto, e.nop);
    tr_letra(&e, 'e');
    COMPRUEBA(!strcmp(e.texto, "Casa de. E"), "tras el punto va «%s»", e.texto);
    // Al guardar no queda ningún espacio colgando.
    tr_a(&e, N0_TECLADO_CELDAS, N0_ACT_ELEGIR);
    escribe_en(&e, N0_ACT_ATRAS_LARGO);
    COMPRUEBA(e.estado == N0_ENTRADA_HECHA && e.texto[e.n - 1] != ' ', "guarda «%s»", e.texto);

    // La que no cabe no se pone.
    tr_abrir(&e, "Año", 5);
    for (int i = 0; i < e.nop; i++) {
        tr_a(&e, N0_TECLADO_CELDAS + i, N0_ACT_ELEGIR);
        COMPRUEBA(n0_entrada_caracteres(&e) <= 5, "con tope 5 lleva «%s»", e.texto);
        tr_abrir(&e, "Año", 5);
    }
    // Una contraseña ni sugiere ni aprende.
    n0_entrada_init(&e, "x", NULL, 40, false);
    for (const char *q = "zuzuki "; *q; q++) tr_letra(&e, *q);
    escribe_en(&e, N0_ACT_ATRAS_LARGO);
    COMPRUEBA(e.nop == 0 && !n0_pal_propias_n() && !strcmp(e.texto, "zuzuki "), "en una contraseña sugiere %d y aprende %d", e.nop, n0_pal_propias_n());
}

static void test_teclado_aprende(void) {
    n0_entrada_t e;
    char op[N0_PAL_OPCIONES][N0_PAL_MAX];
    n0_pal_propias_poner("");
    n0_pal_propias_guardar();
    // Escrita entera, con el espacio de detrás ya se sabe; y la mayúscula de principio de frase no es suya.
    tr_abrir(&e, NULL, 40);
    for (const char *q = "zuzuki "; *q; q++) tr_letra(&e, *q);
    COMPRUEBA(!strcmp(e.texto, "Zuzuki ") && !strcmp(n0_pal_propias(), "zuzuki\n") && n0_pal_propias_guardar() && !n0_pal_propias_guardar(),
              "de «%s» aprende «%s»", e.texto, n0_pal_propias());
    n0_pal_buscar("zu", op);
    COMPRUEBA(!strcmp(op[1], "zuzuki"), "no la sugiere: «%s»", op[1]);
    // La última, al guardar. Lo que ya estaba al abrir no se aprende.
    tr_abrir(&e, "Ver xerez", 40);
    for (const char *q = "ok wuwu"; *q; q++) tr_letra(&e, *q);
    escribe_en(&e, N0_ACT_ATRAS_LARGO);
    COMPRUEBA(!strcmp(n0_pal_propias(), "zuzuki\nwuwu\n"), "aprende «%s»", n0_pal_propias());
    // Lo que ya está, con otra mayúscula o sin su tilde, no se aprende; un número o dos letras tampoco.
    COMPRUEBA(!n0_pal_aprender("Casa") && !n0_pal_aprender("camion") && !n0_pal_aprender("4bcd") && !n0_pal_aprender("zq") &&
              !n0_pal_aprender("Zuzuki") && !n0_pal_aprender(""), "aprende de más: %s", n0_pal_propias());
    // Muchas parecidas: dos como mucho, las últimas, y sin salirse.
    n0_pal_propias_poner("cazuki\ncazuka\ncazuko\ncazukos\n\n3\ncorta");
    COMPRUEBA(n0_pal_propias_n() == 4, "de la flash salen %d", n0_pal_propias_n());
    COMPRUEBA(n0_pal_buscar("ca", op) == N0_PAL_OPCIONES && !strcmp(op[1], "cazukos") && !strcmp(op[2], "cazuko") && strcmp(op[3], "cazuka"),
              "salen «%s», «%s» y «%s»", op[1], op[2], op[3]);
    COMPRUEBA(n0_pal_buscar("cazuk", op) == 2, "de «cazuk» no salen dos");
    // No crece sin fin, y se quedan las últimas.
    char w[8] = "zzaaaa";
    for (int i = 0; i < 400; i++) {
        w[2] = (char)('a' + i % 26);
        w[3] = (char)('a' + i / 26);
        n0_pal_aprender(w);
    }
    COMPRUEBA(strlen(n0_pal_propias()) < N0_PAL_PROPIAS && !strstr(n0_pal_propias(), "cazuki") && strstr(n0_pal_propias(), w), "guarda %zu bytes", strlen(n0_pal_propias()));
    char copia[N0_PAL_PROPIAS];
    snprintf(copia, sizeof(copia), "%s", n0_pal_propias());
    n0_pal_propias_poner(copia);
    COMPRUEBA(!strcmp(copia, n0_pal_propias()), "al volver a ponerlas cambian");
    n0_pal_propias_poner("");
}

// Lo que sea en cualquier orden: el texto siempre vale, el cursor también, y siempre se puede salir.
static void test_teclado_sugiere_no_se_rompe(void) {
    static const uint8_t A[] = {N0_ACT_ELEGIR, N0_ACT_ANTERIOR, N0_ACT_SIGUIENTE, N0_ACT_IZQUIERDA, N0_ACT_DERECHA, N0_ACT_ELEGIR_LARGO, N0_ACT_ATRAS, N0_ACT_ATRAS_LARGO};
    uint32_t azar = 7;
    int mal = 0, cerradas = 0;
    n0_entrada_t e;
    tr_abrir(&e, NULL, 30);
    for (int i = 0; i < 30000; i++) {
        azar = azar * 1103515245u + 12345u;
        const int k = (int)(azar >> 16) % 80;
        const n0_evento_t ev = {N0_EV_ACCION, A[k < 24 ? 0 : k < 70 ? 1 + k % 4 : k < 74 ? 5 : k < 79 ? 6 : 7], (uint8_t)(1 + (azar >> 24) % 3), 0};
        n0_entrada_evento(&e, &ev);
        int car = 0;
        for (int b = 0; b < e.n; car++) {
            uint32_t cp;
            const int va = n0_utf8(e.texto + b, &cp);
            if (va <= 0 || b + va > e.n) { mal++; break; }
            b += va;
        }
        if (e.n < 0 || e.n >= N0_ENTRADA_MAX || (int)strlen(e.texto) != e.n || car > e.tope || e.celda < 0 || e.celda >= N0_TECLADO_CELDAS + e.nop) mal++;
        if (e.estado != N0_ENTRADA_ESCRIBIENDO) {
            cerradas++;
            tr_abrir(&e, cerradas % 3 ? NULL : "Año nuevo, ", (int16_t)(cerradas % 2 ? 30 : 240));
        }
    }
    COMPRUEBA(!mal && cerradas > 50, "%d veces mal, %d cerradas", mal, cerradas);
    n0_pal_propias_poner("");
}

// --- La fecha de un recordatorio, puesta en el aparato ------------------------------------

static int64_t g_rec_ahora;
static int64_t rec_ahora(void) { return g_rec_ahora; }
static int32_t rec_desfase(int64_t t) { return t < 1774746000 ? 3600 : 7200; }  // el cambio del 29-3-2026

static int64_t rec_cuando(const n0_almacen_t *al, n0_entidad_t id) {
    uint16_t n = 0;
    const uint8_t *v = n0_ent_valor(&al->fus, n0_fusion_entidad(&al->fus, id), 4, &n);
    int64_t t = 0;
    for (int i = 0; v && i < n; i++) t = t << 8 | v[i];
    return t;
}

static n0_err_t mg_avisar_en(n0_ctx_t *c, uint32_t ms);
static void mg_plazo(n0_lanzador_t *l);
static bool rec_repite(const n0_almacen_t *al, n0_entidad_t id, int modo, int dia) {
    uint16_t n = 0;
    const uint8_t *v = n0_ent_valor(&al->fus, n0_fusion_entidad(&al->fus, id), 5, &n);
    if (modo == 0) return n == 0;
    return v && v[0] == modo && n == (dia ? 2 : 1) && (!dia || v[1] == dia);
}

static n0_entidad_t rec_nuevo(n0_almacen_t *al, const char *t, int64_t cuando) {
    const n0_entidad_t e = n0_almacen_crear(al, 12);
    n0_almacen_fijar(al, e, 12, 1, t, (uint16_t)strlen(t));
    if (cuando) poner_instante(al, e, 12, cuando);
    return e;
}

// Los mismos bytes que escribe servidor/internal/libros/libros_test.go.
static uint64_t g_pi_lam;
static void de_la_pi(n0_almacen_t *al, n0_op_kind_t que, const uint8_t *v, uint16_t n) {
    static n0_op_t op;
    static uint8_t buf[2048];
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = que;
    op.autor = 1;
    op.autor_tipo = N0_AUTOR_CONSOLA;
    op.lamport = ++g_pi_lam;
    op.version_campo = que == N0_OP_FIJAR ? g_pi_lam : 0;
    op.tipo_entidad = 90;
    op.entidad = (n0_entidad_t){0, 90};
    op.campo = que == N0_OP_FIJAR ? 3 : 0;
    op.n_valor = n;
    if (n) memcpy(op.valor, v, n);
    n0_almacen_recibir(al, buf, n0_op_codificar(buf, sizeof(buf), &op));
}
static void test_libros_de_la_pi(void) {
    static uint8_t log[8192], valores[8192];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD1, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);
    // Por el registro viene el hash de la lista.
    char hash[65];
    uint8_t h[33];
    memset(h, 0xa1, sizeof(h));
    COMPRUEBA(!n0_almacen_libros_pi(hash), "hay libros sin lista");
    de_la_pi(&al, N0_OP_CREAR, NULL, 0);
    COMPRUEBA(!n0_almacen_libros_pi(hash), "la entidad sin su lista no es una lista vacía: se borraría todo");
    de_la_pi(&al, N0_OP_FIJAR, h, 33);
    COMPRUEBA(!n0_almacen_libros_pi(hash), "vale un hash de 33 bytes");
    de_la_pi(&al, N0_OP_FIJAR, h, 32);
    COMPRUEBA(n0_almacen_libros_pi(hash) && strlen(hash) == 64 && !strncmp(hash, "a1a1", 4), "no está el hash");

    uint8_t v[128];
    size_t n = 0, va = 0;
    const uint8_t a[] = {1, 1, 0, 1, 0x11, 0x70}, at[] = {5, 'A', 0xc3, 0xb1, 'i', 'l', 2, 'Y', 'o', 2, 0, 0, 0, 3}, z[] = {1, 'T', 0};
    memcpy(v, a, sizeof(a)), n += sizeof(a);
    memset(v + n, 0xa1, 32), n += 32;
    memcpy(v + n, at, sizeof(at)), n += sizeof(at);
    memset(v + n, 0x0f, 32), n += 32;
    memcpy(v + n, z, sizeof(z)), n += sizeof(z);
    n0_libro_pi_t b;
    COMPRUEBA(n0_libro_pi_leer(v, n, &va, &b), "no está el primero");
    COMPRUEBA(!strcmp(b.titulo, "Añil") && !strcmp(b.autor, "Yo") && b.tamano == 70000 && b.epub && !strncmp(b.hash, "a1a1", 4) && strlen(b.hash) == 64, "el primero es %s", b.titulo);
    COMPRUEBA(n0_libro_pi_leer(v, n, &va, &b) && !strcmp(b.titulo, "T") && !b.autor[0] && b.tamano == 3 && !b.epub && !strncmp(b.hash, "0f0f", 4), "el segundo es %s", b.titulo);
    COMPRUEBA(va == n && !n0_libro_pi_leer(v, n, &va, &b), "hay un tercero");
    // Cortada por donde sea, ni se sale ni se inventa nada.
    for (size_t k = 0; k < n; k++) {
        uint8_t *corta = malloc(k + 1);
        memcpy(corta, v, k);
        corta = realloc(corta, k ? k : 1);
        va = 0;
        COMPRUEBA(n0_libro_pi_leer(corta, k, &va, &b) == (k >= 47) && !n0_libro_pi_leer(corta, k, &va, &b), "cortada en %zu", k);
        free(corta);
    }
    v[0] = 9, va = 0;
    COMPRUEBA(!n0_libro_pi_leer(v, n, &va, &b), "entiende una versión que no conoce");
}

static void test_orden_de_los_libros(void) {
    static const struct { const char *titulo; uint32_t leido; } L[] = {
        {"Zorba", 500}, {"¿Quién?", 10}, {"Ábaco", 0}, {"árbol", 1000}, {"Arbolito", 0}, {"Ñandú", 0}, {"Obra 2", 0}, {"Óbra 3", 0}, {"日本", 0}};
    static const int ORDEN[] = {1, 0, 8, 2, 3, 4, 5, 6, 7};
    n0_libro_t b[9];
    memset(b, 0, sizeof(b));
    for (int i = 0; i < 9; i++) {
        snprintf(b[i].titulo, sizeof(b[i].titulo), "%s", L[i].titulo);
        snprintf(b[i].id, sizeof(b[i].id), "%d", i);
        b[i].bytes = 1000, b[i].leido = L[i].leido;
    }
    b[3].bytes = 0;
    for (int i = 0; i < 9; i++)
        for (int k = 0; k < 9; k++) {
            const int c = n0_libro_orden(&b[ORDEN[i]], &b[ORDEN[k]]);
            COMPRUEBA((c > 0) == (i > k) && (c < 0) == (i < k), "«%s» y «%s»: %d", b[ORDEN[i]].titulo, b[ORDEN[k]].titulo, c);
        }
}

// Con cientos, la app solo pide los de la página que enseña y el cursor va por todos.
static int g_muchos, g_muchos_pedidos;
static n0_err_t muchos_n(n0_ctx_t *c, int *n) { (void)c; *n = g_muchos; return N0_OK; }
static n0_err_t muchos_info(n0_ctx_t *c, int i, n0_libro_t *out) {
    (void)c;
    g_muchos_pedidos++;
    if (i < 0 || i >= g_muchos) return N0_ERR_ARG;
    memset(out, 0, sizeof(*out));
    snprintf(out->id, sizeof(out->id), "n%d", i);
    snprintf(out->titulo, sizeof(out->titulo), "Libro %d", i);
    out->bytes = 1000;
    return N0_OK;
}
static char g_muchos_abierto[N0_LIBRO_ID];
static n0_err_t muchos_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf, uint32_t tope, uint32_t *puestos) {
    (void)c; (void)desde; (void)tope;
    snprintf(g_muchos_abierto, sizeof(g_muchos_abierto), "%s", id);
    *puestos = 4;
    memcpy(buf, "Hola", 4);
    return N0_OK;
}
static void test_muchos_libros(void) {
    n0_servicios_t sv = {0};
    sv.libros_n = muchos_n;
    sv.libros_info = muchos_info;
    sv.libros_texto = muchos_texto;
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, reloj_falso);
    n0_registrar_apps(&l);
    n0_apps_fijar_caja(&l, n0_tema(0), 480, 800);
    static uint8_t bits[480 / 8 * 800];
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, bits, 480, 800);
    g_muchos = 400;
    g_muchos_pedidos = 0;
    COMPRUEBA(n0_abrir(&l, "libros", true) == N0_OK, "no abre");
    COMPRUEBA(g_muchos_pedidos == 3, "pide %d fichas para enseñar tres", g_muchos_pedidos);
    for (int k = 0; k < 200; k++) {
        n0_evento_t ev = {N0_EV_ACCION, N0_ACT_DERECHA, 0, 0};
        COMPRUEBA(n0_evento(&l, &ev) == N0_OK, "falla en el %d", k);
        n0_pintar(&l, &lz, n0_tema(0));
    }
    // Llega uno más, y luego se abre donde está el cursor.
    g_muchos = 401;
    n0_evento_t ev = {N0_EV_DATOS_CAMBIADOS, 0, 0, 0};
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK, "no relee");
    ev = (n0_evento_t){N0_EV_ACCION, N0_ACT_ELEGIR, 0, 0};
    COMPRUEBA(n0_evento(&l, &ev) == N0_OK && !strcmp(g_muchos_abierto, "n200"), "abre %s", g_muchos_abierto);
}

static void test_recordatorios_con_fecha(void) {
    static uint8_t log[16384], valores[16384];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD1, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);
    n0_almacen_formato_instante(formato_de_prueba);
    n0_almacen_reloj(rec_ahora, rec_desfase);
    const int64_t dia = 1774566000;  // el 27-3-2026 a las 0:00 en Madrid
    g_rec_ahora = dia + 16 * 3600 + 600;

    // Por fecha: lo vencido, lo próximo, lo lejano y lo que no tiene.
    const n0_entidad_t sin = rec_nuevo(&al, "Sin fecha", 0);
    rec_nuevo(&al, "Lejano", dia + 40 * 86400);
    rec_nuevo(&al, "Vencido", dia - 86400);
    const n0_entidad_t prox = rec_nuevo(&al, "Próximo", dia + 20 * 3600);
    rec_nuevo(&al, "A la vez", dia + 20 * 3600);
    n0_lanzador_t l;
    n0_lanzador_init(&l, &N0_SERVICIOS_ALMACEN, NULL);
    n0_registrar_apps(&l);
    n0_abrir(&l, "tareas", true);
    pintar_la_de_arriba(&l);
    static const char *const ORDEN[] = {"Vencido", "Próximo", "A la vez", "Sin fecha"};
    const n0_vista_t *v = n0_ultima_vista();
    int k = 0;
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_FILA) {
            COMPRUEBA(k < 4 && !strcmp(v->nodos[i].a, ORDEN[k]), "en el puesto %d sale «%s»", k, v->nodos[i].a);
            k++;
        }
    COMPRUEBA(k == 4 && !strcmp(nodo_de(N0_NODO_LISTA, 0)->b, "PENDIENTES: 4"), "para hoy salen %d", k);

    // Mantener Atrás: los próximos, los hechos y otra vez hoy.
    COMPRUEBA(accion_con_etiqueta(v, "Próximos") != NULL, "la barra no dice cómo ver los próximos");
    wf_accion(&l, N0_ACT_ATRAS_LARGO, 1);
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    COMPRUEBA(fila_con_texto(v, "Lejano") && !fila_con_texto(v, "Vencido") && !fila_con_texto(v, "Sin fecha") && accion_con_etiqueta(v, "Hechos"), "los próximos salen mal");
    wf_accion(&l, N0_ACT_ATRAS_LARGO, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!fila_con_texto(n0_ultima_vista(), "Lejano") && accion_con_etiqueta(n0_ultima_vista(), "Hoy"), "los hechos salen mal");
    wf_accion(&l, N0_ACT_ATRAS_LARGO, 1);

    // Uno de hoy que se repite, al marcarlo es ya de mañana: se queda aquí su margen, y luego
    // pasa a Próximos.
    n0_servicios_t con_plazo = N0_SERVICIOS_ALMACEN;
    con_plazo.avisar_en = mg_avisar_en;
    n0_cerrar(&l);
    n0_lanzador_init(&l, &con_plazo, NULL);
    n0_registrar_apps(&l);
    const n0_entidad_t diario = rec_nuevo(&al, "Pastilla", dia + 17 * 3600);
    n0_almacen_fijar(&al, diario, 12, 5, "", 1);
    n0_abrir(&l, "tareas", true);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *past = fila_con_texto(n0_ultima_vista(), "Pastilla");
    COMPRUEBA(past && past->marca == N0_MARCA_HECHO && !strcmp(nodo_de(N0_NODO_LISTA, 0)->b, "PENDIENTES: 4"), "en su margen no se queda donde se marcó");
    mg_plazo(&l);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!fila_con_texto(n0_ultima_vista(), "Pastilla"), "pasado el margen, lo de mañana sigue en hoy");
    wf_accion(&l, N0_ACT_ATRAS_LARGO, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Pastilla") && nodo_de(N0_NODO_LISTA, 0)->hijo >= 0, "lo de mañana no está en Próximos");
    n0_almacen_borrar(&al, diario, 12);
    n0_cerrar(&l);
    n0_lanzador_init(&l, &N0_SERVICIOS_ALMACEN, NULL);
    n0_registrar_apps(&l);
    n0_abrir(&l, "tareas", true);

    // Al que no tiene: día, y detrás la hora, que es la que se propone.
    wf_accion(&l, N0_ACT_IZQUIERDA, 1);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Día") && !strcmp(fila_con_texto(n0_ultima_vista(), "Día")->b, "Sin fecha"), "la ficha no sale");
    const size_t antes = al.n;
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *mes = nodo_de(N0_NODO_CALENDARIO, 0);
    COMPRUEBA(mes && mes->sel == 27 && mes->modo == 27 && !strcmp(mes->a, "Marzo"), "el calendario no empieza en hoy");
    wf_accion(&l, N0_ACT_IZQUIERDA, 3);  // al pasado no se va
    wf_accion(&l, N0_ACT_SIGUIENTE, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(nodo_de(N0_NODO_ESFERA, 0) && !strcmp(nodo_de(N0_NODO_ESFERA, 0)->a, "09"), "detrás del día no viene la hora");
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_SIGUIENTE, 3);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_DERECHA, 2);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    v = n0_ultima_vista();
    COMPRUEBA(!strcmp(fila_con_texto(v, "Día")->b, "Viernes 3 abr") && !strcmp(fila_con_texto(v, "Hora")->b, "10:30") &&
                  !strcmp(fila_con_texto(v, "Repetición")->b, "Cada mes"), "la ficha dice «%s» a las «%s»", fila_con_texto(v, "Día")->b, fila_con_texto(v, "Hora")->b);
    COMPRUEBA(al.n == antes, "se guarda antes de salir");
    wf_accion(&l, N0_ACT_ATRAS, 1);
    // Las 10:30 del 3 de abril, que ya es horario de verano.
    COMPRUEBA(rec_cuando(&al, sin) == dia + 7 * 86400 + 10 * 3600 + 1800 - 3600 && rec_repite(&al, sin, 3, 3), "se guarda %lld", (long long)rec_cuando(&al, sin));
    pintar_la_de_arriba(&l);
    const n0_nodo_t *lista = nodo_de(N0_NODO_LISTA, 0);
    COMPRUEBA(lista && lista->sel == 0 && fila_con_texto(n0_ultima_vista(), "Lejano") && !fila_con_texto(n0_ultima_vista(), "Vencido"),
              "puesto para otro día, no se va detrás a Próximos");

    // Abrir la ficha y salir no escribe nada; quitarle la fecha le quita también la repetición.
    const size_t quieto = al.n;
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ATRAS, 1);
    COMPRUEBA(al.n == quieto, "mirar la ficha escribe");
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_ATRAS, 1);
    COMPRUEBA(rec_cuando(&al, sin) == 0 && rec_repite(&al, sin, 0, 0), "la fecha no se quita");
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "Vencido") && nodo_de(N0_NODO_LISTA, 0)->sel == 3, "sin fecha no vuelve a los de hoy");

    // La hora primero: sin día, el de hoy, y la próxima en punto.
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    // Y apagar con la ficha abierta la guarda.
    n0_cerrar(&l);
    COMPRUEBA(rec_cuando(&al, sin) == dia + 17 * 3600, "sale a %lld", (long long)(rec_cuando(&al, sin) - dia));

    // Borrar se pide dos veces, y moverse es que no.
    n0_abrir(&l, "tareas", true);
    wf_accion(&l, N0_ACT_DERECHA, 2);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_DERECHA, 2);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_IZQUIERDA, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(n0_ent_viva(&al.fus, n0_fusion_entidad(&al.fus, prox)), "se borra sin preguntar");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(!n0_ent_viva(&al.fus, n0_fusion_entidad(&al.fus, prox)), "no se borra");
    n0_cerrar(&l);

    // Lo que mira y cambia el almacén: el del 31 no se descuelga por corregirle otra cosa.
    n0_ctx_t yo = {"prueba", N0_CAP_STORE, &N0_SERVICIOS_ALMACEN, NULL, NULL, 0, 0, NULL};
    const n0_entidad_t uno = rec_nuevo(&al, "Del 31", dia + 34 * 86400 + 8 * 3600);
    const uint8_t mensual[2] = {3, 31};
    n0_almacen_fijar(&al, uno, 12, 5, mensual, 2);
    n0_cuando_t q;
    const n0_id_t id = {uno.creador, uno.seq};
    COMPRUEBA(N0_SERVICIOS_ALMACEN.recordatorio(&yo, id, &q, false) == N0_OK && q.repite == 3 && q.ahora_s == g_rec_ahora + 3600, "no se lee");
    COMPRUEBA(N0_SERVICIOS_ALMACEN.recordatorio(&yo, id, &q, true) == N0_OK && rec_repite(&al, uno, 3, 31), "se descuelga");
    q.toca_s += 86400;
    COMPRUEBA(N0_SERVICIOS_ALMACEN.recordatorio(&yo, id, &q, true) == N0_OK && rec_repite(&al, uno, 3, 1), "con otra fecha se queda en el 31");
    // Las tres de la noche del cambio de hora, y sin hora de fiar.
    q.toca_s = (dia + 3600) + 2 * 86400 + 12 * 3600;
    COMPRUEBA(N0_SERVICIOS_ALMACEN.recordatorio(&yo, id, &q, true) == N0_OK && rec_cuando(&al, uno) == dia + 2 * 86400 + 11 * 3600, "el día del cambio");
    g_rec_ahora = 0;
    n0_abrir(&l, "tareas", true);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!nodo_de(N0_NODO_CALENDARIO, 0) && n0_activa(&l) >= 0, "sin hora se abre un calendario de 1970");
    n0_cerrar(&l);
    n0_almacen_reloj(NULL, NULL);
    n0_almacen_formato_instante(NULL);
    n0_almacen_activar(NULL);
}

static uint32_t sa_plan;
static int sa_gusto(n0_ctx_t *c, n0_gusto_t cual, int poner) {
    (void)c;
    if (cual != N0_GUSTO_SINC) return 0;
    if (poner >= 0) sa_plan = (uint32_t)poner;
    return (int)sa_plan;
}

static void test_ajustes_sincronizar(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    n0_cerrar(&l);
    sv.gusto = sa_gusto;
    sv.sync_forzar = sin_red;
    sa_plan = N0_SINC_DE_FABRICA;
    sin_red_n = 0;
    n0_abrir(&l, "estado", true);
    ir_a(&l, "Sincronizar");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(sin_red_n == 0, "entrar no es sincronizar");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(sin_red_n == 1, "la primera fila no sincroniza");
    pintar_la_de_arriba(&l);
    COMPRUEBA(!strcmp(fila_con_texto(n0_ultima_vista(), "En casa")->b, "Cada 30 min") &&
                  !strcmp(fila_con_texto(n0_ultima_vista(), "Fuera de casa")->b, "Cada 3 horas") &&
                  !strcmp(fila_con_texto(n0_ultima_vista(), "Todos los días")->b, "A las 7:00"),
              "no dice lo de fábrica");
    wf_accion(&l, N0_ACT_DERECHA, 2);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(n0_sinc_valor(sa_plan, N0_SINC_CASA) == 2 && n0_almacen_ajuste(N0_AJUSTE_SINC + N0_SINC_CASA) == 2, "no cambia lo de casa");
    // La hora se elige en un reloj: OK pasa a los minutos y luego la guarda.
    wf_accion(&l, N0_ACT_DERECHA, 2);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    const n0_nodo_t *re = nodo_de(N0_NODO_ESFERA, 0);
    COMPRUEBA(re && !strcmp(re->a, "07") && !strcmp(re->b, "00") && re->sel == 0, "no sale el reloj con lo que había");
    wf_accion(&l, N0_ACT_ANTERIOR, 1);
    wf_accion(&l, N0_ACT_IZQUIERDA, 3);  // 7 - 6 - 3, que son las 22 de ayer
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_SIGUIENTE, 3);
    wf_accion(&l, N0_ACT_DERECHA, 5);
    COMPRUEBA(n0_sinc_minuto(sa_plan) == 7 * 60, "se guarda a medias");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(n0_sinc_minuto(sa_plan) == 22 * 60 + 35 && !strcmp(fila_con_texto(n0_ultima_vista(), "Todos los días")->b, "A las 22:35") &&
                  n0_almacen_ajuste(N0_AJUSTE_SINC + N0_SINC_HORA) == 22 && n0_almacen_ajuste(N0_AJUSTE_SINC + N0_SINC_MINUTO) == 35, "la hora elegida es %d", n0_sinc_minuto(sa_plan));
    // Atrás deshace: de los minutos a la hora, y de la hora a la lista, sin tocar nada.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_DERECHA, 30);
    wf_accion(&l, N0_ACT_ATRAS, 1);
    pintar_la_de_arriba(&l);
    re = nodo_de(N0_NODO_ESFERA, 0);
    COMPRUEBA(re && re->sel == 0 && !strcmp(re->a, "22") && !strcmp(re->b, "05"), "los minutos tocan la hora");
    wf_accion(&l, N0_ACT_ATRAS, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!nodo_de(N0_NODO_ESFERA, 0) && n0_activa(&l) >= 0 && n0_sinc_minuto(sa_plan) == 22 * 60 + 35, "cancelar cambia algo");
    // A las 0:05, que en lo guardado es la hora 24. Y mantener OK es que no haya.
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_DERECHA, 2);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(n0_sinc_minuto(sa_plan) == 35 && n0_almacen_ajuste(N0_AJUSTE_SINC + N0_SINC_HORA) == 24, "las doce de la noche");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(n0_sinc_minuto(sa_plan) < 0 && !strcmp(fila_con_texto(n0_ultima_vista(), "Todos los días")->b, "No"), "no se quita la hora");
    wf_accion(&l, N0_ACT_IZQUIERDA, 2);
    // Quitada, lo demás no pinta nada y no sale.
    wf_accion(&l, N0_ACT_IZQUIERDA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!strcmp(fila_con_texto(n0_ultima_vista(), "Automática")->b, "Desactivada") &&
                  !fila_con_texto(n0_ultima_vista(), "En casa"), "no se quita");
    wf_accion(&l, N0_ACT_ATRAS, 1);
    COMPRUEBA(n0_activa(&l) >= 0, "Atrás se sale de Ajustes");
    n0_almacen_activar(NULL);
}

static void test_ajustes_teclado(void) {
    static uint8_t log[8192], val[4096];
    static n0_almacen_t al;
    static n0_lanzador_t l;
    static n0_servicios_t sv;
    wf_hasta_la_fila(&l, &sv, log, sizeof(log), val, sizeof(val), &al);
    n0_cerrar(&l);
    sv.gusto = tr_gusto;
    tr_puesto = 0;
    n0_pal_propias_poner("");
    n0_abrir(&l, "estado", true);
    ir_a(&l, "Teclado");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!strcmp(fila_con_texto(n0_ultima_vista(), "Sugerir palabras")->b, "Sí"), "de fábrica no sugiere");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(tr_puesto == N0_SIN_SUGERENCIAS && !strcmp(fila_con_texto(n0_ultima_vista(), "Sugerir palabras")->b, "No"), "no se quitan");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(tr_puesto != N0_SIN_SUGERENCIAS, "no se vuelven a poner");
    // Olvidar pide confirmar, y Atrás es que no.
    n0_pal_aprender("zuzuki");
    wf_accion(&l, N0_ACT_DERECHA, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    wf_accion(&l, N0_ACT_ATRAS, 1);
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(n0_pal_propias_n() == 1, "olvida sin preguntar");
    wf_accion(&l, N0_ACT_ELEGIR, 1);
    COMPRUEBA(n0_pal_propias_n() == 0, "no olvida");
    wf_accion(&l, N0_ACT_ATRAS, 1);
    pintar_la_de_arriba(&l);
    COMPRUEBA(!strcmp(fila_con_texto(n0_ultima_vista(), "Teclado")->b, "Con sugerencias"), "Ajustes no dice cómo está");
    n0_cerrar(&l);

    // Las apps que escriben guardan, y de ninguna se queda uno sin salir.
    static const struct { const char *id, *sale; } APPS[] = {{"listas", "A"}, {"tareas", "A"}};
    for (int i = 0; i < 2; i++) {
        n0_abrir(&l, APPS[i].id, true);
        wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
        wf_accion(&l, N0_ACT_ELEGIR, 1);
        pintar_la_de_arriba(&l);
        COMPRUEBA(hay_nodo(N0_NODO_ENTRADA) && hay_nodo(N0_NODO_ENTRADA)->modo == 1, "«%s» no sugiere", APPS[i].id);
        wf_accion(&l, N0_ACT_ATRAS_LARGO, 1);
        pintar_la_de_arriba(&l);
        COMPRUEBA(fila_con_texto(n0_ultima_vista(), APPS[i].sale), "«%s» no guarda", APPS[i].id);
        n0_desenrollar(&l);
    }
    for (int i = 0; i < l.n_apps; i++) {
        if (n0_abrir(&l, l.apps[i].app->id, true) != N0_OK) continue;
        wf_accion(&l, N0_ACT_ELEGIR_LARGO, 1);
        for (int k = 0; k < 6 && n0_activa(&l) >= 0; k++) wf_accion(&l, k % 2 ? N0_ACT_ATRAS_LARGO : N0_ACT_ATRAS, 1);
        COMPRUEBA(n0_activa(&l) < 0, "«%s» se queda encerrada", l.apps[i].app->id);
        n0_desenrollar(&l);
    }
    n0_almacen_activar(NULL);
}

// --- La línea de diseño -------------------------------------------------------

static void test_mayusculas(void) {
    char b[32];
    n0_mayusculas(b, sizeof(b), "Piñón, café y pingüino");
    COMPRUEBA(strcmp(b, "PIÑÓN, CAFÉ Y PINGÜINO") == 0, "mayúsculas: \"%s\"", b);
    n0_mayusculas(b, sizeof(b), "10 € · «ya» ÷ 2…");
    COMPRUEBA(strcmp(b, "10 € · «YA» ÷ 2…") == 0, "lo que no es letra cambió: \"%s\"", b);
    // Cuatro bytes: caben «añ» y el cero, y no media «ñ» de más.
    char c[4];
    n0_mayusculas(c, sizeof(c), "aññ");
    COMPRUEBA(strcmp(c, "AÑ") == 0, "el corte partió un carácter: \"%s\"", c);
    n0_mayusculas(b, sizeof(b), NULL);
    COMPRUEBA(b[0] == 0, "sin texto tenía que salir vacío");
}

// Lo hecho es la tarjeta entera en negro y lo pendiente es blanco. Es lo que
// se mira de lejos, y es la razón de que el cursor no pueda ser una inversión.
static void test_lo_hecho_va_en_negativo(void) {
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    const n0_maqueta_t *m = n0_tema(0);
    n0_vista_t v;
    n0_vista_init(&v);
    int16_t p = n0_pantalla(&v, "Lista");
    int16_t li = n0_lista(&v, p, 1, 0, 1, N0_LISTA_MARCA);
    n0_fila(&v, li, "a", NULL, N0_MARCA_HECHO);
    n0_fila(&v, li, "b", NULL, N0_MARCA_NINGUNA);
    barra_minima(&v, p);
    n0_lienzo_t l;
    n0_lienzo_init(&l, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    COMPRUEBA(n0_render(&l, &v, m) == N0_VISTA_OK, "no se pintó la lista");
    int16_t y0 = (int16_t)(n0_cuerpo_y(m) + m->alto_rotulo);
    // Lejos del texto y de la casilla: ahí solo está el relleno.
    int16_t x = 300, dy = 27;
    COMPRUEBA(n0_leer(&l, x, (int16_t)(y0 + dy)) == N0_TINTA, "lo hecho no va en negro");
    COMPRUEBA(n0_leer(&l, x, (int16_t)(y0 + m->alto_fila + dy)) == N0_PAPEL,
              "la fila del cursor va en negro, y eso ya significa otra cosa");
}

// La última tarjeta de una página llena se ve entera, con su sombra. Es el
// fallo de contar las filas en un sitio y reservar la etiqueta en otro.
static void test_la_ultima_tarjeta_cabe(void) {
    static uint8_t bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
    for (int i = 0; i < N0_TEMAS; i++) {
        const n0_maqueta_t *m = n0_tema(i);
        int16_t fpp = n0_filas_por_pagina(m, N0_PANEL_ALTO);
        n0_vista_t v;
        n0_vista_init(&v);
        int16_t p = n0_pantalla(&v, "Lista");
        int16_t li = n0_lista(&v, p, 0, 0, 1, N0_LISTA_MARCA);
        n0_lista_rotulo(&v, li, "Cosas");
        n0_lista_contador(&v, li, "PENDIENTES: 24/24");
        for (int k = 0; k < fpp; k++) n0_fila(&v, li, k < fpp - 1 ? "cosa" : "última", NULL, N0_MARCA_HECHO);
        barra_minima(&v, p);
        n0_lienzo_t l;
        n0_lienzo_init(&l, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_render(&l, &v, m);
        // Cada tema pinta lo hecho a su manera, pero en su sitio tiene que haber algo escrito.
        const int16_t y = (int16_t)(n0_cuerpo_y(m) + m->alto_rotulo + (fpp - 1) * m->alto_fila);
        int tinta = 0;
        for (int16_t dy = 14; dy < 44; dy++)
            for (int16_t x = 60; x < 420; x++) tinta += n0_leer(&l, x, (int16_t)(y + dy)) ? 1 : 0;
        COMPRUEBA(tinta > 100, "en %s falta la tarjeta %d de %d", m->nombre, fpp, fpp);
    }
}

// --- El panel de recordatorios del inicio --------------------------------------

static n0_entidad_t recordar(n0_almacen_t *a, const char *txt, int64_t cuando) {
    n0_entidad_t e = n0_almacen_crear(a, 12);
    n0_almacen_fijar(a, e, 12, 1, txt, (uint16_t)strlen(txt));
    if (cuando) poner_instante(a, e, 12, cuando);
    return e;
}

static int64_t g_ahora_s;
static n0_err_t hora_de_prueba(n0_ctx_t *c, n0_tablero_hora_t *out) {
    (void)c;
    memset(out, 0, sizeof(*out));
    snprintf(out->hora, sizeof(out->hora), "12:00");
    out->sinc_min = -1;
    out->ahora_s = g_ahora_s;
    return N0_OK;
}

static const n0_nodo_t *panel_de(const n0_vista_t *v) {
    for (int16_t i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_PANEL) return &v->nodos[i];
    return NULL;
}

static int32_t una_hora_mas(int64_t s) {
    (void)s;
    return 3600;
}

static void test_los_tres_recordatorios_mas_proximos(void) {
    static uint8_t log[16384], valores[16384];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);
    n0_almacen_formato_instante(formato_de_prueba);

    n0_proximo_t p[3];
    int pend = -1;
    COMPRUEBA(n0_almacen_proximos(1000, p, 3, &pend) == 0 && pend == 0,
              "un almacén vacío no tiene próximos");

    // Metidos DESORDENADOS, que es como están en el almacén de verdad.
    recordar(&al, "sin hora", 0);
    recordar(&al, "lejano", 9000);
    recordar(&al, "vencido viejo", 100);
    n0_entidad_t hecho = recordar(&al, "ya hecho", 1100);
    uint8_t uno = 1;
    n0_almacen_fijar(&al, hecho, 12, 2, &uno, 1);
    n0_entidad_t borrado = recordar(&al, "borrado", 1050);
    n0_almacen_borrar(&al, borrado, 12);
    recordar(&al, "vencido reciente", 900);
    recordar(&al, "cercano", 1200);
    // Y un artículo de la compra, que no pinta nada aquí.
    n0_entidad_t art = n0_almacen_crear(&al, 10);
    n0_almacen_fijar(&al, art, 10, 1, "leche", 5);

    int n = n0_almacen_proximos(1000, p, 3, &pend);
    COMPRUEBA(n == 3 && pend == 5, "salieron %d de %d pendientes y esperaba 3 de 5", n, pend);
    COMPRUEBA(strcmp(p[0].texto, "cercano") == 0, "el primero es \"%s\"", p[0].texto);
    COMPRUEBA(strcmp(p[1].texto, "lejano") == 0, "el segundo es \"%s\"", p[1].texto);
    COMPRUEBA(strcmp(p[2].texto, "vencido reciente") == 0 && p[2].vencido,
              "el tercero es \"%s\" (vencido %d)", p[2].texto, p[2].vencido);
    COMPRUEBA(!p[0].vencido && strcmp(p[0].cuando, "hoy 09:00") == 0,
              "el cercano lleva \"%s\"", p[0].cuando);

    // SIN HORA DE FIAR nada se da por vencido: van por fecha y sin hora al final.
    n = n0_almacen_proximos(0, p, 3, &pend);
    COMPRUEBA(n == 3 && strcmp(p[0].texto, "vencido viejo") == 0 && !p[0].vencido,
              "sin reloj el primero es \"%s\"", p[0].texto);

    // LOS DE MAÑANA no salen ni se cuentan hasta que es mañana, y el día es el de aquí.
    n0_entidad_t lejos = recordar(&al, "mañana", 86400);
    n = n0_almacen_proximos(1000, p, 3, &pend);
    COMPRUEBA(n == 3 && pend == 5 && strcmp(p[2].texto, "vencido reciente") == 0, "sale uno de mañana");
    n0_proximo_t muchos[8];
    COMPRUEBA(n0_almacen_proximos(86399, muchos, 8, NULL) == 5, "sobra sitio, y sale el de mañana");
    COMPRUEBA(n0_almacen_proximos(86400, muchos, 8, NULL) == 6, "es su día y no sale");
    n0_almacen_reloj(NULL, una_hora_mas);
    COMPRUEBA(n0_almacen_proximos(82799, muchos, 8, NULL) == 5 && n0_almacen_proximos(82800, muchos, 8, NULL) == 6,
              "el día cambia a medianoche universal, y no a la de aquí");
    n0_almacen_reloj(NULL, NULL);
    COMPRUEBA(n0_almacen_proximos(0, muchos, 8, NULL) == 6, "sin hora de fiar tenían que salir todos");
    n0_almacen_borrar(&al, lejos, 12);

    n0_proximo_t todos[8];
    n = n0_almacen_proximos(1000, todos, 8, NULL);
    COMPRUEBA(n == 5 && strcmp(todos[4].texto, "sin hora") == 0 && todos[4].cuando[0] == 0,
              "el que no tiene hora tenía que ir el último y sin hora inventada");

    // Un texto que se corta en mitad de una «ñ» se queda sin ella, no con media.
    char largo[80];
    memset(largo, 'a', 62);
    memcpy(largo + 62, "ññ", 5);
    recordar(&al, largo, 1001);
    n0_almacen_proximos(1000, p, 3, NULL);
    COMPRUEBA(strlen(p[0].texto) == 62, "el corte dejó %d bytes", (int)strlen(p[0].texto));

    // --- Y en la pantalla de inicio de verdad ---
    n0_servicios_t sv = N0_SERVICIOS_ALMACEN;
    sv.tablero_hora = hora_de_prueba;
    g_ahora_s = 1000;
    n0_lanzador_t l;
    n0_lanzador_init(&l, &sv, NULL);
    n0_registrar_apps(&l);
    pintar_la_de_arriba(&l);
    const n0_vista_t *v = n0_ultima_vista();
    const n0_nodo_t *pan = panel_de(v);
    int filas = 0;
    for (int16_t i = pan ? pan->hijo : -1; i >= 0; i = v->nodos[i].hermano) filas++;
    COMPRUEBA(filas == 6, "el inicio enseña %d recordatorios y caben seis", filas);
    COMPRUEBA(pan && pan->b && strcmp(pan->b, "PENDIENTES: 6") == 0, "el contador dice \"%s\"",
              pan && pan->b ? pan->b : "(nada)");

    // Marcar uno en su app lo quita del inicio sin que nadie avise al panel.
    const n0_nodo_t *f = fila_con_texto(v, "cercano");
    COMPRUEBA(f != NULL, "el cercano no está en el inicio");
    for (int i = 0; i < al.fus.n; i++) {
        uint16_t nt = 0;
        const uint8_t *t = n0_ent_valor(&al.fus, &al.fus.ents[i], 1, &nt);
        if (t && nt == 7 && memcmp(t, "cercano", 7) == 0) {
            n0_almacen_fijar(&al, al.fus.ents[i].id, 12, 2, &uno, 1);
            break;
        }
    }
    pintar_la_de_arriba(&l);
    COMPRUEBA(fila_con_texto(n0_ultima_vista(), "cercano") == NULL,
              "un recordatorio hecho sigue en el inicio");
    n0_almacen_formato_instante(NULL);
}

// Una función y no una macro: dos números en la misma lista no pueden tocar `z` a la vez.
static int16_t azar_de(uint32_t *z, int n) {
    *z = *z * 1103515245u + 12345u;
    return (int16_t)((int16_t)(*z >> 16) % n);
}

// El relleno por bytes contra el obvio, punto a punto: rectángulos al azar,
// también los que se salen, con y sin recorte.
static void test_rellenos_por_bytes(void) {
    enum { AN = 75, AL = 40, B = 10 * AL };
    static uint8_t a[B], b[B];
    n0_lienzo_t la, lb;
    n0_lienzo_init(&la, a, AN, AL);
    n0_lienzo_init(&lb, b, AN, AL);
    uint32_t z = 12345;
    int malos = 0;
#define AZAR(n) azar_de(&z, n)
    for (int i = 0; i < 20000; i++) {
        n0_rect_t r = {AZAR(100), AZAR(60), AZAR(90), AZAR(50)};
        if (i % 3 == 0) {
            n0_rect_t c = {AZAR(70), AZAR(40), AZAR(60), AZAR(40)};
            n0_recorte(&la, c);
            n0_recorte(&lb, c);
        } else {
            n0_sin_recorte(&la);
            n0_sin_recorte(&lb);
        }
        int que = i % 5;
        if (que < 2) n0_rect_lleno(&la, r, (uint8_t)que);
        else n0_invertir(&la, r);
        for (int y = r.y; y < r.y + r.h; y++)
            for (int x = r.x; x < r.x + r.w; x++)
                n0_punto(&lb, (int16_t)x, (int16_t)y,
                         (uint8_t)(que < 2 ? que : !n0_leer(&lb, (int16_t)x, (int16_t)y)));
        if (memcmp(a, b, B) != 0) malos++;
    }
#undef AZAR
    COMPRUEBA(malos == 0, "%d rellenos no coinciden con el punto a punto", malos);
}

// Los paneles llenan el sitio: el pie de la última tarjeta cae siempre en el mismo renglón,
// haya uno o tres y tengan lo que tengan. Y con muchas cosas se ven más que con pocas.
static void test_los_paneles_llenan_el_sitio(void) {
    static uint8_t a[N0_PANEL_ANCHO * N0_PANEL_ALTO / 8], b[sizeof(a)];
    static n0_vista_t v;
    static char texto[40][24];
    for (int i = 0; i < 40; i++) snprintf(texto[i], sizeof(texto[i]), "Cosa %d", i);
    for (int tema = 0; tema < N0_TEMAS; tema++)
        for (int cuantos = 1; cuantos <= N0_TROZOS_APAGADO; cuantos++)
            for (int con_dato = 0; con_dato < 2; con_dato++) {
                int antes = 0;
                for (int filas = 1; filas <= 40; filas++) {
                    // La misma hoja con la última fila que se ve cambiada: así se sabe cuántas
                    // salen sin preguntárselo a quien las pinta.
                    int salen = 0;
                    n0_lienzo_t lz;
                    if (filas > 3 && filas % 9) continue;
                    for (int cambia = -1; cambia < filas; cambia++) {
                        n0_vista_init(&v);
                        const int16_t t = n0_tablero(&v, "nitr0S", "APAGADO", NULL, NULL);
                        for (int k = 0; k < cuantos; k++) {
                            const int16_t p = n0_panel(&v, t, "COMPRA", NULL, NULL);
                            for (int i = 0; i < filas; i++)
                                n0_fila(&v, p, i == cambia && k == 0 ? "Otra" : texto[i], con_dato ? "10:00" : NULL, N0_MARCA_NINGUNA);
                        }
                        n0_accion(&v, n0_barra(&v, t), N0_ACT_ATRAS, "Encender");
                        uint8_t *donde = cambia < 0 ? a : b;
                        n0_lienzo_init(&lz, donde, N0_PANEL_ANCHO, N0_PANEL_ALTO);
                        COMPRUEBA(n0_render_hoja(&lz, &v, n0_tema(tema)) == N0_VISTA_OK, "%d paneles de %d no se pintan", cuantos, filas);
                        if (cambia >= 0) salen += memcmp(a, b, sizeof(a)) != 0;
                    }
                    // Dónde acaba la última caja. Los temas que no las dibujan se miden con una
                    // prestada: el reparto del sitio es el suyo, que depende de sus letras.
                    n0_maqueta_t con_caja = *n0_tema(tema);
                    if (con_caja.cajas == N0_CAJA_REDONDA || con_caja.cajas == N0_CAJA_MAR || con_caja.cajas == N0_CAJA_SURCO || con_caja.cajas == N0_CAJA_CARTELA) con_caja.cajas = N0_CAJA_GRUPO;
                    n0_lienzo_init(&lz, a, N0_PANEL_ANCHO, N0_PANEL_ALTO);
                    // `v` se quedó con la última fila cambiada, que aquí da igual.
                    n0_render_hoja(&lz, &v, &con_caja);
                    const int byte_ancho = N0_PANEL_ANCHO / 8, fondo = a[(N0_PANEL_ALTO - 1) * byte_ancho + 20];
                    int ultima = N0_PANEL_ALTO - 1;
                    while (ultima > 0 && a[ultima * byte_ancho + 20] == fondo) ultima--;
                    COMPRUEBA(ultima > 735 && ultima < 765, "en %s, con %d de %d, acaban en %d", n0_tema(tema)->nombre, cuantos, filas, ultima);
                    COMPRUEBA(salen >= antes && (filas > 5 || salen == filas), "en %s, con %d de %d, salen %d y antes %d",
                              n0_tema(tema)->nombre, cuantos, filas, salen, antes);
                    antes = salen;
                }
                COMPRUEBA(cuantos > 1 || antes >= (con_dato ? 20 : 36), "en %s uno solo enseña %d", n0_tema(tema)->nombre, antes);
            }
}

// --- Los trozos: los widgets del inicio y la pantalla de apagado ---
static int paneles_de(const n0_vista_t *v) {
    int n = 0;
    for (int i = 0; i < v->n; i++)
        if (v->nodos[i].tipo == N0_NODO_PANEL) n += v->nodos[i].hijo >= 0 ? 1 : 100;  // uno vacío no vale
    return n;
}

static void test_los_trozos(void) {
    uint8_t q[N0_TROZOS_APAGADO];
    COMPRUEBA(n0_trozos_leer(0, q) == 0 && n0_trozos_leer(0xF7, q) == 0, "salen trozos que no existen");
    COMPRUEBA(n0_trozos_leer(0x313, q) == 2 && q[0] == 3 && q[1] == 1, "uno repetido sale dos veces");
    uint32_t v = 0;
    for (int i = 1; i <= 4; i++) v = n0_trozos_cambiar(v, (n0_trozo_que_t)i, 3);
    COMPRUEBA(v == 0x421, "con tres puestos, el cuarto no va al sitio del último: %x", (unsigned)v);
    COMPRUEBA(n0_trozos_cambiar(v, N0_TROZO_HORARIO, 3) == 0x41, "quitar el de en medio no junta los demás");

    static uint8_t log[32768], valores[16384];
    static n0_almacen_t al;
    n0_almacen_init(&al, log, sizeof(log), 0xD0, dueno_prueba, valores, sizeof(valores));
    n0_almacen_activar(&al);
    static n0_trozo_fila_t f[N0_HOJA_FILAS_TOTAL];
    n0_trozo_t t;
    const int64_t hoy = (int64_t)HORARIO_MIE * 86400;
    for (int i = 0; i < N0_TROZO__N; i++) {
        n0_trozo(&t, (n0_trozo_que_t)i, i & 1 ? hoy : 0, 0, f, 6, false);
        COMPRUEBA(t.n == 0 && t.total == 0, "el trozo %d, sin nada, enseña algo", i);
    }

    n0_entidad_t e = n0_almacen_crear(&al, 70);
    n0_almacen_fijar(&al, e, 70, 1, HORARIO_SEMANA, sizeof(HORARIO_SEMANA));
    n0_almacen_fijar(&al, e, 70, 2, HORARIO_DIAS, sizeof(HORARIO_DIAS));
    // La hora es la de aquí: con una hora de desfase, las 08:01 universales son las 09:01.
    n0_trozo(&t, N0_TROZO_HORARIO, hoy + 481 * 60, 3600, f, 6, false);
    COMPRUEBA(t.n == 3 && f[0].marca == N0_MARCA_VENCIDO && f[1].marca == N0_MARCA_NINGUNA && !t.casillas,
              "a las 09:01 quedan tres y la primera es la de ahora");
    COMPRUEBA(!strcmp(f[0].dato, "09:00-10:30") && !strcmp(t.titulo, "HORARIO DE HOY"), "sale %s", f[0].dato);
    n0_trozo(&t, N0_TROZO_HORARIO, hoy + 700 * 60, 0, f, 6, false);
    COMPRUEBA(t.n == 1 && t.total == 1, "lo que ya ha pasado sigue saliendo");
    // Solo en la pantalla, lo de mañana va detrás y la cuenta sigue siendo la de hoy.
    n0_trozo(&t, N0_TROZO_HORARIO, hoy + 700 * 60, 0, f, 6, true);
    {
        static n0_horario_dia_t sig;
        int32_t hasta;
        n0_almacen_horario(HORARIO_MIE + 1, &sig, &hasta);
        COMPRUEBA(sig.n > 0 && t.n == 1 + sig.n && t.total == 1 && !strcmp(t.titulo, "HORARIO DE HOY") &&
                      !strncmp(f[1].dato, "mañana ", strlen("mañana ")), "solo, salen %d y la segunda es «%s»", t.n, f[1].dato);
    }
    // El domingo no hay nada: el sábado, acabado lo suyo, no se inventa un «mañana».
    static n0_horario_dia_t d;
    for (int dia = HORARIO_MIE; dia < HORARIO_MIE + 14; dia++) {
        int32_t hasta;
        n0_almacen_horario(dia + 1, &d, &hasta);
        n0_trozo(&t, N0_TROZO_HORARIO, (int64_t)dia * 86400 + 1439 * 60 + 59, 0, f, 6, false);
        const bool manana = !strcmp(t.titulo, "HORARIO DE MAÑANA");
        static n0_horario_dia_t h;
        n0_almacen_horario(dia, &h, &hasta);
        const bool queda = h.n && h.b[h.n - 1].fin > 1439;
        COMPRUEBA(manana == (!queda && d.n > 0) && (!manana || t.total == d.n), "el día %d, de noche, sale mal", dia);
    }

    e = n0_almacen_crear(&al, 80);
    n0_almacen_fijar(&al, e, 80, 1, CALENDARIO, sizeof(CALENDARIO));
    for (int max = 1; max <= 12; max++) {
        n0_trozo(&t, N0_TROZO_CALENDARIO, hoy, 0, f, max, false);
        COMPRUEBA(t.n > 0 && t.n <= max, "caben %d eventos y salen %d", max, t.n);
        for (int i = 0; i < t.n; i++)
            for (int k = 0; k < i; k++)
                COMPRUEBA(strcmp(f[i].texto, f[k].texto) || strcmp(f[i].dato, f[k].dato), "«%s» sale dos veces", f[i].texto);
    }

    // La compra: lo marcado no sale, y cuarenta y cinco cosas caben al apagar en dos columnas.
    for (int i = 0; i < 46; i++) {
        char txt[24];
        snprintf(txt, sizeof(txt), "Cosa número %d", i);
        e = n0_almacen_crear(&al, 10);
        n0_almacen_fijar(&al, e, 10, 1, txt, (uint16_t)strlen(txt));
    }
    const uint8_t uno = 1;
    n0_almacen_fijar(&al, e, 10, 2, &uno, 1);
    n0_trozo(&t, N0_TROZO_COMPRA, 0, 0, f, 6, false);
    COMPRUEBA(t.n == 6 && t.total == 45 && !strcmp(t.cuenta, "PENDIENTES: 45") && t.casillas, "la compra sale mal");

    static n0_lanzador_t l;
    static n0_servicios_t sv;
    static uint8_t bits[N0_PANEL_ANCHO * N0_PANEL_ALTO / 8];
    n0_lienzo_t lz;
    n0_lienzo_init(&lz, bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
    sv = N0_SERVICIOS_ALMACEN;
    sv.tablero_hora = hora_de_prueba;
    n0_lanzador_init(&l, &sv, reloj_falso);
    COMPRUEBA(!n0_pintar_apagado(&l, &lz, n0_tema(0), "1.0", f), "sin elegir nada va el logotipo");
    sv.gusto = ver_p;
    g_ahora_s = hoy + 600 * 60;
    for (int tema = 0; tema < N0_TEMAS; tema++)
        for (uint32_t c = 1; c < 0x600; c++) {
            uint8_t cuales[N0_TROZOS_APAGADO];
            if (tema && c % 7 != (uint32_t)tema) continue;
            g_ver_p[N0_GUSTO_APAGADO] = (int)c;
            // No hay ni recordatorios ni previsión: esos dos no salen, y a solas va la portada.
            int esperados = 0;
            for (int k = n0_trozos_leer(c, cuales); k-- > 0;) esperados += cuales[k] != N0_TROZO_RECORDATORIOS && cuales[k] != N0_TROZO_CLIMA;
            const bool pinta = n0_pintar_apagado(&l, &lz, n0_tema(tema), "1.0", f);
            COMPRUEBA(pinta == (esperados > 0), "la de apagado %x sale mal en %s", (unsigned)c, n0_tema(tema)->nombre);
            COMPRUEBA(!pinta || paneles_de(n0_ultima_vista()) == esperados, "al apagar, con %x salen %d widgets", (unsigned)c, paneles_de(n0_ultima_vista()));
            if (c >= 0x60) continue;
            g_ver_p[N0_GUSTO_INICIO] = (int)c;
            n0_pintar(&l, &lz, n0_tema(tema));
            COMPRUEBA(paneles_de(n0_ultima_vista()) == esperados, "en el inicio, con %x salen %d widgets", (unsigned)c, paneles_de(n0_ultima_vista()));
        }
    g_ver_p[N0_GUSTO_INICIO] = N0_TROZOS_DE_FABRICA;
    g_ver_p[N0_GUSTO_APAGADO] = 0;
    g_ahora_s = 0;
    n0_almacen_activar(NULL);
}

int main(void) {
    test_rellenos_por_bytes();
    printf("pruebas del núcleo de nitr0S\n");
    test_validacion();
    test_utf8();
    test_lienzo();
    test_maquetas();
    test_mover_el_cursor_cambia_poca_anchura();
    test_mayusculas();
    test_lo_hecho_va_en_negativo();
    test_la_ultima_tarjeta_cabe();
    test_los_tres_recordatorios_mas_proximos();
    test_carga();
    test_cuarentena();
    test_ajustes_no_se_bloquea();
    test_plazo_es_un_fallo();
    test_siempre_se_pinta_algo();
    test_desenrollar_siempre_gana();
    test_una_app_que_falla_no_retiene_vigilia();
    test_arena_es_del_sistema();
    test_almacen();
    test_almacen_lleno();
    test_recibidas_no_entran_en_el_registro_propio();
    test_lo_recibido_se_pasa_al_gancho_en_bytes();
    test_lo_propio_que_vuelve_adelanta_los_contadores();
    test_cargar_en_el_mismo_sitio();
    test_sha256_vectores();
    test_sobre();
    test_el_registro_grande_se_sube_a_trozos();
    test_etiquetas_caben();
    test_el_texto_no_se_sale();
    test_presupuesto_de_memoria();
    test_los_iconos_tienen_un_grosor_solo();
    test_cada_cielo_es_distinto();
    test_las_ocho_apps_del_diseno();
    test_horario_formato();
    test_horario_app();
    test_repetir();
    test_completar_lo_que_se_repite();
    test_calendario_formato();
    test_calendario_app();
    test_avisos_y_alarma();
    test_diario();
    test_pomodoro_un_ciclo();
    test_pomodoro_saltar_y_olvidar();
    test_pomodoro_guardar();
    test_pomodoro_cuentas();
    test_pomodoro_app();
    test_tareas_no_ensena_la_compra();
    test_recordatorios_con_fecha();
    test_libros_de_la_pi();
    test_orden_de_los_libros();
    test_muchos_libros();
    test_los_bancos_salen_por_su_puerta();
    test_edicion();
    test_noticias_se_leen_y_se_marcan();
    test_la_prevision();
    test_la_app_del_clima();
    test_lo_que_se_reescribe_no_llena_nada();
    test_perder_el_registro_no_pierde_lo_tachado();
    test_los_registros_no_se_llenan();
    test_letra_de_leer_alineada();
    test_repaso_codificado();
    test_autonomia();
    test_autonomia_apagado();
    test_pantalla_de_bateria();
    test_subir_repasos();
    test_un_banco_grande_sale_entero();
    test_planificador();
    test_los_repasos_salen_cuando_tocan();
    test_test_entra_por_dos_puertas();
    test_una_lista_pinta_su_rotulo();
    test_el_lector_del_banco_lee_un_banco();
    test_el_lector_del_banco_entiende_los_escapes();
    test_una_llave_en_el_enunciado_no_descuadra_el_banco();
    test_el_lector_del_banco_avisa_cuando_recorta();
    test_un_banco_roto_no_da_preguntas_a_medias();
    test_tareas_vacia_dice_que_hacer();
    test_teclas();
    test_sincronizar_es_del_shell();
    test_poner_a_punto_hace_las_dos();
    test_silabas();
    test_paginas_de_libro();
    test_leer_un_libro();
    test_libro_sin_convertir_se_pide();
    test_teclado_se_mueve_y_da_la_vuelta();
    test_teclado_escribe_tildes_y_mayuscula_inicial();
    test_olvidar_una_red();
    test_novedad();
    test_anuncio_de_firmware();
    test_el_orden_de_las_apps();
    test_la_app_store();
    test_tarjetas();
    test_notas();
    test_pantalla_de_version();
    test_los_temas();
    test_los_paneles_llenan_el_sitio();
    test_los_trozos();
    test_sincronizar_sin_red_no_rompe_ajustes();
    test_lo_tecleado_se_guarda();
    test_lo_marcado_se_va_a_completados_tras_su_margen();
    test_sin_plazo_lo_marcado_se_va_en_el_acto();
    test_el_wifi_pide_buscar_y_recoge_el_resultado();
    test_la_clave_tecleada_llega_entera_con_su_red();
    test_el_wifi_apagado_no_ensena_redes();
    test_nadie_se_queda_con_atras_para_siempre();
    test_teclado_borra_caracteres_y_no_bytes();
    test_teclado_respeta_el_tope();
    test_teclado_cierra_y_cancela();
    test_ventana();
    test_prensado();
    test_diccionario();
    test_teclado_sugiere();
    test_teclado_aprende();
    test_teclado_sugiere_no_se_rompe();
    test_ajustes_sincronizar();
    test_ajustes_teclado();
    test_la_barra_ensena_lo_que_hace_mantener();
    test_la_rejilla_de_inicio_se_mueve_en_cruz();
    test_el_tablero_dice_la_hora_y_la_sincronizacion();
    test_el_tablero_dice_el_tiempo();
    test_la_pila_dibuja_lo_que_queda();
    test_en_una_lista_derecha_es_bajar();
    test_lo_que_se_cambia_en_el_panel();
    printf("%d comprobaciones, %d fallos\n", hechas, fallos);
    return fallos == 0 ? 0 : 1;
}
