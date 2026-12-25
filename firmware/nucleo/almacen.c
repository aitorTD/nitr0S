#include "almacen.h"

#include "calendario.h"
#include "diario.h"
#include "repetir.h"
#include "sinc.h"

#include <stdio.h>
#include <string.h>

// Campos del ítem de lista. Los asigna el esquema del manifiesto; aquí se
// nombran para que el código no lleve números sueltos.
#define CAMPO_TEXTO 1
#define CAMPO_HECHO 2
#define CAMPO_CUANDO 4
#define CAMPO_REPETIR 5  // modo y día del mes: ver repetir.h
#define TIPO_ITEM 10
#define TIPO_RECORDATORIO 12
// Una nota: su texto, cuyo primer renglón es el título, y cuándo se tocó por última vez.
#define TIPO_NOTA 13
#define CAMPO_TOCADA 2
// El banco de preguntas. 20 en la tabla de propiedad del estado, y sus campos
// son los que emite la consola al publicar: dónde están sus bytes, cómo se
// llama y de qué es.
#define TIPO_BANCO 20
#define CAMPO_HASH 1
#define CAMPO_NOMBRE 2
#define CAMPO_CATEGORIA 3
// El parte del tiempo. 40 y no 30 porque 30 ya son los ajustes del aparato en
// la tabla de propiedad del estado del servidor, y los números son los mismos
// a los dos lados de la sincronización o no son nada.
#define TIPO_TIEMPO 40
#define CAMPO_CIELO 1
#define CAMPO_PREVISION 5
#define CAMPO_CIELO_FINO 6
#define CAMPO_DETALLE 7
#define CAMPO_GRADOS 2
#define CAMPO_HUMEDAD 3
#define CAMPO_MEDIDO 4
// La edición de noticias, una entidad que se reutiliza: qué documento es (lo escribe
// el servidor) y cuáles se han leído (solo el aparato). Ver servidor/internal/noticias.
#define TIPO_NOTICIAS 50
#define CAMPO_LEIDAS 2
// El horario: la semana que se repite y los días con lo suyo (servidor/internal/horario).
#define TIPO_HORARIO 70
#define CAMPO_SEMANA 1
#define CAMPO_DIAS 2
// El calendario, repartido en N0_CAL_CAMPOS campos (servidor/internal/calendario).
#define TIPO_CALENDARIO 80
// Qué nitr0S hay publicado. Una entidad que se reutiliza; ver servidor/internal/firmware.
#define TIPO_FIRMWARE 60
#define CAMPO_FW_VERSION 2
#define CAMPO_FW_FECHA 3
#define CAMPO_FW_TAMANO 4
#define CAMPO_FW_NOTAS 5
// Los libros que se suben al panel: una entidad con la lista, que la escribe el servidor, y
// los que hay en la tarjeta, que los dice el aparato. Ver servidor/internal/libros.
#define TIPO_LIBROS 90
#define CAMPO_CATALOGO 3  // el 1 y el 2 fueron la lista entera y los que había: no se reutilizan
// Todos los que hay en la tarjeta, sean de quien sean, y por dónde va cada uno. Una entidad
// que solo escribe el aparato.
#define TIPO_ESTANTE 91
#define CAMPO_ESTANTE 1  // y los siguientes, uno por página
// Lo que se hace cada día, una entidad por mes. Ver servidor/internal/diario.
#define TIPO_DIARIO 92
// Los ajustes que se cambian también desde el panel. Ver servidor/internal/ajustes.
#define TIPO_AJUSTE 30
#define CAMPO_VALOR 1

// --- De conjunto de datos a tipo de entidad ----------------------------------
//
// Esta tabla faltaba, y su ausencia era el motivo real de que los
// recordatorios no se vieran en el aparato. `sv_abrir` recibía el conjunto de
// datos y lo TIRABA —«(void)ds;»— para fijar TIPO_ITEM siempre, así que la
// capa de abajo solo sabía enseñar una cosa por mucho que una app pidiera
// otra. No faltaba la app: faltaba esto.
//
// Los números son los mismos que usan la consola y el agente (TipoItem 10,
// TipoRecordatorio 12), porque son los mismos datos vistos desde el otro lado
// de la sincronización.
//
// Cada conjunto dice además QUÉ CAMPO va de segunda línea, porque eso es
// propiedad del conjunto y no de la app: la hora de un recordatorio es suya
// mire quien la mire, y si cada app eligiera su campo, dos pantallas de los
// mismos datos acabarían enseñando cosas distintas.
// La clase del secundario importa porque NO todos los campos son texto. El
// `cuando` de un recordatorio son ocho bytes big-endian de segundos Unix —así
// lo escriben la consola y el agente—, y pintarlos tal cual habría puesto en
// pantalla cuatro caracteres de basura con pinta de dato. Es el fallo que
// vuelve cuando se supone que «un valor es una cadena».
// SEC_PUNTERO es el caso raro y está nombrado para que se vea: el segundo dato
// del conjunto NO ES PARA PINTARLO. El de un banco es el hash de su contenido,
// sesenta y cuatro caracteres hexadecimales que la app necesita para bajárselo
// y que en una fila de pantalla serían ruido. Sin un nombre propio, el día que
// alguien pinte el secundario «porque los otros conjuntos lo pintan» se
// encontrará un resumen sha256 debajo del nombre del tema.
typedef enum { SEC_NINGUNO = 0, SEC_TEXTO, SEC_INSTANTE, SEC_PUNTERO } sec_clase_t;

typedef struct {
    uint16_t tipo;
    // QUÉ CAMPO ES EL TEXTO DE LA FILA. Antes iba fijo a CAMPO_TEXTO, y valía
    // mientras todos los conjuntos fueran listas de cosas escritas a mano. Un
    // banco no tiene «texto»: tiene NOMBRE, que es el campo 2, porque el 1 ya
    // es el hash en el esquema que emite la consola. Dejarlo fijo habría
    // obligado a renumerar los campos del banco a los dos lados de la
    // sincronización para que cuadraran con esta función, que es exactamente el
    // rabo meneando al perro.
    uint16_t principal;
    uint16_t secundario;  // 0: este conjunto no tiene segunda línea
    uint8_t clase;        // sec_clase_t
    // FILTRAR ES DEL CONJUNTO, NO DE LA APP.
    //
    // «Test TAI» y «Test Psicología» son el mismo TIPO de entidad con distinta
    // categoría, así que separarlos es filtrar por un campo. Podría hacerlo la
    // app, y entonces cada app que mirara bancos tendría que acordarse de
    // filtrar, y la que se olvidara enseñaría los de la carrera dentro de las
    // oposiciones. Puesto aquí, abrir el conjunto equivocado es imposible:
    // sólo hay dos puertas y cada una da a lo suyo.
    uint16_t filtro;            // 0: sin filtro
    const char *filtro_valor;   // qué tiene que valer el campo filtrado
    // DE QUIÉN SON ESTOS DATOS.
    //
    // Un banco lo publica la consola y el aparato sólo lo lee. Si el aparato
    // escribiera encima, la regla de fusión «gana el dispositivo» le daría la
    // razón a él, y una pregunta corregida en el panel se perdería en silencio
    // en el lado que manda. Prohibirlo aquí es más barato que acordarse de no
    // hacerlo en cada app.
    bool solo_lectura;
} ds_t;

static ds_t tipo_de_ds(uint32_t ds) {
    switch (ds) {
        case 1001u:
            return (ds_t){TIPO_ITEM, CAMPO_TEXTO, 0, SEC_NINGUNO, 0, NULL, false};
        case 1002u:
            return (ds_t){TIPO_RECORDATORIO, CAMPO_TEXTO, CAMPO_CUANDO, SEC_INSTANTE,
                          0, NULL, false};
        case 1003u:
            return (ds_t){TIPO_BANCO, CAMPO_NOMBRE, CAMPO_HASH, SEC_PUNTERO,
                          CAMPO_CATEGORIA, "tai", true};
        case 1004u:
            return (ds_t){TIPO_BANCO, CAMPO_NOMBRE, CAMPO_HASH, SEC_PUNTERO,
                          CAMPO_CATEGORIA, "psicologia", true};
        case 1005u:
            // El «texto» es el hash: no es para pintarlo.
            return (ds_t){TIPO_NOTICIAS, CAMPO_HASH, CAMPO_HASH, SEC_PUNTERO, 0, NULL, true};
        case 1006u:
            return (ds_t){TIPO_BANCO, CAMPO_NOMBRE, CAMPO_HASH, SEC_PUNTERO,
                          CAMPO_CATEGORIA, "tarjetas", true};
        case 1007u:
            return (ds_t){TIPO_NOTA, CAMPO_TEXTO, 0, SEC_NINGUNO, 0, NULL, false};
        default:
            return (ds_t){0, 0, 0, SEC_NINGUNO, 0, NULL, false};  // 0 no es un tipo válido
    }
}

// Quién sabe convertir un instante en algo que una persona lee.
//
// NO lo sabe el almacén, y es importante que no lo sepa: hacen falta el huso
// horario y una hora de pared fiable, y el aparato puede no tener ninguna de
// las dos —el reloj se declara «dudoso» después de un apagón—. El almacén sabe
// que el campo es un instante; la plataforma sabe cómo se escribe.
//
// Sin formateador instalado la segunda línea no se pinta. Esa es la respuesta
// correcta y no un hueco pendiente: el móvil tiene `Date` y el huso del
// navegador y lo instala; el ESP32 todavía no tiene reloj de pared propio, y
// enseñar una hora inventada o corrida dos husos en un recordatorio es peor
// que no enseñar hora.
static void (*g_formato_instante)(int64_t, char *, int);

