// El aparato dentro del navegador.
//
// Expone a JavaScript lo mismo que el aparato de verdad expone al mundo: una
// pantalla que mirar y unos botones que pulsar. Nada más. El núcleo, el
// lanzador, el árbitro, las apps y el renderizador son LOS MISMOS FICHEROS que
// se compilan para el simulador y que irán en el Xteink.
//
// Lo que no viene de serie en un navegador, y por tanto entra por la costura:
// el reloj (lo pone JavaScript) y la red (fetch, desde el lado de JS).
#include <stdint.h>

#include "../nucleo/almacen.h"
#include "../nucleo/lanzador.h"
#include "../apps/registro.h"
#include "../nucleo/render.h"
#include "../nucleo/sinc.h"

#include "../nucleo/panel.h"

// El ANCHO es el del panel: así el texto sale al mismo tamaño relativo que en
// el aparato y el diseño es el mismo. El ALTO, en cambio, lo dice el móvil al
// arrancar, porque una pantalla de móvil es más larga que el panel y dejar
// bandas negras arriba y abajo no es usar el móvil, es enseñarle una foto del
// aparato. Lo único que cambia es que caben más filas; el reparto lo calcula
// el mismo renderizador de siempre.
#define ANCHO N0_PANEL_ANCHO
#define ALTO_MAX 2048

static int16_t g_alto = N0_PANEL_ALTO;

// La maqueta del móvil: la misma que la del aparato, SIN la barra de
// acciones. En el Xteink la barra es lo que dice qué hace cada uno de los
// cuatro botones y sin ella el aparato sería inusable; en un móvil las
// acciones se hacen con gestos sobre lo que se ve, y una fila de etiquetas
// que no se pueden pulsar solo ocupa sitio. El resto —tipos, alturas,
// márgenes, reglas, selección invertida— es idéntico, que es lo que hace que
// esto siga siendo el mismo aparato.
static n0_maqueta_t MAQ_MOVIL;

extern const n0_app_t n0_app_listas;
extern const n0_app_t n0_app_tests;
extern const n0_app_t n0_app_estado;
extern const n0_maqueta_t n0_maqueta_densa;

// JavaScript da la hora: el navegador la tiene y el núcleo no debe pedirla por
// su cuenta a nadie.
extern uint64_t js_ahora_us(void);

// La hora de un recordatorio la escribe JavaScript, que tiene `Date` y el huso
// del navegador. El núcleo no: sabe que el campo es un instante y nada más.
extern void js_formato_instante(int64_t segundos, char *buf, int cap);
extern int64_t js_ahora_s(void);
extern int32_t js_desfase_s(int64_t segundos);

static uint8_t g_bits[((ANCHO + 7) / 8) * ALTO_MAX];
static uint8_t g_log[32 * 1024];
static uint8_t g_valores[64 * 1024];

static n0_almacen_t AL;
static n0_sinc_t SI;
static n0_lanzador_t LA;
static n0_arbitro_t AR;
static n0_contabilidad_t CO;
static n0_lienzo_t LZ;
static n0_servicios_t SV;

// Declarada por delante porque sinc_respuesta la usa. SIN `static`: una
// declaración estática le quitaría el enlace externo a la definición de abajo
// y el enlazador tiraría la exportación en silencio, que es exactamente lo que
// pasó la primera vez.
void pintar(void);

static n0_dueno_t dueno(uint16_t t) {
    (void)t;
    return N0_DUENO_COMPARTIDO;
}

static n0_err_t sv_bateria(n0_ctx_t *c, int *pct, int *mv, bool *cargando) {
    if (cargando) *cargando = false;  // el navegador no lo dice
    if (!(c->capacidades & N0_CAP_POWER_READ)) return N0_ERR_SIN_CAP;
    // En el móvil no hay celda que medir, y decir un número inventado sería
    // peor que decir la verdad: se declara lo que es.
    *pct = 100;
    *mv = 0;
    return N0_OK;
}

