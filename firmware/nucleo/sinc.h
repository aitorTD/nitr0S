// sinc — el sobre y el ciclo de sincronización, lado del aparato.
//
// MISMO SOBRE, byte a byte, que internal/wire del servidor.
//
// Las apps NO ven nada de esto: escriben en el almacén, el almacén añade al
// registro, y esto lo drena. Exponerlo invertiría la dependencia y destruiría
// en silencio el funcionamiento sin red, porque una app que se olvidara de
// llamarlo perdería datos sin avisar.
#ifndef NITR0S_SINC_H
#define NITR0S_SINC_H

#include "almacen.h"
#include "sha256.h"

#define N0_SOBRE_MAGIC "nitr0Sop"
#define N0_SOBRE_CAB 47
#define N0_PROTO_VERSION 1
#define N0_MAX_SECRETO 64

// Los dos buffers del ciclo síncrono —petición y respuesta—, que son los dos
// consumos de memoria más gordos de todo el firmware. En el simulador y en el
// navegador sobra sitio y se dejan grandes; EN EL APARATO NO CABEN: con 96 KB
// cada uno, el enlazador se pasaba de la RAM del S3 en 198 432 bytes, que es
// casi exactamente estos dos.
//
// Bajarlos es seguro desde que n0_sinc_preparar trocea: un registro más grande
// que el buffer se sube en varios ciclos en vez de no subirse. En el aparato los
// pone la plataforma en la PSRAM (N0_SINC_DE_FUERA) antes de la primera
// sincronización.
#ifndef N0_SINC_BUF
#define N0_SINC_BUF (96 * 1024)
#endif
// Los bytes de operaciones que se le dejan mandar al servidor en una respuesta. Un número
// a secas porque va escrito en la ruta.
#ifndef N0_SINC_TOPE
#define N0_SINC_TOPE 32000
#endif
// Solo con N0_SINC_DE_FUERA: de dónde salen.
bool n0_sinc_memoria(void *(*pedir)(size_t));

typedef struct {
    uint16_t proto;
    uint64_t dataset;
    uint64_t emisor;
    uint8_t emisor_tipo;
    uint64_t sobre_seq;
    uint32_t n_ops;
    uint64_t confirmado_hasta;
} n0_sobre_t;

// Empaqueta y firma. Devuelve los bytes escritos, o 0 si no cabe.
size_t n0_sobre_empaquetar(uint8_t *dst, size_t cap, const n0_sobre_t *s,
                           const uint8_t *ops, size_t n_ops_bytes,
                           const uint8_t *secreto, size_t n_secreto);

typedef enum {
    N0_SOBRE_OK = 0,
    N0_SOBRE_CORTO,
    N0_SOBRE_MAGIC_MAL,
    N0_SOBRE_FIRMA,
    N0_SOBRE_OTRO,
} n0_sobre_err_t;

// El nombre de cada causa, para poder decirla por la consola.
const char *n0_sobre_str(n0_sobre_err_t e);

// El lamport más alto de un registro de operaciones, o 0 si no hay ninguna.
//
// Es la marca de agua de lo recibido, y hace falta en DOS sitios: al abrir una
// respuesta del servidor, y al arrancar, cuando el aparato vuelve a aplicar lo
// que tenía guardado y necesita recordar por dónde iba. Si se calculara dos
// veces acabarían contando cosas distintas, y entonces el aparato pediría de
// menos —se perdería operaciones— o de más, que es bajarse el conjunto entero
// en cada arranque.
//
// Lo de `propio` —este aparato— no cuenta: su lamport sale de OTRO contador, y en el
// registro de entrada puede haber copias de lo suyo (ver n0_almacen_compactar).
uint64_t n0_sinc_tope_lamport(const uint8_t *log, size_t n, uint64_t propio);

// Verifica la firma y devuelve dónde empiezan las operaciones.
n0_sobre_err_t n0_sobre_desempaquetar(const uint8_t *src, size_t n, n0_sobre_t *s,
                                      const uint8_t **ops, size_t *n_ops_bytes,
                                      const uint8_t *secreto, size_t n_secreto);

// El transporte es una costura: en el simulador son sockets, en el aparato
// será esp_http_client. El ciclo de sincronización no sabe cuál es.
typedef struct {
    // Devuelve 0 si la petición se hizo; *http lleva el código. Un fallo de
    // red devuelve != 0, que NO es lo mismo que un 401.
    int (*post)(void *ctx, const char *ruta, const uint8_t *cuerpo, size_t n,
                uint8_t *resp, size_t cap, size_t *n_resp, int *http);
    void *ctx;
} n0_transporte_t;