void n0_almacen_formato_instante(void (*f)(int64_t, char *, int)) {
    g_formato_instante = f;
}

static int64_t (*g_ahora_s)(void);
static int32_t (*g_desfase_s)(int64_t);

void n0_almacen_reloj(int64_t (*ahora_s)(void), int32_t (*desfase_s)(int64_t)) {
    g_ahora_s = ahora_s;
    g_desfase_s = desfase_s;
}

static n0_almacen_t *g_al;  // el almacén del sistema

void n0_almacen_activar(n0_almacen_t *a) { g_al = a; }

void n0_almacen_init(n0_almacen_t *a, uint8_t *log, size_t cap, uint64_t device_id,
                     n0_dueno_t (*dueno)(uint16_t), uint8_t *valores, size_t val_cap) {
    memset(a, 0, sizeof(*a));
    a->log = log;
    a->cap = cap;
    a->device_id = device_id;
    n0_fusion_init(&a->fus, dueno, valores, val_cap);
    a->fus.propio = device_id;
}

size_t n0_almacen_cargar(n0_almacen_t *a, const uint8_t *bytes, size_t n) {
    // Pasada de recuperación PRIMERO: lo que haya después del último registro
    // válido se descarta, que es el caso de la tarjeta sacada a mitad.
    size_t valido = n0_op_recuperar(bytes, n, NULL, NULL);
    if (valido > a->cap) valido = a->cap;
    // CARGA EN EL MISMO SITIO: quien lee de un medio lento —la flash del
    // aparato— quiere volcar la región encima del propio registro y no pagar
    // un segundo buffer de 80 KB, que en un S3 con la radio encendida es
    // memoria que no sobra. Con los dos punteros iguales no hay nada que
    // copiar, y hacer el memcpy igualmente sería solaparse consigo mismo:
    // comportamiento indefinido que hoy funciona y mañana lo vectoriza alguien.
    if (bytes != a->log) memcpy(a->log, bytes, valido);
    a->n = valido;
    n0_fusion_aplicar_log(&a->fus, a->log, a->n);

    // El lamport y el contador de creación se reconstruyen del registro: no
    // hace falta persistirlos aparte, y así no pueden quedar por detrás.
    size_t off = 0;
    n0_op_t op;
    while (off < a->n) {
        size_t k = 0;
        if (n0_op_decodificar(a->log + off, a->n - off, &op, &k) != N0_DEC_OK) break;
        if (op.autor == a->device_id && op.lamport > a->lamport) a->lamport = op.lamport;
        if (op.entidad.creador == a->device_id && op.entidad.seq > a->creator_seq)
            a->creator_seq = op.entidad.seq;
        off += k;
    }
    return valido;
}

// emitir escribe la operación en el registro y la fusiona. Si no cabe, NO
// escribe a medias: o entra entera o no entra.
static n0_err_t emitir(n0_almacen_t *a, uint8_t kind, n0_entidad_t e, uint16_t tipo,
                       uint16_t campo, const void *valor, uint16_t n) {
    if (n > N0_MAX_VALOR) return N0_ERR_ARG;

    n0_op_t op;
    memset(&op, 0, sizeof(op));
    op.schema = N0_OP_SCHEMA;
    op.kind = kind;
    op.autor = a->device_id;
    op.autor_tipo = N0_AUTOR_APARATO;
    op.lamport = ++a->lamport;  // monótono, nunca se reinicia
    op.reloj_pared = 0;         // el aparato puede no tener hora; no ordena nada
    op.tipo_entidad = tipo;
    op.entidad = e;
    op.campo = campo;
    op.n_valor = n;
    if (n && valor) memcpy(op.valor, valor, n);

    if (kind != N0_OP_CREAR) {
        // La versión se calcula desde el registro, que es la verdad, y no desde
        // ningún contador que pudiera quedar desincronizado.
        uint16_t c = (kind == N0_OP_BORRAR) ? N0_CAMPO_BORRADO : campo;
        const n0_ent_t *ent = n0_fusion_entidad(&a->fus, e);
        const n0_campo_t *prev = ent ? n0_ent_campo(ent, c) : NULL;
        op.version_campo = prev ? prev->version + 1 : 1;
    }

    size_t escrito = n0_op_codificar(a->log + a->n, a->cap - a->n, &op);
    if (escrito == 0) {
        a->lleno = true;
        a->lamport--;  // no se gastó: la operación no existe
        return N0_ERR_CUOTA;
    }
    a->n += escrito;
    n0_fusion_aplicar(&a->fus, &op);
    return N0_OK;
}

n0_entidad_t n0_almacen_crear(n0_almacen_t *a, uint16_t tipo) {
    n0_entidad_t e = {a->device_id, ++a->creator_seq};
    if (emitir(a, N0_OP_CREAR, e, tipo, 0, NULL, 0) != N0_OK) {
        a->creator_seq--;
        e.seq = 0;
    }
    return e;
}

n0_err_t n0_almacen_fijar(n0_almacen_t *a, n0_entidad_t e, uint16_t tipo,
                          uint16_t campo, const void *valor, uint16_t n) {
    return emitir(a, N0_OP_FIJAR, e, tipo, campo, valor, n);
}

n0_err_t n0_almacen_borrar(n0_almacen_t *a, n0_entidad_t e, uint16_t tipo) {
    uint8_t uno = 1;
    return emitir(a, N0_OP_BORRAR, e, tipo, N0_CAMPO_BORRADO, &uno, 1);
}

// Dos bytes con signo en orden de red, que es como los escribe el servidor.
// Se lee a mano y no con un cast porque el aparato no garantiza alineación y
// porque el formato de la red no es el de la máquina, aunque hoy coincida.
static bool leer_i16(const n0_fusion_t *f, const n0_ent_t *e, uint16_t campo, int16_t *out) {
    uint16_t n = 0;
    const uint8_t *v = n0_ent_valor(f, e, campo, &n);
    if (!v || n != 2) return false;
    *out = (int16_t)(((uint16_t)v[0] << 8) | v[1]);
    return true;
}

static bool leer_i64(const n0_fusion_t *f, const n0_ent_t *e, uint16_t campo, int64_t *out) {
    uint16_t n = 0;
    const uint8_t *v = n0_ent_valor(f, e, campo, &n);
    if (!v || n != 8) return false;
    uint64_t u = 0;
    for (int i = 0; i < 8; i++) u = (u << 8) | v[i];
    *out = (int64_t)u;
    return true;
}

static const n0_ent_t *el_parte(int64_t *medido_s) {
    if (!g_al) return NULL;
    const n0_fusion_t *f = &g_al->fus;

    // Se queda con el parte MÁS RECIENTE y no con el primero que aparezca. En
    // condiciones normales hay uno solo —el servidor reescribe la misma
    // entidad—, pero si alguna vez hubiera dos, enseñar el de ayer porque está
    // antes en la tabla sería un fallo silencioso y de los peores: un dato
    // viejo con pinta de fresco.
    const n0_ent_t *mejor = NULL;
    int64_t mejor_medido = 0;
    for (int i = 0; i < f->n; i++) {
        const n0_ent_t *e = &f->ents[i];
        if (e->tipo != TIPO_TIEMPO) continue;
        if (n0_ent_borrada(f, e)) continue;
        int64_t medido = 0;
        leer_i64(f, e, CAMPO_MEDIDO, &medido);
        if (!mejor || medido > mejor_medido) {
            mejor = e;
            mejor_medido = medido;
        }
    }
    *medido_s = mejor_medido;
    return mejor;
}

bool n0_almacen_tiempo(n0_tiempo_dato_t *out) {
    int64_t mejor_medido = 0;
    const n0_ent_t *mejor = out ? el_parte(&mejor_medido) : NULL;
    if (!mejor) return false;
    const n0_fusion_t *f = &g_al->fus;

    // El cielo es OBLIGATORIO: sin él no hay icono que pintar y media ficha de
    // clima es peor que ninguna. Los grados y la humedad son opcionales porque
    // el renderizador sabe dejarlos fuera.
    uint16_t nc = 0;
    const uint8_t *cielo = n0_ent_valor(f, mejor, CAMPO_CIELO, &nc);
    if (!cielo || nc != 1 || cielo[0] > N0_CIELO_LLUVIA) return false;

    out->cielo = cielo[0];
    out->medido_s = mejor_medido;
    out->grados = 0;
    out->humedad = -1;
    int16_t g = 0;
    if (leer_i16(f, mejor, CAMPO_GRADOS, &g)) out->grados = g;
    int16_t hum = 0;
    if (leer_i16(f, mejor, CAMPO_HUMEDAD, &hum) && hum >= 0 && hum <= 100)
        out->humedad = hum;
    const uint8_t *fino = n0_ent_valor(f, mejor, CAMPO_CIELO_FINO, &nc);
    out->fino = fino && nc == 1 && fino[0] < N0_FINO__N ? fino[0] : N0_FINO__N;
    return true;
}

bool n0_almacen_prevision(n0_prevision_t *out) {
    int64_t medido = 0;
    const n0_ent_t *e = el_parte(&medido);
    uint16_t n = 0;
    const uint8_t *b = e ? n0_ent_valor(&g_al->fus, e, CAMPO_PREVISION, &n) : NULL;
    if (!n0_prevision_leer(b, n, out)) return false;
    b = n0_ent_valor(&g_al->fus, e, CAMPO_DETALLE, &n);
    n0_detalle_leer(b, n, out);
    return true;
}