// Lo que la app de Estado enseña es el estado REAL de la sincronización, no
// uno fijo: si dice «al día» tiene que serlo.
static n0_err_t sv_sync_estado(n0_ctx_t *c, n0_sync_estado_t *out) {
    if (!(c->capacidades & N0_CAP_SYNC_STATUS)) return N0_ERR_SIN_CAP;
    if (SI.sobre_seq == 0) {
        *out = N0_SYNC_NUNCA;
    } else if (SI.fallos_seguidos > 0) {
        *out = N0_SYNC_FALLANDO;
    } else if (SI.enviado_bytes < AL.n) {
        *out = N0_SYNC_PENDIENTE;
    } else {
        *out = N0_SYNC_AL_DIA;
    }
    return N0_OK;
}

// La app de Estado pide sincronizar; la red la pone JavaScript, que es
// asíncrona. Así que aquí solo se levanta una bandera y quien llama la
// atiende: la app no sabe nada de sobres, de HMAC ni de fetch.
static int g_pide_sinc;

static n0_err_t sv_sync_forzar(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_SYNC_FORCE)) return N0_ERR_SIN_CAP;
    g_pide_sinc = 1;
    return N0_OK;
}

__attribute__((export_name("sinc_pedida"))) int sinc_pedida(void) {
    int v = g_pide_sinc;
    g_pide_sinc = 0;
    return v;
}

static n0_err_t sv_diag(n0_ctx_t *c, const char **ultimo, uint32_t *reinicios) {
    if (!(c->capacidades & N0_CAP_DIAG)) return N0_ERR_SIN_CAP;
    *ultimo = "ninguno";
    *reinicios = 0;
    return N0_OK;
}


// --- Los recordatorios de la portada -----------------------------------------
//
// La tarjeta de recordatorios de la portada es del SHELL, no de una app: se ve
// sin abrir nada, igual que el reloj o el clima. Pero los datos que enseña son
// los mismos que enseña Tareas, y eso obliga a elegir de dónde los saca.
//
// Los saca por el MISMO servicio y pidiendo el MISMO conjunto de datos que la
// app. Leer la fusión por su cuenta —recorrer AL.fus buscando el tipo 12—
// habría sido más corto y habría puesto el número «12» y el campo «4» en un
// segundo sitio: el día que el esquema cambie, la portada y la app enseñarían
// cosas distintas, y la portada es justo donde no se va a mirar.
//
// Es solo lectura y no toca la pila de pantallas: la portada no «abre» Tareas.
#define DS_RECORDATORIOS 1002u
#define MAX_RECORDATORIOS 16
#define MAX_REC_TEXTO 64

static struct {
    char texto[MAX_RECORDATORIOS][MAX_REC_TEXTO];
    char cuando[MAX_RECORDATORIOS][24];
    uint8_t hecho[MAX_RECORDATORIOS];
    int n;
} g_rec;

// Un contexto del shell con lo justo para leer. No es una app: no tiene arena,
// no entra en la pila y no puede escribir, porque leer es todo lo que la
// portada necesita hacer.
static n0_ctx_t g_ctx_portada;

static void copiar(char *destino, unsigned cap, const char *origen) {
    unsigned i = 0;
    if (!origen) { destino[0] = 0; return; }
    while (origen[i] && i + 1 < cap) { destino[i] = origen[i]; i++; }
    destino[i] = 0;
}

__attribute__((export_name("recordatorios_releer"))) int recordatorios_releer(void) {
    g_rec.n = 0;
    g_ctx_portada.app_id = "portada";
    g_ctx_portada.capacidades = N0_CAP_STORE;
    g_ctx_portada.sv = &SV;
    void *it = 0;
    if (SV.lista_abrir(&g_ctx_portada, DS_RECORDATORIOS, &it) != N0_OK) return 0;
    while (g_rec.n < MAX_RECORDATORIOS) {
        const char *t = 0, *cu = 0;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        if (SV.lista_siguiente(&g_ctx_portada, it, &t, &cu, &id, &m) != N0_OK) break;
        copiar(g_rec.texto[g_rec.n], MAX_REC_TEXTO, t);
        copiar(g_rec.cuando[g_rec.n], sizeof(g_rec.cuando[0]), cu);
        g_rec.hecho[g_rec.n] = (m == N0_MARCA_HECHO);
        g_rec.n++;
    }
    SV.lista_cerrar(&g_ctx_portada, it);
    return g_rec.n;
}

