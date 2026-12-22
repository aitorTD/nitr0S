// De un .epub a texto con marcas, y de ahí su ficha y su portada.
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "../esp32/nitr0s/main/epub.h"
#include "../esp32/nitr0s/main/tapa.h"
#include "esp_heap_caps.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "miniz.h"

// Los libros de prueba van sin comprimir, así que de la ROM no hace falta nada.
tinfl_status tinfl_decompress(tinfl_decompressor *r, const uint8_t *a, size_t *b, uint8_t *c,
                              uint8_t *d, size_t *e, const uint32_t f) {
    (void)r; (void)a; (void)b; (void)c; (void)d; (void)e; (void)f;
    return TINFL_STATUS_FAILED;
}

void *heap_caps_malloc(size_t n, uint32_t donde) { (void)donde; return malloc(n); }
UBaseType_t uxTaskGetStackHighWaterMark(TaskHandle_t t) { (void)t; return 0; }

static int comprobadas, fallos;
#define COMPRUEBA(c, ...) \
    do { comprobadas++; if (!(c)) { fallos++; printf("FALLO: " __VA_ARGS__); printf("\n"); } } while (0)

#define D "pruebas/datos/epub/"
#define TMP "/tmp/nitr0epub"

static void texto(const char *libro, const char *espera) {
    static char buf[4096];
    COMPRUEBA(epub_a_texto(libro, TMP, NULL), "%s no se convierte", libro);
    FILE *f = fopen(TMP, "rb");
    size_t n = f ? fread(buf, 1, sizeof(buf) - 1, f) : 0;
    if (f) fclose(f);
    buf[n] = 0;
    COMPRUEBA(strcmp(buf, espera) == 0, "%s sale:\n[%s]\ny se esperaba\n[%s]", libro, buf, espera);
    remove(TMP);
}

static void ficha(const char *libro, const char *titulo, const char *autor) {
    epub_ficha_t f;
    uint8_t bits[16 * 176];
    COMPRUEBA(epub_ficha(libro, TMP, &f), "%s no se abre", libro);
    COMPRUEBA(strcmp(f.titulo, titulo) == 0, "%s: título «%s»", libro, f.titulo);
    COMPRUEBA(strcmp(f.autor, autor) == 0, "%s: autor «%s»", libro, f.autor);
    COMPRUEBA(f.imagen && tapa_de_imagen(f.imagen, f.n_imagen, bits, 128, 176),
              "%s: sin portada (%u bytes)", libro, (unsigned)f.n_imagen);
    free(f.imagen);
}

int main(void) {
    texto(D "tres.epub",
          "\x0c\x01" "Capítulo uno El principio\nDijo nunca más, y se fue.\n"
          "—Extraordinario —respondió…\n* * *\nOtra escena.\n"
          "\x0c\x01" "Dos\nFinal & adiós.\n");
    ficha(D "tres.epub", "Un título & medio", "Ana Núñez");
    ficha(D "dos.epub", "Dos", "");
    ficha(D "nada.epub", "", "");
    COMPRUEBA(!epub_a_texto(D "nada.epub", TMP, NULL), "un libro sin texto se da por bueno");
    COMPRUEBA(!epub_a_texto(D "hacer.py", TMP, NULL), "un .py se da por libro");
    printf("%d comprobaciones, %d fallos\n", comprobadas, fallos);
    return fallos != 0;
}
