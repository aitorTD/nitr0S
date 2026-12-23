// App Tareas: los recordatorios, en el aparato.
//
// La primera «app prevista» que pasa a ser real, y la que cierra un círculo
// que llevaba abierto: los recordatorios se escriben desde la consola y desde
// el agente, se sincronizan, y hasta ahora NO SE VEÍAN EN NINGÚN SITIO del
// aparato. La tarjeta de la portada del móvil decía literalmente «todavía no
// hay app de recordatorios», que era verdad y era un agujero.
//
// Es casi la misma app que Compra, y eso es una señal buena y no un copiar y
// pegar perezoso: son los mismos datos con otra cara —una lista de cosas que
// se marcan— y cuando dos pantallas quieren lo mismo, conviene que se parezcan
// de verdad. Lo que cambia es el conjunto de datos y que aquí hay una HORA.
//
// Capacidades: store y nada más. No pide `time_status` a propósito: la hora de
// un recordatorio viene con el dato, no del reloj del aparato, y pedir una
// capacidad «por si acaso» es como se acaba con permisos que nadie recuerda
// por qué están.

#include "registro.h"
#include "completar.h"
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"
#include "../nucleo/teclado.h"

#define DS_RECORDATORIOS 1002u
#define MAX_VISIBLES 24
#define MAX_TEXTO 48
#define MAX_CUANDO 40  // «mañana 09:00 · cada semana»

typedef struct {
    int16_t sel;
    int16_t pagina;
    int16_t fpp;
    int16_t n;
    n0_id_t ids[MAX_VISIBLES];
    char textos[MAX_VISIBLES][MAX_TEXTO];
    char cuandos[MAX_VISIBLES][MAX_CUANDO];
    uint8_t marcas[MAX_VISIBLES];
    bool editando;
    bool corrigiendo;
    n0_id_t editada;
    n0_entrada_t ed;
    // Lo hecho y lo que queda, igual que en Compra: ver completar.h.
    n0_completar_t comp;
    int16_t otros;
    // Para la etiqueta de sección: cuánto queda y cuánto hay, contando TODO el
    // conjunto y no solo las filas que caben en ids[].
    int16_t quedan, total;
    char contador[28];
} estado_t;

// Tope VISIBLE de un recordatorio. Más largo que un artículo de la compra
// —«Repasar Tema 4» no cabe en veinticuatro— y aun así bajo: el teclado del
// aparato es el apaño, no el sitio donde se escribe de verdad.
#define TOPE_RECORDATORIO 32

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static n0_err_t releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    void *it = NULL;
    n0_err_t r = c->sv->lista_abrir(c, DS_RECORDATORIOS, &it);
    if (r != N0_OK) return r;
    e->n = 0;
    e->otros = 0;
    e->quedan = 0;
    e->total = 0;
    for (;;) {
        const char *t = NULL, *cuando = NULL;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        if (c->sv->lista_siguiente(c, it, &t, &cuando, &id, &m) != N0_OK) break;
        // Lo que se repite no se queda hecho, pasa a la vez siguiente. En su margen se
        // enseña marcado igual, y con la hora nueva.
        if (e->comp.hay_margen && n0_completar_misma(e->comp.margen, id)) m = N0_MARCA_HECHO;
        // Se recorre todo y se filtra: lo que no sale aquí sale en la otra
        // lista, y hay que contarlo para poder decir cuánto hay allí.
        e->total++;
        if (m != N0_MARCA_HECHO) e->quedan++;
        if (!n0_completar_visible(&e->comp, id, m)) {
            e->otros++;
            continue;
        }
        if (e->n >= MAX_VISIBLES) continue;
        e->ids[e->n] = id;
        // Copia propia: el almacén reutiliza sus dos buffers en cada llamada, y
        // guardar los punteros hace que todas las filas acaben enseñando lo
        // último leído.
        snprintf(e->textos[e->n], MAX_TEXTO, "%s", t ? t : "");
        // Un recordatorio sin hora es un recordatorio válido —se escribe así
        // desde la consola—, así que la ausencia se guarda como ausencia y no
        // como «--:--», que sería inventarse un dato que no hay.
        snprintf(e->cuandos[e->n], MAX_CUANDO, "%s", cuando ? cuando : "");
        e->marcas[e->n] = m;
        e->n++;
    }
    c->sv->lista_cerrar(c, it);
    if (e->sel >= e->n) e->sel = (int16_t)(e->n > 0 ? e->n - 1 : 0);
    return N0_OK;
}

