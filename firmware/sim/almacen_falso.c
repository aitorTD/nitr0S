// Almacén de mentira para el simulador.
//
// Es un sustituto temporal del almacén de verdad, que hablará el formato del
// registro de operaciones de diseno/registro-de-operaciones-y-sincronizacion.md
// y sincronizará con el servidor. Lo único que hace falta hoy es mover las
// apps y poder verlas.
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"

#define MAX_ITEMS 24

typedef struct {
    uint32_t ds;  // a qué conjunto pertenece: el falso tampoco puede mezclarlos
    uint32_t id;
    char texto[64];
    char cuando[24];
    uint8_t marca;
} item_t;

static item_t g_items[MAX_ITEMS];
static int g_n;
static int g_cursor;
static uint32_t g_ds_abierto;
static n0_sync_estado_t g_sync = N0_SYNC_PENDIENTE;
static n0_reloj_estado_t g_reloj = N0_RELOJ_FIABLE;
static int g_sync_forzados;

void almacen_reset(void) {
    g_n = 0;
    g_sync_forzados = 0;
}

void almacen_poner_en(uint32_t ds, uint32_t id, const char *texto, const char *cuando,
                      uint8_t marca);

// Lo de siempre: un artículo de la compra. Se deja con esta firma porque es
// lo que llaman los guiones, y añadir el conjunto a todas las llamadas para
// escribir «1001» noventa veces no aclara nada.
void almacen_poner(uint32_t id, const char *texto, uint8_t marca) {
    almacen_poner_en(1001u, id, texto, NULL, marca);
}

// El falso ignoraba el conjunto de datos igual que lo ignoraba el de verdad,
// y con una sola app con lista eso no se notaba. Con dos, el simulador
// enseñaría la compra dentro de Tareas: un fallo que NO está en el aparato,
// que es la peor clase de fallo que puede tener un simulador.
void almacen_poner_en(uint32_t ds, uint32_t id, const char *texto, const char *cuando,
                      uint8_t marca) {
    if (g_n >= MAX_ITEMS) return;
    g_items[g_n].ds = ds;
    g_items[g_n].id = id;
    snprintf(g_items[g_n].texto, sizeof(g_items[g_n].texto), "%s", texto);
    snprintf(g_items[g_n].cuando, sizeof(g_items[g_n].cuando), "%s", cuando ? cuando : "");
    g_items[g_n].marca = marca;
    g_n++;
}

void almacen_reloj(n0_reloj_estado_t r) { g_reloj = r; }
void almacen_sync(n0_sync_estado_t s) { g_sync = s; }
int almacen_sync_forzados(void) { return g_sync_forzados; }

static n0_err_t lista_abrir(n0_ctx_t *c, uint32_t ds, void **it) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (ds != 1001u && ds != 1002u) return N0_ERR_NO_ENCONTRADO;
    g_ds_abierto = ds;
    g_cursor = 0;
    *it = &g_cursor;
    return N0_OK;
}

static n0_err_t lista_siguiente(n0_ctx_t *c, void *it, const char **texto,
                                const char **secundario, n0_id_t *id, uint8_t *marca) {
    (void)c;
    int *cur = (int *)it;
    while (*cur < g_n && g_items[*cur].ds != g_ds_abierto) (*cur)++;
    if (*cur >= g_n) return N0_ERR_NO_ENCONTRADO;
    *texto = g_items[*cur].texto;
    if (secundario) *secundario = g_items[*cur].cuando[0] ? g_items[*cur].cuando : NULL;
    id->creador = 0;
    id->seq = g_items[*cur].id;
    *marca = g_items[*cur].marca;
    (*cur)++;
    return N0_OK;
}

static n0_err_t lista_cerrar(n0_ctx_t *c, void *it) {
    (void)c;
    (void)it;
    return N0_OK;
}

static n0_err_t marcar(n0_ctx_t *c, uint32_t ds, n0_id_t id, bool hecho) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    for (int i = 0; i < g_n; i++) {
        if (g_items[i].ds == ds && g_items[i].id == id.seq) {
            g_items[i].marca = hecho ? N0_MARCA_HECHO : N0_MARCA_NINGUNA;
            return N0_OK;
        }
    }
    return N0_ERR_NO_ENCONTRADO;
}

static n0_err_t sync_estado(n0_ctx_t *c, n0_sync_estado_t *out) {
    if (!(c->capacidades & N0_CAP_SYNC_STATUS)) return N0_ERR_SIN_CAP;
    *out = g_sync;
    return N0_OK;
}

static n0_err_t sync_forzar(n0_ctx_t *c) {
    if (!(c->capacidades & N0_CAP_SYNC_FORCE)) return N0_ERR_SIN_CAP;
    g_sync_forzados++;
    g_sync = N0_SYNC_AL_DIA;
    return N0_OK;
}

static n0_err_t bateria(n0_ctx_t *c, int *pct, int *mv, bool *cargando) {
    if (!(c->capacidades & N0_CAP_POWER_READ)) return N0_ERR_SIN_CAP;
    *pct = 72;
    *mv = 3894;
    if (cargando) *cargando = true;
    return N0_OK;
}

static n0_err_t reloj_estado(n0_ctx_t *c, n0_reloj_estado_t *out) {
    if (!(c->capacidades & N0_CAP_TIME_STATUS)) return N0_ERR_SIN_CAP;
    *out = g_reloj;
    return N0_OK;
}

