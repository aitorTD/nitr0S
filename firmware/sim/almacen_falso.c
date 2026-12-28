// Almacén de mentira para el simulador.
//
// Es un sustituto temporal del almacén de verdad, que hablará el formato del
// registro de operaciones de diseno/registro-de-operaciones-y-sincronizacion.md
// y sincronizará con el servidor. Lo único que hace falta hoy es mover las
// apps y poder verlas.
#include <stdio.h>
#include <string.h>

#include "almacen_falso.h"
#include "../nucleo/agenda.h"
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
    if (ds != 1001u && ds != 1002u && ds != 1003u && ds != 1004u && ds != 1006u)
        return N0_ERR_NO_ENCONTRADO;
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
    if (cargando) *cargando = strcmp(c->app_id, "estado") != 0;
    return N0_OK;
}

int g_gustos_falsos[N0_GUSTO__N] = {[N0_GUSTO_INICIO] = 1, [N0_GUSTO_SINC] = N0_SINC_DE_FABRICA};  // con ellos pinta el guion
static int gusto(n0_ctx_t *c, n0_gusto_t cual, int poner) {
    (void)c;
    if (poner >= 0) g_gustos_falsos[cual] = poner;
    return g_gustos_falsos[cual];
}

static n0_err_t fw_estado(n0_ctx_t *c, n0_fw_t *out) {
    (void)c;
    *out = (n0_fw_t){.estado = N0_FW_LISTA, .corriente = true, .bajado = 100, .esta = "1.0.0+4f0c2ab",
                     .nueva = "1.1.0+9be17d3", .anterior = "0.9.2+405cd87"};
    return N0_OK;
}
static n0_err_t fw_poner(n0_ctx_t *c, bool anterior) { (void)c; (void)anterior; return N0_OK; }

static int bateria_horas(n0_ctx_t *c) { (void)c; return 107; }

static n0_err_t bateria_historia(n0_ctx_t *c, n0_bateria_historia_t *out) {
    if (!(c->capacidades & N0_CAP_POWER_READ)) return N0_ERR_SIN_CAP;
    // Nueve días: carga, cinco de uso, otra carga, y de esta, dos días apagado en medio.
    for (int i = 0; i < N0_NIVELES; i++) {
        const int k = i - (N0_NIVELES - 108);
        const bool cable = (k >= 0 && k < 2) || (k >= 62 && k < 65), apagado = k >= 76 && k < 100;
        int pct = k < 2 ? 100 : k < 62 ? 100 - (k - 2) * 8 / 5 : k < 65 ? 4 + (k - 61) * 32
                : 100 - ((k < 76 ? k : k < 100 ? 76 : k - 24) - 64) * 4 / 3 - (k >= 88 ? 1 : 0);
        if (pct > 100) pct = 100;
        const bool nada = k < 0 || i % 12 == 2 || i % 12 == 3 || (apagado && k != 76 && k != 88);
        out->niveles[i] = nada ? 0 : (uint16_t)((pct + 1) | (cable ? N0_NIVEL_CABLE : 0) | (apagado ? N0_NIVEL_APAGADO : 0));
    }
    out->niveles[N0_NIVELES - 1] = 73;
    out->fin_local_s = 1766404800 + 12 * 3600;
    out->gasto_dia[N0_ENCENDIDO] = 161;
    out->gasto_dia[N0_APAGADO] = 6;
    return N0_OK;
}

static n0_err_t reloj_estado(n0_ctx_t *c, n0_reloj_estado_t *out) {
    if (!(c->capacidades & N0_CAP_TIME_STATUS)) return N0_ERR_SIN_CAP;
    *out = g_reloj;
    return N0_OK;
}

static n0_err_t diag(n0_ctx_t *c, const char **ultimo, uint32_t *reinicios) {
    if (!(c->capacidades & N0_CAP_DIAG)) return N0_ERR_SIN_CAP;
    *ultimo = "";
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
    const char *id, *titulo, *autor;
    uint32_t bytes, leido;
    bool portada;
} LIBROS_FALSOS[] = {
    {"moby-dick", "Moby Dick", "Herman Melville", 1200000, 384000, true},
    {"la-regenta", "La Regenta", "Leopoldo Alas «Clarín»", 1800000, 0, true},
    {"el-quijote", "Don Quijote de la Mancha", "Miguel de Cervantes", 2100000, 2099600, false},
    {"ensayo-sobre-la-ceguera", "Ensayo sobre la ceguera", "José Saramago", 620000, 0, true},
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
    snprintf(out->autor, sizeof(out->autor), "%s", LIBROS_FALSOS[i].autor);
    out->bytes = LIBROS_FALSOS[i].bytes;
    out->leido = LIBROS_FALSOS[i].leido;
    out->portada = LIBROS_FALSOS[i].portada;
    return N0_OK;
}