static n0_err_t arrancar(n0_ctx_t *c, bool frio) {
    (void)frio;
    c->estado = n0_reservar(c, sizeof(estado_t));
    if (!c->estado) return N0_ERR_CUOTA;
    estado_t *e = est(c);
    e->sel = 0;
    e->pagina = 0;
    e->fpp = 8;  // el shell lo corrige antes de pintar
    return releer(c);
}

static void abrir_teclado(estado_t *e, bool corregir) {
    e->editando = true;
    e->corrigiendo = corregir && e->n > 0;
    if (e->corrigiendo) {
        e->editada = e->ids[e->sel];
        n0_entrada_init(&e->ed, "Corregir", e->textos[e->sel], TOPE_RECORDATORIO, true);
    } else {
        n0_entrada_init(&e->ed, "Recordatorio nuevo", NULL, TOPE_RECORDATORIO, true);
    }
}

static n0_err_t cerrar_teclado(n0_ctx_t *c) {
    estado_t *e = est(c);
    n0_err_t r = N0_OK;
    if (e->ed.estado == N0_ENTRADA_HECHA && e->ed.n > 0) {
        // Sin hora: un recordatorio escrito aquí es una nota, y ponerle una
        // hora inventada sería peor que no ponerle ninguna. La hora se pone
        // desde la consola, que es donde hay con qué elegirla.
        if (e->corrigiendo)
            r = c->sv->texto_fijar
                    ? c->sv->texto_fijar(c, DS_RECORDATORIOS, e->editada, e->ed.texto)
                    : N0_ERR_ESTADO;
        else
            r = c->sv->crear ? c->sv->crear(c, DS_RECORDATORIOS, e->ed.texto, NULL)
                             : N0_ERR_ESTADO;
    }
    e->editando = false;
    if (r != N0_OK) return r;
    return releer(c);
}

// Con el teclado abierto, atrás borra y mantener atrás guarda. Sin esto las
// dos cerraban la app y tiraban lo escrito, aunque la barra lo prometiera.
// Ver retiene_atras en app.h.
static bool retiene_atras(n0_ctx_t *c, n0_accion_t a) {
    estado_t *e = est(c);
    if (e->editando) return true;
    // Solo la larga, que es la que alterna entre pendientes y completados. La
    // corta NUNCA: es la salida, y la salida no se toca.
    return a == N0_ACT_ATRAS_LARGO;
}

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS) return releer(c);
    if (ev->tipo == N0_EV_PLAZO) {
        n0_completar_plazo(&e->comp);
        return releer(c);
    }

    if (e->editando) {
        if (!n0_entrada_evento(&e->ed, ev)) return N0_OK;
        if (e->ed.estado != N0_ENTRADA_ESCRIBIENDO) return cerrar_teclado(c);
        return N0_OK;
    }
    if (ev->tipo == N0_EV_FILA) {
        int16_t abs = (int16_t)(e->pagina * e->fpp + (int16_t)ev->arg);
        if (abs < e->n) e->sel = abs;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;

    // Mantener atrás ALTERNA entre las dos listas; atrás a secas sale de la
    // app desde las dos. Ver el comentario gemelo en listas.c: que atrás no
    // vuelva a la otra lista es lo que mantiene cierto el invariante de que
    // atrás siempre saca de aquí.
    if (ev->accion == N0_ACT_ATRAS_LARGO) {
        e->comp.mirando_hechos = !e->comp.mirando_hechos;
        e->sel = 0;
        e->pagina = 0;
        return releer(c);
    }

    // Antes del corte por lista vacía: apuntar el primero es justo lo que
    // hace falta cuando no hay ninguno.
    if (ev->accion == N0_ACT_ELEGIR_LARGO) {
        abrir_teclado(e, false);
        return N0_OK;
    }
    if (ev->accion == N0_ACT_1 && e->n > 0) {
        abrir_teclado(e, true);
        return N0_OK;
    }
    if (e->n == 0) return N0_OK;

    int16_t paso = (int16_t)(ev->repeat > 0 ? ev->repeat : 1);
    switch (ev->accion) {
        case N0_ACT_SIGUIENTE:
        case N0_ACT_ANTERIOR:
        case N0_ACT_IZQUIERDA:
        case N0_ACT_DERECHA:
            e->sel = n0_mover_sel(e->sel, e->n, e->fpp, ev->accion, paso);
            break;
        case N0_ACT_ELEGIR: {
            // Marcar un recordatorio como hecho es lo único que el aparato
            // escribe aquí, y es justo lo que la tabla de propiedad le da:
            // «hecho / no hecho» quiere autoridad del aparato, porque es el
            // que tienes en la mano cuando la cosa pasa.
            // EL CURSOR SIGUE A LA FILA, y hace falta porque esta pulsación
            // puede quitar otra de en medio: solo hay UN margen, así que
            // marcar algo manda definitivamente a Completados lo que estuviera
            // en el margen anterior y todo lo de debajo sube un puesto. Sin
            // esto el cursor se quedaba en su número y acababa encima de otra
            // cosa, que es la peor forma de perder una pulsación: la siguiente
            // marca lo que no era.
            n0_id_t objetivo = e->ids[e->sel];
            n0_err_t r = n0_completar_elegir(c, &e->comp, DS_RECORDATORIOS, objetivo);
            if (r != N0_OK) return r;
            r = releer(c);
            if (r != N0_OK) return r;
            for (int16_t i = 0; i < e->n; i++)
                if (n0_completar_misma(e->ids[i], objetivo)) {
                    e->sel = i;
                    break;
                }
            if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
            return N0_OK;
        }
        default:
            break;
    }
    if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
    return N0_OK;
}

