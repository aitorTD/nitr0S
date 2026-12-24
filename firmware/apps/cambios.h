// Lo que trajo cada versión, de la más nueva a la más vieja: las notas del parche de Ajustes ›
// Versión. Se escriben en servidor/internal/versiones/versiones.json y las copia
// herramientas/cambios.py.
#ifndef NITR0S_CAMBIOS_H
#define NITR0S_CAMBIOS_H

typedef struct {
    const char *version, *fecha, *cambios;  // un cambio por renglón
} n0_cambios_t;
extern const n0_cambios_t n0_cambios[];
extern const int n0_cambios_n;

#endif