typedef struct {
    uint64_t device_id;
    uint64_t dataset;
    uint8_t secreto[N0_MAX_SECRETO];
    size_t n_secreto;

    uint64_t sobre_seq;       // antirreplay: estrictamente creciente, se persiste
    size_t enviado_bytes;     // cuánto del registro propio ha aceptado el servidor
    size_t ultimo_envio;      // hasta dónde cubría el sobre que está en vuelo
    uint64_t recibido_hasta;  // lamport del flujo DEL SERVIDOR que ya tenemos

    // Diagnóstico, que es lo que la app de Estado enseña.
    uint32_t fallos_seguidos;
    int ultimo_http;
    // POR QUÉ no se pudo leer la última respuesta, cuando no se pudo.
    //
    // «respuesta ilegible» a secas cuesta una tarde: las tres causas se
    // arreglan en sitios distintos. CORTO es que no cabía o llegó a medias;
    // MAGIC_MAL es que lo que contestó no era un sobre —una página de error de
    // un proxy, por ejemplo—; FIRMA es que el sobre es bueno pero está firmado
    // con otro secreto, que es lo que pasa cuando el aparato y el servidor
    // tienen identidades distintas. Saber cuál de las tres es la diferencia
    // entre mirar el buffer, mirar la red o mirar el alta del aparato.
    n0_sobre_err_t ultimo_sobre;
    size_t ultimo_n_resp;
    // Cuántas operaciones trajo la última respuesta buena. Quien llama la mira
    // para saber si repetir: el servidor tope lo que manda en cada respuesta
    // (ver MaxOpsPorRespuesta), así que un ciclo con operaciones puede
    // significar que quedan más, y un ciclo con cero significa que no.
    uint32_t ultimas_ops;
    int64_t hora_servidor;  // la que vino en el último 401, para ajustar el reloj
} n0_sinc_t;

void n0_sinc_init(n0_sinc_t *s, uint64_t device_id, uint64_t dataset,
                  const uint8_t *secreto, size_t n_secreto);

typedef enum {
    N0_SINC_OK = 0,
    N0_SINC_SIN_RED,
    N0_SINC_RECHAZADO,   // 4xx: el cuerpo dice por qué
    N0_SINC_NO_AUTORIZADO,
    N0_SINC_RESPUESTA_MALA,
} n0_sinc_res_t;

const char *n0_sinc_str(n0_sinc_res_t r);

// Un ciclo: sube lo pendiente, baja lo que falte y lo fusiona.
n0_sinc_res_t n0_sinc_ciclo(n0_sinc_t *s, n0_almacen_t *a, const n0_transporte_t *t);

// Un lote de hechos que solo se añaden: las respuestas de los tests. `ops` son operaciones
// enteras y tienen que caber en un sobre. No se fusiona nada; con N0_SINC_OK el servidor
// las tiene, y repetir un lote no las duplica.
n0_sinc_res_t n0_sinc_eventos(n0_sinc_t *s, const uint8_t *ops, size_t n, const n0_transporte_t *t);

// Lo que el servidor guarda escrito por ESTE aparato, en orden, para cuando aquí se ha
// perdido: ver n0_almacen_conciliar(). N0_SINC_RECHAZADO también si el servidor es de antes
// de esto, o si no cabe.
n0_sinc_res_t n0_sinc_mias(n0_sinc_t *s, uint8_t *dst, size_t cap, size_t *n, const n0_transporte_t *t);

// Lo que se ha contestado hasta hoy, según el servidor: el trozo que empieza en el registro número
// `desde`, en el mismo orden siempre. *ops apunta dentro del búfer y dura hasta la llamada
// siguiente; *n a cero es que ya está todo. N0_SINC_RESPUESTA_MALA con un servidor de antes de esto.
n0_sinc_res_t n0_sinc_recuperar(n0_sinc_t *s, uint64_t desde, const uint8_t **ops, size_t *n,
                                const n0_transporte_t *t);

// --- El ciclo partido por el transporte --------------------------------------
//
// Para quien no pueda llamar a la red de forma síncrona, que es el caso del
// navegador: `fetch` es asíncrono y el ciclo de arriba no lo es.
//
// La partición va EXACTAMENTE por el transporte, y no más adentro, para que el
// formato del sobre y el HMAC sigan estando SOLO en C. Una segunda
// implementación en JavaScript sería una que puede derivar, y el proyecto ya
// tiene una prueba cruzada precisamente para no permitirse eso.
//
//   1. n0_sinc_preparar  → deja el sobre firmado en dst, devuelve su tamaño
//   2. quien llama lo manda y trae la respuesta
//   3. n0_sinc_respuesta → la verifica, la fusiona y mueve las marcas de agua
size_t n0_sinc_preparar(n0_sinc_t *s, n0_almacen_t *a, uint8_t *dst, size_t cap);
n0_sinc_res_t n0_sinc_respuesta(n0_sinc_t *s, n0_almacen_t *a,
                                const uint8_t *resp, size_t n, int http);

#endif