bool n0_almacen_firmware(n0_firmware_t *out) {
    if (!out || !g_al) return false;
    const n0_fusion_t *f = &g_al->fus;
    for (int i = 0; i < f->n; i++) {
        const n0_ent_t *e = &f->ents[i];
        if (e->tipo != TIPO_FIRMWARE || n0_ent_borrada(f, e)) continue;
        uint16_t nh = 0, nv = 0, nt = 0;
        const uint8_t *h = n0_ent_valor(f, e, CAMPO_HASH, &nh);
        const uint8_t *v = n0_ent_valor(f, e, CAMPO_FW_VERSION, &nv);
        const uint8_t *t = n0_ent_valor(f, e, CAMPO_FW_TAMANO, &nt);
        if (!h || nh != 64 || !v || nv == 0 || nv >= sizeof(out->version) || !t || nt != 4 ||
            !leer_i64(f, e, CAMPO_FW_FECHA, &out->fecha_s))
            continue;
        bool hexa = true;  // va a parar a una ruta
        for (int k = 0; k < 64; k++)
            hexa = hexa && ((h[k] >= '0' && h[k] <= '9') || (h[k] >= 'a' && h[k] <= 'f'));
        if (!hexa) continue;
        memcpy(out->hash, h, 64);
        out->hash[64] = 0;
        memcpy(out->version, v, nv);
        out->version[nv] = 0;
        out->tamano = (uint32_t)t[0] << 24 | (uint32_t)t[1] << 16 | (uint32_t)t[2] << 8 | t[3];
        return true;
    }
    return false;
}

// El corte, entre caracteres: medio carácter UTF-8 no se pinta.
static void copiar_texto(char *dst, size_t cap, const uint8_t *t, uint16_t n) {
    uint16_t m = n < cap ? n : (uint16_t)(cap - 1);
    while (m < n && m > 0 && (t[m] & 0xC0u) == 0x80u) m--;
    memcpy(dst, t, m);
    dst[m] = 0;
}

bool n0_almacen_firmware_notas(char out[N0_FIRMWARE_NOTAS]) {
    for (int i = 0; g_al && i < g_al->fus.n; i++) {
        const n0_ent_t *e = &g_al->fus.ents[i];
        if (e->tipo != TIPO_FIRMWARE || n0_ent_borrada(&g_al->fus, e)) continue;
        uint16_t n = 0;
        const uint8_t *t = n0_ent_valor(&g_al->fus, e, CAMPO_FW_NOTAS, &n);
        if (!t || n == 0) continue;
        copiar_texto(out, N0_FIRMWARE_NOTAS, t, n);
        return true;
    }
    return false;
}

bool n0_almacen_libros_pi(char hash[65]) {
    for (int i = 0; g_al && i < g_al->fus.n; i++) {
        const n0_ent_t *e = &g_al->fus.ents[i];
        if (e->tipo != TIPO_LIBROS || !n0_ent_viva(&g_al->fus, e)) continue;
        uint16_t n = 0;
        const uint8_t *v = n0_ent_valor(&g_al->fus, e, CAMPO_CATALOGO, &n);
        if (!v || n != 32) return false;
        for (int k = 0; k < 32; k++) snprintf(hash + 2 * k, 3, "%02x", v[k]);
        return true;
    }
    return false;
}

// Por libro: 1 si es EPUB o 2 si es texto, el tamaño en cuatro bytes, el hash en 32, y el
// título y el autor con su largo delante. Lo escribe servidor/internal/libros.
bool n0_libro_pi_leer(const uint8_t *v, size_t n, size_t *va, n0_libro_pi_t *out) {
    if (n == 0 || v[0] != 1) return false;
    if (*va == 0) *va = 1;
    if (*va > n || n - *va < 39) return false;
    const uint8_t *b = v + *va, *fin = v + n, *t = b + 37;
    if (fin - t < 2 + t[0]) return false;
    const uint8_t *a = t + 1 + t[0];
    if (fin - a < 1 + a[0]) return false;
    out->epub = b[0] == 1;
    out->tamano = (uint32_t)b[1] << 24 | (uint32_t)b[2] << 16 | (uint32_t)b[3] << 8 | b[4];
    for (int k = 0; k < 32; k++) snprintf(out->hash + 2 * k, 3, "%02x", b[5 + k]);
    copiar_texto(out->titulo, sizeof(out->titulo), t + 1, t[0]);
    copiar_texto(out->autor, sizeof(out->autor), a + 1, a[0]);
    *va = (size_t)(a + 1 + a[0] - v);
    return true;
}

// ¿Va `a` antes que `b`? Tres montones —por venir, vencidos, sin hora— y
// dentro de cada uno el más cercano a ahora.
static bool toca_antes(int64_t a, int64_t b, int64_t ahora) {
    int ma = a == 0 ? 2 : (ahora > 0 && a < ahora) ? 1 : 0;
    int mb = b == 0 ? 2 : (ahora > 0 && b < ahora) ? 1 : 0;
    if (ma != mb) return ma < mb;
    return ma == 1 ? a > b : a < b;
}

static int64_t dia_de_aqui(int64_t s) { return (s + (g_desfase_s ? g_desfase_s(s) : 0)) / 86400; }

int n0_almacen_proximos(int64_t ahora_s, n0_proximo_t *out, int max, int *pendientes) {
    if (pendientes) *pendientes = 0;
    if (!out || max <= 0 || !g_al) return 0;
    const n0_fusion_t *f = &g_al->fus;
    int n = 0;
    for (int i = 0; i < f->n; i++) {
        const n0_ent_t *e = &f->ents[i];
        if (e->tipo != TIPO_RECORDATORIO || !n0_ent_viva(f, e)) continue;
        uint16_t nt = 0, nh = 0;
        const uint8_t *t = n0_ent_valor(f, e, CAMPO_TEXTO, &nt);
        if (!t || nt == 0) continue;
        const uint8_t *h = n0_ent_valor(f, e, CAMPO_HECHO, &nh);
        if (h && nh > 0 && h[0] == 1) continue;
        int64_t cuando = 0;
        if (!leer_i64(f, e, CAMPO_CUANDO, &cuando) || cuando < 0) cuando = 0;
        if (ahora_s > 0 && cuando > 0 && dia_de_aqui(cuando) > dia_de_aqui(ahora_s)) continue;
        if (pendientes) (*pendientes)++;

        // Inserción ordenada en un hueco de `max`. A igualdad se queda delante
        // el que ya estaba: el orden del almacén es estable y el panel no
        // puede bailar entre dos pintados.
        int k = n;
        while (k > 0 && toca_antes(cuando, out[k - 1].cuando_s, ahora_s)) k--;
        if (k >= max) continue;
        for (int j = n < max ? n : max - 1; j > k; j--) out[j] = out[j - 1];
        if (n < max) n++;

        n0_proximo_t *p = &out[k];
        copiar_texto(p->texto, sizeof(p->texto), t, nt);
        p->cuando_s = cuando;
        p->vencido = cuando > 0 && ahora_s > 0 && cuando < ahora_s;
        p->cuando[0] = 0;
    }
    for (int k = 0; k < n; k++)
        if (out[k].cuando_s > 0 && g_formato_instante) {
            g_formato_instante(out[k].cuando_s, out[k].cuando, (int)sizeof(out[k].cuando));
            out[k].cuando[sizeof(out[k].cuando) - 1] = 0;
        }
    return n;
}

int n0_almacen_compra(n0_trozo_fila_t *out, int max, int *total) {
    int n = 0;
    *total = 0;
    for (int i = 0; g_al && i < g_al->fus.n; i++) {
        const n0_ent_t *e = &g_al->fus.ents[i];
        if (e->tipo != TIPO_ITEM || !n0_ent_viva(&g_al->fus, e)) continue;
        uint16_t nt = 0, nh = 0;
        const uint8_t *t = n0_ent_valor(&g_al->fus, e, CAMPO_TEXTO, &nt);
        const uint8_t *h = n0_ent_valor(&g_al->fus, e, CAMPO_HECHO, &nh);
        if (!t || nt == 0 || (h && nh > 0 && h[0] == 1)) continue;
        (*total)++;
        if (n < max) copiar_texto(out[n++].texto, sizeof(out->texto), t, nt);
    }
    return n;
}

static void (*g_al_recibir)(const uint8_t *, size_t);

void n0_almacen_al_recibir(void (*f)(const uint8_t *log, size_t n)) {
    g_al_recibir = f;
}