__attribute__((export_name("recordatorio_texto"))) const char *recordatorio_texto(int i) {
    return (i >= 0 && i < g_rec.n) ? g_rec.texto[i] : 0;
}
__attribute__((export_name("recordatorio_cuando"))) const char *recordatorio_cuando(int i) {
    return (i >= 0 && i < g_rec.n && g_rec.cuando[i][0]) ? g_rec.cuando[i] : 0;
}
__attribute__((export_name("recordatorio_hecho"))) int recordatorio_hecho(int i) {
    return (i >= 0 && i < g_rec.n) ? g_rec.hecho[i] : 0;
}

// --- Lo que ve JavaScript ----------------------------------------------------

__attribute__((export_name("ancho"))) int ancho(void) { return ANCHO; }
__attribute__((export_name("alto"))) int alto(void) { return g_alto; }
__attribute__((export_name("pantalla"))) uint8_t *pantalla(void) { return g_bits; }
__attribute__((export_name("pantalla_bytes"))) int pantalla_bytes(void) {
    return ((ANCHO + 7) / 8) * g_alto;
}

// El registro de salida, para que JS lo suba al servidor.
__attribute__((export_name("registro"))) uint8_t *registro(void) { return AL.log; }
__attribute__((export_name("registro_n"))) int registro_n(void) { return (int)AL.n; }
__attribute__((export_name("entidades"))) int entidades(void) { return AL.fus.n; }

// Zona donde JS deja lo que baja del servidor antes de fusionarlo.
static uint8_t g_entrada[64 * 1024];
__attribute__((export_name("entrada"))) uint8_t *entrada(void) { return g_entrada; }
__attribute__((export_name("entrada_cap"))) int entrada_cap(void) { return (int)sizeof(g_entrada); }

// --- Sincronización ----------------------------------------------------------
//
// El ciclo va PARTIDO por el transporte: C empaqueta y firma, JavaScript manda
// con fetch, y C verifica y fusiona. Así el formato del sobre y el HMAC siguen
// estando solo en C, sin una segunda implementación que pueda derivar.

static uint8_t g_salida[64 * 1024];
static uint8_t g_secreto[64];

__attribute__((export_name("salida"))) uint8_t *salida(void) { return g_salida; }
__attribute__((export_name("secreto"))) uint8_t *secreto_buf(void) { return g_secreto; }

// JS deja el secreto en secreto_buf() y llama aquí. El aparato del móvil tiene
// su propia identidad, igual que cualquier otro cliente.
__attribute__((export_name("credenciales"))) void credenciales(uint32_t device_id, int n_sec,
                                                               uint32_t dataset) {
    if (n_sec < 0 || (unsigned)n_sec > sizeof(g_secreto)) return;
    n0_sinc_init(&SI, device_id, dataset, g_secreto, (size_t)n_sec);
}

// Deja el sobre firmado en salida() y devuelve su tamaño.
__attribute__((export_name("sinc_preparar"))) int sinc_preparar(void) {
    return (int)n0_sinc_preparar(&SI, &AL, g_salida, sizeof(g_salida));
}

// JS deja la respuesta en entrada() y llama aquí con su tamaño y el código
// HTTP. Devuelve el n0_sinc_res_t.
__attribute__((export_name("sinc_respuesta"))) int sinc_respuesta(int n, int http) {
    if (n < 0 || (unsigned)n > sizeof(g_entrada)) n = 0;
    n0_sinc_res_t r = n0_sinc_respuesta(&SI, &AL, g_entrada, (size_t)n, http);
    n0_fusion_ordenar(&AL.fus);
    pintar();
    return (int)r;
}

__attribute__((export_name("sinc_pendiente"))) int sinc_pendiente(void) {
    return (int)(AL.n - (SI.enviado_bytes <= AL.n ? SI.enviado_bytes : 0));
}
__attribute__((export_name("sinc_seq"))) int sinc_seq(void) { return (int)SI.sobre_seq; }
__attribute__((export_name("sinc_fijar_seq"))) void sinc_fijar_seq(int v) {
    if (v >= 0) SI.sobre_seq = (uint64_t)v;
}