// El texto es un ciclo que se repite, servido POR POSICIÓN: pedir desde el byte N
// da lo que hay en N, como un fichero. Antes daba siempre el mismo trozo, y así
// no se podía ver si pasar página y volver caía en el mismo sitio.
static const char CICLO[] =
    "\x0c\x01" "1. Espejismos\n"
    "Llamadme Ismael. Hace unos años, no importa cuántos exactamente, teniendo poco "
    "o ningún dinero en el bolsillo, y nada en particular que me interesara en tierra, "
    "pensé en navegar un poco y ver la parte acuática del mundo.\n"
    "—¿Y adónde piensa ir? —preguntó el posadero sin levantar la vista del mostrador.\n"
    "—Al sur. «Donde acaban los mapas», como decía mi abuelo.\n"
    "Es un modo que tengo de echar fuera la melancolía y regular la circulación. Cada "
    "vez que la boca se me tuerce en una mueca amarga; cada vez que en mi alma se posa "
    "un noviembre húmedo y lluvioso; cada vez que me encuentro parándome sin querer "
    "ante las tiendas de ataúdes, entonces entiendo que es más que hora de hacerme a "
    "la mar tan pronto como pueda.\n"
    "* * *\n"
    "La extraordinaria inmensidad del océano, inexplicablemente “tranquilo”, "
    "resplandecía aquella madrugada. Desconcertados, los balleneros desembarcaron "
    "silenciosamente en la península, arrastrando tras ellos sus aparejos.\n"
    "\x01" "Segunda parte: lo que encontraron al otro lado\n"
    "Nadie habló durante el desayuno. El contramaestre, corpulento y supersticioso, "
    "contemplaba la oscuridad de las aguas como quien relee una carta. Transcurrieron "
    "cuarenta minutos hasta que alguien se atrevió a preguntar por el tripulante.\n";

