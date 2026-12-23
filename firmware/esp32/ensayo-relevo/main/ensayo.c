// El relevo, en el emulador. A arranca, se guarda y pone B; B vuelve a poner A; A acaba.
// F hace de firmware de fábrica en app0: es quien tiene que salir si se corta la corriente.
#include <stdio.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "relevo.h"

// Relleno que tiene que estar entero: si la copia pierde un sector, no suma.
__asm__(".section .rodata.relleno,\"a\"\n.align 4\n.global relleno\nrelleno:\n"
        ".set i, 0\n.rept 131072\n.long i * 7 + " LETRA_TXT "\n.set i, i + 1\n.endr\n.text\n");
extern const volatile uint32_t relleno[131072];

static bool relleno_bien(void) {
    for (uint32_t i = 0; i < 131072; i++)
        if (relleno[i] != i * 7 + (uint32_t)LETRA) return false;
    return true;
}

void app_main(void) {
    printf("ENSAYO soy %c, relleno %s\n", LETRA, relleno_bien() && relevo_fecha() == 1700000000 ? "bien" : "MAL");
    if (LETRA == 'F') return;
    nvs_handle_t h;
    uint8_t vueltas = 0;
    esp_err_t en = nvs_flash_init();
    if (en == ESP_OK) en = nvs_open("ensayo", NVS_READWRITE, &h);
    if (en != ESP_OK) {
        printf("ENSAYO sin nvs: %s\n", esp_err_to_name(en));
        return;
    }
    nvs_get_u8(h, "vueltas", &vueltas);
    if (LETRA == 'A' && vueltas >= 2) {
        printf("ENSAYO fin\n");
        return;
    }
    nvs_set_u8(h, "vueltas", vueltas + 1);
    nvs_commit(h);
    relevo_imagen_t im;
    if (LETRA == 'A') {
        printf("ENSAYO guardada %d\n", relevo_guardar_esta());
        // Un trozo malo se nota y no se toca nada.
        printf("ENSAYO fuera de sitio %d\n", relevo_escribir(RELEVO_ESPERA, RELEVO_HUECO - 8, "0123456789", 10));
    }
    const relevo_sitio_t s = LETRA == 'A' ? RELEVO_ESPERA : RELEVO_ANTERIOR;
    const bool hay = relevo_mirar(s, &im);
    printf("ENSAYO en espera %d %s\n", hay, hay ? im.version : "-");
    relevo_copiar(s);
    printf("ENSAYO no ha querido\n");
}