// Restaurar el registro propio al recargar la página. Sin esto, el móvil
// perdería lo que hubiera escrito sin sincronizar, que es justo lo que un
// aparato offline no puede permitirse.
__attribute__((export_name("cargar_registro"))) int cargar_registro(int n) {
    if (n <= 0 || (unsigned)n > sizeof(g_entrada)) return 0;
    size_t valido = n0_almacen_cargar(&AL, g_entrada, (size_t)n);
    n0_fusion_ordenar(&AL.fus);
    return (int)valido;
}

__attribute__((export_name("recibir"))) void recibir(int n) {
    if (n > 0 && (unsigned)n <= sizeof(g_entrada)) {
        n0_almacen_recibir(&AL, g_entrada, (size_t)n);
        n0_fusion_ordenar(&AL.fus);
    }
}

// Cuántas filas entran en "una página". En el aparato es cuántas caben en el
// panel, porque un e-ink no se desplaza: pasar de página es un refresco. Un
// móvil SÍ se desplaza, así que aquí no hay páginas: la lista entera está en
// la pantalla y el dedo la recorre, que es lo que se espera de una
// aplicación.
//
// El tope no es arbitrario: el árbol de vista tiene N0_MAX_NODOS nodos y si se
// pasa queda marcado como desbordado y NO se pinta. Así que se deja sitio para
// la pantalla, la lista, la barra y sus acciones.
#define FPP_MOVIL (N0_MAX_NODOS - 16)

static void fijar_fpp(void) { n0_apps_fijar_fpp(&LA, FPP_MOVIL); }

__attribute__((export_name("pintar"))) void pintar(void) {
    n0_lienzo_init(&LZ, g_bits, ANCHO, g_alto);
    n0_pintar(&LA, &LZ, &MAQ_MOVIL);
}

__attribute__((export_name("arrancar"))) void arrancar(uint32_t device_id, int alto_px) {
    MAQ_MOVIL = n0_maqueta_densa;
    MAQ_MOVIL.sin_barra = true;
    g_alto = (int16_t)(alto_px < N0_PANEL_ALTO ? N0_PANEL_ALTO
                                               : (alto_px > ALTO_MAX ? ALTO_MAX : alto_px));

    n0_almacen_init(&AL, g_log, sizeof(g_log), device_id, dueno, g_valores, sizeof(g_valores));
    n0_almacen_activar(&AL);
    n0_almacen_formato_instante(js_formato_instante);
    n0_almacen_reloj(js_ahora_s, js_desfase_s);

    SV = N0_SERVICIOS_ALMACEN;
    SV.bateria = sv_bateria;
    SV.diag = sv_diag;
    SV.sync_estado = sv_sync_estado;
    SV.sync_forzar = sv_sync_forzar;

    n0_lanzador_init(&LA, &SV, js_ahora_us);
    n0_arbitro_init(&AR, &CO, js_ahora_us);
    n0_lanzador_arbitro(&LA, &AR);
    n0_arbitro_despertar(&AR, N0_DESPERTAR_BOTON);

    n0_registrar_apps(&LA);
    pintar();  // arranca en la pantalla de inicio del lanzador
}

// Abrir la app número N de la pantalla de inicio. El número es su POSICIÓN en
// el registro, que es la misma que ocupa su icono en la rejilla.
//
// Antes aquí había tres identificadores escritos a mano —«listas», «tests»,
// «estado»— y un comentario que decía qué número era cuál. En cuanto cambió la
// lista de apps, el comentario pasó a mentir y los números a señalar a otra
// cosa. Ahora sale del mismo sitio que la pantalla, así que no puede.
__attribute__((export_name("abrir"))) void abrir(int cual) {
    if (cual < 0 || cual >= LA.n_apps) return;
    n0_abrir(&LA, LA.apps[cual].app->id, true);
    fijar_fpp();
    pintar();
}

__attribute__((export_name("pulsar"))) void pulsar(int accion, int repeticiones) {
    n0_evento_t ev = {N0_EV_ACCION, (uint8_t)accion, (uint8_t)(repeticiones > 0 ? repeticiones : 1), 0};
    n0_evento(&LA, &ev);
    fijar_fpp();
    pintar();
}

