// estudio — ver estudio.h.
#include "estudio.h"

#include <stdio.h>
#include <string.h>

#include "../nucleo/banco.h"
#include "../nucleo/planificador.h"

uint32_t n0_estudio_mezclar(uint32_t x) {
    x ^= x >> 16;
    x *= 0x45D9F3Bu;
    x ^= x >> 16;
    x *= 0x45D9F3Bu;
    return x ^ (x >> 16);
}

int64_t n0_estudio_hora(n0_ctx_t *c) {
    static n0_tablero_hora_t h;
    memset(&h, 0, sizeof(h));
    return c->sv->tablero_hora && c->sv->tablero_hora(c, &h) == N0_OK ? h.ahora_s : 0;
}

static const n0_plan_tabla_t *plan(n0_ctx_t *c) { return c->sv->tests_plan ? c->sv->tests_plan(c) : NULL; }

static const char *documento(n0_ctx_t *c, const char *hash, size_t *n) {
    const char *datos = NULL;
    *n = 0;
    if (!c->sv->banco_bytes || !hash[0] || c->sv->banco_bytes(c, hash, &datos, n) != N0_OK) return NULL;
    return datos;
}

// Contar un mazo: cuántas trae y, de esas, cuántas tocan.
typedef struct {
    const n0_plan_tabla_t *plan;
    n0_mazo_t *m;
    uint16_t dia;
} cuenta_t;

static void contar_una(void *ctx, int i, const n0_banco_pregunta_t *p) {
    (void)i;
    cuenta_t *k = ctx;
    const n0_plan_t *q = p->correcta >= 0 ? n0_plan_de(k->plan, p->question_id) : NULL;
    if (!q) return;
    k->m->vistas++;
    k->m->falladas = (int16_t)(k->m->falladas + q->mal);
    if (!k->dia) return;
    k->m->hoy = (int16_t)(k->m->hoy + (q->vence <= k->dia));
    k->m->manana = (int16_t)(k->m->manana + (q->vence <= k->dia + 1));
}

void n0_estudio_contar(n0_ctx_t *c, n0_mazo_t *m) {
    m->bajado = false;
    m->preguntas = -1;
    m->hoy = m->manana = m->falladas = m->vistas = 0;
    cuenta_t k = {.plan = plan(c), .m = m, .dia = n0_plan_dia(n0_estudio_hora(c))};
    m->hay_plan = k.plan != NULL;
    size_t n = 0;
    const char *datos = documento(c, m->hash, &n);
    if (!datos) return;
    m->bajado = true;
    m->preguntas = (int16_t)n0_banco_recorrer(datos, n, contar_una, &k);
}

int16_t n0_estudio_mazos(n0_ctx_t *c, uint32_t ds, n0_mazo_t *out, int16_t max) {
    void *it = NULL;
    int16_t n = 0;
    if (!c->sv->lista_abrir || c->sv->lista_abrir(c, ds, &it) != N0_OK) return 0;
    for (;;) {
        const char *t = NULL, *h = NULL;
        n0_id_t id = {0, 0};
        uint8_t marca = 0;
        if (n == max || c->sv->lista_siguiente(c, it, &t, &h, &id, &marca) != N0_OK) break;
        // Copiados: el almacén reutiliza su buffer en cada llamada.
        snprintf(out[n].nombre, sizeof(out[n].nombre), "%s", t ? t : "(sin nombre)");
        snprintf(out[n].hash, sizeof(out[n].hash), "%s", h ? h : "");
        n0_estudio_contar(c, &out[n++]);
    }
    c->sv->lista_cerrar(c, it);
    return n;
}

// ELEGIR CON EL PLAN. De una pasada, quedándose con las de número más bajo: primero lo que
// toca, por lo que lleva esperando; luego las nuevas, revueltas; luego lo que aún no toca; y
// al final las que no traen solución, que ni se corrigen ni se aprenden.
typedef struct {
    const n0_plan_tabla_t *plan;
    int16_t *cuales, n, quiere;
    bool fallos;
    uint16_t dia;
    uint32_t azar;
} eleccion_t;
static uint32_t g_puntos[N0_ESTUDIO_MAX];

static void elegir_una(void *ctx, int i, const n0_banco_pregunta_t *p) {
    eleccion_t *k = ctx;
    const n0_plan_t *q = p->correcta >= 0 ? n0_plan_de(k->plan, p->question_id) : NULL;
    const uint32_t az = k->azar ? n0_estudio_mezclar(k->azar + (uint32_t)i) : 0;
    uint32_t v;
    if (k->fallos) {
        if (!q || !q->mal) return;
        v = (127u - q->fallos) << 8 | (az & 0xFF);
    } else if (q) {  // sin hora no se sabe qué ha vencido: por orden, y basta
        v = (k->dia && q->vence > k->dia ? 2u << 30 : 0) | (uint32_t)q->vence << 8 | (az & 0xFF);
    } else {
        v = (p->correcta >= 0 ? 1u : 3u) << 30 | az >> 2;
    }
    if (k->n == k->quiere && g_puntos[k->n - 1] <= v) return;
    int j = k->n < k->quiere ? k->n++ : k->n - 1;
    for (; j > 0 && g_puntos[j - 1] > v; j--) {
        g_puntos[j] = g_puntos[j - 1];
        k->cuales[j] = k->cuales[j - 1];
    }
    g_puntos[j] = v;
    k->cuales[j] = (int16_t)i;
}

int16_t n0_estudio_elegir(n0_ctx_t *c, const char *hash, bool fallos, int16_t quiere, int16_t *cuales) {
    size_t n = 0;
    const char *datos = documento(c, hash, &n);
    if (!datos || quiere <= 0) return 0;
    const int64_t s = n0_estudio_hora(c);
    eleccion_t k = {.plan = plan(c), .cuales = cuales, .quiere = quiere, .fallos = fallos, .dia = n0_plan_dia(s),
                    .azar = s > 0 ? n0_estudio_mezclar((uint32_t)s) : 0};  // sin hora, en el orden del banco
    n0_banco_recorrer(datos, n, elegir_una, &k);
    return k.n;
}