static size_t fundir(n0_almacen_t *a, const uint8_t *log, size_t n) {
    // Lo que viene del servidor se fusiona pero NO entra en el registro de
    // salida: cada lado es dueño de su propio registro.
    //
    // Que no entre en el de salida NO quiere decir que no se guarde: para eso
    // está el gancho de abajo. Durante meses no lo hubo, y entonces esta línea
    // era todo lo que le pasaba a lo que mandaba el servidor —fusionarse en
    // RAM— y al cortar la corriente no quedaba nada.
    // EL PREFIJO EN BYTES, y se saca con n0_op_recuperar() y no con lo que
    // devuelve n0_fusion_aplicar_log(): eso son OPERACIONES APLICADAS, que es
    // otra unidad. Tomar una por la otra no da un error, da algo peor: el
    // gancho de abajo recibió «28» creyendo que eran bytes cuando eran 28
    // operaciones, guardó los 28 primeros bytes de un lote de mil y pico, y al
    // arrancar esos 28 bytes eran un marco cortado que no decodificaba. El
    // aparato entonces daba la región por ilegible y la borraba entera: lo
    // guardaba y lo tiraba en el mismo viaje.
    //
    // Las dos recorren el registro igual —las dos saltan los marcos de esquema
    // desconocido y las dos paran en el primero que no cuadra—, así que el
    // prefijo que devuelve ésta es exactamente hasta dónde llegó la otra.
    size_t validos = n0_op_recuperar(log, n, NULL, NULL);
    n0_fusion_aplicar_log(&a->fus, log, validos);

    // Pero los contadores SÍ tienen que mirar lo PROPIO que acaba de volver, y
    // antes no lo miraban. Los dos identificadores que este aparato reparte
    // —el `seq` de las entidades que acuña y su `lamport`— se reconstruyen del
    // registro de salida, que es la verdad... mientras el registro de salida
    // siga teniendo esas operaciones dentro.
    //
    // En cuanto el servidor devuelve operaciones de este mismo aparato —que es
    // lo normal en la segunda sincronización— y el registro local no las cubre
    // (se reinstala el firmware, se trunca el registro, se restaura un
    // respaldo), el aparato vuelve a repartir identificadores que YA EXISTEN.
    // No falla: fusiona. Un `crear` cae sobre una entidad ajena, puede que de
    // otro tipo, y los campos que vienen detrás se escriben encima. El diseño
    // dice que `(creador, seq)` es único POR CONSTRUCCIÓN, y este era el único
    // camino por el que dejaba de serlo. Con el `lamport` pasa lo mismo una
    // capa más abajo: la clave de idempotencia es `(autor, lamport)`, y
    // repetir un par es que la operación nueva se descarte por repetida.
    //
    // Se vio en el guion del simulador, que usa el mismo identificador de
    // aparato que trae el registro de pruebas: dos recordatorios recién
    // creados aterrizaron sobre dos artículos de la compra y desaparecieron de
    // Tareas. Era el simulador, pero el camino es exactamente el del aparato.
    //
    // Lo que NO se toca es el reloj de los demás, y por eso los dos filtros son
    // por `device_id`. Esto no es un reloj de Lamport completo y no debe serlo:
    // `gana_meta` solo compara lamport entre operaciones del MISMO autor, una
    // vez ya empataron versión, lado y autor. Subirlo con el de la consola no
    // arreglaría ningún orden y sí gastaría números por nada.
    size_t off = 0;
    n0_op_t op;
    while (off < validos) {
        size_t k = 0;
        if (n0_op_decodificar(log + off, validos - off, &op, &k) != N0_DEC_OK) break;
        if (op.autor == a->device_id && op.lamport > a->lamport) a->lamport = op.lamport;
        if (op.entidad.creador == a->device_id && op.entidad.seq > a->creator_seq)
            a->creator_seq = op.entidad.seq;
        off += k;
    }
    return validos;
}

size_t n0_almacen_recibir(n0_almacen_t *a, const uint8_t *log, size_t n) {
    size_t validos = fundir(a, log, n);
    // Y lo guarda quien sepa dónde. Se avisa con el PREFIJO VÁLIDO y no con los
    // `n` que entraron: guardar bytes que la fusión no supo leer sería guardar
    // basura, y al arrancar se volvería a intentar leerla.
    if (g_al_recibir && validos > 0) g_al_recibir(log, validos);
    return validos;
}

// ¿Es esta la operación que manda en su campo, o en la creación?
static bool manda(const n0_ent_t *e, const n0_op_t *op) {
    if (op->kind == N0_OP_CREAR) return e->crear_autor == op->autor && e->crear_lamport == op->lamport;
    const n0_campo_t *c = n0_ent_campo(e, op->kind == N0_OP_BORRAR ? N0_CAMPO_BORRADO : op->campo);
    return !c || (c->autor == op->autor && c->lamport == op->lamport);
}

static bool es_lapida(const n0_op_t *op) {
    return op->kind == N0_OP_BORRAR || (op->kind == N0_OP_FIJAR && op->campo == N0_CAMPO_BORRADO);
}

static n0_op_t g_op_a, g_op_b;  // 4 KB cada una: fuera de la pila

// Cuenta lo que queda escrito de cada entidad, sin contar lápidas. Devuelve cuántas
// lápidas de este aparato hay sobre cosas ajenas.
static int apuntar(n0_almacen_t *a, const uint8_t *log, size_t n) {
    int lapidas = 0;
    size_t off = 0, k = 0;
    for (; log && off < n; off += k) {
        n0_dec_t d = n0_op_decodificar(log + off, n - off, &g_op_a, &k);
        if (d == N0_DEC_SCHEMA) continue;
        if (d != N0_DEC_OK) break;
        n0_ent_t *e = (n0_ent_t *)n0_fusion_entidad(&a->fus, g_op_a.entidad);
        if (!e) continue;
        if (!es_lapida(&g_op_a)) e->apuntes++;
        else if (manda(e, &g_op_a) && g_op_a.autor == a->device_id && e->id.creador != a->device_id)
            lapidas++;
    }
    return lapidas;
}

size_t n0_almacen_compactar(n0_almacen_t *a, n0_registro_t cual, uint8_t *log, size_t n,
                            const uint8_t *otro, size_t n_otro, bool asentado) {
    // Si la fusión se quedó sin sitio no sabe quién ha ganado, y tirar lo que ella
    // no recuerda sería perder datos de verdad.
    if (!a || !log || a->fus.desbordado) return n;
    if (cual == N0_REG_SALIDA && !asentado) return n;
    const uint64_t yo = a->device_id;
    const uint64_t tope = n0_sinc_tope_lamport(log, n, yo);
    int sobran = 0;
    if (asentado) {
        for (int i = 0; i < a->fus.n; i++) a->fus.ents[i].apuntes = 0;
        sobran = apuntar(a, log, n) - N0_LAPIDAS_AJENAS;
        apuntar(a, otro, n_otro);
    }

    n0_op_t *const op = &g_op_a, *const par = &g_op_b;
    size_t off = 0, w = 0, k = 0, en_otro = 0, kp = 0;
    uint64_t anterior = 0;
    for (; off < n; off += k) {
        n0_dec_t d = n0_op_decodificar(log + off, n - off, op, &k);
        if (d != N0_DEC_OK && d != N0_DEC_SCHEMA) break;
        bool queda = true;
        if (d == N0_DEC_OK) {
            const n0_ent_t *e = n0_fusion_entidad(&a->fus, op->entidad);
            const bool mio = op->autor == yo;
            // LAS ANCLAS se quedan aunque ya no manden. De la última del servidor sale por
            // dónde va su flujo; de la última propia y de la última cosa creada aquí, los
            // contadores del aparato, y un número repetido es una operación que el
            // servidor descarta por vista.
            const bool ancla = mio ? op->lamport == a->lamport : op->lamport == tope;
            const bool ultima = op->entidad.creador == yo && op->entidad.seq == a->creator_seq;
            if (!ancla && !ultima) {
                if (e) queda = manda(e, op);
                if (asentado && !e) {
                    // Ya olvidada: solo puede ser su lápida, salvo que se soltara por falta
                    // de sitio. Entonces se queda, y se irá tras el arranque siguiente.
                    queda = a->fus.apretado;
                } else if (asentado && queda && n0_ent_borrada(&a->fus, e)) {
                    queda = es_lapida(op) && e->apuntes > 0;
                    if (es_lapida(op) && mio && e->id.creador != yo && sobran-- <= 0) queda = true;
                    if (es_lapida(op) && !queda) n0_fusion_olvidar(&a->fus, op->entidad);
                }
            }
            // La copia de lo propio que se dejó aquí mientras se reescribía el de salida.
            // Los dos van en orden de lamport, así que se busca de una pasada.
            if (queda && mio && cual == N0_REG_ENTRADA && otro) {
                if (op->lamport <= anterior) en_otro = 0;
                anterior = op->lamport;
                while (en_otro < n_otro) {
                    n0_dec_t dp = n0_op_decodificar(otro + en_otro, n_otro - en_otro, par, &kp);
                    if (dp != N0_DEC_OK && dp != N0_DEC_SCHEMA) break;
                    if (dp == N0_DEC_OK && par->autor == yo && par->lamport >= op->lamport) {
                        queda = par->lamport != op->lamport;
                        break;
                    }
                    en_otro += kp;
                }
            }
        }
        if (queda) {
            memmove(log + w, log + off, k);
            w += k;
        }
    }
    return w;
}

static int creada_en(const n0_concilia_t *t, uint64_t seq) {
    for (int i = 0; i < t->n; i++)
        if (t->c[i].seq == seq) return i;
    return -1;
}

