// novedad — ver novedad.h.
#include "novedad.h"

#include <stdio.h>
#include <string.h>

bool n0_nov_arranca(n0_novedad_t *n, uint32_t fecha_de_esta, bool *guardar) {
    *guardar = n->prueba != 0;
    if (!n->prueba) return false;
    if (n->prueba != fecha_de_esta) {  // se ha puesto otra por el cable
        n->prueba = 0;
        return false;
    }
    if (n->arranques < N0_NOV_ARRANQUES) {
        n->arranques++;
        return false;
    }
    n->prueba = 0;
    memcpy(n->mala, n->hash, sizeof(n->mala));
    return true;
}

bool n0_nov_sana(n0_novedad_t *n) {
    if (!n->prueba) return false;
    n->prueba = 0;
    n->arranques = 0;
    return true;
}

void n0_nov_a_prueba(n0_novedad_t *n, uint32_t fecha) {
    n->prueba = fecha;
    n->arranques = 0;
}

static bool interesa(const n0_novedad_t *n, const n0_firmware_t *f, uint32_t esta) {
    return f && f->fecha_s > (int64_t)esta && strcmp(f->hash, n->mala) != 0;
}

bool n0_nov_toca_bajar(n0_novedad_t *n, const n0_firmware_t *f, uint32_t esta) {
    if (n->prueba || !interesa(n, f, esta)) return false;
    if (strcmp(n->hash, f->hash) != 0) {
        snprintf(n->hash, sizeof(n->hash), "%s", f->hash);
        n->bajado = 0;
        n->entera = false;
    }
    return !n->entera;
}

n0_fw_estado_t n0_nov_estado(const n0_novedad_t *n, const n0_firmware_t *f, uint32_t esta) {
    if (f && f->fecha_s > (int64_t)esta && !strcmp(f->hash, n->mala)) return N0_FW_NO_FUE;
    if (!interesa(n, f, esta)) return N0_FW_AL_DIA;
    return n->entera && !strcmp(n->hash, f->hash) ? N0_FW_LISTA : N0_FW_BAJANDO;
}
