// App Notas: leer las del panel y apuntar algo corto desde aquí.
//
// Una nota es un texto y su primer renglón, el título. Lo largo se escribe en el panel; aquí
// se crean y se les añade por el final, renglón a renglón. Lo que ya hay no se corrige: con
// este teclado sería más fácil estropearlo que arreglarlo.
#include <stdio.h>
#include <string.h>

#include "../nucleo/render.h"
#include "../nucleo/teclado.h"
#include "registro.h"

#define DS_NOTAS 1007u
#define MAX_NOTAS 60
#define MAX_PAGINAS 24
#define TOPE_RENGLON 40  // caracteres

typedef enum { VISTA_LISTA = 0, VISTA_NOTA, VISTA_BORRAR } vista_t;

typedef struct {
    vista_t vista;
    int16_t sel, fpp;
    int n;
    n0_nota_titulo_t notas[MAX_NOTAS];
    // La abierta: el texto entero, con un cero donde acababa el título.
    n0_id_t id;
    char texto[N0_NOTA_MAX];
    uint16_t cuerpo;                 // dónde empieza lo demás
    uint16_t paginas[MAX_PAGINAS];   // dónde empieza cada una
    int16_t pagina, n_paginas;
    char trozo[N0_NOTA_MAX];         // lo que se ve
    const n0_maqueta_t *m;
    int16_t lienzo_w, lienzo_h;
    bool escribiendo, nueva;
    n0_entrada_t ed;
    char contador[16];
} estado_t;
_Static_assert(sizeof(estado_t) <= N0_ARENA_NOTAS, "no cabe en su arena");

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static void releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->n = MAX_NOTAS;
    if (!c->sv->notas || c->sv->notas(c, e->notas, &e->n) != N0_OK) e->n = 0;
    if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
}

static void a_la_pagina(estado_t *e, int16_t k) {
    e->pagina = k;
    const uint16_t ini = e->paginas[k], fin = k + 1 < e->n_paginas ? e->paginas[k + 1] : (uint16_t)(e->cuerpo + strlen(e->texto + e->cuerpo));
    memcpy(e->trozo, e->texto + ini, (size_t)(fin - ini));
    e->trozo[fin - ini] = 0;
}

static void paginar(estado_t *e) {
    e->n_paginas = 1;
    e->paginas[0] = e->cuerpo;
    while (e->m && e->n_paginas < MAX_PAGINAS) {
        const uint16_t ini = e->paginas[e->n_paginas - 1];
        const uint32_t va = n0_texto_pagina(e->m, e->lienzo_w, e->lienzo_h, e->n_paginas == 1 ? e->texto : NULL, e->texto + ini);
        if (!va || !e->texto[ini + va]) break;
        e->paginas[e->n_paginas++] = (uint16_t)(ini + va);
    }
}

// Falso si ya no está.
static bool abrir(n0_ctx_t *c, n0_id_t id, int16_t pagina) {
    estado_t *e = est(c);
    if (!c->sv->texto_leer || c->sv->texto_leer(c, DS_NOTAS, id, e->texto, sizeof(e->texto)) != N0_OK) return false;
    char *salto = strchr(e->texto, '\n');
    e->cuerpo = (uint16_t)(salto ? salto + 1 - e->texto : (long)strlen(e->texto));
    while (e->texto[e->cuerpo] == '\n') e->cuerpo++;  // el renglón en blanco de debajo del título
    if (salto) *salto = 0;
    e->id = id;
    e->vista = VISTA_NOTA;
    paginar(e);
    a_la_pagina(e, pagina < e->n_paginas ? pagina : (int16_t)(e->n_paginas - 1));
    return true;
}

static void a_la_lista(n0_ctx_t *c) {
    estado_t *e = est(c);
    const n0_id_t id = e->id;
    e->vista = VISTA_LISTA;
    releer(c);
    for (int i = 0; i < e->n; i++)
        if (e->notas[i].id.creador == id.creador && e->notas[i].id.seq == id.seq) e->sel = (int16_t)i;
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    memset(c->estado, 0, sizeof(estado_t));
    est(c)->fpp = 8;  // el shell lo corrige
    releer(c);
    return N0_OK;
}