static n0_err_t libros_texto(n0_ctx_t *c, const char *id, uint32_t desde, char *buf,
                             uint32_t tope, uint32_t *puestos) {
    (void)c;
    const uint32_t ciclo = (uint32_t)sizeof(CICLO) - 1;
    uint32_t total = 0;
    for (int i = 0; i < N_LIBROS_FALSOS; i++)
        if (strcmp(LIBROS_FALSOS[i].id, id) == 0) total = LIBROS_FALSOS[i].bytes;
    uint32_t n = 0;
    while (n < tope && desde + n < total) {
        buf[n] = CICLO[(desde + n) % ciclo];
        n++;
    }
    while (n > 0 && desde + n < total && ((unsigned char)buf[n - 1] & 0xC0) == 0x80) n--;
    if (n > 0 && desde + n < total && ((unsigned char)buf[n - 1] & 0x80)) n--;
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

// --- El wifi de mentira ------------------------------------------------------
//
// En el ordenador no hay radio, pero la PANTALLA del wifi sí tiene que poder
// verse y probarse: es la que elige la red de casa, se maneja con seis botones
// y no se puede ir corrigiendo a base de flashear el aparato. Esto es lo que
// deja que `make todo` la recorra entera.
//
// Buscar es INSTANTÁNEO aquí, y en el aparato tarda segundos. Esa diferencia
// no se puede tapar: lo que la prueba comprueba es que la app pide y recoge
// bien, no cuánto se tarda.
static bool g_wifi_on = true;
static char g_wifi_red[N0_WIFI_SSID] = "MiRedDeCasa";
static int g_wifi_n = 0;
static int g_wifi_ultimo = 0;

static const struct {
    const char *ssid;
    uint8_t fuerza;
    bool abierta;
} REDES[] = {
    {"MiRedDeCasa", 3, false},
    {"MOVISTAR_PLUS_4A21", 2, false},
    {"Cafeteria WiFi", 2, true},
    {"vodafone1B90", 1, false},
    {"HUAWEI-P30-Lite", 1, false},
};
#define REDES_N ((int)(sizeof(REDES) / sizeof(REDES[0])))

static n0_err_t wifi_estado(n0_ctx_t *c, n0_wifi_estado_t *out, char *ssid, int16_t cap) {
    (void)c;
    if (!out) return N0_ERR_ARG;
    if (!g_wifi_on) *out = N0_WIFI_APAGADO;
    else *out = g_wifi_red[0] ? N0_WIFI_LISTO : N0_WIFI_SIN_RED;
    if (ssid && cap > 0) snprintf(ssid, (size_t)cap, "%s", g_wifi_on ? g_wifi_red : "");
    return N0_OK;
}

static n0_err_t wifi_permitir(n0_ctx_t *c, bool si) {
    (void)c;
    g_wifi_on = si;
    if (!si) g_wifi_n = 0;  // lo que se oyó con la radio encendida ya no vale
    return N0_OK;
}

static n0_err_t wifi_buscar(n0_ctx_t *c) {
    (void)c;
    g_wifi_n = g_wifi_on ? REDES_N : 0;
    return N0_OK;
}

static n0_err_t wifi_n(n0_ctx_t *c, int *n) {
    (void)c;
    if (!n) return N0_ERR_ARG;
    *n = g_wifi_n;
    return N0_OK;
}

static n0_err_t wifi_info(n0_ctx_t *c, int i, n0_wifi_red_t *out) {
    (void)c;
    if (!out || i < 0 || i >= g_wifi_n) return N0_ERR_ARG;
    memset(out, 0, sizeof(*out));
    snprintf(out->ssid, sizeof(out->ssid), "%s", REDES[i].ssid);
    out->fuerza = REDES[i].fuerza;
    out->abierta = REDES[i].abierta;
    out->guardada = strcmp(REDES[i].ssid, g_wifi_red) == 0;
    return N0_OK;
}

// Entra si la contraseña tiene pinta de contraseña. Ocho caracteres es el
// mínimo de WPA2 de verdad, así que una más corta la rechaza el router y no
// el aparato; aquí se imita eso para que la pantalla de «no se pudo entrar»
// se pueda ver sin un router al lado.
static n0_err_t wifi_olvidar(n0_ctx_t *c, const char *ssid) {
    if (!(c->capacidades & N0_CAP_RADIO)) return N0_ERR_SIN_CAP;
    if (strcmp(ssid, g_wifi_red) != 0) return N0_ERR_ARG;
    g_wifi_red[0] = 0;
    return N0_OK;
}

static n0_err_t wifi_conectar(n0_ctx_t *c, const char *ssid, const char *clave) {
    (void)c;
    if (!ssid || !*ssid) return N0_ERR_ARG;
    bool abierta = false;
    for (int i = 0; i < REDES_N; i++)
        if (strcmp(REDES[i].ssid, ssid) == 0) abierta = REDES[i].abierta;
    bool va = abierta || (clave && strlen(clave) >= 8);
    if (va) snprintf(g_wifi_red, sizeof(g_wifi_red), "%s", ssid);
    g_wifi_ultimo = va ? 1 : -1;
    return N0_OK;
}

static n0_err_t wifi_ultimo(n0_ctx_t *c, int *resultado) {
    (void)c;
    if (!resultado) return N0_ERR_ARG;
    *resultado = g_wifi_ultimo;
    return N0_OK;
}

// --- Un banco de preguntas de mentira ----------------------------------------
//
// El simulador no tiene tarjeta ni cache: lo que devuelve aquí es un banco
// escrito a mano, el mismo para cualquier hash que tenga pinta de hash. Sirve
// para lo que sirve el simulador —ver la maqueta de la pregunta, comprobar que
// un enunciado largo se parte, que las opciones caben—, y no para comprobar
// que el canal de contenido funciona, que eso se prueba contra el servidor.
//
// Va en el JSON de verdad, el mismo que valida el servidor, y no en un struct
// de C: así el lector del núcleo se ejercita también desde aquí.
static const char BANCO_FALSO[] =
    "{\"bank_id\":\"falso\",\"nombre\":\"Banco de muestra\",\"preguntas\":["
    "{\"question_id\":1,"
    "\"enunciado\":\"¿Qué órgano constitucional ejerce la función legislativa del Estado?\","
    "\"opciones\":[\"El Gobierno\",\"Las Cortes Generales\",\"El Consejo de Estado, como supremo órgano consultivo del Gobierno\","
    "\"El Tribunal Constitucional, cuando así lo acuerde el Pleno por mayoría de dos tercios\"],\"correcta\":1},"
    "{\"question_id\":2,"
    "\"enunciado\":\"¿Cuántos bits tiene una dirección IPv6?\","
    "\"opciones\":[\"32\",\"64\",\"128\",\"256\"],\"correcta\":2},"
    "{\"question_id\":3,"
    "\"enunciado\":\"En el condicionamiento clásico, ¿cómo se llama la respuesta que "
    "aparece ante el estímulo neutro una vez establecida la asociación?\","
    "\"opciones\":[\"Respuesta incondicionada\",\"Respuesta condicionada\","
    "\"Respuesta operante\",\"Respuesta de orientación\"],\"correcta\":1}"
    "]}";

// Un mazo de tarjetas: una sola opción, el reverso.
static const char MAZO_FALSO[] =
    "{\"bank_id\":\"mazo\",\"nombre\":\"Mazo de muestra\",\"preguntas\":["
    "{\"question_id\":101,\"enunciado\":\"to get along with\",\"opciones\":[\"llevarse bien con\"],\"correcta\":0},"
    "{\"question_id\":102,\"enunciado\":\"¿Qué dice la ley de Yerkes-Dodson sobre la activación y el rendimiento?\","
    "\"opciones\":[\"Que el rendimiento mejora con la activación hasta un punto, y a partir de ahí empeora.\\nEn las tareas "
    "difíciles ese punto llega antes; en las fáciles, más tarde.\"],\"correcta\":0},"
    "{\"question_id\":103,\"enunciado\":\"deadline\",\"opciones\":[\"fecha límite\"],\"correcta\":0}"
    "]}";

// Una edición de noticias de mentira, compuesta como la compone el servidor
// (servidor/internal/noticias, Componer). Los titulares son de tres largos distintos,
// que es lo que hay que mirar en la lista.
static const struct { const char *titular, *detalle, *cuerpo; } NOTICIAS[] = {
    {"El Ayuntamiento amplía el horario de las bibliotecas durante los exámenes de enero",
     "Granada Hoy · 22 dic",
     "Las bibliotecas municipales abrirán hasta la medianoche entre el 7 de enero y el 4 de "
     "febrero, según ha anunciado esta mañana el área de Cultura.\n"
     "La medida afecta a las seis salas con más de cien plazas. Las demás mantienen su horario, "
     "aunque abrirán también los domingos por la mañana.\n"
     "\x01Quién puede entrar\n"
     "No hará falta carné hasta las nueve de la noche. A partir de esa hora se pedirá el de "
     "usuario, que se saca en el mostrador en el momento y es gratuito.\n"
     "El año pasado la ampliación duró dos semanas y, según los datos del propio Ayuntamiento, "
     "la ocupación media de madrugada fue del setenta por ciento. Las asociaciones de "
     "estudiantes llevaban desde octubre pidiendo que se repitiera y durase más.\n"
     "• La sala de la Chana abre todos los días.\n"
     "• La del Zaidín cierra los viernes a las ocho.\n"
     "Quedan fuera los días 24, 25 y 31 de diciembre, 1 y 6 de enero, en los que no abrirá "
     "ninguna. El calendario completo está en la puerta de cada biblioteca."},
    {"Nieva por encima de mil metros", "AEMET · 22 dic",
     "La cota baja esta noche y sube mañana a mediodía. Conviene llevar cadenas por la A-44."},
    {"Convocadas 1.200 plazas de técnico auxiliar de informática en la oferta de empleo público",
     "BOE · 22 dic", "El plazo de instancias es de veinte días hábiles."},
    {"La Alhambra bate su récord de visitas", "El País · 21 dic", "Van 2,7 millones este año."},
    {"El precio de la luz cae un 12 % en diciembre", "21 dic", "Es el mes más barato del año."},
    {"Abre la nueva línea de autobús entre el centro y el campus de la Salud", "Ideal · 21 dic",
     "Pasa cada diez minutos."},
};

static const char *edicion_falsa(size_t *n) {
    static char doc[8192];
    size_t w = (size_t)snprintf(doc, sizeof(doc), "nitr0s-noticias 1\n");
    for (size_t i = 0; i < sizeof(NOTICIAS) / sizeof(NOTICIAS[0]); i++) {
        const char *t = NOTICIAS[i].titular, *d = NOTICIAS[i].detalle, *k = NOTICIAS[i].cuerpo;
        w += (size_t)snprintf(doc + w, sizeof(doc) - w, "%zu %zu %zu %zu\n%s%s\x01%s\n%s\n%s\n",
                              i + 1, strlen(t), strlen(d), strlen(t) + strlen(d) + strlen(k) + 3,
                              t, d, t, d, k);
    }
    *n = w;
    return doc;
}

static n0_err_t banco_bytes(n0_ctx_t *c, const char *hash64, const char **datos, size_t *n) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!hash64 || !hash64[0] || !datos || !n) return N0_ERR_ARG;
    if (hash64[0] == '5') {  // el hash que el guion le pone a la edición
        *datos = edicion_falsa(n);
        return N0_OK;
    }
    if (hash64[0] == '6' || hash64[0] == '7') {
        *datos = MAZO_FALSO;
        *n = sizeof(MAZO_FALSO) - 1;
        return N0_OK;
    }
    *datos = BANCO_FALSO;
    if (n) *n = sizeof(BANCO_FALSO) - 1;
    return N0_OK;
}

