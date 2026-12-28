// ajustes — lo que el aparato sabe de sí mismo, en NVS y en ningún otro sitio.
//
// QUÉ GUARDA: su identidad (device_id y el secreto con el que firma los
// sobres), las credenciales de la red y la URL del servidor.
//
// POR QUÉ NVS Y NO LA TARJETA: el firmware de fábrica guarda el SSID y la
// contraseña del wifi EN CLARO en XTCache/ota_config.json, en una FAT que se
// monta sola en cualquier ordenador al que se enchufe el aparato (dossier
// F-19). Eso es el hallazgo que hizo que el brief exija NVS para las
// credenciales de red. NVS está en la flash interna, no se monta en ningún
// sitio, y no sale en el volcado que se publica.
//
// ESTA PARTICIÓN NVS ES LA DE FÁBRICA y se comparte con el firmware original,
// que guarda ahí su calibración de radio (phy_init). Por eso aquí NO SE BORRA
// NVS NUNCA: se escriben claves en un espacio de nombres propio y se deja el
// resto en paz. Borrarla dejaría el aparato sin calibración de radio.
//
// CÓMO ENTRAN: por la consola USB, una vez, cuando faltan. Nunca por un
// fichero en la tarjeta, nunca compiladas dentro de la imagen —una imagen con
// la contraseña dentro es una contraseña publicada en cuanto alguien lee el
// flash— y nunca por la red, que es lo que se está intentando levantar.
#ifndef NITR0S_AJUSTES_H
#define NITR0S_AJUSTES_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "../../../nucleo/novedad.h"
#include "../../../nucleo/app.h"

#define AJUSTES_ESPACIO "nitr0s"
#define AJUSTES_MAX_SECRETO 64
#define AJUSTES_MAX_SSID 32
#define AJUSTES_MAX_CLAVE 64
#define AJUSTES_MAX_URL 128

// Abre NVS. Si estuviera sin formatear o de otra versión, lo dice y SIGUE SIN
// BORRARLO: aquí no se llama a nvs_flash_erase() ni aunque ESP-IDF lo sugiera.
bool ajustes_init(void);

// A quién se le dice lo que tarda cada viaje a la NVS, para que no cuente en el plazo de la app.
void ajustes_al_tardar(void (*f)(uint64_t us));

// La identidad del aparato. Devuelve false si todavía no está aprovisionado.
bool ajustes_identidad(uint64_t *device_id, uint8_t *secreto, size_t cap, size_t *n);
bool ajustes_fijar_identidad(uint64_t device_id, const uint8_t *secreto, size_t n);

// LAS REDES QUE RECUERDA: la de casa, la del teléfono y dos más. Se prueban por orden, la
// más antigua primero. `ajustes_fijar_wifi` añade, o cambia la clave de una que ya está;
// con todas ocupadas se pierde la última. Las claves salen de aquí para el driver y para
// nadie más: quien las pida borra su copia.
#define AJUSTES_REDES 4
typedef struct {
    char ssid[AJUSTES_MAX_SSID + 1];
    char clave[AJUSTES_MAX_CLAVE + 1];  // vacía: red abierta
} ajustes_red_t;
int ajustes_redes(ajustes_red_t out[AJUSTES_REDES]);

// La primera de ellas.
bool ajustes_wifi(char *ssid, size_t ssid_cap, char *clave, size_t clave_cap);
bool ajustes_fijar_wifi(const char *ssid, const char *clave);
bool ajustes_olvidar_red(const char *ssid);

// ¿SE PUEDE ENCENDER LA RADIO? El interruptor de la pantalla de Wifi.
//
// De fábrica SÍ, y es importante que sea así: un aparato recién flasheado que
// no se conecta y no dice por qué es un aparato roto. Lo que esto guarda es la
// decisión de apagarlo, no la de encenderlo.
//
// Apagado quiere decir apagado del todo: no se sincroniza. Es el modo avión de
// este aparato, y vale también para dejarlo semanas en un cajón sin que un
// despertar accidental encienda la radio.
// La numeración de las respuestas y hasta cuál tiene el servidor. Ver repasos_sd.c.
uint64_t ajustes_repasos_techo(void);
bool ajustes_fijar_repasos_techo(uint64_t v);
uint64_t ajustes_repasos_subido(void);
bool ajustes_fijar_repasos_subido(uint64_t v);
// Si lo que hay en la tarjeta ya está cotejado con lo que guarda el servidor.
bool ajustes_repasos_cotejados(void);
bool ajustes_fijar_repasos_cotejados(bool si);

// Cómo se quieren los tests: lo empaqueta y lo entiende apps/tests.c.
bool ajustes_tests(uint32_t *v);
bool ajustes_fijar_tests(uint32_t v);

// Cómo se quiere ver el aparato: lo que da n0_servicios_t.gusto. `si_no`, si nunca se eligió.
uint32_t ajustes_gusto(n0_gusto_t cual, uint32_t si_no);
bool ajustes_fijar_gusto(n0_gusto_t cual, uint32_t v);

// Las palabras que ha aprendido el teclado: ver palabras.h.
bool ajustes_palabras(char *dst, size_t cap);
bool ajustes_fijar_palabras(const char *texto);