void n0_notas_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado && fpp > 0) est(c)->fpp = fpp;
}

void n0_notas_fijar_caja(n0_ctx_t *c, const n0_maqueta_t *m, int16_t ancho, int16_t alto) {
    estado_t *e = est(c);
    if (!e) return;
    e->m = m;
    e->lienzo_w = ancho;
    e->lienzo_h = alto;
}

static n0_err_t cambiaron_datos(n0_ctx_t *c, uint32_t ds) {
    (void)ds;
    estado_t *e = est(c);
    if (e->vista == VISTA_LISTA) releer(c);
    else if (e->vista == VISTA_NOTA && !abrir(c, e->id, e->pagina)) a_la_lista(c);  // la han borrado en el panel
    return N0_OK;
}

static void escribir(estado_t *e, bool nueva) {
    e->escribiendo = true;
    e->nueva = nueva;
    n0_entrada_init(&e->ed, nueva ? "Título" : "Añadir", NULL, TOPE_RENGLON, true);
}

static n0_err_t escrito(n0_ctx_t *c) {
    estado_t *e = est(c);
    e->escribiendo = false;
    if (e->ed.estado != N0_ENTRADA_HECHA || e->ed.n == 0) return N0_OK;
    n0_err_t r;
    if (e->nueva) {
        r = c->sv->crear(c, DS_NOTAS, e->ed.texto, &e->id);
        if (r == N0_OK) abrir(c, e->id, 0);
        return r;
    }
    // Se añade a lo que haya AHORA, que puede haber cambiado mientras se escribía.
    if (c->sv->texto_leer(c, DS_NOTAS, e->id, e->trozo, sizeof(e->trozo)) != N0_OK) {
        a_la_lista(c);
        return N0_OK;
    }
    const size_t n = strlen(e->trozo);
    if (n + 2 + (size_t)e->ed.n > sizeof(e->trozo)) return N0_OK;
    snprintf(e->trozo + n, sizeof(e->trozo) - n, "\n%s", e->ed.texto);
    r = c->sv->texto_fijar(c, DS_NOTAS, e->id, e->trozo);
    if (r == N0_OK) abrir(c, e->id, MAX_PAGINAS);  // por el final, a ver lo escrito
    return r;
}

// Lo que queda libre da para un renglón más.
static bool cabe_mas(const estado_t *e) {
    return e->cuerpo + strlen(e->texto + e->cuerpo) + 2 + N0_ENTRADA_MAX < N0_NOTA_MAX;
}

static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    const estado_t *e = est(c);
    return e->escribiendo || (a == N0_ACT_ATRAS && e->vista != VISTA_LISTA);
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (e->escribiendo) {
        if (!n0_entrada_evento(&e->ed, ev) || e->ed.estado == N0_ENTRADA_ESCRIBIENDO) return N0_OK;
        return escrito(c);
    }
    if (ev->tipo == N0_EV_FILA) {
        const int16_t i = (int16_t)(e->sel / e->fpp * e->fpp + (int16_t)ev->arg);
        if (e->vista == VISTA_LISTA && i < e->n) e->sel = i;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
    const int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    switch (e->vista) {
        case VISTA_LISTA:
            if (ev->accion == N0_ACT_ELEGIR_LARGO) escribir(e, true);
            else if (ev->accion == N0_ACT_ELEGIR) {
                if (e->n > 0 && !abrir(c, e->notas[e->sel].id, 0)) releer(c);
            } else e->sel = n0_mover_sel(e->sel, (int16_t)e->n, e->fpp, ev->accion, paso);
            break;
        case VISTA_NOTA:
            if (ev->accion == N0_ACT_ATRAS) a_la_lista(c);
            else if (ev->accion == N0_ACT_ELEGIR_LARGO) e->vista = VISTA_BORRAR;
            else if (ev->accion == N0_ACT_ELEGIR) {
                if (cabe_mas(e)) escribir(e, false);
            } else a_la_pagina(e, n0_mover_sel(e->pagina, e->n_paginas, 1, ev->accion, paso));
            break;
        case VISTA_BORRAR:
            if (ev->accion == N0_ACT_ELEGIR) {
                const n0_err_t r = c->sv->borrar(c, DS_NOTAS, e->id);
                if (r != N0_OK) return r;
                e->vista = VISTA_LISTA;
                releer(c);
            } else if (ev->accion == N0_ACT_ATRAS) e->vista = VISTA_NOTA;
            break;
    }
    return N0_OK;
}