int n0_almacen_conciliar(n0_almacen_t *nuevo, const n0_almacen_t *viejo, uint8_t *suyo, size_t n_suyo,
                         const uint8_t *entrada, size_t n_entrada, n0_concilia_t *tmp, size_t *asentado) {
    const uint64_t yo = viejo->device_id;
    n0_op_t *const op = &g_op_a, *const par = &g_op_b;
    size_t k = 0, kp = 0, j = 0;
    memset(tmp, 0, sizeof(*tmp));

    // Lo creado aquí, y si algo de lo suyo no es lo que el servidor guardó con ese número.
    // Los dos registros van en orden de lamport: basta una pasada.
    for (size_t off = 0; off < viejo->n; off += k) {
        n0_dec_t d = n0_op_decodificar(viejo->log + off, viejo->n - off, op, &k);
        if (d == N0_DEC_SCHEMA) continue;
        if (d != N0_DEC_OK) break;
        if (op->kind == N0_OP_CREAR && op->entidad.creador == yo) {
            if (tmp->n >= N0_MAX_ENTIDADES) return -1;
            tmp->c[tmp->n].seq = op->entidad.seq;
            tmp->c[tmp->n++].lamport = op->lamport;
        }
        bool igual = false;
        for (; j < n_suyo; j += kp) {
            d = n0_op_decodificar(suyo + j, n_suyo - j, par, &kp);
            if (d != N0_DEC_OK && d != N0_DEC_SCHEMA) return -1;
            if (d == N0_DEC_OK && par->lamport >= op->lamport) {
                igual = k == kp && memcmp(viejo->log + off, suyo + j, k) == 0;
                break;
            }
        }
        const int c = op->entidad.creador == yo ? creada_en(tmp, op->entidad.seq) : -1;
        if (!igual && c >= 0) tmp->c[c].distinto = true;
    }
    for (size_t off = 0; off < n_suyo; off += kp) {
        if (n0_op_decodificar(suyo + off, n_suyo - off, par, &kp) == N0_DEC_OK &&
            par->kind == N0_OP_CREAR && par->entidad.creador == yo) {
            const int c = creada_en(tmp, par->entidad.seq);
            if (c >= 0 && !tmp->c[c].en_servidor) tmp->c[c].en_servidor = par->lamport;
        }
    }

    if (fundir(nuevo, suyo, n_suyo) != n_suyo) return -1;
    fundir(nuevo, entrada, n_entrada);
    const size_t q = n0_almacen_compactar(nuevo, N0_REG_SALIDA, suyo, n_suyo, entrada, n_entrada, true);
    if (nuevo->fus.desbordado || q > nuevo->cap) return -1;
    memcpy(nuevo->log, suyo, q);
    nuevo->n = *asentado = q;
    if (viejo->lamport > nuevo->lamport) nuevo->lamport = viejo->lamport;
    if (viejo->creator_seq > nuevo->creator_seq) nuevo->creator_seq = viejo->creator_seq;

    // Y lo que se ve aquí y allí no. Solo lo que manda: lo que otro cambió después, no.
    int van = 0;
    for (size_t off = 0; off < viejo->n; off += k) {
        n0_dec_t d = n0_op_decodificar(viejo->log + off, viejo->n - off, op, &k);
        if (d == N0_DEC_SCHEMA) continue;
        if (d != N0_DEC_OK) break;
        const n0_ent_t *ev = n0_fusion_entidad(&viejo->fus, op->entidad);
        if (!ev || !manda(ev, op)) continue;

        n0_entidad_t id = op->entidad;
        const int c = id.creador == yo ? creada_en(tmp, id.seq) : -1;
        const bool es_otra = c >= 0 && tmp->c[c].en_servidor &&
                             (tmp->c[c].distinto || tmp->c[c].en_servidor != tmp->c[c].lamport);
        if (es_otra) {
            if (n0_ent_borrada(&viejo->fus, ev)) continue;  // creada y borrada: no hay nada que contar
            if (!tmp->c[c].otro) tmp->c[c].otro = ++nuevo->creator_seq;
            id.seq = tmp->c[c].otro;
        }
        const n0_ent_t *en = n0_fusion_entidad(&nuevo->fus, id);
        if (op->kind == N0_OP_CREAR) {
            if (en && en->creada) continue;
            if (!es_otra && c >= 0 && tmp->c[c].en_servidor) continue;  // allí ya se borró
        } else {
            if (!en) continue;  // lo mismo
            uint16_t nv = 0;
            const uint8_t *v = n0_ent_valor(&nuevo->fus, en,
                                            op->kind == N0_OP_BORRAR ? N0_CAMPO_BORRADO : op->campo, &nv);
            if (v && nv == op->n_valor && memcmp(v, op->valor, nv) == 0) continue;
        }
        if (emitir(nuevo, op->kind, id, op->tipo_entidad, op->campo, op->valor, op->n_valor) != N0_OK) return -1;
        van++;
    }
    return nuevo->fus.desbordado ? -1 : van;
}

// --- Los ajustes que se comparten con el panel ---------------------------------

static n0_entidad_t de_ajuste(uint64_t cual) { return (n0_entidad_t){N0_CREADOR_AJUSTES, cual}; }

int n0_almacen_ajuste(uint64_t cual) {
    const n0_ent_t *e = g_al ? n0_fusion_entidad(&g_al->fus, de_ajuste(cual)) : NULL;
    uint16_t n = 0;
    const uint8_t *v = e && e->tipo == TIPO_AJUSTE ? n0_ent_valor(&g_al->fus, e, CAMPO_VALOR, &n) : NULL;
    return v && n == 1 ? v[0] : -1;
}

// La crea quien la escribe primero, sea el aparato o la Pi: la segunda creación no hace nada.
static n0_err_t fijar_sabida(n0_entidad_t id, uint16_t tipo, uint16_t campo, const void *v, uint16_t n) {
    const n0_ent_t *e = n0_fusion_entidad(&g_al->fus, id);
    if (!e || !e->creada) {
        const n0_err_t r = emitir(g_al, N0_OP_CREAR, id, tipo, 0, NULL, 0);
        if (r != N0_OK) return r;
    }
    return emitir(g_al, N0_OP_FIJAR, id, tipo, campo, v, n);
}

n0_err_t n0_almacen_ajuste_fijar(uint64_t cual, uint8_t valor) {
    if (!g_al) return N0_ERR_ESTADO;
    if (n0_almacen_ajuste(cual) == valor) return N0_OK;
    return fijar_sabida(de_ajuste(cual), TIPO_AJUSTE, CAMPO_VALOR, &valor, 1);
}

// --- La estantería ---

size_t n0_estante_libro(uint8_t v[N0_ESTANTE_LIBRO], const n0_libro_t *b, const uint8_t hash[4]) {
    size_t n = 0;
    v[n++] = (uint8_t)n0_libro_pct(b);
    memcpy(v + n, hash, 4);
    n += 4;
    // De los de la Pi, el panel ya sabe cómo se llaman.
    const bool suyo = hash[0] || hash[1] || hash[2] || hash[3];
    const char *const t[] = {suyo ? "" : b->titulo, suyo ? "" : b->autor};
    for (int i = 0; i < 2; i++) {
        const size_t k = strlen(t[i]);
        v[n++] = (uint8_t)k;
        memcpy(v + n, t[i], k);
        n += k;
    }
    return n;
}

bool n0_almacen_estante(int pagina, const uint8_t *v, size_t n) {
    if (!g_al || pagina < 0 || pagina >= N0_ESTANTE_PAGINAS || n == 0 || n > N0_MAX_VALOR) return false;
    const n0_entidad_t id = {N0_CREADOR_AJUSTES, N0_ESTANTE};
    const n0_ent_t *e = n0_fusion_entidad(&g_al->fus, id);
    const uint16_t campo = (uint16_t)(CAMPO_ESTANTE + pagina);
    uint16_t k = 0;
    const uint8_t *hay = e ? n0_ent_valor(&g_al->fus, e, campo, &k) : NULL;
    if (hay ? k == n && memcmp(hay, v, n) == 0 : n == 1) return false;  // sin nada que decir, ni se crea
    return fijar_sabida(id, TIPO_ESTANTE, campo, v, (uint16_t)n) == N0_OK;
}

// --- El diario ---

const uint8_t *n0_almacen_diario(int32_t mes, uint16_t campo, uint16_t *n) {
    const n0_ent_t *e = g_al ? n0_fusion_entidad(&g_al->fus, de_ajuste(N0_DIARIO_BASE + (uint64_t)mes)) : NULL;
    *n = 0;
    return e && e->tipo == TIPO_DIARIO ? n0_ent_valor(&g_al->fus, e, campo, n) : NULL;
}

int32_t n0_almacen_diario_primero(void) {
    int32_t m = -1;
    for (int i = 0; g_al && i < g_al->fus.n; i++) {
        const n0_ent_t *e = &g_al->fus.ents[i];
        if (e->tipo != TIPO_DIARIO || e->id.seq < N0_DIARIO_BASE) continue;
        const int32_t este = (int32_t)(e->id.seq - N0_DIARIO_BASE);
        if (m < 0 || este < m) m = este;
    }
    return m;
}

n0_err_t n0_almacen_diario_fijar(int32_t mes, uint16_t campo, const void *v, uint16_t n) {
    if (!g_al) return N0_ERR_ESTADO;
    uint16_t k = 0;
    const uint8_t *hay = n0_almacen_diario(mes, campo, &k);
    if (hay && k == n && memcmp(hay, v, n) == 0) return N0_OK;
    return fijar_sabida(de_ajuste(N0_DIARIO_BASE + (uint64_t)mes), TIPO_DIARIO, campo, v, n);
}

int32_t n0_almacen_hoy(void) {
    const int64_t t = g_ahora_s ? g_ahora_s() : 0;
    return t > 0 ? (int32_t)((t + (g_desfase_s ? g_desfase_s(t) : 0)) / 86400) : 0;
}

// --- La tabla de servicios ---------------------------------------------------

typedef struct {
    int i;
    int64_t va;  // en los recordatorios, por qué hora se va
    uint16_t tipo;
    uint16_t principal;
    uint16_t secundario;
    uint8_t clase;
    uint16_t filtro;
    const char *filtro_valor;
    char texto[96];
    // 72 Y NO 32: un hash sha256 en hexadecimal son 64 caracteres y el cero
    // final hace 65. Con los 32 de antes el puntero de un banco se habría
    // CORTADO por la mitad, y un hash cortado no da un error: da un 404 al
    // bajárselo, que es el fallo que se busca durante una hora en la red.
    char segunda[72];
} iter_t;

static iter_t g_iter;  // una app a la vez en el aparato

