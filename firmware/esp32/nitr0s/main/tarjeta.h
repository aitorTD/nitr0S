// tarjeta — la microSD del aparato, montada como FAT.
//
// Es la primera pieza del firmware que toca la tarjeta. Hasta ahora nitr0S
// vivía entero en la flash: el registro, los ajustes y las apps compiladas
// dentro de la imagen. La tarjeta hacía falta para lo que no cabe ni tiene
// por qué caber —los libros, y algún día los paquetes de apps y los bancos de
// preguntas—, y eso es lo que abre esto.
//
// VA POR SDMMC NATIVO DE UN BIT, ranura 1, no por SPI. Las patas salen del
// perfil de la placa (patas.h) y la ranura tiene su propia alimentación en
// una pata aparte, activa a nivel bajo.
//
// NO SE FORMATEA NUNCA. Ver el comentario de `format_if_mount_failed`.
#ifndef NITR0S_TARJETA_H
#define NITR0S_TARJETA_H

#include <stdbool.h>

// Dónde queda montada. Todo lo que lea de la tarjeta cuelga de aquí.
#ifndef TARJETA_RAIZ
#define TARJETA_RAIZ "/sd"
#endif

// Monta. Devuelve false si no hay tarjeta, si no es FAT o si no se deja leer;
// en los tres casos el aparato sigue funcionando sin ella, porque nada de lo
// que ya hacía dependía de la tarjeta y eso no va a cambiar: lo que viva en la
// tarjeta tiene que poder faltar.
bool tarjeta_init(void);

bool tarjeta_montada(void);

// Desmonta, para dejarla consistente antes de apagar. Una FAT a medio escribir
// es una FAT rota, y la tarjeta es de quien usa el aparato.
void tarjeta_desmontar(void);

#endif