// «■ TAREAS                [PENDIENTES: 6/7]». Lo que está en su margen de
// cinco segundos ya cuenta como hecho: el número dice lo que hay guardado.
static void encabezar(n0_vista_t *v, int16_t l, estado_t *e) {
    if (e->comp.mirando_hechos)
        snprintf(e->contador, sizeof(e->contador), "HECHOS: %d/%d", e->total - e->quedan, e->total);
    else
        snprintf(e->contador, sizeof(e->contador), "PENDIENTES: %d/%d", e->quedan, e->total);
    n0_lista_rotulo(v, l, "Tareas");
    n0_lista_contador(v, l, e->contador);
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    const char *titulo = e->comp.mirando_hechos ? "Completados" : "Recordatorios";
    int16_t p = n0_pantalla(v, e->editando ? e->ed.etiqueta : titulo);

    if (e->editando) {
        if (e->n > 0) {
            int16_t pags = (int16_t)(e->fpp > 0 ? (e->n + e->fpp - 1) / e->fpp : 1);
            int16_t l = n0_lista(v, p, e->sel, e->pagina, pags, N0_LISTA_MARCA);
            encabezar(v, l, e);
            for (int16_t i = 0; i < e->n; i++) {
                const char *cuando = e->cuandos[i][0] ? e->cuandos[i] : NULL;
                n0_fila(v, l, e->textos[i], cuando, (n0_marca_t)e->marcas[i]);
            }
        }
        n0_entrada_vista(v, p, &e->ed);
        int16_t bt = n0_barra(v, p);
        n0_accion(v, bt, N0_ACT_IZQUIERDA, "Izq.");
        n0_accion(v, bt, N0_ACT_DERECHA, "Der.");
        n0_accion(v, bt, N0_ACT_ANTERIOR, "Arriba");
        n0_accion(v, bt, N0_ACT_SIGUIENTE, "Abajo");
        n0_accion(v, bt, N0_ACT_ELEGIR, "Escribir");
        n0_accion(v, bt, N0_ACT_ELEGIR_LARGO, "Mayúscula");
        n0_accion(v, bt, N0_ACT_ATRAS, "Borrar");
        n0_accion(v, bt, N0_ACT_ATRAS_LARGO, "Guardar");
        return N0_OK;
    }

    if (e->n == 0) {
        // El estado vacío dice qué falta Y qué hacer: sin el segundo, el
        // núcleo rechaza el árbol. Y nombra los DOS sitios desde los que se
        // escriben, porque los dos existen.
        int16_t b0;
        if (e->comp.mirando_hechos) {
            n0_vacio(v, p, "Sin completados",
                     "Lo que marques aparecerá aquí.");
            b0 = n0_barra(v, p);
            n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
            return N0_OK;
        }
        n0_vacio(v, p,
                 e->otros > 0 ? "Todo hecho" : "Sin recordatorios", "Mantén OK para añadir.");
        b0 = n0_barra(v, p);
        // La barra del estado vacío declara lo de mantener: es la única
        // acción que hay aquí y tiene que verse, no solo leerse en la frase.
        n0_accion(v, b0, N0_ACT_ELEGIR_LARGO, "Apuntar");
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        if (e->otros > 0) n0_accion(v, b0, N0_ACT_ATRAS_LARGO, "Hechos");
        return N0_OK;
    }

    int16_t pags = (int16_t)(e->fpp > 0 ? (e->n + e->fpp - 1) / e->fpp : 1);
    int16_t l = n0_lista(v, p, e->sel, e->pagina, pags, N0_LISTA_MARCA);
    encabezar(v, l, e);
    for (int16_t i = 0; i < e->n; i++) {
        // La hora va de secundaria cuando la hay. Una cadena vacía no es
        // «sin hora» para el renderizador, es una cadena vacía que ocupa
        // sitio, así que se pasa NULL.
        const char *cuando = e->cuandos[i][0] ? e->cuandos[i] : NULL;
        n0_fila(v, l, e->textos[i], cuando, (n0_marca_t)e->marcas[i]);
    }

    int16_t b = n0_barra(v, p);
    // Arriba y abajo siguen declaradas: son acciones que la pantalla ACEPTA,
    // y el validador y la consola web las necesitan. Lo que ya no hacen es
    // salir en la barra del aparato, porque las producen las teclas del canto
    // y la barra son las cuatro de abajo.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    // Las dos laterales. No se pintan en la barra —la barra son los cuatro de
    // abajo—, pero se declaran: es lo que lee la consola web, y es lo que hace
    // que un mapa de teclas cambiado las siga encontrando.
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR,
              n0_completar_etiqueta(&e->comp, e->ids[e->sel], e->marcas[e->sel]));
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    if (e->comp.mirando_hechos) {
        n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Volver");
        return N0_OK;
    }
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Apuntar");
    // «Hechos» y no «Completados» porque la barra son cuatro huecos en 480 px
    // y la palabra larga sale cortada, que es peor que una corta: una etiqueta
    // a medias no dice qué hace el botón. La pantalla a la que lleva sí se
    // llama Completados, que es donde hay sitio para decirlo entero.
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Hechos");
    return N0_OK;
}

static n0_err_t parar(n0_ctx_t *c) {
    (void)c;
    return N0_OK;
}

static const n0_ficha_t FICHA = {
    .categoria = N0_CAT_DIA,
    .subtitulo = "Recordatorios con su hora",
    .texto = "Lo que tienes pendiente, ordenado por fecha. Los que se repiten vuelven solos el día que "
             "toca.",
    .novedades = "Recordatorios diarios, semanales y mensuales.",
    .version = "0.9.5",
    .datos = "Panel web y aparato",
};

const n0_app_t n0_app_tareas = {
    .ficha = &FICHA,
    .api_required = 1,
    .id = "tareas",
    .nombre = "Tareas",
    .capacidades = N0_CAP_STORE,
    .al_arrancar = arrancar,
    .al_evento = evento,
    .al_volver = NULL,
    .al_cambiar_datos = NULL,
    .al_parar = parar,
    .pintar = pintar,
    .retiene_atras = retiene_atras,
};

// Igual que en Compra: cuántas filas caben lo dice el shell, porque depende de
// la maqueta y la maqueta no es cosa de la app.
void n0_tareas_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado) est(c)->fpp = fpp;
}