static n0_err_t sv_abrir(n0_ctx_t *c, uint32_t ds, void **it) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al) return N0_ERR_ESTADO;
    ds_t d = tipo_de_ds(ds);
    // Un conjunto de datos que no se conoce es un error, no «enséñame lo de
    // siempre». Devolver artículos a quien pidió recordatorios es peor que no
    // devolver nada: la app los pintaría como suyos.
    if (d.tipo == 0) return N0_ERR_NO_ENCONTRADO;
    g_iter.i = 0;
    g_iter.va = INT64_MIN;
    g_iter.tipo = d.tipo;
    g_iter.principal = d.principal;
    g_iter.secundario = d.secundario;
    g_iter.clase = d.clase;
    g_iter.filtro = d.filtro;
    g_iter.filtro_valor = d.filtro_valor;
    *it = &g_iter;
    return N0_OK;
}

// LOS RECORDATORIOS SALEN POR FECHA: primero lo más antiguo, que es lo vencido, luego lo que
// está por venir de lo más próximo a lo más lejano, y al final lo que no tiene fecha. Es el
// orden del panel. A la misma hora, por orden de llegada.
static const n0_ent_t *siguiente_por_fecha(iter_t *s) {
    const n0_ent_t *mejor = NULL;
    int64_t suya = 0;
    for (int i = 0; i < g_al->fus.n; i++) {
        const n0_ent_t *e = &g_al->fus.ents[i];
        int64_t t = INT64_MAX;
        if (e->tipo != s->tipo) continue;
        (void)leer_i64(&g_al->fus, e, CAMPO_CUANDO, &t);
        if (t < s->va || (t == s->va && i < s->i) || (mejor && t >= suya)) continue;
        mejor = e;
        suya = t;
    }
    if (mejor) {
        s->va = suya;
        s->i = (int)(mejor - g_al->fus.ents) + 1;
    }
    return mejor;
}

static const n0_ent_t *siguiente(iter_t *s) {
    if (s->tipo == TIPO_RECORDATORIO) return siguiente_por_fecha(s);
    return s->i < g_al->fus.n ? &g_al->fus.ents[s->i++] : NULL;
}

static n0_err_t sv_siguiente(n0_ctx_t *c, void *it, const char **texto,
                             const char **secundario, n0_id_t *id, uint8_t *marca) {
    (void)c;
    iter_t *s = (iter_t *)it;
    for (const n0_ent_t *e; (e = siguiente(s)) != NULL;) {
        if (e->tipo != s->tipo) continue;
        // Un borrado es un valor, no una ausencia: aquí se usa para NO
        // mostrarlo, pero sus hechos siguen en el registro.
        if (!n0_ent_viva(&g_al->fus, e)) continue;
        // El filtro del conjunto, si lo tiene. Una entidad a la que le falta el
        // campo filtrado NO pasa: un banco publicado antes de que existieran
        // las categorías no es «de los dos», es de ninguno, y enseñarlo en las
        // dos puertas sería inventarse un dato que nadie puso.
        if (s->filtro && s->filtro_valor) {
            uint16_t nf = 0;
            const uint8_t *f = n0_ent_valor(&g_al->fus, e, s->filtro, &nf);
            size_t nq = strlen(s->filtro_valor);
            if (!f || nf != nq || memcmp(f, s->filtro_valor, nq) != 0) continue;
        }
        uint16_t nt = 0;
        const uint8_t *t = n0_ent_valor(&g_al->fus, e, s->principal, &nt);
        if (!t) continue;
        uint16_t n = nt < sizeof(s->texto) - 1 ? nt : (uint16_t)(sizeof(s->texto) - 1);
        memcpy(s->texto, t, n);
        s->texto[n] = 0;
        *texto = s->texto;
        if (secundario) {
            // La ausencia se devuelve como ausencia. Una cadena vacía no es
            // «sin hora»: es una segunda línea en blanco ocupando sitio.
            *secundario = NULL;
            s->segunda[0] = 0;
            uint16_t ns = 0;
            const uint8_t *sv = s->secundario
                                    ? n0_ent_valor(&g_al->fus, e, s->secundario, &ns)
                                    : NULL;
            if (sv && ns > 0) {
                if (s->clase == SEC_INSTANTE) {
                    // Ocho bytes exactos o no es un instante. Un campo de otro
                    // tamaño es un dato que no entendemos, y lo que se hace con
                    // un dato que no se entiende es no pintarlo.
                    if (ns == 8 && g_formato_instante) {
                        int64_t t = 0;
                        for (int b = 0; b < 8; b++) t = (t << 8) | sv[b];
                        g_formato_instante(t, s->segunda, (int)sizeof(s->segunda));
                        s->segunda[sizeof(s->segunda) - 1] = 0;
                        uint16_t nr = 0;
                        const uint8_t *rep = n0_ent_valor(&g_al->fus, e, CAMPO_REPETIR, &nr);
                        const char *cada = rep && nr ? n0_repite_nombre(rep[0]) : NULL;
                        const size_t k = strlen(s->segunda);
                        if (cada && k) snprintf(s->segunda + k, sizeof(s->segunda) - k, "\n%s", cada);
                    }
                } else if (s->clase == SEC_PUNTERO) {
                    // Un puntero se entrega ENTERO o no se entrega. Recortarlo
                    // a lo que quepa daría un hash con pinta de hash que no
                    // apunta a nada.
                    if (ns < sizeof(s->segunda)) {
                        memcpy(s->segunda, sv, ns);
                        s->segunda[ns] = 0;
                    }
                } else {
                    uint16_t m = ns < sizeof(s->segunda) - 1 ? ns : (uint16_t)(sizeof(s->segunda) - 1);
                    memcpy(s->segunda, sv, m);
                    s->segunda[m] = 0;
                }
                if (s->segunda[0]) *secundario = s->segunda;
            }
        }
        id->creador = e->id.creador;
        id->seq = e->id.seq;
        uint16_t nh = 0;
        const uint8_t *h = n0_ent_valor(&g_al->fus, e, CAMPO_HECHO, &nh);
        *marca = (h && nh > 0 && h[0] == 1) ? N0_MARCA_HECHO : N0_MARCA_NINGUNA;
        return N0_OK;
    }
    return N0_ERR_NO_ENCONTRADO;
}

static n0_err_t sv_cerrar(n0_ctx_t *c, void *it) {
    (void)c;
    (void)it;
    return N0_OK;
}

// El último que se repite que se ha completado, por si es sin querer: su hora de antes.
static struct {
    n0_entidad_t id;
    int64_t cuando;
    bool hay;
} g_vuelta;

static n0_err_t fijar_cuando(n0_entidad_t id, int64_t t) {
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)((uint64_t)t >> (56 - 8 * i));
    return n0_almacen_fijar(g_al, id, TIPO_RECORDATORIO, CAMPO_CUANDO, b, 8);
}

// Lo que se repite no se queda hecho: pasa a la vez siguiente. Devuelve si era de esos.
static bool marcar_repetido(n0_entidad_t id, bool hecho, n0_err_t *r) {
    const n0_ent_t *e = n0_fusion_entidad(&g_al->fus, id);
    if (!e) return false;
    uint16_t nh = 0, nr = 0;
    const uint8_t *h = n0_ent_valor(&g_al->fus, e, CAMPO_HECHO, &nh);
    if (h && nh > 0 && h[0] == 1) return false;  // está en Completados: se devuelve y ya
    if (!hecho) {
        if (!g_vuelta.hay || g_vuelta.id.creador != id.creador || g_vuelta.id.seq != id.seq) return false;
        g_vuelta.hay = false;
        *r = fijar_cuando(id, g_vuelta.cuando);
        return true;
    }
    int64_t cuando = 0;
    const uint8_t *rep = n0_ent_valor(&g_al->fus, e, CAMPO_REPETIR, &nr);
    if (!rep || nr == 0 || !n0_repite_nombre(rep[0]) || !leer_i64(&g_al->fus, e, CAMPO_CUANDO, &cuando))
        return false;
    const int64_t luego = n0_repite_siguiente(rep[0], nr > 1 ? rep[1] : 0, cuando,
                                              g_ahora_s ? g_ahora_s() : 0, g_desfase_s);
    *r = fijar_cuando(id, luego);
    g_vuelta.id = id;
    g_vuelta.cuando = cuando;
    g_vuelta.hay = *r == N0_OK;
    return true;
}

static n0_err_t sv_marcar(n0_ctx_t *c, uint32_t ds, n0_id_t id, bool hecho) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al) return N0_ERR_ESTADO;
    ds_t d = tipo_de_ds(ds);
    // Marcar con el tipo equivocado escribiría una operación que dice ser de
    // un artículo sobre la entidad de un recordatorio. Se fusionaría igual
    // —el motor va por identidad, no por tipo— y el dato quedaría torcido
    // para siempre, sin que nada avisara.
    if (d.tipo == 0) return N0_ERR_NO_ENCONTRADO;
    if (d.solo_lectura) return N0_ERR_SIN_CAP;
    uint8_t v = hecho ? 1 : 0;
    n0_entidad_t e = {id.creador, id.seq};
    n0_err_t r = N0_OK;
    if (d.tipo != TIPO_RECORDATORIO || !marcar_repetido(e, hecho, &r))
        r = n0_almacen_fijar(g_al, e, d.tipo, CAMPO_HECHO, &v, 1);
    if (r == N0_OK && d.tipo == TIPO_RECORDATORIO) n0_diario_sumar(N0_DIARIO_RECORDATORIOS, hecho ? 1 : -1);
    if (r == N0_OK && d.tipo == TIPO_ITEM) n0_diario_sumar(N0_DIARIO_COMPRA, hecho ? 1 : -1);
    return r;
}

