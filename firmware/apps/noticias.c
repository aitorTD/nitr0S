// noticias — los titulares del día y su texto, leídos sin red.
//
// Las escribe un agente (o la consola) en la Pi. Aquí llega UN documento con todas,
// por el canal de contenido, igual que un banco de preguntas; ver nucleo/edicion.h.
//
// LEÍDA ES HABER LLEGADO A SU ÚLTIMA PÁGINA. Se marca al enseñarla y no al salir de
// ella: si el aparato se apaga ahí, lo leído ya está apuntado. Quien se equivoque lo
// deshace manteniendo «Elegir» en la lista.
//
// Las que quedan por leer van delante. Al acabar una se cae al final, así que el
// cursor queda solo sobre la siguiente.

#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/diario.h"
#include "../nucleo/edicion.h"
#include "../nucleo/lectura.h"
#include "../nucleo/render.h"
#include "../nucleo/vista.h"
#include "registro.h"

#define DS_NOTICIAS 1005u
#define POR_PAGINA 4
#define RESUMEN_MAX 180
#define TITULAR_MAX 164
#define DETALLE_MAX 56
// Una página de texto y un poco más: con la letra pequeña no llega a 1,5 KB.
#define TROZO 2560
#define COMIENZOS 64

typedef struct {
    char hash[65];
    n0_noticia_t ns[N0_NOTICIAS_MAX];
    uint8_t orden[N0_NOTICIAS_MAX];  // las sin leer delante
    bool leida[N0_NOTICIAS_MAX];     // por posición en `ns`
    int16_t n, sin_leer;
    const char *por_que;  // por qué no hay nada que enseñar, si es por un fallo

    int16_t sel, pagina, fpp;
    // Los textos de la página de la lista que se ve. Solo esos: el documento es de
    // la plataforma y guardar los cuarenta titulares serían 9 KB.
    char titulares[POR_PAGINA][TITULAR_MAX];
    char detalles[POR_PAGINA][DETALLE_MAX];
    char resumenes[POR_PAGINA][RESUMEN_MAX];
    char contador[24];

    bool leyendo;
    uint32_t abierta;  // id
    int letra;
    char titular[TITULAR_MAX], detalle[DETALLE_MAX], fuente[DETALLE_MAX];
    uint32_t inicio;  // dónde empieza el cuerpo: delante van el titular y el detalle
    char trozo[TROZO + 1];
    uint32_t desde, hasta, total;  // la página, en bytes del texto
    uint32_t comienzos[COMIENZOS];
    int16_t n_comienzos;
    int16_t lienzo_w, lienzo_h;
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static void copiar(char *out, size_t cap, const char *s, size_t n) {
    if (n >= cap) {
        n = cap - 1;
        while (n > 0 && ((unsigned char)s[n] & 0xC0) == 0x80) n--;
    }
    memcpy(out, s, n);
    out[n] = 0;
}

static int indice(const estado_t *e, uint32_t id) {
    for (int i = 0; i < e->n; i++)
        if (e->ns[i].id == id) return i;
    return -1;
}

static void ordenar(estado_t *e) {
    int16_t k = 0;
    for (int vuelta = 0; vuelta < 2; vuelta++) {
        for (int16_t i = 0; i < e->n; i++)
            if (e->leida[i] == (vuelta == 1)) e->orden[k++] = (uint8_t)i;
        if (vuelta == 0) e->sin_leer = k;
    }
}

// El documento, o NULL. Se pide cada vez: el buffer es compartido y una
// sincronización puede haberlo usado. Si sigue cargado no cuesta nada.
static const char *documento(n0_ctx_t *c, size_t *n) {
    estado_t *e = est(c);
    const char *doc = NULL;
    if (!e->hash[0] || !c->sv->banco_bytes ||
        c->sv->banco_bytes(c, e->hash, &doc, n) != N0_OK)
        return NULL;
    return doc;
}

// Dónde empieza el cuerpo. El texto trae delante el titular, con su marca de título, y el
// detalle, cada uno en su renglón; aquí los pinta la cabeza.
static uint32_t cuerpo_de(const char *doc, const n0_noticia_t *x) {
    const char *t = doc + x->texto;
    const uint32_t a = 1u + x->n_titular + 1u, b = a + x->n_detalle + 1u;
    if (b >= x->n_texto || t[0] != N0_LEC_TITULO || memcmp(t + 1, doc + x->titular, x->n_titular) != 0 ||
        memcmp(t + a, doc + x->detalle, x->n_detalle) != 0)
        return 0;
    return b;
}

// Cómo empieza, en un solo renglón de texto.
static void resumir(char *out, const char *t, uint32_t n) {
    size_t k = 0;
    uint32_t i = 0;
    while (i < n && k + 1 < RESUMEN_MAX) {
        char x = t[i++];
        if (x == N0_LEC_TITULO) {  // un ladillo no es una frase: se salta
            while (i < n && t[i] != '\n') i++;
            continue;
        }
        if ((unsigned char)x < 0x20) x = ' ';
        if (x == ' ' && (k == 0 || out[k - 1] == ' ')) continue;
        out[k++] = x;
    }
    // Ni media letra ni media palabra al final.
    if (i < n) while (k > 0 && out[k - 1] != ' ') k--;
    out[k] = 0;
}

static void titulares_de_la_pagina(n0_ctx_t *c) {
    estado_t *e = est(c);
    if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
    e->pagina = (int16_t)(e->sel / e->fpp);
    size_t n = 0;
    const char *doc = e->n > 0 ? documento(c, &n) : NULL;
    for (int16_t k = 0; k < e->fpp; k++) {
        e->titulares[k][0] = e->detalles[k][0] = e->resumenes[k][0] = 0;
        int i = e->pagina * e->fpp + k;
        if (!doc || i >= e->n) continue;
        const n0_noticia_t *x = &e->ns[e->orden[i]];
        copiar(e->titulares[k], TITULAR_MAX, doc + x->titular, x->n_titular);
        copiar(e->detalles[k], DETALLE_MAX, doc + x->detalle, x->n_detalle);
        const uint32_t ini = cuerpo_de(doc, x);
        resumir(e->resumenes[k], doc + x->texto + ini, x->n_texto - ini);
    }
}

static void releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->n = e->sin_leer = 0;
    e->hash[0] = 0;
    e->por_que = NULL;
    void *it = NULL;
    if (c->sv->lista_abrir(c, DS_NOTICIAS, &it) == N0_OK) {
        const char *h = NULL, *s = NULL;
        n0_id_t id;
        uint8_t m;
        if (c->sv->lista_siguiente(c, it, &h, &s, &id, &m) == N0_OK && h)
            snprintf(e->hash, sizeof(e->hash), "%s", h);
        c->sv->lista_cerrar(c, it);
    }
    if (!e->hash[0]) return;  // nunca ha habido noticias: no es un fallo
    size_t n = 0;
    const char *doc = documento(c, &n);
    if (!doc) {
        e->por_que = c->sv->banco_por_que ? c->sv->banco_por_que(c) : "Sincroniza para descargarlas.";
        return;
    }
    int k = n0_edicion_leer(doc, n, e->ns, N0_NOTICIAS_MAX);
    if (k < 0) {
        e->por_que = "Actualiza la Pi y sincroniza.";
        return;
    }
    e->n = (int16_t)k;
    uint32_t ids[N0_NOTICIAS_MAX];
    int ni = N0_NOTICIAS_MAX;
    if (!c->sv->noticias_leidas || c->sv->noticias_leidas(c, ids, &ni, false) != N0_OK) ni = 0;
    memset(e->leida, 0, sizeof(e->leida));
    for (int i = 0; i < ni; i++) {
        int j = indice(e, ids[i]);
        if (j >= 0) e->leida[j] = true;
    }
    ordenar(e);
}

