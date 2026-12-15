// guardado — añadir al registro en flash sin borrar, y leerlo al arrancar.
#include "guardado.h"

#include <string.h>

#include "esp_log.h"
#include "esp_partition.h"

static const char *ETQ = "guardado";

static const esp_partition_t *g_part;
static size_t g_escrito;

// Flash SPI quiere desplazamientos y tamaños de 4 en 4. Redondear hacia abajo
// el principio y hacia arriba el final deja los bordes cubiertos:
//
//   · los bytes de delante se vuelven a escribir CON EL MISMO VALOR, que en
//     NOR no cambia nada —escribir el bit que ya está no lo mueve—;
//   · los de detrás se rellenan con 0xFF, que es el valor de borrado, así que
//     tampoco cambia nada y el siguiente añadido podrá escribir ahí encima.
//
// La alternativa —guardar los 1-3 bytes sueltos en RAM hasta completar grupo—
// rompería la promesa del almacén: un corte de corriente se llevaría la última
// operación aunque hubiera devuelto N0_OK.
#define ABAJO4(x) ((x) & ~(size_t)3)
#define ARRIBA4(x) (((x) + 3) & ~(size_t)3)

bool guardado_hay(void) { return g_part != NULL; }
size_t guardado_escrito(void) { return g_escrito; }

size_t guardado_abrir(uint8_t *log, size_t cap) {
    g_part = NULL;
    g_escrito = 0;
    if (!log || cap < GUARDADO_TAM) {
        ESP_LOGE(ETQ, "el registro en RAM es más pequeño que su sitio en flash");
        return 0;
    }

    const esp_partition_t *p = esp_partition_find_first(
        ESP_PARTITION_TYPE_DATA, ESP_PARTITION_SUBTYPE_DATA_SPIFFS, NULL);
    if (!p) {
        ESP_LOGE(ETQ, "no hay partición de datos: el aparato NO RECORDARÁ nada");
        return 0;
    }
    if (p->size < GUARDADO_TAM) {
        ESP_LOGE(ETQ, "la partición mide %u y hacen falta %u",
                 (unsigned)p->size, (unsigned)GUARDADO_TAM);
        return 0;
    }

    if (esp_partition_read(p, 0, log, GUARDADO_TAM) != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudo leer la partición");
        return 0;
    }
    g_part = p;
    ESP_LOGI(ETQ, "registro en 0x%06x, %u bytes", (unsigned)p->address,
             (unsigned)GUARDADO_TAM);
    return GUARDADO_TAM;
}

// ¿Está borrado de `desde` hasta el final? Mira la copia en RAM, que es la
// región tal y como salió de la flash: n0_almacen_cargar() no toca lo que hay
// detrás del último marco bueno, justo para que se pueda mirar aquí.
static bool cola_borrada(const uint8_t *log, size_t desde) {
    for (size_t i = desde; i < GUARDADO_TAM; i++) {
        if (log[i] != 0xFF) return false;
    }
    return true;
}

bool guardado_recuperar(const uint8_t *log, size_t validos) {
    if (!g_part || !log) return false;
    if (validos > GUARDADO_TAM) validos = GUARDADO_TAM;
    g_escrito = validos;

    if (cola_borrada(log, validos)) {
        ESP_LOGI(ETQ, "%u bytes válidos, la cola está limpia", (unsigned)validos);
        return true;
    }

    // Hay algo por delante que no es 0xFF: o es del firmware de fábrica, o es
    // un marco que se quedó a medias. Las dos cosas se arreglan igual.
    ESP_LOGW(ETQ, "la cola no está borrada: se recompacta (%u bytes buenos)",
             (unsigned)validos);

    // El prefijo bueno NO se copia a ningún sitio: ya está en `log`, que es
    // RAM y que nadie toca entre el borrado y la reescritura —esto corre en el
    // arranque, antes de que haya apps ni radio—. Un buffer de respaldo serían
    // otros 80 KB estáticos, que es justo lo que la carga en el mismo sitio
    // había dejado de gastar.
    if (esp_partition_erase_range(g_part, 0, GUARDADO_TAM) != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudo borrar para recompactar: el aparato NO GUARDARÁ");
        g_part = NULL;
        return false;
    }
    g_escrito = 0;
    if (validos == 0) return true;
    return guardado_sincronizar(log, validos);
}

bool guardado_sincronizar(const uint8_t *log, size_t n) {
    if (!g_part) return false;
    if (n <= g_escrito) return true;  // nada nuevo
    if (n > GUARDADO_TAM) {
        ESP_LOGE(ETQ, "el registro (%u) no cabe en la partición (%u)",
                 (unsigned)n, (unsigned)GUARDADO_TAM);
        return false;
    }

    size_t desde = ABAJO4(g_escrito);
    size_t hasta = ARRIBA4(n);
    if (hasta > GUARDADO_TAM) hasta = GUARDADO_TAM;

    // El relleno de la cola va con 0xFF, que es lo que ya hay en flash borrada:
    // escribirlo no cambia nada y deja esos bytes libres para el añadido
    // siguiente.
    uint8_t trozo[256];
    size_t off = desde;
    while (off < hasta) {
        size_t cuanto = hasta - off;
        if (cuanto > sizeof(trozo)) cuanto = sizeof(trozo);
        for (size_t i = 0; i < cuanto; i++) {
            size_t p = off + i;
            trozo[i] = p < n ? log[p] : 0xFF;
        }
        if (esp_partition_write(g_part, off, trozo, cuanto) != ESP_OK) {
            ESP_LOGE(ETQ, "fallo al escribir en 0x%x", (unsigned)off);
            return false;
        }
        off += cuanto;
    }

    g_escrito = n;
    return true;
}

bool guardado_borrar(void) {
    if (!g_part) return false;
    if (esp_partition_erase_range(g_part, 0, GUARDADO_TAM) != ESP_OK) {
        ESP_LOGE(ETQ, "no se pudo borrar la región");
        return false;
    }
    g_escrito = 0;
    ESP_LOGW(ETQ, "región borrada: el aparato empieza sin registro");
    return true;
}