// Al tocar una nota se apunta cuándo, si hay hora. Que no la haya no impide guardarla.
static n0_err_t tocar(n0_entidad_t e, uint16_t tipo) {
    const int64_t t = g_ahora_s ? g_ahora_s() : 0;
    if (tipo != TIPO_NOTA || t <= 0) return N0_OK;
    uint8_t b[8];
    for (int i = 0; i < 8; i++) b[i] = (uint8_t)((uint64_t)t >> (56 - 8 * i));
    return n0_almacen_fijar(g_al, e, tipo, CAMPO_TOCADA, b, 8);
}

static n0_err_t sv_crear(n0_ctx_t *c, uint32_t ds, const char *texto, n0_id_t *out) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al || !texto) return N0_ERR_ESTADO;
    ds_t d = tipo_de_ds(ds);
    if (d.tipo == 0) return N0_ERR_NO_ENCONTRADO;
    if (d.solo_lectura) return N0_ERR_SIN_CAP;
    size_t n = strlen(texto);
    if (n == 0) return N0_ERR_ARG;  // una entidad sin texto es basura, no un dato
    if (n > 0xFFFFu) return N0_ERR_ARG;
    n0_entidad_t e = n0_almacen_crear(g_al, d.tipo);
    n0_err_t r = n0_almacen_fijar(g_al, e, d.tipo, d.principal, texto, (uint16_t)n);
    if (r != N0_OK) return r;
    if (out) {
        out->creador = e.creador;
        out->seq = e.seq;
    }
    return tocar(e, d.tipo);
}

static n0_err_t sv_texto_fijar(n0_ctx_t *c, uint32_t ds, n0_id_t id, const char *texto) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al || !texto) return N0_ERR_ESTADO;
    ds_t d = tipo_de_ds(ds);
    if (d.tipo == 0) return N0_ERR_NO_ENCONTRADO;
    if (d.solo_lectura) return N0_ERR_SIN_CAP;
    size_t n = strlen(texto);
    if (n == 0 || n > 0xFFFFu) return N0_ERR_ARG;
    n0_entidad_t e = {id.creador, id.seq};
    n0_err_t r = n0_almacen_fijar(g_al, e, d.tipo, d.principal, texto, (uint16_t)n);
    return r == N0_OK ? tocar(e, d.tipo) : r;
}

static n0_err_t sv_texto_leer(n0_ctx_t *c, uint32_t ds, n0_id_t id, char *buf, size_t cap) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al) return N0_ERR_ESTADO;
    if (!buf || cap == 0) return N0_ERR_ARG;
    buf[0] = 0;
    const ds_t d = tipo_de_ds(ds);
    const n0_ent_t *e = n0_fusion_entidad(&g_al->fus, (n0_entidad_t){id.creador, id.seq});
    if (d.tipo == 0 || !e || e->tipo != d.tipo || !n0_ent_viva(&g_al->fus, e)) return N0_ERR_NO_ENCONTRADO;
    uint16_t n = 0;
    const uint8_t *v = n0_ent_valor(&g_al->fus, e, d.principal, &n);
    if (!v) return N0_ERR_NO_ENCONTRADO;
    size_t k = n;
    if (k >= cap)
        for (k = cap - 1; k > 0 && (v[k] & 0xC0) == 0x80;) k--;
    memcpy(buf, v, k);
    buf[k] = 0;
    return N0_OK;
}

static n0_err_t sv_recordatorio(n0_ctx_t *c, n0_id_t id, n0_cuando_t *q, bool poner) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al || !q) return N0_ERR_ESTADO;
    const int64_t ahora = g_ahora_s ? g_ahora_s() : 0;
    n0_cuando_t hay = {ahora > 0 ? ahora + (g_desfase_s ? g_desfase_s(ahora) : 0) : 0, 0, N0_REPITE_NO};
    const n0_entidad_t cual = {id.creador, id.seq};
    const n0_ent_t *e = n0_fusion_entidad(&g_al->fus, cual);
    if (!e && id.seq == 0 && !poner) {
        *q = hay;
        return N0_OK;
    }
    if (!e || e->tipo != TIPO_RECORDATORIO || !n0_ent_viva(&g_al->fus, e)) return N0_ERR_NO_ENCONTRADO;
    int64_t t = 0;
    uint16_t nr = 0;
    const uint8_t *rep = n0_ent_valor(&g_al->fus, e, CAMPO_REPETIR, &nr);
    if (leer_i64(&g_al->fus, e, CAMPO_CUANDO, &t)) hay.toca_s = t + (g_desfase_s ? g_desfase_s(t) : 0);
    if (rep && nr && n0_repite_nombre(rep[0])) hay.repite = rep[0];
    if (!poner) {
        *q = hay;
        return N0_OK;
    }
    // Solo lo que cambia: escribir lo mismo le ganaría a lo que se haya cambiado en el panel.
    // Y sin tocar ni la hora ni cada cuánto, el día del mes se queda: uno del 31 que en
    // febrero toca el 28 sigue siendo del 31.
    const uint8_t repite = q->toca_s > 0 && n0_repite_nombre(q->repite) ? q->repite : N0_REPITE_NO;
    const bool otra = q->toca_s != hay.toca_s;
    if (!otra && repite == hay.repite) return N0_OK;
    if (g_vuelta.id.creador == id.creador && g_vuelta.id.seq == id.seq) g_vuelta.hay = false;
    n0_err_t r = N0_OK;
    if (otra && q->toca_s > 0) {
        const int32_t mas = g_desfase_s ? g_desfase_s(q->toca_s - g_desfase_s(q->toca_s)) : 0;
        r = fijar_cuando(cual, q->toca_s - mas);
    } else if (otra) {
        r = n0_almacen_fijar(g_al, cual, TIPO_RECORDATORIO, CAMPO_CUANDO, "", 0);
    }
    if (r != N0_OK) return r;
    int dia = 0;
    (void)n0_mes_de((int32_t)(q->toca_s / 86400), &dia);
    const uint8_t v[2] = {repite, (uint8_t)dia};
    if (repite == N0_REPITE_NO && hay.repite == N0_REPITE_NO) return N0_OK;
    if (repite == hay.repite && repite != N0_REPITE_MES) return N0_OK;
    return n0_almacen_fijar(g_al, cual, TIPO_RECORDATORIO, CAMPO_REPETIR, v, repite == N0_REPITE_NO ? 0 : repite == N0_REPITE_MES ? 2 : 1);
}

static n0_err_t sv_notas(n0_ctx_t *c, n0_nota_titulo_t *out, int *n) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al) return N0_ERR_ESTADO;
    if (!out || !n || *n <= 0) return N0_ERR_ARG;
    const n0_fusion_t *f = &g_al->fus;
    int hay = 0;
    for (int i = 0; i < f->n; i++) {
        const n0_ent_t *e = &f->ents[i];
        if (e->tipo != TIPO_NOTA || !n0_ent_viva(f, e)) continue;
        uint16_t nt = 0;
        const uint8_t *t = n0_ent_valor(f, e, CAMPO_TEXTO, &nt);
        if (!t || !nt) continue;
        n0_nota_titulo_t x = {.id = {e->id.creador, e->id.seq}};
        leer_i64(f, e, CAMPO_TOCADA, &x.tocada_s);
        uint16_t k = 0;
        while (k < nt && k < sizeof(x.titulo) - 1 && t[k] != '\n') k++;
        while (k > 0 && k < nt && (t[k] & 0xC0) == 0x80) k--;
        memcpy(x.titulo, t, k);
        x.titulo[k] = 0;
        // Por inserción, quedándose con las últimas que se han tocado.
        int j = hay < *n ? hay++ : hay;
        if (j == *n && out[j - 1].tocada_s >= x.tocada_s) continue;
        if (j == *n) j--;
        for (; j > 0 && out[j - 1].tocada_s < x.tocada_s; j--) out[j] = out[j - 1];
        out[j] = x;
    }
    for (int i = 0; i < hay; i++)
        if (out[i].tocada_s > 0 && g_formato_instante) g_formato_instante(out[i].tocada_s, out[i].cuando, (int)sizeof(out[i].cuando));
    *n = hay;
    return N0_OK;
}

static n0_err_t sv_borrar(n0_ctx_t *c, uint32_t ds, n0_id_t id) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al) return N0_ERR_ESTADO;
    const ds_t d = tipo_de_ds(ds);
    if (d.tipo == 0) return N0_ERR_NO_ENCONTRADO;
    if (d.solo_lectura) return N0_ERR_SIN_CAP;
    return n0_almacen_borrar(g_al, (n0_entidad_t){id.creador, id.seq}, d.tipo);
}

static n0_err_t sv_clima(n0_ctx_t *c, n0_tiempo_dato_t *ahora, n0_prevision_t *prev) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!ahora || !prev) return N0_ERR_ARG;
    n0_almacen_prevision(prev);
    return n0_almacen_tiempo(ahora) ? N0_OK : N0_ERR_NO_ENCONTRADO;
}

bool n0_almacen_horario(int32_t dia, n0_horario_dia_t *out, int32_t *hasta) {
    if (!g_al || dia < 0 || dia > 0xFFFF) return false;
    const n0_fusion_t *f = &g_al->fus;
    for (int i = 0; i < f->n; i++) {
        const n0_ent_t *e = &f->ents[i];
        if (e->tipo != TIPO_HORARIO || n0_ent_borrada(f, e)) continue;
        uint16_t ns = 0, nd = 0;
        const uint8_t *s = n0_ent_valor(f, e, CAMPO_SEMANA, &ns);
        const uint8_t *d = n0_ent_valor(f, e, CAMPO_DIAS, &nd);
        if (!s && !d) continue;
        *hasta = n0_horario_hasta(d, nd);
        out->propio = false;
        if (n0_horario_leer(d, nd, (uint16_t)dia, out)) out->propio = true;
        else n0_horario_leer(s, ns, (uint16_t)((n0_dia_semana(dia) + 6) % 7), out);
        return true;
    }
    return false;
}