// Apunta una como leída, o como no leída. Se escribe la lista entera con solo las
// que siguen en la edición: así no crece para siempre.
static n0_err_t apuntar(n0_ctx_t *c, int i, bool leida) {
    estado_t *e = est(c);
    if (e->leida[i] == leida) return N0_OK;
    if (!c->sv->noticias_leidas) return N0_ERR_ESTADO;
    e->leida[i] = leida;
    uint32_t ids[N0_NOTICIAS_MAX];
    int n = 0;
    for (int j = 0; j < e->n; j++)
        if (e->leida[j]) ids[n++] = e->ns[j].id;
    n0_err_t r = c->sv->noticias_leidas(c, ids, &n, true);
    if (r != N0_OK) e->leida[i] = !leida;  // no se guardó: que no lo parezca
    else n0_diario_sumar(N0_DIARIO_NOTICIAS, leida ? 1 : -1);
    return r;
}

// Lo que ocupa la cabeza, que solo lleva la primera página.
static int16_t cabeza(const estado_t *e) {
    return e->inicio > 0 && e->desde == e->inicio
               ? n0_lectura_cabeza(NULL, e->lienzo_w, e->titular, e->detalle) : 0;
}

// Trae la página que empieza en `desde` y averigua dónde acaba. Fuera de `pintar`,
// que tiene 10 ms.
static n0_err_t traer(n0_ctx_t *c, uint32_t desde) {
    estado_t *e = est(c);
    size_t n = 0;
    const char *doc = documento(c, &n);
    int i = indice(e, e->abierta);
    if (!doc || i < 0) {
        e->leyendo = false;
        titulares_de_la_pagina(c);
        return N0_OK;
    }
    const n0_noticia_t *x = &e->ns[i];
    e->inicio = cuerpo_de(doc, x);
    if (desde < e->inicio || desde >= x->n_texto) desde = e->inicio;
    uint32_t cuanto = x->n_texto - desde;
    if (cuanto > TROZO) cuanto = TROZO;
    memcpy(e->trozo, doc + x->texto + desde, cuanto);
    e->trozo[cuanto] = 0;
    copiar(e->titular, TITULAR_MAX, doc + x->titular, x->n_titular);
    copiar(e->detalle, DETALLE_MAX, doc + x->detalle, x->n_detalle);
    e->total = x->n_texto;
    e->desde = desde;
    e->hasta = desde + n0_lectura_pagina_en(NULL, e->letra, cabeza(e), e->lienzo_w, e->lienzo_h, e->trozo);
    return e->hasta >= e->total ? apuntar(c, i, true) : N0_OK;
}

