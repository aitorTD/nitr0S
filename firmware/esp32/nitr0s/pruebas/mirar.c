// mirar — enseña, en el ordenador, lo que el aparato va a sacar por la consola.
//
// El firmware del aparato vuelca el lienzo por el puerto serie mientras no haya
// mapa de patas del panel. Esto compila ESE MISMO volcador con las pantallas de
// muestra del proyecto, para poder juzgar si se lee ANTES de grabar nada: si
// los bloques salieran ilegibles, la primera sesión con el aparato se gastaría
// entera en descubrirlo.
#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "../../../nucleo/panel.h"
#include "../../../nucleo/render.h"
#include "../../../sim/muestras.h"
#include "../main/consolapantalla.h"

extern const n0_maqueta_t n0_maqueta_densa;

static uint8_t g_bits[((N0_PANEL_ANCHO + 7) / 8) * N0_PANEL_ALTO];
static n0_vista_t g_vista;

int main(int argc, char **argv) {
    const char *cual = NULL;
    bool exacta = false;
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--exacta") == 0) exacta = true;
        else cual = argv[i];
    }
    int enseñadas = 0;

    for (int i = 0; i < n0_n_muestras; i++) {
        if (cual && strcmp(cual, n0_muestras[i].nombre) != 0) continue;

        n0_vista_init(&g_vista);
        n0_muestras[i].construir(&g_vista);

        n0_lienzo_t lz;
        n0_lienzo_init(&lz, g_bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        n0_render(&lz, &g_vista, &n0_maqueta_densa);

        if (exacta) {
            consola_pantalla_base64(g_bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        } else {
            printf("\n=== %s ===\n", n0_muestras[i].nombre);
            consola_pantalla(g_bits, N0_PANEL_ANCHO, N0_PANEL_ALTO);
        }
        enseñadas++;
    }

    if (enseñadas == 0) {
        printf("no hay ninguna muestra que se llame «%s». Las hay:\n", cual ? cual : "");
        for (int i = 0; i < n0_n_muestras; i++) printf("  %s\n", n0_muestras[i].nombre);
        return 1;
    }
    return 0;
}