static void barra_teclado(n0_vista_t *v, int16_t p) {
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Izq.");
    n0_accion(v, b, N0_ACT_DERECHA, "Der.");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, "Escribir");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Mayúscula");
    n0_accion(v, b, N0_ACT_ATRAS, "Borrar");
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Guardar");
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    const int16_t p = n0_pantalla(v, e->escribiendo && e->nueva ? "Nota nueva" : e->vista == VISTA_LISTA ? "Notas" : "Nota");
    if (e->vista == VISTA_BORRAR) {
        n0_vacio(v, p, "¿Borrar esta nota?", "También se borra en el panel.");
        const int16_t b = n0_barra(v, p);
        n0_accion(v, b, N0_ACT_ELEGIR, "Borrar");
        n0_accion(v, b, N0_ACT_ATRAS, "No");
        return N0_OK;
    }
    if (e->vista == VISTA_NOTA) {
        const int16_t t = n0_texto(v, p, e->trozo, e->pagina, e->n_paginas);
        if (e->pagina == 0) n0_texto_titulo(v, t, e->texto);
        if (e->escribiendo) {
            n0_entrada_vista(v, p, &e->ed);
            barra_teclado(v, p);
            return N0_OK;
        }
        const int16_t b = n0_barra(v, p);
        if (e->n_paginas > 1) {
            n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
            n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
        }
        if (cabe_mas(e)) n0_accion(v, b, N0_ACT_ELEGIR, "Añadir");
        n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Borrar");
        n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }
    if (e->n > 0) {
        const int16_t l = n0_lista(v, p, e->sel, (int16_t)(e->sel / e->fpp), (int16_t)((e->n + e->fpp - 1) / e->fpp), N0_LISTA_ABRE);
        snprintf(e->contador, sizeof(e->contador), "TOTAL: %d", e->n);
        n0_lista_rotulo(v, l, "Tus notas");
        n0_lista_contador(v, l, e->contador);
        for (int i = 0; i < e->n; i++)
            n0_fila(v, l, e->notas[i].titulo[0] ? e->notas[i].titulo : "Sin título", e->notas[i].cuando[0] ? e->notas[i].cuando : NULL,
                    N0_MARCA_NINGUNA);
    } else if (!e->escribiendo) {
        n0_vacio(v, p, "Sin notas", "Mantén OK para escribir una.");
    }
    if (e->escribiendo) {
        n0_entrada_vista(v, p, &e->ed);
        barra_teclado(v, p);
        return N0_OK;
    }
    const int16_t b = n0_barra(v, p);
    if (e->n > 0) {
        n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
        n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
        n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
        n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
        n0_accion(v, b, N0_ACT_ELEGIR, "Leer");
    }
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Nueva");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_DIA,
    .a_demanda = true,
    .subtitulo = "Tus notas, a mano",
    .texto = "Lee aquí las notas que escribes en el panel, apunta otras y añade renglones a las que ya "
             "tienes. Las últimas que tocas salen las primeras.",
    .novedades = "Aplicación nueva.",
    .version = "0.9.16",
    .datos = "Panel web y aparato",
};

const n0_app_t n0_app_notas = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "notas",
    .nombre = "Notas",
    .capacidades = N0_CAP_STORE | N0_CAP_SYNC_STATUS,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_cambiar_datos = cambiaron_datos,
    .retiene_atras = retiene_atras,
    .pintar = pintar,
};
