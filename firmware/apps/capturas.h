// Las capturas de las fichas de la App Store: una pantalla de cada app, a la mitad de su
// tamaño. Las hace herramientas/capturas.py con el simulador.
#ifndef NITR0S_CAPTURAS_H
#define NITR0S_CAPTURAS_H

#include <stdint.h>

// La de esa app, o NULL si no hay. Van N0_CAPTURA_ANCHO × N0_CAPTURA_ALTO puntos (vista.h),
// un bit cada uno y 1 = negro, apretados así: un octeto con el bit alto puesto dice cuántas
// veces se repite el siguiente, menos una; sin él, cuántos van seguidos tal cual, menos uno.
const uint8_t *n0_captura(const char *app_id);

#endif