static const char *banco_por_que(n0_ctx_t *c) {
    (void)c;
    return "Sin caché en el simulador.";
}

const n0_servicios_t ALMACEN_FALSO = {
    .lista_abrir = lista_abrir,
    .lista_siguiente = lista_siguiente,
    .lista_cerrar = lista_cerrar,
    .marcar = marcar,
    .sync_estado = sync_estado,
    .sync_forzar = sync_forzar,
    .bateria = bateria,
    .bateria_horas = bateria_horas,
    .gusto = gusto,
    .fw_estado = fw_estado,
    .fw_poner = fw_poner,
    .bateria_historia = bateria_historia,
    .reloj_estado = reloj_estado,
    .diag = diag,
    .libros_n = libros_n,
    .libros_info = libros_info,
    .libros_texto = libros_texto,
    .libros_marcar = libros_marcar,
    .libros_portada = libros_portada,
    .wifi_estado = wifi_estado,
    .wifi_permitir = wifi_permitir,
    .wifi_buscar = wifi_buscar,
    .wifi_n = wifi_n,
    .wifi_info = wifi_info,
    .wifi_conectar = wifi_conectar,
    .wifi_olvidar = wifi_olvidar,
    .wifi_ultimo = wifi_ultimo,
    .banco_bytes = banco_bytes,
    .banco_por_que = banco_por_que,
};