static void cerrar(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->leyendo = false;
    ordenar(e);
    titulares_de_la_pagina(c);
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = est(c);
    memset(e, 0, sizeof(*e));
    e->fpp = POR_PAGINA - 1;  // el shell lo corrige
    // La letra es la que se haya elegido en Libros: es la misma persona leyendo.
    e->letra = N0_LETRA_DEFECTO;
    if (c->sv->libros_letra && c->sv->libros_letra(c, &e->letra, false) != N0_OK)
        e->letra = N0_LETRA_DEFECTO;
    releer(c);
    titulares_de_la_pagina(c);
    return N0_OK;
}

static n0_err_t cambiar_datos(n0_ctx_t *c, uint32_t dataset) {
    (void)dataset;
    estado_t *e = est(c);
    char antes[65];
    memcpy(antes, e->hash, sizeof(antes));
    releer(c);
    if (e->leyendo) {
        // Una edición nueva con una noticia abierta: si sigue estando se lee desde
        // el principio, porque puede que ya no diga lo mismo; si no, a la lista.
        bool misma = strcmp(antes, e->hash) == 0;
        if (!misma) e->n_comienzos = 0;
        return traer(c, misma ? e->desde : 0);
    }
    titulares_de_la_pagina(c);
    return N0_OK;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS) return cambiar_datos(c, DS_NOTICIAS);
    if (ev->tipo == N0_EV_FILA) {
        int16_t i = (int16_t)(e->pagina * e->fpp + (int16_t)ev->arg);
        if (!e->leyendo && i < e->n) e->sel = i;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;

    if (e->leyendo) {
        switch (ev->accion) {
            case N0_ACT_DERECHA:
            case N0_ACT_SIGUIENTE:
                if (e->hasta >= e->total) {
                    cerrar(c);  // se acabó: a la lista, ya sobre la siguiente
                    return N0_OK;
                }
                if (e->n_comienzos == COMIENZOS) {
                    memmove(e->comienzos, e->comienzos + 1,
                            sizeof(e->comienzos[0]) * (COMIENZOS - 1));
                    e->n_comienzos--;
                }
                e->comienzos[e->n_comienzos++] = e->desde;
                return traer(c, e->hasta);
            case N0_ACT_IZQUIERDA:
            case N0_ACT_ANTERIOR:
                if (e->desde <= e->inicio) return N0_OK;
                return traer(c, e->n_comienzos > 0 ? e->comienzos[--e->n_comienzos] : 0);
            case N0_ACT_ATRAS: cerrar(c); return N0_OK;
            default: return N0_OK;
        }
    }

    if (e->n == 0) return N0_OK;
    const int i = e->orden[e->sel];
    if (ev->accion == N0_ACT_ELEGIR) {
        e->leyendo = true;
        e->abierta = e->ns[i].id;
        e->n_comienzos = 0;
        return traer(c, 0);
    }
    if (ev->accion == N0_ACT_ELEGIR_LARGO) {
        n0_err_t r = apuntar(c, i, !e->leida[i]);
        if (r != N0_OK) return r;
        ordenar(e);
    } else {
        e->sel = n0_mover_sel(e->sel, e->n, e->fpp, ev->accion,
                              (int16_t)(ev->repeat > 0 ? ev->repeat : 1));
    }
    titulares_de_la_pagina(c);
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    int16_t p, b;
    if (e->leyendo) {
        p = n0_pantalla(v, e->titular);
        const bool ultima = e->hasta >= e->total;
        // Al pie, de dónde sale: el titular ya está en la primera página.
        char *punto = NULL;
        snprintf(e->fuente, sizeof(e->fuente), "%s", e->detalle);
        for (char *q = e->fuente; (q = strstr(q, " · ")); q += 4) punto = q;
        if (punto) *punto = 0;
        int16_t t = n0_lectura(v, p, e->trozo, punto ? e->fuente : e->titular,
                               (int16_t)(ultima ? 100 : (uint64_t)(e->desde - e->inicio) * 100 /
                                                            (e->total - e->inicio)),
                               (int16_t)e->letra, false);
        if (cabeza(e) > 0) n0_lectura_noticia(v, t, e->titular, e->detalle);
        b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Anterior");
        n0_accion(v, b, N0_ACT_DERECHA, ultima ? "Terminar" : "Siguiente");
        n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
        n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
        n0_accion(v, b, N0_ACT_ATRAS, "Cerrar");
        return N0_OK;
    }

    p = n0_pantalla(v, "Noticias");
    if (e->n == 0) {
        if (!c->sv->banco_bytes)
            n0_vacio(v, p, "No disponible",
                     "Las noticias se leen en el aparato.");
        else if (e->por_que)
            n0_vacio(v, p, "Sin descargar", e->por_que);
        else
            n0_vacio(v, p, "Sin noticias", "Sincroniza para descargarlas.");
        b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    int16_t l = n0_lista(v, p, e->sel, e->pagina, (int16_t)((e->n + e->fpp - 1) / e->fpp),
                         N0_LISTA_TITULARES);
    snprintf(e->contador, sizeof(e->contador), "SIN LEER: %d/%d", e->sin_leer, e->n);
    n0_lista_rotulo(v, l, "Titulares");
    n0_lista_contador(v, l, e->contador);
    for (int16_t i = 0; i < e->n; i++) {
        int k = i - e->pagina * e->fpp;
        bool se_ve = k >= 0 && k < e->fpp;
        int16_t f = n0_fila(v, l, se_ve ? e->titulares[k] : "", se_ve ? e->detalles[k] : NULL,
                            e->leida[e->orden[i]] ? N0_MARCA_HECHO : N0_MARCA_NINGUNA);
        if (se_ve) n0_fila_resumen(v, f, e->resumenes[k]);
    }
    b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Leer");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, e->leida[e->orden[e->sel]] ? "Sin leer" : "Leída");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

// Atrás, leyendo, vuelve a los titulares. Mantenerlo sale, como en todas partes.
static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    estado_t *e = est(c);
    return a == N0_ACT_ATRAS && e && e->leyendo;
}

void n0_noticias_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto) {
    estado_t *e = est(c);
    if (!e) return;
    e->lienzo_w = ancho;
    e->lienzo_h = alto;
    int16_t fpp = n0_titulares_por_pagina(m, alto);
    if (fpp < 1) fpp = 1;
    if (fpp > POR_PAGINA) fpp = POR_PAGINA;
    if (fpp == e->fpp) return;
    e->fpp = fpp;
    if (!e->leyendo) titulares_de_la_pagina(c);
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_LECTURA,
    .subtitulo = "El periódico de cada día",
    .texto = "Los titulares de tus fuentes, con el texto entero para leerlo sin conexión. Lo que ya "
             "has leído se queda al final.",
    .novedades = "Los titulares, como en un periódico: con su entradilla.",
    .version = "0.9.6",
    .datos = "Panel web",
};

const n0_app_t n0_app_noticias = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "noticias",
    .nombre = "Noticias",
    .capacidades = N0_CAP_STORE,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_cambiar_datos = cambiar_datos,
    .retiene_atras = retiene_atras,
    .pintar = pintar,
};
