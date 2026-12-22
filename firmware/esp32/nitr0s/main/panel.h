// panel — la tinta electrónica: meter el lienzo de 1 bit en el UC8279.
//
// ES LA ÚNICA PIEZA DEL FIRMWARE QUE TODAVÍA NO PUEDE FUNCIONAR, y por un solo
// motivo: no se sabe en qué patas está. Todo lo demás de esta carpeta está
// escrito y no depende de ello.
//
// MIENTRAS PATAS.H NO LO SEPA, AQUÍ NO SE ESCRIBE EN NINGUNA PATA. No es
// prudencia de más: meter un nivel en una pata que otro chip está metiendo a
// la fuerza es la forma realista de destruir la única unidad que hay, y no
// avisa —funciona hasta que el driver se calienta—. panel_init() se niega y lo
// dice, y nitr0s.c pinta esa explicación en vez de quedarse en negro.
//
// LAS TABLAS DE FORMA DE ONDA NO ESTÁN AQUÍ, Y NO ES UN OLVIDO. Las que se
// sacaron del firmware de fábrica no se pueden publicar con licencia MIT
// (TERCEROS.md), así que este driver usa la tabla que el propio panel trae
// grabada de fábrica —LUT desde OTP—, que da refresco COMPLETO y no necesita
// ninguna tabla de nadie. El refresco PARCIAL sí la necesita, y entra después,
// por un camino que deja esas tablas fuera del repositorio público.
#ifndef NITR0S_PANEL_DRV_H
#define NITR0S_PANEL_DRV_H

#include <stdbool.h>
#include <stdint.h>

#include "panel_transponer.h"

// Cuánto se espera como mucho a que el panel diga que acabó. Un refresco
// completo de tinta de 4,3" ronda los dos segundos; cinco es el techo a partir
// del cual se da por colgado en vez de esperar para siempre, que con el
// aparato despierto es batería.
#define PANEL_ESPERA_MS 5000

typedef enum {
    PANEL_OK = 0,
    PANEL_SIN_MAPA,   // patas.h no sabe dónde está: NO se ha tocado nada
    PANEL_SIN_BUS,    // el SPI no se pudo abrir
    PANEL_COLGADO,    // el panel no soltó la línea de ocupado
} panel_err_t;

const char *panel_err_str(panel_err_t e);

// Abre el bus y despierta el panel. Devuelve PANEL_SIN_MAPA sin tocar nada si
// las patas no se conocen.
panel_err_t panel_init(void);

// Vuelca el lienzo y refresca. `bits` son PANEL_BYTES, un bit por píxel, el
// mismo formato que usa n0_lienzo_t: no hay conversión por medio.
panel_err_t panel_pintar(const uint8_t *bits);

// Igual, pero con la forma de onda RÁPIDA y una ventana parcial. Es lo que
// usa el firmware de fábrica para navegar, y la razón de que se sienta fluido.
//
// DOS CONDICIONES. La primera: el plano viejo del controlador tiene que ser
// válido, o sea que antes ha tenido que haber un pintado completo; por eso el
// primero nunca puede ser rápido. La segunda: deja fantasmas, porque va
// directo en vez de pasar por negro y blanco limpiando, así que hay que
// intercalar un completo cada pocas pantallas.
panel_err_t panel_pintar_rapido(const uint8_t *bits);

// Decirle al controlador qué hay YA en el cristal, sin pintar nada. Después de
// esto un rápido vale aunque el panel acabe de abrirse. Solo se puede llamar si
// se SABE qué imagen quedó puesta: con otra, el rápido dejaría restos.
panel_err_t panel_sembrar(const uint8_t *bits);

// El barrido de LIMPIEZA, para intercalar cada pocos rápidos. Es un completo,
// pero siembra el plano viejo con el complemento de la imagen en vez de con
// blanco, y eso no es un detalle: con semilla blanca el barrido solo redibuja
// los píxeles que van a negro y **deja el fondo aparcado con su carga vieja**,
// o sea con el fantasma que se pretendía quitar. Sembrando el complemento,
// cada píxel pasa por una transición. Está medido por terceros en esta misma
// placa y documentado por ellos como una regresión que sufrieron.
panel_err_t panel_pintar_limpiando(const uint8_t *bits);

// Refresco rápido limitado a un RECTÁNGULO DEL LIENZO. Fuera de él la tinta no
// se toca, así que lo que hubiera sigue estando: el lienzo que se manda tiene
// que seguir siendo coherente con lo que hay en pantalla.
//
// Para qué sirve: para cambiar una esquina sin pagar el refresco entero.
//
// LO QUE ABARATA ESTO ES ESTRECHAR LA VENTANA EN X, NO EN Y, y eso no es una
// decisión: el cristal está montado girado, el barrido recorre PUERTAS y una
// puerta es una COLUMNA del lienzo. Una franja horizontal fina cuesta casi lo
// mismo que la pantalla entera; una vertical, casi nada.
//
// `ms_onda`, si no es nulo, recibe lo que tardó el barrido. Está en la firma
// porque la frase de arriba había que medirla, no suponerla.
panel_err_t panel_pintar_parcial(const uint8_t *bits, int16_t x, int16_t y,
                                 int16_t w, int16_t h, int *ms_onda);

// CALIBRAR: lo que el firmware de fábrica ofrece con ese nombre. No ajusta
// nada; lleva cada píxel a negro y a blanco `pasadas` veces para descargar la
// tinta que se quedó a medio girar. Es el remedio del «se ven resquicios de
// pantallas anteriores»: no es quemado, no hay nada roto, es carga residual
// que una forma de onda normal no toca porque solo mueve lo que cambia.
//
// Tarda segundos y parpadea. Acaba SIEMPRE en blanco, porque lo que se pinte
// después compara contra el plano viejo que deja.
panel_err_t panel_calibrar(int pasadas);

// Apaga el panel y lo deja en sueño profundo. HAY QUE LLAMARLO antes de
// dormir: un UC8279 al que se le quita el reloj sin mandarle dormir se queda
// consumiendo, y la tinta ya retiene la imagen sin ayuda de nadie.
void panel_dormir(void);

bool panel_listo(void);

#endif
