// Lo que el panel tiene que saber de este nitr0S y solo está aquí: cómo se llaman los temas,
// y la ficha de cada app. Sale en JSON; lo guarda herramientas/catalogo.py en
// servidor/internal/ajustes, y `make catalogo` avisa si se ha quedado viejo.
#include <stdio.h>

#include "../apps/registro.h"
#include "../nucleo/lanzador.h"
#include "../nucleo/render.h"

int catalogo(void);

static void texto(const char *clave, const char *s, const char *fin) {
    printf("\"%s\": \"", clave);
    for (; *s; s++) {
        if (*s == '"' || *s == '\\') putchar('\\');
        putchar(*s);
    }
    printf("\"%s", fin);
}

int catalogo(void) {
    static const char *const CATEGORIA[N0_CAT__N] = {"Estudio", "Lectura", "Uso diario"};
    printf("{\n  \"temas\": [");
    for (int i = 0; i < N0_TEMAS; i++) printf("%s\"%s\"", i ? ", " : "", n0_tema(i)->nombre);
    printf("],\n  \"apps\": [\n");
    bool otra = false;
    for (int i = 0; i < n0_apps_n(); i++) {
        const n0_app_t *a = n0_apps_app(i);
        if (!n0_app_quitable(a)) continue;
        const n0_ficha_t *f = a->ficha;
        printf("%s    {\"numero\": %d, ", otra ? ",\n" : "", i);
        otra = true;
        texto("id", a->id, ", ");
        texto("nombre", a->nombre, ", ");
        printf("\"de_fabrica\": %s, ", n0_app_puesta(a, i, 0) ? "true" : "false");
        texto("categoria", CATEGORIA[f->categoria], ",\n     ");
        texto("subtitulo", f->subtitulo, ",\n     ");
        texto("texto", f->texto, ",\n     ");
        texto("novedades", f->novedades, ",\n     ");
        texto("version", f->version, ", ");
        texto("datos", f->datos, "}");
    }
    printf("\n  ]\n}\n");
    return 0;
}