__attribute__((export_name("hay_app"))) int hay_app(void) { return n0_activa(&LA) >= 0; }

// Qué acciones tiene la pantalla ACTUAL. En el móvil no se pinta ninguna
// etiqueta, pero los gestos sí necesitan saber si esta pantalla tiene un
// "elegir" o un "atrás": deslizar hacia atrás donde no hay atrás no debe
// hacer nada, y eso lo dice el FIRMWARE, no una lista escrita en JavaScript.
__attribute__((export_name("barra_n"))) int barra_n(void) {
    const n0_vista_t *v = n0_ultima_vista();
    int n = 0;
    for (int16_t k = 0; k < v->n; k++)
        if (v->nodos[k].tipo == N0_NODO_ACCION) n++;
    return n;
}

__attribute__((export_name("barra_accion"))) int barra_accion(int hueco) {
    const n0_vista_t *v = n0_ultima_vista();
    int n = 0;
    for (int16_t k = 0; k < v->n; k++) {
        if (v->nodos[k].tipo != N0_NODO_ACCION) continue;
        if (n == hueco) return v->nodos[k].accion;
        n++;
    }
    return -1;
}

// Geometría de las filas, para traducir un toque a un número de fila. La dice
// el firmware, igual que la barra: así tocar la tercera fila elige la tercera
// fila, también cuando la maqueta cambie de alturas.
__attribute__((export_name("fila_y"))) int fila_y(void) { return n0_cuerpo_y(&MAQ_MOVIL); }
__attribute__((export_name("fila_alto"))) int fila_alto(void) { return MAQ_MOVIL.alto_fila; }
__attribute__((export_name("filas_por_pagina"))) int filas_por_pagina(void) {
    return n0_filas_por_pagina(&MAQ_MOVIL, g_alto);
}

// ¿Hay una lista en la pantalla actual? Si no, tocar el cuerpo no selecciona
// nada y vale como «elegir».
__attribute__((export_name("hay_lista"))) int hay_lista(void) {
    const n0_vista_t *v = n0_ultima_vista();
    for (int16_t k = 0; k < v->n; k++)
        if (v->nodos[k].tipo == N0_NODO_LISTA || v->nodos[k].tipo == N0_NODO_PREGUNTA) return 1;
    return 0;
}

// Cuántas filas tiene de verdad la lista de la pantalla, para no seleccionar
// un hueco vacío.
__attribute__((export_name("filas_visibles"))) int filas_visibles(void) {
    const n0_vista_t *v = n0_ultima_vista();
    for (int16_t k = 0; k < v->n; k++) {
        if (v->nodos[k].tipo != N0_NODO_LISTA && v->nodos[k].tipo != N0_NODO_PREGUNTA) continue;
        int n = 0;
        for (int16_t h = v->nodos[k].hijo; h >= 0; h = v->nodos[h].hermano) n++;
        int fpp = n0_filas_por_pagina(&MAQ_MOVIL, g_alto);
        return n < fpp ? n : fpp;
    }
    return 0;
}

// --- El árbol de vista, tal cual ---------------------------------------------
//
// Aquí está la diferencia entre el móvil y el aparato, y es la que el diseño
// ya preveía: el MISMO árbol de vista, DOS renderizadores. El aparato lo pinta
// en C sobre un e-ink de un bit; el móvil lo pinta en HTML, con lo que un
// móvil sabe hacer —desplazarse, resaltar lo elegido, tipografía del sistema,
// zonas de toque de verdad—. No es un emulador de píxeles: el brief rechaza
// expresamente el emulador píxel a píxel, y con razón, porque copiar las
// limitaciones de un panel de un bit a una pantalla que no las tiene no da
// fidelidad, da una aplicación peor.
//
// Se exponen accesos uno a uno en vez de serializar el árbol: así no hay un
// formato nuevo que mantener al día ni un segundo sitio donde se pueda
// desincronizar del tipo.
static const n0_nodo_t *nodo(int i) {
    const n0_vista_t *v = n0_ultima_vista();
    return (i >= 0 && i < v->n) ? &v->nodos[i] : 0;
}

