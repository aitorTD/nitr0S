// selector — cómo volver al firmware de fábrica sin ordenador.
//
// EL PROBLEMA. Hasta ahora cambiar de firmware era cosa del Mac:
// `herramientas/aparato.sh fabrica` reescribe otadata y el aparato arranca lo
// de fábrica; `aparato.sh nitr0s` hace lo contrario. Funciona, pero obliga a
// tener el aparato enchufado a un ordenador con ESP-IDF cargado para salir de
// un firmware que no arranca bien. Es justo la situación en la que uno no
// quiere depender de nada.
//
// CÓMO FUNCIONA. Al arrancar en frío se mira una tecla. Si está pulsada, se
// apunta el arranque a la partición de fábrica y se reinicia. Nada más: no se
// borra nada, no se toca la tabla de particiones, y el firmware de fábrica
// sigue intacto en app0 donde ha estado siempre.
//
// POR QUÉ ES SEGURO. Lo único que se escribe es otadata, que son 8 KB cuyo
// propósito exacto es decir qué partición arranca. Es la operación que hace
// cualquier actualización OTA. Y la vuelta es simétrica: desde fábrica se
// vuelve a nitr0S con el Mac, o con el propio firmware de fábrica si algún día
// se le añade.
//
// LA TECLA. Se lee como ENTRADA DIGITAL, nunca como salida, así que leerla no
// puede romper nada aunque el mapa de patas esté equivocado. Y ahí está el
// matiz honesto: el mapa digital de los botones viene de fuera y NO está
// medido en esta unidad (ver el conflicto documentado en patas.h). Si resulta
// estar mal, este selector simplemente no se disparará nunca. Falla hacia el
// lado bueno: lo peor que hace es no hacer nada.
#ifndef NITR0S_SELECTOR_H
#define NITR0S_SELECTOR_H

#include <stdbool.h>

// ¿Está pulsada la tecla de «llévame a fábrica»? Solo lee.
bool selector_piden_fabrica(void);

// Apunta el arranque a la partición de fábrica. Devuelve false si no pudo, y
// entonces NO se ha cambiado nada y el aparato sigue arrancando nitr0S.
bool selector_ir_a_fabrica(void);

#endif