static n0_err_t sv_horario(n0_ctx_t *c, int32_t dia, n0_horario_dia_t *out, int32_t *hasta) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al || !out || !hasta || dia < 0 || dia > 0xFFFF) return N0_ERR_ARG;
    return n0_almacen_horario(dia, out, hasta) ? N0_OK : N0_ERR_NO_ENCONTRADO;
}

bool n0_almacen_calendario(int32_t primero, int32_t dia, n0_calendario_t *out) {
    memset(out, 0, sizeof(*out));
    if (!g_al) return false;
    const n0_fusion_t *f = &g_al->fus;
    for (int i = 0; i < f->n; i++) {
        const n0_ent_t *e = &f->ents[i];
        if (e->tipo != TIPO_CALENDARIO || n0_ent_borrada(f, e)) continue;
        for (uint16_t k = 1; k <= N0_CAL_CAMPOS; k++) {
            uint16_t n = 0;
            const uint8_t *b = n0_ent_valor(f, e, k, &n);
            n0_calendario_leer(b, n, primero, dia, out);
        }
        if (out->ultimo) return true;
    }
    return false;
}

// Un recordatorio con fecha y sin hacer.
typedef struct {
    const uint8_t *texto;
    uint16_t n;
    int64_t cuando;
    uint8_t repite, dia_mes;
} aviso_t;

static bool leer_aviso(const n0_ent_t *e, aviso_t *a) {
    const n0_fusion_t *f = &g_al->fus;
    if (e->tipo != TIPO_RECORDATORIO || !n0_ent_viva(f, e)) return false;
    uint16_t nh = 0, nr = 0;
    const uint8_t *h = n0_ent_valor(f, e, CAMPO_HECHO, &nh);
    if (h && nh > 0 && h[0] == 1) return false;
    a->texto = n0_ent_valor(f, e, CAMPO_TEXTO, &a->n);
    if (!a->texto || a->n == 0 || !leer_i64(f, e, CAMPO_CUANDO, &a->cuando) || a->cuando <= 0) return false;
    const uint8_t *r = n0_ent_valor(f, e, CAMPO_REPETIR, &nr);
    a->repite = r && nr && n0_repite_nombre(r[0]) ? r[0] : N0_REPITE_NO;
    a->dia_mes = r && nr > 1 ? r[1] : 0;
    return true;
}

// La primera vez que toca después de `tras`, o 0.
static int64_t toca_tras(const aviso_t *a, int64_t tras) {
    if (a->cuando > tras) return a->cuando;
    return a->repite == N0_REPITE_NO ? 0 : n0_repite_siguiente(a->repite, a->dia_mes, a->cuando, tras, g_desfase_s);
}

bool n0_almacen_calendario_avisos(int32_t primero, int32_t dia, n0_calendario_t *out) {
    bool hay = false;
    for (int i = 0; g_al && i < g_al->fus.n; i++) {
        aviso_t a;
        if (!leer_aviso(&g_al->fus.ents[i], &a) || a.repite == N0_REPITE_DIA) continue;
        hay = true;
        // De dos en dos días por delante, para que el cambio de hora no se coma ninguna. Se
        // sigue hasta pasar del mes y del día elegido: la siguiente también cuenta.
        const int32_t mira = primero < dia ? primero : dia;
        for (int64_t t = toca_tras(&a, (int64_t)(mira - 2) * 86400); t > 0; t = toca_tras(&a, t)) {
            const int64_t local = t + (g_desfase_s ? g_desfase_s(t) : 0);
            n0_cita_t c = {.ini = (uint16_t)(local % 86400 / 60), .fin = N0_CAL_SIN_HORA, .aviso = true, .repite = a.repite};
            c.dia = c.hasta = (int32_t)(local / 86400);
            if (c.dia >= mira) {
                copiar_texto(c.titulo, sizeof(c.titulo), a.texto, a.n);
                n0_calendario_poner(out, primero, dia, &c);
            }
            if (c.dia > dia && c.dia >= primero + 31) break;
        }
    }
    return hay;
}

int64_t n0_almacen_alarma_tras(int64_t tras) {
    int64_t pronto = 0;
    for (int i = 0; g_al && i < g_al->fus.n; i++) {
        aviso_t a;
        if (!leer_aviso(&g_al->fus.ents[i], &a)) continue;
        const int64_t t = toca_tras(&a, tras);
        if (t > 0 && (!pronto || t < pronto)) pronto = t;
    }
    return pronto;
}

int n0_almacen_alarmas(int64_t tras, int64_t hasta, n0_alarma_t *out, int max, int *total) {
    int n = 0;
    *total = 0;
    for (int i = 0; g_al && i < g_al->fus.n; i++) {
        aviso_t a;
        if (!leer_aviso(&g_al->fus.ents[i], &a)) continue;
        const int64_t t = toca_tras(&a, tras);
        if (t <= 0 || t > hasta) continue;
        (*total)++;
        int k = n;
        while (k > 0 && t < out[k - 1].cuando_s) k--;
        if (k >= max) continue;
        for (int j = n < max ? n : max - 1; j > k; j--) out[j] = out[j - 1];
        if (n < max) n++;
        memset(&out[k], 0, sizeof(out[k]));
        copiar_texto(out[k].texto, sizeof(out[k].texto), a.texto, a.n);
        out[k].cuando_s = t;
        const int32_t m = (int32_t)((t + (g_desfase_s ? g_desfase_s(t) : 0)) % 86400 / 60);
        const char h[] = {(char)('0' + m / 600), (char)('0' + m / 60 % 10), ':', (char)('0' + m % 60 / 10), (char)('0' + m % 10), 0};
        memcpy(out[k].hora, h, sizeof(h));
    }
    return n;
}

static n0_err_t sv_calendario(n0_ctx_t *c, int32_t primero, int32_t dia, n0_calendario_t *out) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al || !out) return N0_ERR_ARG;
    const bool eventos = n0_almacen_calendario(primero, dia, out);
    return n0_almacen_calendario_avisos(primero, dia, out) || eventos ? N0_OK : N0_ERR_NO_ENCONTRADO;
}

static n0_err_t sv_pomodoro(n0_ctx_t *c, n0_pomo_t **out) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!out) return N0_ERR_ARG;
    *out = n0_pomo();
    return N0_OK;
}

static n0_err_t sv_noticias_leidas(n0_ctx_t *c, uint32_t *ids, int *n, bool poner) {
    if (!(c->capacidades & N0_CAP_STORE)) return N0_ERR_SIN_CAP;
    if (!g_al || !ids || !n) return N0_ERR_ESTADO;
    const n0_ent_t *e = NULL;
    for (int i = 0; i < g_al->fus.n && !e; i++)
        if (g_al->fus.ents[i].tipo == TIPO_NOTICIAS && n0_ent_viva(&g_al->fus, &g_al->fus.ents[i]))
            e = &g_al->fus.ents[i];
    if (!e) return N0_ERR_NO_ENCONTRADO;
    // Cuatro bytes por id, en orden de red, que es como los lee el servidor.
    if (!poner) {
        uint16_t nb = 0;
        const uint8_t *v = n0_ent_valor(&g_al->fus, e, CAMPO_LEIDAS, &nb);
        int k = 0;
        for (; v && k < *n && (k + 1) * 4 <= nb; k++, v += 4)
            ids[k] = (uint32_t)v[0] << 24 | (uint32_t)v[1] << 16 | (uint32_t)v[2] << 8 | v[3];
        *n = k;
        return N0_OK;
    }
    uint8_t b[64 * 4];
    if (*n < 0 || *n > 64) return N0_ERR_ARG;
    for (int k = 0; k < *n; k++)
        for (int j = 0; j < 4; j++) b[k * 4 + j] = (uint8_t)(ids[k] >> (24 - 8 * j));
    return n0_almacen_fijar(g_al, e->id, TIPO_NOTICIAS, CAMPO_LEIDAS, b, (uint16_t)(*n * 4));
}

static n0_err_t sv_sync_estado(n0_ctx_t *c, n0_sync_estado_t *out) {
    if (!(c->capacidades & N0_CAP_SYNC_STATUS)) return N0_ERR_SIN_CAP;
    *out = N0_SYNC_PENDIENTE;
    return N0_OK;
}

static n0_err_t sv_reloj(n0_ctx_t *c, n0_reloj_estado_t *out) {
    if (!(c->capacidades & N0_CAP_TIME_STATUS)) return N0_ERR_SIN_CAP;
    *out = N0_RELOJ_DUDOSO;  // hasta que haya RTC de verdad, se dice la verdad
    return N0_OK;
}

const n0_servicios_t N0_SERVICIOS_ALMACEN = {
    .lista_abrir = sv_abrir,
    .lista_siguiente = sv_siguiente,
    .lista_cerrar = sv_cerrar,
    .marcar = sv_marcar,
    .crear = sv_crear,
    .texto_fijar = sv_texto_fijar,
    .texto_leer = sv_texto_leer,
    .recordatorio = sv_recordatorio,
    .borrar = sv_borrar,
    .notas = sv_notas,
    .noticias_leidas = sv_noticias_leidas,
    .clima = sv_clima,
    .horario = sv_horario,
    .calendario = sv_calendario,
    .pomodoro = sv_pomodoro,
    .sync_estado = sv_sync_estado,
    .sync_forzar = NULL,
    .bateria = NULL,
    .reloj_estado = sv_reloj,
    .diag = NULL,
};