static n0_err_t diag(n0_ctx_t *c, const char **ultimo, uint32_t *reinicios) {
    if (!(c->capacidades & N0_CAP_DIAG)) return N0_ERR_SIN_CAP;
    *ultimo = "ninguno";
    *reinicios = 0;
    return N0_OK;
}

// --- Unos libros de mentira --------------------------------------------------
//
// Existen para poder mirar la estantería sin el aparato y sin tarjeta, que es
// de lo que va el simulador. El texto es el mismo párrafo repetido: lo que se
// comprueba aquí es la maqueta —dónde cae la portada, si el título se corta,
// si la barra de avance cuadra—, no el contenido.
static const struct {
    const char *id, *titulo;
    uint32_t bytes, leido;
    bool portada;
} LIBROS_FALSOS[] = {
    {"moby-dick", "Moby Dick", 1200000, 384000, true},
    {"la-regenta", "La Regenta", 1800000, 36000, true},
    {"el-quijote", "Don Quijote de la Mancha", 2100000, 2100000, false},
    {"ensayo-sobre-la-ceguera", "Ensayo sobre la ceguera", 620000, 0, true},
};
#define N_LIBROS_FALSOS ((int)(sizeof(LIBROS_FALSOS) / sizeof(LIBROS_FALSOS[0])))

static n0_err_t libros_n(n0_ctx_t *c, int *n) {
    (void)c;
    if (n) *n = N_LIBROS_FALSOS;
    return N0_OK;
}

static n0_err_t libros_info(n0_ctx_t *c, int i, n0_libro_t *out) {
    (void)c;
    if (i < 0 || i >= N_LIBROS_FALSOS || !out) return N0_ERR_ARG;
    memset(out, 0, sizeof(*out));
    snprintf(out->id, sizeof(out->id), "%s", LIBROS_FALSOS[i].id);
    snprintf(out->titulo, sizeof(out->titulo), "%s", LIBROS_FALSOS[i].titulo);
    out->bytes = LIBROS_FALSOS[i].bytes;
    out->leido = LIBROS_FALSOS[i].leido;
    out->portada = LIBROS_FALSOS[i].portada;
    return N0_OK;
}

static n0_err_t libros_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf,
                             uint32_t tope, uint32_t *puestos) {
    (void)c;
    (void)id;
    (void)desde;
    static const char PARRAFO[] =
        "Llamadme Ismael. Hace unos años, no importa cuántos exactamente, "
        "teniendo poco o ningún dinero en el bolsillo, y nada en particular "
        "que me interesara en tierra, pensé en navegar un poco y ver la parte "
        "acuática del mundo. Es un modo que tengo de echar fuera la "
        "melancolía y regular la circulación.\n\n";
    uint32_t n = 0;
    while (n + sizeof(PARRAFO) - 1 < tope) {
        memcpy(buf + n, PARRAFO, sizeof(PARRAFO) - 1);
        n += (uint32_t)(sizeof(PARRAFO) - 1);
    }
    if (puestos) *puestos = n;
    return N0_OK;
}

static n0_err_t libros_marcar(n0_ctx_t *c, const char *id, uint32_t leido) {
    (void)c;
    (void)id;
    (void)leido;
    return N0_OK;
}

// Una portada de mentira que no es un cuadrado negro: un marco, una banda
// arriba y unas rayas donde iría el título. Sirve para ver si el dibujo cae
// donde tiene que caer, que es lo único que se puede comprobar sin tarjeta.
static n0_err_t libros_portada(n0_ctx_t *c, const char *id, uint8_t *bits, int16_t ancho,
                               int16_t alto) {
    (void)c;
    if (!bits || ancho <= 0 || alto <= 0) return N0_ERR_ARG;
    int paso = (ancho + 7) / 8;
    memset(bits, 0, (size_t)paso * alto);
    int semilla = id ? (int)strlen(id) : 0;
    for (int16_t y = 0; y < alto; y++) {
        for (int16_t x = 0; x < ancho; x++) {
            int tinta = 0;
            if (y >= alto / 6 && y < alto / 6 + alto / 12) tinta = 1;  // la banda
            if (y > alto * 2 / 3 && y < alto * 2 / 3 + 3) tinta = 1;
            if (y > alto * 2 / 3 + 8 && y < alto * 2 / 3 + 11 && x < ancho * 2 / 3) tinta = 1;
            if (((x + y + semilla) % 17) == 0 && y > alto / 3 && y < alto * 3 / 5) tinta = 1;
            if (tinta) bits[y * paso + x / 8] |= (uint8_t)(0x80 >> (x % 8));
        }
    }
    return N0_OK;
}

const n0_servicios_t ALMACEN_FALSO = {
    .lista_abrir = lista_abrir,
    .lista_siguiente = lista_siguiente,
    .lista_cerrar = lista_cerrar,
    .marcar = marcar,
    .sync_estado = sync_estado,
    .sync_forzar = sync_forzar,
    .bateria = bateria,
    .reloj_estado = reloj_estado,
    .diag = diag,
    .libros_n = libros_n,
    .libros_info = libros_info,
    .libros_texto = libros_texto,
    .libros_marcar = libros_marcar,
    .libros_portada = libros_portada,
};
