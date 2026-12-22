// movil — el timbre del teléfono, por Bluetooth.
//
// POR AQUÍ NO PASAN DATOS, y no es una elección: el iPhone solo comparte internet por
// Bluetooth clásico y este chip solo tiene el de baja energía. Lo que sí puede hacer es
// LLAMAR: al conectarse, una automatización de Atajos enciende el punto de acceso, y los
// datos van por el wifi de siempre.
//
// Para que iOS deje emparejarlo desde Ajustes y vuelva a conectarse solo, el aparato se
// presenta como un mando a distancia. No manda ninguna tecla. Y un mando, no un teclado:
// con un teclado conectado el iPhone esconde el suyo.
//
// La radio se enciende para llamar y se apaga al colgar, como la otra.
#ifndef NITR0S_MOVIL_H
#define NITR0S_MOVIL_H

#include <stdbool.h>

#define MOVIL_ENLAZAR_MS 90000  // lo que se tarda en encontrar los Ajustes del teléfono
#define MOVIL_LLAMAR_MS 10000

// ¿Hay un teléfono emparejado? No enciende nada.
bool movil_enlazado(void);

// Dejarse ver hasta que un teléfono se empareje. Olvida al de antes: es de uno solo.
// `prisa` lo corta. Deja la radio apagada.
bool movil_enlazar(int bateria_pct, bool (*prisa)(void));

// Llamar al teléfono emparejado. Con true se queda CONECTADO: hay que colgar.
bool movil_llamar(int bateria_pct, bool (*prisa)(void));
void movil_colgar(void);

void movil_olvidar(void);

#endif
