// librospi — los libros que se suben al panel, a la tarjeta. Ver servidor/internal/libros.
#ifndef NITR0S_LIBROSPI_H
#define NITR0S_LIBROSPI_H

#include <stdbool.h>

enum {
    LIBROSPI_ESTANTE = 1,  // hay libros nuevos, o de menos
    LIBROSPI_DICHO = 2,    // se ha apuntado en el registro cuáles hay: falta que la Pi lo sepa
};

// Baja lo que falte y borra lo que se quitó del panel. Con la radio ya encendida y la tarjeta
// montada. Son megas: se deja en cuanto `prisa` lo dice, y la vez siguiente sigue por donde iba.
//
// Solo borra lo que bajó él. Un libro que alguien haya copiado a mano no se toca, esté en la
// carpeta que esté.
int librospi_poner_al_dia(bool (*prisa)(void));

// Apunta en el registro TODOS los libros que hay en la tarjeta y por dónde va cada uno, para
// que salgan en el panel. Solo escribe si algo ha cambiado, y entonces devuelve verdadero. No
// necesita la radio: se llama antes de encenderla.
bool librospi_contar(void);

#endif