__attribute__((export_name("v_n"))) int v_n(void) { return n0_ultima_vista()->n; }
__attribute__((export_name("v_tipo"))) int v_tipo(int i) { const n0_nodo_t *x = nodo(i); return x ? x->tipo : -1; }
__attribute__((export_name("v_marca"))) int v_marca(int i) { const n0_nodo_t *x = nodo(i); return x ? x->marca : 0; }
__attribute__((export_name("v_accion"))) int v_accion(int i) { const n0_nodo_t *x = nodo(i); return x ? x->accion : -1; }
__attribute__((export_name("v_hijo"))) int v_hijo(int i) { const n0_nodo_t *x = nodo(i); return x ? x->hijo : -1; }
__attribute__((export_name("v_hermano"))) int v_hermano(int i) { const n0_nodo_t *x = nodo(i); return x ? x->hermano : -1; }
__attribute__((export_name("v_modo"))) int v_modo(int i) { const n0_nodo_t *x = nodo(i); return x ? x->modo : 0; }
__attribute__((export_name("v_sel"))) int v_sel(int i) { const n0_nodo_t *x = nodo(i); return x ? x->sel : -1; }
__attribute__((export_name("v_pagina"))) int v_pagina(int i) { const n0_nodo_t *x = nodo(i); return x ? x->pagina : 0; }
__attribute__((export_name("v_paginas"))) int v_paginas(int i) { const n0_nodo_t *x = nodo(i); return x ? x->paginas : 0; }
__attribute__((export_name("v_a"))) const char *v_a(int i) { const n0_nodo_t *x = nodo(i); return x ? x->a : 0; }
__attribute__((export_name("v_b"))) const char *v_b(int i) { const n0_nodo_t *x = nodo(i); return x ? x->b : 0; }
__attribute__((export_name("v_c"))) const char *v_c(int i) { const n0_nodo_t *x = nodo(i); return x ? x->c : 0; }

// En qué página va la lista de la pantalla, y cuántas hay. Lo necesita el
// gesto de arrastrar hacia abajo: en la primera página ese gesto es
// "actualizar", como en cualquier aplicación de móvil, y en las demás es
// "página anterior". Cuál de las dos cosas es depende del estado de la lista,
// que lo sabe el firmware y no JavaScript.
__attribute__((export_name("pagina"))) int pagina(void) {
    const n0_vista_t *v = n0_ultima_vista();
    for (int16_t k = 0; k < v->n; k++)
        if (v->nodos[k].tipo == N0_NODO_LISTA || v->nodos[k].tipo == N0_NODO_PREGUNTA)
            return v->nodos[k].pagina;
    return 0;
}
__attribute__((export_name("paginas"))) int paginas(void) {
    const n0_vista_t *v = n0_ultima_vista();
    for (int16_t k = 0; k < v->n; k++)
        if (v->nodos[k].tipo == N0_NODO_LISTA || v->nodos[k].tipo == N0_NODO_PREGUNTA)
            return v->nodos[k].paginas;
    return 0;
}

// Cambiar de alto sin reiniciar: el móvil gira, o el navegador cambia de
// tamaño, y entonces caben otras tantas filas. Se recalcula el reparto y se
// repinta; no se pierde en qué pantalla estaba.
__attribute__((export_name("fijar_alto"))) void fijar_alto(int alto_px) {
    int16_t nuevo = (int16_t)(alto_px < N0_PANEL_ALTO ? N0_PANEL_ALTO
                                                      : (alto_px > ALTO_MAX ? ALTO_MAX : alto_px));
    if (nuevo == g_alto) return;
    g_alto = nuevo;
    fijar_fpp();
    pintar();
}

// Tocar la fila visible N. Es el evento de selección directa, no un invento
// del navegador.
__attribute__((export_name("tocar_fila"))) void tocar_fila(int i) {
    n0_evento_t ev = {N0_EV_FILA, 0, 1, (uint32_t)(i < 0 ? 0 : i)};
    n0_evento(&LA, &ev);
    fijar_fpp();
    pintar();
}
