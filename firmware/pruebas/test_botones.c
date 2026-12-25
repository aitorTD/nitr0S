// Los botones, de la pata a la acción, con un reloj y unas patas de mentira. Incluye el fichero
// entero: lo que se prueba es su máquina de estados, que no se ve desde fuera.
#include "../esp32/nitr0s/main/botones.c"

static int64_t g_us;
static int g_nivel[64];
int gpio_get_level(int g) { return g_nivel[g]; }
esp_err_t gpio_config(const gpio_config_t *c) { (void)c; return 0; }
int64_t esp_timer_get_time(void) { return g_us; }
esp_err_t esp_timer_create(const esp_timer_create_args_t *a, esp_timer_handle_t *h) { (void)a; (void)h; return 0; }
esp_err_t esp_timer_start_periodic(esp_timer_handle_t t, uint64_t p) { (void)t; (void)p; return 0; }
void portENTER_CRITICAL(portMUX_TYPE *m) { (void)m; }
void portEXIT_CRITICAL(portMUX_TYPE *m) { (void)m; }
void vTaskDelay(TickType_t t) { (void)t; }
TaskHandle_t xTaskGetCurrentTaskHandle(void) { return NULL; }
int xTaskNotifyGive(TaskHandle_t t) { (void)t; return 1; }
uint32_t ulTaskNotifyTake(int borrar, TickType_t t) { (void)borrar; (void)t; return 0; }

static int g_n, g_mal;
static void es(const char *que, const char *sale) {
    // Lo que hay en la cola, una letra por acción: a atrás, o elegir, < > anterior y siguiente,
    // i d izquierda y derecha, A O las largas, P poner a punto.
    char t[64] = {0};
    n0_evento_t ev;
    while (botones_siguiente(&ev)) {
        const char c = ev.accion == N0_ACT_ATRAS ? 'a' : ev.accion == N0_ACT_ELEGIR ? 'o' : ev.accion == N0_ACT_ANTERIOR ? '<'
                     : ev.accion == N0_ACT_SIGUIENTE ? '>' : ev.accion == N0_ACT_IZQUIERDA ? 'i' : ev.accion == N0_ACT_DERECHA ? 'd'
                     : ev.accion == N0_ACT_ATRAS_LARGO ? 'A' : ev.accion == N0_ACT_ELEGIR_LARGO ? 'O' : ev.accion == N0_ACT_PONER_A_PUNTO ? 'P' : '?';
        for (int i = 0; i < ev.repeat && strlen(t) < 60; i++) t[strlen(t)] = c;
    }
    g_n++;
    if (strcmp(t, sale)) {
        g_mal++;
        printf("FALLO: %s: sale «%s» y tenía que ser «%s»\n", que, t, sale);
    }
}
static void ms(int n) {
    for (; n > 0; n -= 5, g_us += 5000) muestrear(NULL);
}
static void baja(n0_tecla_t t) { g_nivel[PATA_DE[t]] = 0; }
static void sube(n0_tecla_t t) { g_nivel[PATA_DE[t]] = 1; }
static void toca(n0_tecla_t t, int cuanto) {
    baja(t);
    ms(cuanto);
    sube(t);
    ms(60);
}

int main(void) {
    const n0_tecla_t A = N0_TECLA_INF_1, O = N0_TECLA_INF_2, ANT = N0_TECLA_INF_3, SIG = N0_TECLA_INF_4, I = N0_TECLA_LAT_IZQ, D = N0_TECLA_LAT_DER;
    for (int i = 0; i < 64; i++) g_nivel[i] = 1;
    g_us = 1000000;
    botones_init();
    ms(100);

    toca(A, 100); toca(O, 100); toca(ANT, 100); toca(SIG, 100); toca(I, 120); toca(D, 120);
    es("una a una", "ao<>id");
    toca(I, 50);
    es("un toque corto en una lateral", "i");
    toca(A, 800); toca(O, 800);
    es("mantener", "AO");
    toca(ANT, 1000);
    es("mantener una que repite", "<<<<");
    baja(I); ms(20); baja(D); ms(200); sube(I); ms(40); sube(D); ms(100);
    es("las dos laterales", "P");

    // Rodar: la segunda baja antes de que suba la primera, en todos los pares que no son combinación.
    const char *LETRA = "idao<>";
    for (int a = 0; a < N0_TECLA__MAX; a++)
        for (int b = 0; b < N0_TECLA__MAX; b++) {
            if (a == b || combo_de((uint8_t)(1u << a | 1u << b)) < N0_ACT__MAX) continue;
            const char sale[3] = {LETRA[a], LETRA[b], 0};
            baja((n0_tecla_t)a); ms(110); baja((n0_tecla_t)b); ms(50); sube((n0_tecla_t)a); ms(80); sube((n0_tecla_t)b); ms(300);
            es("rodar", sale);
            // Y la segunda, que entra y sale con la primera puesta.
            baja((n0_tecla_t)a); ms(110); baja((n0_tecla_t)b); ms(60); sube((n0_tecla_t)b); ms(60); sube((n0_tecla_t)a); ms(300);
            es("una dentro de otra", sale);
        }
    baja(A); ms(100); baja(O); ms(60); sube(A); ms(60); baja(SIG); ms(60); sube(O); ms(60); baja(A); ms(60); sube(SIG); ms(60); sube(A); ms(100);
    es("cuatro encadenadas", "ao>a");
    baja(A); ms(100); baja(O); ms(60); sube(A); ms(800); sube(O); ms(100);
    es("la segunda, mantenida", "aO");
    // Treinta letras sin que nadie recoja: no se pierde ninguna.
    for (int i = 0; i < 15; i++) toca(A, 40), toca(O, 40);
    es("sin recoger", "aoaoaoaoaoaoaoaoaoaoaoaoaoaoao");
    botones_escuchar();
    baja(A); ms(100); baja(O); ms(100); sube(A); ms(50); sube(O); ms(100);
    n0_evento_t ev;
    g_n++;
    if (!botones_siguiente(&ev) || ev.tipo != N0_EV_TECLA || ev.arg != (1u << A | 1u << O)) g_mal++, printf("FALLO: escuchar\n");
    toca(A, 100);
    es("después de escuchar", "a");
    printf("%d comprobaciones, %d fallos\n", g_n, g_mal);
    return g_mal != 0;
}
