// elegir — ver elegir.h.
#include "elegir.h"

#include <stdio.h>
#include <string.h>

#include "calendario.h"
#include "clima.h"

#define DIA_MIN 1440
#define SALTO_H 6
#define SALTO_M 10

static void abrir(n0_elige_t *e, const char *titulo, const char *pie, const char *quitar, bool fecha) {
    memset(e, 0, sizeof(*e));
    e->abierto = true;
    e->fecha = fecha;
    e->titulo = titulo;
    e->pie = pie;
    e->quitar = quitar;
}

void n0_elige_hora(n0_elige_t *e, const char *titulo, const char *pie, const char *quitar, int min) {
    abrir(e, titulo, pie, quitar, false);
    e->min = min >= 0 && min < DIA_MIN ? min : 9 * 60;
}

void n0_elige_dia(n0_elige_t *e, const char *titulo, const char *quitar, int32_t dia, int32_t hoy) {
    abrir(e, titulo, NULL, quitar, true);
    e->hoy = hoy;
    e->dia = dia > hoy ? dia : hoy;
}

static n0_elige_que_t cerrar(n0_elige_t *e, n0_elige_que_t que) {
    e->abierto = false;
    return que;
}

n0_elige_que_t n0_elige_evento(n0_elige_t *e, const n0_evento_t *ev) {
    if (ev->tipo != N0_EV_ACCION) return N0_ELIGE_SIGUE;
    int va = ev->repeat > 0 ? ev->repeat : 1;
    switch (ev->accion) {
        case N0_ACT_IZQUIERDA: va = -va; break;
        case N0_ACT_DERECHA: break;
        case N0_ACT_ANTERIOR: va *= e->fecha ? -7 : e->parte ? -SALTO_M : -SALTO_H; break;
        case N0_ACT_SIGUIENTE: va *= e->fecha ? 7 : e->parte ? SALTO_M : SALTO_H; break;
        case N0_ACT_ELEGIR:
            if (e->fecha || e->parte) return cerrar(e, N0_ELIGE_HECHO);
            e->parte = 1;
            return N0_ELIGE_SIGUE;
        case N0_ACT_ELEGIR_LARGO: return e->quitar ? cerrar(e, N0_ELIGE_QUITADO) : N0_ELIGE_SIGUE;
        case N0_ACT_ATRAS:
            if (e->fecha || !e->parte) return cerrar(e, N0_ELIGE_CANCELADO);
            e->parte = 0;
            return N0_ELIGE_SIGUE;
        case N0_ACT_ATRAS_LARGO: return cerrar(e, N0_ELIGE_CANCELADO);
        default: return N0_ELIGE_SIGUE;
    }
    if (e->fecha) {
        // De hoy en adelante, y sin salirse de lo que se puede escribir.
        e->dia += va;
        if (e->dia < e->hoy) e->dia = e->hoy;
        if (e->dia > e->hoy + 5 * 366) e->dia = e->hoy + 5 * 366;
    } else if (e->parte) {
        // Los minutos dan la vuelta sin tocar la hora, que ya está dicha.
        e->min = e->min / 60 * 60 + ((e->min + va) % 60 + 60) % 60;
    } else {
        e->min = ((e->min + va * 60) % DIA_MIN + DIA_MIN) % DIA_MIN;
    }
    return N0_ELIGE_SIGUE;
}

static void pintar_dia(n0_vista_t *v, int16_t p, n0_elige_t *e) {
    int d = 0;
    const int32_t mes = n0_mes_de(e->dia, &d), uno = n0_mes_dia(mes, 1), de_hoy = e->hoy - uno + 1;
    const int largo = n0_mes_largo(mes);
    memset(e->puntos, '0', (size_t)largo);
    e->puntos[largo] = 0;
    snprintf(e->a, sizeof(e->a), "%d", (int)(mes / 12));
    const char *cual = e->dia == e->hoy ? "Hoy · " : e->dia == e->hoy + 1 ? "Mañana · " : "";
    snprintf(e->dice, sizeof(e->dice), "%s%s %d %s", cual, N0_DIAS_SEMANA[n0_dia_semana(e->dia)], d, N0_MESES_CORTOS[mes % 12]);
    n0_mes(v, p, N0_MESES[mes % 12], e->a, e->dice, e->puntos, (int16_t)((n0_dia_semana(uno) + 6) % 7), (int16_t)d,
           (int16_t)(de_hoy >= 1 && de_hoy <= largo ? de_hoy : 0), N0_MES_ELEGIR);
}

void n0_elige_pintar(n0_vista_t *v, n0_elige_t *e) {
    const int16_t p = n0_pantalla(v, e->titulo);
    if (e->fecha) {
        pintar_dia(v, p, e);
    } else {
        snprintf(e->a, sizeof(e->a), "%02d", e->min / 60);
        snprintf(e->b, sizeof(e->b), "%02d", e->min % 60);
        n0_esfera_hora(v, p, e->a, e->b, e->pie, e->parte);
    }
    const int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Menos");
    n0_accion(v, b, N0_ACT_DERECHA, "Más");
    n0_accion(v, b, N0_ACT_ANTERIOR, e->fecha ? "Sem -" : e->parte ? "-10 min" : "-6 h");
    n0_accion(v, b, N0_ACT_SIGUIENTE, e->fecha ? "Sem +" : e->parte ? "+10 min" : "+6 h");
    n0_accion(v, b, N0_ACT_ELEGIR, e->fecha || e->parte ? "Listo" : "Minutos");
    if (e->quitar) n0_accion(v, b, N0_ACT_ELEGIR_LARGO, e->quitar);
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}
