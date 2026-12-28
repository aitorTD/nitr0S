#include "sinc.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "octetos.h"

size_t n0_sobre_empaquetar(uint8_t *dst, size_t cap, const n0_sobre_t *s,
                           const uint8_t *ops, size_t n_ops_bytes,
                           const uint8_t *secreto, size_t n_secreto) {
    size_t total = N0_SOBRE_CAB + n_ops_bytes + N0_SHA256_LEN;
    if (cap < total) return 0;
    memcpy(dst, N0_SOBRE_MAGIC, 8);
    n0_p16(dst + 8, s->proto);
    n0_p64(dst + 10, s->dataset);
    n0_p64(dst + 18, s->emisor);
    dst[26] = s->emisor_tipo;
    n0_p64(dst + 27, s->sobre_seq);
    n0_p32(dst + 35, s->n_ops);
    n0_p64(dst + 39, s->confirmado_hasta);
    if (n_ops_bytes) memcpy(dst + N0_SOBRE_CAB, ops, n_ops_bytes);
    n0_hmac_sha256(secreto, n_secreto, dst, N0_SOBRE_CAB + n_ops_bytes,
                   dst + N0_SOBRE_CAB + n_ops_bytes);
    return total;
}

n0_sobre_err_t n0_sobre_desempaquetar(const uint8_t *src, size_t n, n0_sobre_t *s,
                                      const uint8_t **ops, size_t *n_ops_bytes,
                                      const uint8_t *secreto, size_t n_secreto) {
    if (n < N0_SOBRE_CAB + N0_SHA256_LEN) return N0_SOBRE_CORTO;
    if (memcmp(src, N0_SOBRE_MAGIC, 8) != 0) return N0_SOBRE_MAGIC_MAL;

    size_t cuerpo = n - N0_SHA256_LEN;
    uint8_t mac[N0_SHA256_LEN];
    n0_hmac_sha256(secreto, n_secreto, src, cuerpo, mac);
    // En tiempo constante: comparar un MAC con memcmp filtra por tiempo.
    if (!n0_iguales_ct(mac, src + cuerpo, N0_SHA256_LEN)) return N0_SOBRE_FIRMA;

    s->proto = n0_g16(src + 8);
    s->dataset = n0_g64(src + 10);
    s->emisor = n0_g64(src + 18);
    s->emisor_tipo = src[26];
    s->sobre_seq = n0_g64(src + 27);
    s->n_ops = n0_g32(src + 35);
    s->confirmado_hasta = n0_g64(src + 39);
    *ops = src + N0_SOBRE_CAB;
    *n_ops_bytes = cuerpo - N0_SOBRE_CAB;
    return N0_SOBRE_OK;
}

void n0_sinc_init(n0_sinc_t *s, uint64_t device_id, uint64_t dataset,
                  const uint8_t *secreto, size_t n_secreto) {
    memset(s, 0, sizeof(*s));
    s->device_id = device_id;
    s->dataset = dataset;
    s->n_secreto = n_secreto > N0_MAX_SECRETO ? N0_MAX_SECRETO : n_secreto;
    memcpy(s->secreto, secreto, s->n_secreto);
}

uint64_t n0_sinc_tope_lamport(const uint8_t *log, size_t n, uint64_t propio) {
    if (!log) return 0;
    uint64_t tope = 0;
    size_t off = 0;
    // Estática y no en la pila: n0_op_t lleva el valor dentro y en el aparato
    // esto corre en la tarea de main, que ya se desbordó una vez por meter un
    // buffer grande en la pila.
    static n0_op_t op;
    while (off < n) {
        size_t k = 0;
        if (n0_op_decodificar(log + off, n - off, &op, &k) != N0_DEC_OK) break;
        if (op.autor != propio && op.lamport > tope) tope = op.lamport;
        off += k;
    }
    return tope;
}

const char *n0_sobre_str(n0_sobre_err_t e) {
    switch (e) {
        case N0_SOBRE_OK: return "bien";
        case N0_SOBRE_CORTO: return "corto: llegó a medias o no cabía";
        case N0_SOBRE_MAGIC_MAL: return "no es un sobre: lo que contestó es otra cosa";
        case N0_SOBRE_FIRMA: return "firma: el sobre es bueno pero el secreto no es el mismo";
        case N0_SOBRE_OTRO: return "no contesta a lo que se ha preguntado";
    }
    return "?";
}

const char *n0_sinc_str(n0_sinc_res_t r) {
    switch (r) {
        case N0_SINC_OK: return "ok";
        case N0_SINC_SIN_RED: return "sin red";
        case N0_SINC_RECHAZADO: return "el servidor rechazó el lote";
        case N0_SINC_NO_AUTORIZADO: return "no autorizado";
        case N0_SINC_RESPUESTA_MALA: return "respuesta ilegible";
    }
    return "?";
}

