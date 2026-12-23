// guardado — añadir a los registros en flash sin borrar, y leerlos al arrancar.
#include "guardado.h"

#include <string.h>

#include "esp_log.h"
#include "esp_partition.h"

// Las dos regiones. Lo único que las distingue es en qué partición caen,
// cuánto miden y cómo se llaman en el registro; todo lo demás es el mismo
// código, que es justo por lo que están parametrizadas.
struct guardado_region {
    const char *etq;
    esp_partition_subtype_t subtipo;
    size_t tam;
    const esp_partition_t *part;
    size_t escrito;
};

static struct guardado_region g_salida = {
    .etq = "guardado", .subtipo = ESP_PARTITION_SUBTYPE_DATA_SPIFFS, .tam = GUARDADO_TAM};
static struct guardado_region g_entrada = {
    .etq = "recibido", .subtipo = ESP_PARTITION_SUBTYPE_DATA_COREDUMP, .tam = RECIBIDO_TAM};

guardado_region_t *const GUARDADO_SALIDA = &g_salida;
guardado_region_t *const GUARDADO_ENTRADA = &g_entrada;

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

bool guardado_hay(const guardado_region_t *r) { return r && r->part != NULL; }
size_t guardado_escrito(const guardado_region_t *r) { return r ? r->escrito : 0; }
size_t guardado_tam(const guardado_region_t *r) { return r ? r->tam : 0; }

size_t guardado_abrir(guardado_region_t *r, uint8_t *log, size_t cap) {
    if (!r) return 0;
    r->part = NULL;
    r->escrito = 0;
    if (!log || cap < r->tam) {
        ESP_LOGE(r->etq, "el registro en RAM es más pequeño que su sitio en flash");
        return 0;
    }

    const esp_partition_t *p =
        esp_partition_find_first(ESP_PARTITION_TYPE_DATA, r->subtipo, NULL);
    if (!p) {
        ESP_LOGE(r->etq, "no hay partición de datos: el aparato NO RECORDARÁ nada");
        return 0;
    }
    if (p->size < r->tam) {
        ESP_LOGE(r->etq, "la partición mide %u y hacen falta %u",
                 (unsigned)p->size, (unsigned)r->tam);
        return 0;
    }

    if (esp_partition_read(p, 0, log, r->tam) != ESP_OK) {
        ESP_LOGE(r->etq, "no se pudo leer la partición");
        return 0;
    }
    r->part = p;
    ESP_LOGI(r->etq, "registro en 0x%06x, %u bytes", (unsigned)p->address,
             (unsigned)r->tam);
    return r->tam;
}

// ¿Está borrado de `desde` hasta el final? Mira la copia en RAM, que es la
// región tal y como salió de la flash: n0_almacen_cargar() no toca lo que hay
// detrás del último marco bueno, justo para que se pueda mirar aquí.
static bool cola_borrada(const guardado_region_t *r, const uint8_t *log, size_t desde) {
    for (size_t i = desde; i < r->tam; i++) {
        if (log[i] != 0xFF) return false;
    }
    return true;
}

bool guardado_recuperar(guardado_region_t *r, const uint8_t *log, size_t validos) {
    if (!r || !r->part || !log) return false;
    if (validos > r->tam) validos = r->tam;
    r->escrito = validos;

    if (cola_borrada(r, log, validos)) {
        ESP_LOGI(r->etq, "%u bytes válidos, la cola está limpia", (unsigned)validos);
        return true;
    }

    // Hay algo por delante que no es 0xFF: o es del firmware de fábrica, o es
    // un marco que se quedó a medias. Las dos cosas se arreglan igual.
    ESP_LOGW(r->etq, "la cola no está borrada: se recompacta (%u bytes buenos)",
             (unsigned)validos);

    // El prefijo bueno NO se copia a ningún sitio: ya está en `log`, que es
    // RAM y que nadie toca entre el borrado y la reescritura —esto corre en el
    // arranque, antes de que haya apps ni radio—. Un buffer de respaldo serían
    // otros 80 KB estáticos, que es justo lo que la carga en el mismo sitio
    // había dejado de gastar.
    if (esp_partition_erase_range(r->part, 0, r->tam) != ESP_OK) {
        ESP_LOGE(r->etq, "no se pudo borrar para recompactar: el aparato NO GUARDARÁ");
        r->part = NULL;
        return false;
    }
    r->escrito = 0;
    if (validos == 0) return true;
    return guardado_anadir(r, log, validos);
}

bool guardado_anadir(guardado_region_t *r, const uint8_t *log, size_t n) {
    if (!r || !r->part) return false;
    if (n <= r->escrito) return true;  // nada nuevo
    if (n > r->tam) {
        ESP_LOGE(r->etq, "el registro (%u) no cabe en la partición (%u)",
                 (unsigned)n, (unsigned)r->tam);
        return false;
    }

    size_t desde = ABAJO4(r->escrito);
    size_t hasta = ARRIBA4(n);
    if (hasta > r->tam) hasta = r->tam;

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
        if (esp_partition_write(r->part, off, trozo, cuanto) != ESP_OK) {
            ESP_LOGE(r->etq, "fallo al escribir en 0x%x", (unsigned)off);
            return false;
        }
        off += cuanto;
    }

    r->escrito = n;
    return true;
}

bool guardado_rehacer(guardado_region_t *r, const uint8_t *log, size_t n) {
    return guardado_borrar(r) && guardado_anadir(r, log, n) && guardado_igual(r, log, n);
}

bool guardado_igual(const guardado_region_t *r, const uint8_t *log, size_t n) {
    if (!r || !r->part || n > r->tam) return false;
    uint8_t trozo[256];
    for (size_t off = 0; off < n; off += sizeof(trozo)) {
        size_t k = n - off < sizeof(trozo) ? n - off : sizeof(trozo);
        if (esp_partition_read(r->part, off, trozo, k) != ESP_OK || memcmp(trozo, log + off, k)) return false;
    }
    return true;
}

bool guardado_borrar(guardado_region_t *r) {
    if (!r || !r->part) return false;
    if (esp_partition_erase_range(r->part, 0, r->tam) != ESP_OK) {
        ESP_LOGE(r->etq, "no se pudo borrar la región");
        return false;
    }
    r->escrito = 0;
    ESP_LOGW(r->etq, "región borrada: el aparato empieza sin registro");
    return true;
}