// Por dónde va la actualización: ver nucleo/novedad.h. Falso si no hay nada apuntado.
bool ajustes_novedad(n0_novedad_t *n);
bool ajustes_fijar_novedad(const n0_novedad_t *n);

bool ajustes_wifi_permitido(void);
bool ajustes_fijar_wifi_permitido(bool si);

// URL base del servidor, sin barra final. Si no hay, devuelve false.
bool ajustes_servidor(char *url, size_t cap);
bool ajustes_fijar_servidor(const char *url);

// Por dónde se llega a la Pi desde su propia red: «ip:puerto», hasta tres con comas. Lo dice
// ella. Fijar lo que ya había no escribe nada.
#define AJUSTES_MAX_CASA 72
bool ajustes_casa(char *dst, size_t cap);
bool ajustes_fijar_casa(const char *donde);

// La marca de agua de subida: hasta qué byte del registro se confirmó. Volver
// a mandar lo ya mandado es inocuo —las operaciones llevan clave de
// idempotencia (autor, lamport)— pero son bytes de radio, que es lo caro.
uint64_t ajustes_marca(void);

// El Pomodoro: por dónde va, sus ajustes y sus cuentas, en un solo bloque. La NVS lo
// escribe entero o no lo escribe, y con eso un apagón no puede apuntar dos veces lo mismo.
// Devuelve los bytes leídos, o 0.
size_t ajustes_pomodoro(void *out, size_t cap);
bool ajustes_fijar_pomodoro(const void *b, size_t n);
// Y lo mismo con las cuentas de los últimos días: nucleo/diario.h.
size_t ajustes_diario(void *out, size_t cap);
bool ajustes_fijar_diario(const void *b, size_t n);

bool ajustes_fijar_marca(uint64_t bytes);

// Si el registro de salida se ha comparado con lo que la Pi tiene de este aparato. Pasa a no
// cuando se ve que se ha perdido: ver conciliar_registro() en nitr0s.c.
bool ajustes_conciliado(void);
bool ajustes_fijar_conciliado(bool si);

// El mapa de teclas. Si no hay ninguno guardado, `ajustes_teclas` deja el de
// fábrica y devuelve false; el aparato funciona igual, que es lo que tiene que
// pasar la primera vez y después de cada actualización.
//
// Se guarda como un bloque y no como claves sueltas a propósito: es una cosa
// que se escribe entera o no se escribe, y media configuración de teclas es
// peor que ninguna.
bool ajustes_teclas(n0_teclas_t *out);
bool ajustes_fijar_teclas(const n0_teclas_t *t);

// Pide por la consola USB lo que falte, y lo guarda. Bloquea: solo se llama
// cuando el aparato no puede funcionar sin ello. Devuelve false si no se pudo.
bool ajustes_pedir_por_consola(void);

// Dice por el log qué hay guardado: device_id, SSID y URL del servidor.
//
// POR QUÉ EXISTE: durante el primer aprovisionamiento de verdad no hubo manera
// de responder a «¿habré escrito mal la URL?», porque nada imprimía nunca lo
// que había dentro. Un ajuste que no se puede leer es un ajuste que no se
// puede depurar: se tarda más en descartarlo que en arreglar el fallo de al
// lado.
//
// EL SECRETO NO SALE, ni truncado, ni su primer byte. Sale su longitud, que es
// lo único que hace falta para distinguir «no hay secreto» de «hay uno y mide
// lo que debe». La contraseña del wifi tampoco sale, por lo mismo: el log de
// la consola acaba pegado en un informe de fallos tarde o temprano.
void ajustes_decir(void);

// Borra lo que se le pida de la red y deja la identidad en pie.
//
// Separado de la identidad a propósito: cambiar de router o de servidor no
// debería costar un device_id nuevo. El secreto se acuerda con el servidor una
// vez y tirarlo obliga a volver a la consola del servidor a por otro.
//
// Y el wifi separado del servidor por la misma razón una vuelta más abajo:
// cambiar a qué servidor habla el aparato obligaba a teclear otra vez la
// contraseña del wifi, que es justo la que nadie se sabe de memoria y la que
// acaba apuntada en un papel por culpa de cosas como esa.
// `identidad` borra también el device_id, el secreto y la marca de envío. Eso
// NO es para cambiar de router: es para cuando el servidor no conoce al
// aparato —contesta 401— y hay que darlo de alta allí, lo que genera un
// secreto nuevo que hay que poder meter aquí. Sin esto no había forma: la NVS
// no se puede borrar entera porque es la de fábrica y lleva la calibración de
// radio.
bool ajustes_olvidar(bool wifi, bool url, bool identidad);

// Abre una ventana de `segundos` en la consola: si llega cualquier tecla,
// olvida la red y la vuelve a pedir. Devuelve true si se reconfiguró algo, y
// entonces al llamante le toca reiniciar.
//
// CUÁNDO SE LLAMA: solo en arranque en frío. Despertar del sueño profundo son
// los miles de arranques que vive el aparato con la batería puesta, y pagar
// ahí tres segundos de espera en una consola que no hay nadie mirando es
// regalar batería. Enchufarlo al USB y darle al reset son los diez arranques
// en los que sí hay alguien delante.
bool ajustes_ventana_reconfigurar(unsigned segundos);

#endif