// Cuenta cuántas operaciones hay en un trozo de registro.
// Abre la respuesta a lo último que se mandó. Que la firma sea buena no basta: también lo es la de
// una respuesta de otro día, y la de nuestra propia petición devuelta tal cual.
static n0_sobre_err_t abrir(n0_sinc_t *s, const uint8_t *r, size_t n, n0_sobre_t *sob,
                            const uint8_t **ops, size_t *n_ops) {
    s->ultimo_n_resp = n;
    s->ultimo_sobre = n0_sobre_desempaquetar(r, n, sob, ops, n_ops, s->secreto, s->n_secreto);
    if (s->ultimo_sobre == N0_SOBRE_OK && (sob->sobre_seq != s->sobre_seq || sob->emisor == s->device_id))
        s->ultimo_sobre = N0_SOBRE_OTRO;
    return s->ultimo_sobre;
}

// Saca un entero detrás de una clave de un JSON plano. No es un analizador de
// JSON: los cuerpos de error los escribe nuestro propio servidor.
static int64_t leer_num(const char *txt, size_t n, const char *clave) {
    static char buf[512];
    size_t k = n < sizeof(buf) - 1 ? n : sizeof(buf) - 1;
    memcpy(buf, txt, k);
    buf[k] = 0;
    const char *p = strstr(buf, clave);
    if (!p) return 0;
    return (int64_t)strtoll(p + strlen(clave), NULL, 10);
}

static uint32_t contar(const uint8_t *log, size_t n) {
    int ops = 0;
    n0_op_recuperar(log, n, &ops, NULL);
    return (uint32_t)ops;
}

// --- El ciclo, partido por el transporte -------------------------------------

size_t n0_sinc_preparar(n0_sinc_t *s, n0_almacen_t *a, uint8_t *dst, size_t cap) {
    // Lo pendiente de subir: la cola del registro propio que el servidor
    // todavía no ha aceptado. Es un desplazamiento, así que reenviar desde ahí
    // siempre es seguro y un corte a mitad no necesita lógica especial.
    size_t desde = s->enviado_bytes <= a->n ? s->enviado_bytes : 0;
    const uint8_t *pendiente = a->log + desde;
    size_t n_pend = a->n - desde;

    // SE MANDA LO QUE QUEPA, NO TODO.
    //
    // Antes este sobre llevaba siempre el pendiente ENTERO, y si no cabía en
    // el buffer, n0_sobre_empaquetar devolvía 0 y la sincronización fallaba
    // del todo. Con un buffer más grande que cualquier registro posible eso no
    // se nota nunca; en el aparato, donde el buffer tiene que caber en la RAM
    // que deja la radio, significaba que pasado cierto tamaño el aparato
    // DEJABA DE SINCRONIZAR para siempre y sin decir por qué.
    //
    // El corte lo hace n0_op_recuperar, que ya sabe encontrar el prefijo de
    // operaciones completas más largo dentro de un límite: así el sobre nunca
    // parte una operación por la mitad, y no hay un segundo recorredor de
    // marcos que pueda discrepar del que ya existe.
    //
    // Las marcas de agua ya admitían esto: al aceptar el servidor,
    // `enviado_bytes` avanza hasta donde cubrió ESTE sobre, y el ciclo
    // siguiente sigue desde ahí.
    size_t techo = cap > (N0_SOBRE_CAB + N0_SHA256_LEN)
                       ? cap - N0_SOBRE_CAB - N0_SHA256_LEN
                       : 0;
    size_t enviar = n_pend;
    uint32_t n_ops = 0;
    if (enviar > techo) {
        int ops = 0;
        enviar = n0_op_recuperar(pendiente, techo, &ops, NULL);
        n_ops = (uint32_t)ops;
        // Ni una operación entera cabe. Con los tamaños de campo del proyecto
        // esto no puede pasar —la mayor ronda los cientos de bytes y el buffer
        // más pequeño son 16 KB—, pero si pasara, mandar un sobre vacío
        // mientras hay cosas pendientes sería decirle al servidor que no hay
        // nada que subir: mejor fallar y que se vea.
        if (enviar == 0) return 0;
    } else {
        n_ops = contar(pendiente, enviar);
    }

    n0_sobre_t sob;
    memset(&sob, 0, sizeof(sob));
    sob.proto = N0_PROTO_VERSION;
    sob.dataset = s->dataset;
    sob.emisor = s->device_id;
    sob.emisor_tipo = N0_AUTOR_APARATO;
    // Estrictamente creciente, también en un reintento: el antirreplay lo
    // exige, y la idempotencia por op_id impide que el reintento duplique.
    sob.sobre_seq = ++s->sobre_seq;
    sob.n_ops = n_ops;
    sob.confirmado_hasta = s->recibido_hasta;
    s->ultimo_envio = desde + enviar;  // hasta dónde cubre ESTE sobre

    return n0_sobre_empaquetar(dst, cap, &sob, pendiente, enviar, s->secreto, s->n_secreto);
}

