// energia — cuánta batería queda, y si está cargando.
//
// El aparato lleva un medidor de carga CW2017 colgado del I2C y una línea de
// estado del cargador en una pata. Hasta ahora no se leía ninguno de los dos:
// `sv_bateria` devolvía «no encontrado» y el tablero pintaba un hueco. Era lo
// honrado mientras no hubiera driver —un 100% inventado es justo lo que impide
// notar que la batería se está yendo—, pero el hueco lleva demasiado puesto.
//
// AQUÍ NO SE ESCRIBE NADA EN EL MEDIDOR. Ni el perfil de batería, ni el modo,
// ni los umbrales de alarma. Un medidor de carga aprende de la batería que
// tiene debajo, y lo que lleva aprendido se pierde si se le reescribe el
// perfil; el firmware de fábrica ya lo dejó configurado y lo que hace falta de
// él es leerlo. Si algún día hace falta escribirle, será con el perfil de ESTA
// batería delante, no con uno de ejemplo.
#ifndef NITR0S_ENERGIA_H
#define NITR0S_ENERGIA_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/i2c_master.h"

typedef struct {
    int pct;         // 0..100
    int mv;          // milivoltios de la celda
    bool cargando;   // la línea STAT del cargador
    bool estimado;   // el % no lo dio el medidor: sale de la tensión
} energia_t;

// Abre el bus y busca el medidor. Devuelve false si no contesta, y entonces
// `energia_leer` solo podrá decir si está cargando. Se puede llamar aunque no
// haya medidor: la pata del cargador se configura igual.
bool energia_init(void);

// El bus I2C, abierto si hace falta. NULL si no se pudo.
i2c_master_bus_handle_t energia_bus(void);

// ¿Está cargando? Solo la pata, sin preguntar al medidor.
bool energia_enchufado(void);

// Lee. Devuelve false si no hay nada que decir del nivel —ni del medidor ni de
// la tensión—, y en ese caso `out->cargando` sigue valiendo.
bool energia_leer(energia_t *out);

// Para la consola de diagnóstico: los cuatro registros crudos del medidor, tal
// y como vienen. Si no hay medidor devuelve false. Esto existe porque la hoja
// de datos del CW2017 circula en copias de terceros y la forma de comprobar
// que se está interpretando bien es mirar los bytes con la batería medida con
// un polímetro al lado.
bool energia_crudo(uint8_t out[4]);

#endif
