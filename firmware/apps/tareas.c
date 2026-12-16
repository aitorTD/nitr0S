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
#include <stdio.h>
#include <string.h>

#include "../nucleo/app.h"
#include "../nucleo/render.h"

#define DS_RECORDATORIOS 1002u
#define MAX_VISIBLES 24
#define MAX_TEXTO 48
#define MAX_CUANDO 20

typedef struct {
    int16_t sel;
    int16_t pagina;
    int16_t fpp;
    int16_t n;
    n0_id_t ids[MAX_VISIBLES];
    char textos[MAX_VISIBLES][MAX_TEXTO];
    char cuandos[MAX_VISIBLES][MAX_CUANDO];
    uint8_t marcas[MAX_VISIBLES];
} estado_t;

static estado_t *est(n0_ctx_t *c) { return (estado_t *)c->estado; }

static n0_err_t releer(n0_ctx_t *c) {
    estado_t *e = est(c);
    void *it = NULL;
    n0_err_t r = c->sv->lista_abrir(c, DS_RECORDATORIOS, &it);
    if (r != N0_OK) return r;
    e->n = 0;
    while (e->n < MAX_VISIBLES) {
        const char *t = NULL, *cuando = NULL;
        n0_id_t id = {0, 0};
        uint8_t m = 0;
        if (c->sv->lista_siguiente(c, it, &t, &cuando, &id, &m) != N0_OK) break;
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

static n0_err_t evento(n0_ctx_t *c, const n0_evento_t *ev) {
    estado_t *e = est(c);
    if (ev->tipo == N0_EV_DATOS_CAMBIADOS) return releer(c);
    if (ev->tipo == N0_EV_FILA) {
        int16_t abs = (int16_t)(e->pagina * e->fpp + (int16_t)ev->arg);
        if (abs < e->n) e->sel = abs;
        return N0_OK;
    }
    if (ev->tipo != N0_EV_ACCION) return N0_OK;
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
            bool hecho = e->marcas[e->sel] == N0_MARCA_HECHO;
            n0_err_t r = c->sv->marcar(c, DS_RECORDATORIOS, e->ids[e->sel], !hecho);
            if (r != N0_OK) return r;
            return releer(c);
        }
        default:
            break;
    }
    if (e->fpp > 0) e->pagina = (int16_t)(e->sel / e->fpp);
    return N0_OK;
}

static n0_err_t pintar(n0_ctx_t *c, n0_vista_t *v) {
    estado_t *e = est(c);
    int16_t p = n0_pantalla(v, "Tareas");

    if (e->n == 0) {
        // El estado vacío dice qué falta Y qué hacer: sin el segundo, el
        // núcleo rechaza el árbol. Y nombra los DOS sitios desde los que se
        // escriben, porque los dos existen.
        n0_vacio(v, p, "No hay nada apuntado.",
                 "Se añaden desde la consola de la Pi, o los dicta un agente.");
        int16_t b0 = n0_barra(v, p);
        n0_accion(v, b0, N0_ACT_ATRAS, "Atrás");
        return N0_OK;
    }

    int16_t pags = (int16_t)(e->fpp > 0 ? (e->n + e->fpp - 1) / e->fpp : 1);
    int16_t l = n0_lista(v, p, e->sel, e->pagina, pags, N0_LISTA_MARCA);
    n0_lista_rotulo(v, l, "Recordatorios");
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
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Pág. -");
    n0_accion(v, b, N0_ACT_DERECHA, "Pág. +");
    n0_accion(v, b, N0_ACT_ELEGIR,
              e->marcas[e->sel] == N0_MARCA_HECHO ? "Desmarcar" : "Marcar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
    return N0_OK;
}

static n0_err_t parar(n0_ctx_t *c) {
    (void)c;
    return N0_OK;
}

const n0_app_t n0_app_tareas = {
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
};

// Igual que en Compra: cuántas filas caben lo dice el shell, porque depende de
// la maqueta y la maqueta no es cosa de la app.
void n0_tareas_fijar_fpp(n0_ctx_t *c, int16_t fpp) {
    if (c->estado) est(c)->fpp = fpp;
}
