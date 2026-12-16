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

#include "../../../nucleo/panel.h"

#define PANEL_BYTES_POR_FILA ((N0_PANEL_ANCHO + 7) / 8)
#define PANEL_BYTES (PANEL_BYTES_POR_FILA * N0_PANEL_ALTO)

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

// Apaga el panel y lo deja en sueño profundo. HAY QUE LLAMARLO antes de
// dormir: un UC8279 al que se le quita el reloj sin mandarle dormir se queda
// consumiendo, y la tinta ya retiene la imagen sin ayuda de nadie.
void panel_dormir(void);

bool panel_listo(void);

#endif
