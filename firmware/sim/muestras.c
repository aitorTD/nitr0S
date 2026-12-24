#include <stddef.h>
#include "muestras.h"

#include "../nucleo/render.h"
#include "../nucleo/teclado.h"

// --- Pantallas de muestra ----------------------------------------------------
//
// El contenido es de las apps, y construye el MISMO árbol de vista que
// construirían ellas, que es lo que hace falta para juzgar una maqueta. Para
// Compra y Tareas eso ya es literalmente lo que hacen: cuando se escribió esto
// ninguna existía, y conviene recordar que estas muestras siguen siendo una
// copia a mano y no la app, así que si una cambia de forma hay que traerla.

static void pantalla_compra(n0_vista_t *v, int16_t sel, int16_t pag, int16_t pags) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Lista de la compra");
    n0_pantalla_bateria(v, "62%", 62, false);
    int16_t l = n0_lista(v, p, sel, pag, pags, N0_LISTA_MARCA);
    n0_lista_rotulo(v, l, "Artículos");
    n0_lista_contador(v, l, "PENDIENTES: 8/10");
    n0_fila(v, l, "Leche entera", NULL, N0_MARCA_HECHO);
    n0_fila(v, l, "Pan de centeno", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Pilas AAA", NULL, N0_MARCA_HECHO);
    n0_fila(v, l, "Bolsas de basura", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Café molido", "2 paquetes", N0_MARCA_NINGUNA);
    n0_fila(v, l, "Champú", NULL, N0_MARCA_SIN_ENTREGAR);
    n0_fila(v, l, "Plátanos", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Queso curado", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Papel de aluminio", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Aceite de oliva", "el de 5 L", N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    // Arriba y abajo siguen declaradas: son acciones que la pantalla ACEPTA,
    // y el validador y la consola web las necesitan. Lo que ya no hacen es
    // salir en la barra del aparato, porque las producen las teclas del canto
    // y la barra son las cuatro de abajo.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Marcar");
    // Mantener «elegir» abre el teclado. Sale en la barra como segunda línea
    // del mismo hueco, que es la única forma de que mantener un botón deje
    // de ser invisible.
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Añadir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

// Tareas: la pantalla que estrena la segunda línea con un dato CORTO. En
// Compra y en Estado el secundario es una frase; aquí son cinco caracteres de
// hora, que es el caso que de verdad va a haber, y uno de los recordatorios no
// tiene hora: eso no es un hueco que rellenar, es una fila de una sola línea
// conviviendo con las demás, que es lo que hay que poder mirar.
static void pantalla_tareas(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Recordatorios");
    n0_pantalla_bateria(v, "62%", 62, false);
    int16_t l = n0_lista(v, p, 1, 0, 1, N0_LISTA_MARCA);
    n0_lista_rotulo(v, l, "Por hacer");
    n0_lista_contador(v, l, "PENDIENTES: 4/5");
    n0_fila(v, l, "Llamar al médico", "hoy 09:00", N0_MARCA_HECHO);
    n0_fila(v, l, "Sacar la basura", "hoy 21:30", N0_MARCA_NINGUNA);
    n0_fila(v, l, "Entregar la práctica de Fisiología", "mañana 23:59", N0_MARCA_VENCIDO);
    n0_fila(v, l, "Comprar el regalo", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Renovar el abono del transporte", "lun 08:00", N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    // Arriba y abajo siguen declaradas: son acciones que la pantalla ACEPTA,
    // y el validador y la consola web las necesitan. Lo que ya no hacen es
    // salir en la barra del aparato, porque las producen las teclas del canto
    // y la barra son las cuatro de abajo.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Desmarcar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

// Las dos puertas de Test. Es la PRIMERA pantalla de la app, y está aquí
// porque es la que explica de qué va: lo que se repasa son dos cosas que no se
// mezclan, y el número de bancos de cada una es lo que decide por dónde entrar.
static void pantalla_tests_puertas(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Test");
    int16_t l = n0_lista(v, p, 0, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "QUÉ SE REPASA");
    n0_fila(v, l, "Test TAI", "4 bancos", N0_MARCA_PENDIENTE);
    n0_fila(v, l, "Test Psicología", "2 bancos", N0_MARCA_PENDIENTE);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ELEGIR, "Entrar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static void pantalla_tests(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Test TAI");
    int16_t l = n0_lista(v, p, 1, 0, 1, N0_LISTA_ABRE);
    n0_lista_rotulo(v, l, "BANCOS");
    n0_fila(v, l, "Constitución, título I", "48 preguntas", N0_MARCA_PENDIENTE);
    n0_fila(v, l, "Redes, direccionamiento IP", "30 preguntas", N0_MARCA_PENDIENTE);
    n0_fila(v, l, "Bases de datos, SQL", "sin bajar", N0_MARCA_SIN_ENTREGAR);
    n0_fila(v, l, "Seguridad, ENS", "12 preguntas", N0_MARCA_PENDIENTE);
    int16_t b = n0_barra(v, p);
    // Arriba y abajo siguen declaradas: son acciones que la pantalla ACEPTA,
    // y el validador y la consola web las necesitan. Lo que ya no hacen es
    // salir en la barra del aparato, porque las producen las teclas del canto
    // y la barra son las cuatro de abajo.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Empezar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static void pantalla_vacia(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Compra");
    n0_vacio(v, p, "Lista vacía",
             "Mantén OK para añadir.");
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, "Añadir");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static void pantalla_error(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Sincronizar");
    n0_error(v, p, "NET-01", "El servidor no acepta este aparato.",
             "Vuelve a aprovisionarlo con provision.json en la tarjeta.");
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, "Reintentar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

static void pantalla_sin_reloj(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Tests");
    n0_error(v, p, "TIME-02", "El reloj no es de fiar desde el último apagón.",
             "Los repasos se guardan en orden, pero sin fecha hasta sincronizar.");
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, "Repasar");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}



static void m_compra(n0_vista_t *v) { pantalla_compra(v, 2, 0, 2); }

// La pantalla de Estado: cuatro acciones, que es la barra más apretada que
// existe hoy. El árbol es el mismo que construye apps/estado.c, y está aquí
// para que la prueba de etiquetas y el volcado a PBM la vean como las demás.
static void pantalla_estado(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Estado");
    int16_t l = n0_lista(v, p, -1, 0, 1, N0_LISTA_ABRE);   // informativa
    n0_fila(v, l, "Batería", "100% (0 mV)", N0_MARCA_NINGUNA);
    n0_fila(v, l, "Sincronización", "nunca", N0_MARCA_NINGUNA);
    n0_fila(v, l, "Reloj", "dudoso desde el último apagón", N0_MARCA_NINGUNA);
    n0_fila(v, l, "Último fallo", "ninguno (0 reinicios)", N0_MARCA_NINGUNA);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_ELEGIR, "Sinc. ya");
    n0_accion(v, b, N0_ACT_ATRAS, "Atrás");
}

// El tablero de inicio, las dos veces que importa: como está HOY, con todos
// los datos por llegar, y como quedará cuando lleguen. La segunda no es una
// mentira piadosa: está aquí para poder juzgar la maqueta, y por eso vive en
// las muestras del simulador y no en el firmware.
static void rejilla_apps(n0_vista_t *v, int16_t t, int16_t sel, const char *contador) {
    static const char *const ids[] = {"tests", "listas", "tareas", "noticias",
                                      "horario", "clima", "estado", "pomodoro", "libros", "calendario", "tienda"};
    static const char *const nom[] = {"Test", "Compra", "Recordatorios", "Noticias",
                                      "Horario", "Clima", "Ajustes", "Pomodoro", "Libros", "Calendario", "App Store"};
    int16_t r = n0_rejilla(v, t, "APLICACIONES", contador, sel);
    for (int i = 0; i < 11; i++)
        n0_celda(v, r, nom[i], ids[i], NULL, N0_MARCA_NINGUNA);
}

static void barra_inicio(n0_vista_t *v, int16_t t) {
    int16_t b = n0_barra(v, t);
    // Arriba y abajo siguen declaradas: son acciones que la pantalla ACEPTA,
    // y el validador y la consola web las necesitan. Lo que ya no hacen es
    // salir en la barra del aparato, porque las producen las teclas del canto
    // y la barra son las cuatro de abajo.
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Subir");
    n0_accion(v, b, N0_ACT_DERECHA, "Bajar");
    n0_accion(v, b, N0_ACT_ANTERIOR, N0_ETQ_PAG_ANT);
    n0_accion(v, b, N0_ACT_SIGUIENTE, N0_ETQ_PAG_SIG);
    n0_accion(v, b, N0_ACT_ELEGIR, "Abrir");
    n0_accion(v, b, N0_ACT_ATRAS, "Dormir");
}

static void pantalla_inicio(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t t = n0_tablero(v, "nitr0S", NULL, NULL, NULL);
    n0_reloj_vista(v, t, NULL, NULL, NULL);
    n0_tiempo(v, t, NULL, NULL, NULL);
    n0_panel(v, t, "RECORDATORIOS", NULL, NULL);
    rejilla_apps(v, t, 0, NULL);
    barra_inicio(v, t);
}

static void pantalla_inicio_lleno(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t t = n0_tablero(v, "nitr0S", "· OK", "62%", "SINCRONIZADO A LAS 12:30");
    // 62% y no 100%: la maqueta de la pantalla llena es la que se mira para
    // saber si el dibujo de la pila funciona, y con la pila llena no se
    // distingue de la que la pintaba siempre llena hubiera lo que hubiera.
    n0_tablero_nivel(v, t, 62, true);
    n0_reloj_vista(v, t, "12:20", "GRANADA", "Sábado, 12 dic 2026");
    n0_tiempo(v, t, "13°", "NUBES", "tiempo-nube");
    int16_t p = n0_panel(v, t, "RECORDATORIOS", "PENDIENTES: 8", NULL);
    n0_fila(v, p, "Cita tutoría UNED", "hoy 18:30", N0_MARCA_NINGUNA);
    n0_fila(v, p, "Repasar Tema 4", "mañana 20:15", N0_MARCA_NINGUNA);
    n0_fila(v, p, "Lentillas", "14/12 12:00", N0_MARCA_NINGUNA);
    n0_fila(v, p, "Pedir cita en el dentista", "18/12 10:00", N0_MARCA_NINGUNA);
    n0_fila(v, p, "Medicamento", "hoy 09:00", N0_MARCA_VENCIDO);
    n0_fila(v, p, "Agua", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, p, "Renovar el carné", NULL, N0_MARCA_NINGUNA);
    rejilla_apps(v, t, 1, NULL);
    barra_inicio(v, t);
}

// Escribiendo en la lista de la compra. La lista sigue debajo a propósito:
// ver lo que ya hay es lo que evita apuntar dos veces la misma cosa. La celda
// elegida es la «é» de la primera fila, para que se vea a la vez el cursor y
// la cara larga que cada tecla lleva en la esquina.
static void pantalla_teclado(n0_vista_t *v) {
    n0_vista_init(v);
    int16_t p = n0_pantalla(v, "Artículo nuevo");
    int16_t l = n0_lista(v, p, 0, 0, 2, N0_LISTA_MARCA);
    n0_lista_rotulo(v, l, "Artículos");
    n0_fila(v, l, "Leche entera", NULL, N0_MARCA_HECHO);
    n0_fila(v, l, "Pan de centeno", NULL, N0_MARCA_NINGUNA);
    n0_fila(v, l, "Pilas AAA", NULL, N0_MARCA_HECHO);
    n0_fila(v, l, "Bolsas de basura", NULL, N0_MARCA_NINGUNA);
    n0_entrada_nodo(v, p, "Artículo nuevo", "Café molido", 4, 11, 24);
    int16_t b = n0_barra(v, p);
    n0_accion(v, b, N0_ACT_IZQUIERDA, "Izq.");
    n0_accion(v, b, N0_ACT_DERECHA, "Der.");
    n0_accion(v, b, N0_ACT_ANTERIOR, "Arriba");
    n0_accion(v, b, N0_ACT_SIGUIENTE, "Abajo");
    n0_accion(v, b, N0_ACT_ELEGIR, "Escribir");
    n0_accion(v, b, N0_ACT_ELEGIR_LARGO, "Mayúscula");
    n0_accion(v, b, N0_ACT_ATRAS, "Borrar");
    n0_accion(v, b, N0_ACT_ATRAS_LARGO, "Guardar");
}

const n0_muestra_t n0_muestras[] = {
    {"inicio", pantalla_inicio},
    {"inicio-lleno", pantalla_inicio_lleno},
    {"compra", m_compra},
    {"tareas", pantalla_tareas},
    {"tests-puertas", pantalla_tests_puertas},
    {"tests", pantalla_tests},
    {"vacia", pantalla_vacia},
    {"error", pantalla_error},
    {"sin-reloj", pantalla_sin_reloj},
    {"estado", pantalla_estado},
    {"teclado", pantalla_teclado},
};
const int n0_n_muestras = (int)(sizeof(n0_muestras) / sizeof(n0_muestras[0]));