void n0_falso_plataforma(n0_servicios_t *sv) {
    sv->libros_n = ALMACEN_FALSO.libros_n;
    sv->libros_info = ALMACEN_FALSO.libros_info;
    sv->libros_texto = ALMACEN_FALSO.libros_texto;
    sv->libros_marcar = ALMACEN_FALSO.libros_marcar;
    sv->libros_portada = ALMACEN_FALSO.libros_portada;
    sv->banco_bytes = ALMACEN_FALSO.banco_bytes;
    sv->banco_por_que = ALMACEN_FALSO.banco_por_que;
    sv->wifi_estado = ALMACEN_FALSO.wifi_estado;
    sv->wifi_permitir = ALMACEN_FALSO.wifi_permitir;
    sv->wifi_buscar = ALMACEN_FALSO.wifi_buscar;
    sv->wifi_n = ALMACEN_FALSO.wifi_n;
    sv->wifi_info = ALMACEN_FALSO.wifi_info;
    sv->wifi_conectar = ALMACEN_FALSO.wifi_conectar;
    sv->wifi_olvidar = ALMACEN_FALSO.wifi_olvidar;
    sv->wifi_ultimo = ALMACEN_FALSO.wifi_ultimo;
    sv->gusto = ALMACEN_FALSO.gusto;
    sv->diag = ALMACEN_FALSO.diag;
}