n0_sinc_res_t n0_sinc_respuesta(n0_sinc_t *s, n0_almacen_t *a,
                                const uint8_t *resp, size_t n, int http) {
    s->ultimo_http = http;

    if (http == 401) {
        // El cuerpo lleva la hora del servidor: el aparato ajusta su reloj y
        // reintenta exactamente una vez.
        s->hora_servidor = leer_num((const char *)resp, n, "\"server_time\":");
        s->fallos_seguidos++;
        return N0_SINC_NO_AUTORIZADO;
    }
    if (http == 409) {
        // Puede que hayamos perdido el contador. El servidor dice cuál fue el
        // último que vio, y quien llama decide si reintenta.
        int64_t visto = leer_num((const char *)resp, n, "\"last_envelope_seq\":");
        if (visto > 0 && (uint64_t)visto >= s->sobre_seq) s->sobre_seq = (uint64_t)visto;
        s->fallos_seguidos++;
        return N0_SINC_RECHAZADO;
    }
    if (http != 200) {
        s->fallos_seguidos++;
        return N0_SINC_RECHAZADO;
    }

    const uint8_t *ops = NULL;
    size_t n_ops = 0;
    n0_sobre_t rsob;
    if (abrir(s, resp, n, &rsob, &ops, &n_ops) != N0_SOBRE_OK) {
        s->fallos_seguidos++;
        return N0_SINC_RESPUESTA_MALA;
    }

    // Lo que viene del servidor se fusiona pero NO entra en el registro de
    // salida: cada lado es dueño de su propio registro.
    n0_almacen_recibir(a, ops, n_ops);

    uint64_t tope = n0_sinc_tope_lamport(ops, n_ops, s->device_id);
    if (tope > s->recibido_hasta) s->recibido_hasta = tope;

    s->enviado_bytes = s->ultimo_envio;
    s->ultimas_ops = rsob.n_ops;
    s->fallos_seguidos = 0;
    return N0_SINC_OK;
}

// El ciclo síncrono es ahora las dos mitades más el transporte en medio. Así
// no hay dos copias de la misma lógica que puedan separarse: lo que corre en
// el simulador y lo que correrá en el navegador comparten TODO menos el
// transporte.
//
// `reintentado` acota a UNO el reintento por contador perdido: ponerse al día
// no puede convertirse en un bucle contra el servidor.
#ifdef N0_SINC_DE_FUERA
static uint8_t *pet, *resp;
bool n0_sinc_memoria(void *(*pedir)(size_t)) {
    if (!pet) pet = pedir(N0_SINC_BUF);
    if (!resp) resp = pedir(N0_SINC_BUF);
    return pet && resp;
}
#define HAY_SITIO (pet && resp)
#else
static uint8_t pet[N0_SINC_BUF];
static uint8_t resp[N0_SINC_BUF];
#define HAY_SITIO true
#endif

// Cuánto cabe en la respuesta, dicho en la propia petición: así lo atrasado viene en un
// viaje y no de dos en dos kilobytes. Un servidor que no lo entienda manda lo de siempre.
#define TOPE_(n) #n
#define TOPE(n) TOPE_(n)
_Static_assert(N0_SINC_TOPE + N0_SOBRE_CAB + N0_SHA256_LEN <= N0_SINC_BUF, "la respuesta no cabría");

static n0_sinc_res_t ciclo_r(n0_sinc_t *s, n0_almacen_t *a,
                             const n0_transporte_t *t, bool reintentado) {
    if (!HAY_SITIO) return N0_SINC_SIN_RED;
    size_t n_pet = n0_sinc_preparar(s, a, pet, N0_SINC_BUF);
    if (n_pet == 0) return N0_SINC_RESPUESTA_MALA;

    size_t n_resp = 0;
    int http = 0;
    if (t->post(t->ctx, "/v1/sync/ops?tope=" TOPE(N0_SINC_TOPE), pet, n_pet, resp, N0_SINC_BUF, &n_resp, &http) != 0) {
        s->fallos_seguidos++;
        return N0_SINC_SIN_RED;
    }

    n0_sinc_res_t r = n0_sinc_respuesta(s, a, resp, n_resp, http);
    // Un 409 con el contador ya puesto al día merece exactamente un reintento.
    if (r == N0_SINC_RECHAZADO && http == 409 && !reintentado) return ciclo_r(s, a, t, true);
    return r;
}

n0_sinc_res_t n0_sinc_ciclo(n0_sinc_t *s, n0_almacen_t *a, const n0_transporte_t *t) {
    return ciclo_r(s, a, t, false);
}

// Un sobre de ida y vuelta fuera del ciclo, con el mismo reintento si se perdió el contador.
static n0_sinc_res_t mandar(n0_sinc_t *s, const char *ruta, const uint8_t *ops, size_t n,
                            uint64_t hasta, const n0_transporte_t *t, size_t *n_resp, bool reintentado) {
    if (!HAY_SITIO) return N0_SINC_SIN_RED;
    n0_sobre_t sob;
    memset(&sob, 0, sizeof(sob));
    sob.proto = N0_PROTO_VERSION;
    sob.dataset = s->dataset;
    sob.emisor = s->device_id;
    sob.emisor_tipo = N0_AUTOR_APARATO;
    sob.sobre_seq = ++s->sobre_seq;
    sob.n_ops = contar(ops, n);
    sob.confirmado_hasta = hasta;
    size_t n_pet = n0_sobre_empaquetar(pet, N0_SINC_BUF, &sob, ops, n, s->secreto, s->n_secreto);
    if (n_pet == 0) return N0_SINC_RESPUESTA_MALA;
    int http = 0;
    *n_resp = 0;
    if (t->post(t->ctx, ruta, pet, n_pet, resp, N0_SINC_BUF, n_resp, &http) != 0) return N0_SINC_SIN_RED;
    s->ultimo_http = http;
    if (http == 401) return N0_SINC_NO_AUTORIZADO;
    if (http == 409) {
        int64_t visto = leer_num((const char *)resp, *n_resp, "\"last_envelope_seq\":");
        if (visto > 0 && (uint64_t)visto >= s->sobre_seq) s->sobre_seq = (uint64_t)visto;
        return reintentado ? N0_SINC_RECHAZADO : mandar(s, ruta, ops, n, hasta, t, n_resp, true);
    }
    return http == 200 ? N0_SINC_OK : N0_SINC_RECHAZADO;
}

n0_sinc_res_t n0_sinc_eventos(n0_sinc_t *s, const uint8_t *ops, size_t n, const n0_transporte_t *t) {
    size_t n_resp = 0;
    n0_sinc_res_t r = mandar(s, "/v1/sync/events", ops, n, s->recibido_hasta, t, &n_resp, false);
    if (r != N0_SINC_OK) return r;
    // Un 200 de otro que no sea el servidor —un portal de wifi— no confirma nada.
    return leer_num((const char *)resp, n_resp, "\"accepted\":") == (int64_t)contar(ops, n)
               ? N0_SINC_OK : N0_SINC_RESPUESTA_MALA;
}

n0_sinc_res_t n0_sinc_mias(n0_sinc_t *s, uint8_t *dst, size_t cap, size_t *n, const n0_transporte_t *t) {
    static n0_op_t op;
    uint64_t hasta = 0;
    *n = 0;
    for (;;) {
        size_t n_resp = 0, n_ops = 0;
        n0_sinc_res_t r = mandar(s, "/v1/sync/ops?mias=1&tope=" TOPE(N0_SINC_TOPE), NULL, 0, hasta, t, &n_resp, false);
        if (r != N0_SINC_OK) return r;
        n0_sobre_t sob;
        const uint8_t *ops = NULL;
        if (abrir(s, resp, n_resp, &sob, &ops, &n_ops) != N0_SOBRE_OK) return N0_SINC_RESPUESTA_MALA;
        n_ops = n0_op_recuperar(ops, n_ops, NULL, NULL);
        if (n_ops == 0) return N0_SINC_OK;
        if (*n + n_ops > cap) return N0_SINC_RECHAZADO;
        // Un servidor que no conoce la pregunta contesta con lo SUYO.
        for (size_t off = 0, k = 0; off < n_ops; off += k) {
            if (n0_op_decodificar(ops + off, n_ops - off, &op, &k) != N0_DEC_OK ||
                op.autor != s->device_id || op.lamport <= hasta)
                return N0_SINC_RECHAZADO;
            hasta = op.lamport;
        }
        memcpy(dst + *n, ops, n_ops);
        *n += n_ops;
    }
}

n0_sinc_res_t n0_sinc_recuperar(n0_sinc_t *s, uint64_t desde, const uint8_t **ops, size_t *n,
                                const n0_transporte_t *t) {
    size_t n_resp = 0;
    *n = 0;
    n0_sinc_res_t r = mandar(s, "/v1/sync/events?mias=1&tope=" TOPE(N0_SINC_TOPE), NULL, 0, desde, t, &n_resp, false);
    if (r != N0_SINC_OK) return r;
    n0_sobre_t sob;
    if (abrir(s, resp, n_resp, &sob, ops, n) != N0_SOBRE_OK) return N0_SINC_RESPUESTA_MALA;
    *n = n0_op_recuperar(*ops, *n, NULL, NULL);
    return N0_SINC_OK;
}
