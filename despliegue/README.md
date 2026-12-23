# Desplegar nitr0sd en la Raspberry Pi

> **Probado de verdad el 28-11-2026**: Raspberry Pi 3 con Raspberry Pi OS Lite
> de 64 bits (`aarch64`), desplegado desde Windows con `desplegar.ps1`.
> El servicio arrancó a la primera y la consola respondió por un túnel SSH.

> **¿Tarjeta en blanco?** Ve a [primera-vez.md](primera-vez.md): el camino
> completo en orden, de grabar la tarjeta a tener la consola abierta, con una
> comprobación por paso.

La Pi arranca de una microSD que puedes meter en tu ordenador, así que todo lo
que sigue se hace desde ahí. No hace falta tener consola en la Pi.

## 1. Saber si la imagen es de 64 o de 32 bits, sin arrancar nada

Esto responde a **Q12** del brief, y se ve en la **partición de arranque**, que
es la única que tu ordenador lee sin herramientas raras (es FAT; la otra
partición es ext4 y Windows y macOS no la montan de serie).

Al meter la tarjeta aparece un volumen llamado **`bootfs`** (en versiones más
antiguas, `boot`). Dentro:

| Lo que ves | Qué significa | Qué binario necesitas |
| --- | --- | --- |
| `kernel8.img` | imagen de **64 bits** | `nitr0sd-arm64` |
| `arm_64bit=1` en `config.txt` | imagen de **64 bits** | `nitr0sd-arm64` |
| `kernel7.img` o `kernel7l.img` y **no** `kernel8.img` | imagen de **32 bits** | `nitr0sd-armv7` |

Una Pi 3 admite las dos. Si la tarjeta está sin grabar, elige la de **64 bits**:
el binario sale igual de pequeño y es lo que se mantiene mejor.

> Si prefieres no mirar: `desplegar.sh` detecta la arquitectura por SSH y
> compila la que toca, así que la pregunta se resuelve sola en cuanto la Pi
> esté en red.

## 2. Que la Pi arranque con SSH y WiFi, sin teclado ni pantalla

**Esto es lo único que no he podido verificar**: la documentación oficial de
Raspberry Pi está detrás de un desafío de Cloudflare que bloquea la lectura
automática, así que no la he leído y no te la copio de memoria como si lo
hubiera hecho.

Lo que sí es seguro: **Raspberry Pi Imager lo hace por ti**. Al grabar la
tarjeta, en los ajustes (el engranaje, o «Editar ajustes») puedes fijar nombre
de equipo, usuario y contraseña, activar SSH y meter la red WiFi con su país.
Si grabas la tarjeta así, el paso 2 está hecho y no hay que escribir ningún
fichero a mano.

Si la tarjeta **ya está grabada** y no sabes si lleva SSH activado, dímelo y lo
vemos: hay formas de comprobarlo mirando la partición de arranque, pero
prefiero confirmarte la sintaxis exacta antes de que escribas nada en la
tarjeta.

## 3. Desplegar

Con la Pi encendida y en red, desde tu ordenador y en la raíz del repositorio:

```powershell
.\despliegue\desplegar.ps1 pi@nitr0s.local   # Windows
```

```sh
./despliegue/desplegar.sh pi@nitr0s.local     # macOS o Linux
```

Detecta la arquitectura, compila cruzado con `CGO_ENABLED=0`, copia el binario
y lo instala como servicio de systemd. Son unos 5,7 MB estáticos, sin
dependencias en la Pi: no hace falta instalar Go ni nada ahí.

Para actualizar, el mismo comando. Es idempotente.

## 4. Primera vez: usuario y aparato

```sh
sudo -u nitr0s nitr0sd -db /var/lib/nitr0s/nitr0s.db -add-user aitor
sudo -u nitr0s nitr0sd -db /var/lib/nitr0s/nitr0s.db \
     -provision 1 -provision-out /var/lib/nitr0s \
     -provision-url https://<tu-nombre>.ts.net:8443
```

El primero pide la contraseña por la entrada estándar, así que no queda en el
historial. El segundo da de alta el aparato y escribe `provision.json` con
permisos 0600, que es el fichero que va a la **tarjeta del aparato** —esa es la
otra tarjeta, la del Xteink, que todavía no sirve de nada porque no hay
firmware.

## 5. Exponerlo con Tailscale

El servicio escucha **solo en loopback** a propósito. Quien pone el TLS es
Tailscale, y el autenticador es el HMAC y no el TLS, porque el TLS termina
fuera de la Pi.

Y hay **tres puertas distintas**, que es lo que conviene tener claro antes de
tocar nada:

| | Puerto | Qué expone | Quién llega |
| --- | --- | --- | --- |
| **Serve** o **Funnel** | 443 | `/` — la consola y `/aparato/` | Con Serve, **solo la tailnet**; con Funnel, **todo internet** |
| **Funnel** | 8443 | `/v1/agente` | **Todo internet** |
| **Funnel** | 8443 | `/v1/sync/ops` | **Todo internet** |
| **Funnel** | 8443 | `/v1/content` | **Todo internet** |

```sh
tailscale serve  --bg 8080
tailscale funnel --bg --https=8443 --set-path=/v1/agente http://127.0.0.1:8080/v1/agente
tailscale funnel --bg --https=8443 --set-path=/v1/sync/ops http://127.0.0.1:8080/v1/sync/ops
tailscale funnel --bg --https=8443 --set-path=/v1/content http://127.0.0.1:8080/v1/content
tailscale funnel status
```

El reparto es deliberado: **el agente y el aparato entran desde fuera**
—Instinct vive en un reloj y el Xteink es un ESP32, y ninguno de los dos puede
estar en la tailnet— así que sus dos APIs tienen que ser públicas, y se publican
**solo ellas**. La consola se abre aparte, y solo si se quiere entrar sin
Tailscale: ver [«Si lo quieres abierto sin Tailscale»](#si-lo-quieres-abierto-sin-tailscale).

### Dos cosas de esos comandos que no son opcionales

**La ruta va TAMBIÉN en el destino**, y es el error que más caro sale.
`--set-path=/v1/sync 8080` **no** sirve: Tailscale **quita el punto de montaje**
antes de reenviar, así que una petición a `/v1/sync/ops` le llega al servidor
como `/ops`, y el servidor registra `/v1/sync/ops`. Resultado: 404 en todo,
desde fuera y solo desde fuera, que es la clase de fallo que cuesta una tarde.
Es comportamiento a propósito de Tailscale, no un fallo
([tailscale#12413](https://github.com/tailscale/tailscale/issues/12413)), y la
forma de convivir con él es repetir la ruta en el destino, que es lo que hacen
los comandos de arriba.

**`--https=8443` tampoco es opcional.** Sin él, Funnel publica en el 443, y el
443 es el de Serve: la consola entera acabaría en internet sin que nadie lo
pidiera. Funnel solo admite 443, 8443 y 10000.

### El aparato no está en la tailnet, y nunca va a estarlo

Es la consecuencia que faltaba escribir aquí, y por no estarlo se perdió una
sesión entera persiguiendo un error de TLS.

El Xteink es un ESP32: no corre WireGuard y no va a ser un nodo de la tailnet
jamás. Para él el servidor es **un sitio de internet**, exactamente igual que
para el reloj del agente. Si se le da la URL del 443 —que es lo que hacía el
ejemplo de `-provision-url` de la sección anterior— pasa esto:

1. El nombre `ts.net` **sí resuelve** públicamente, a las IPs del ingress de
   Funnel.
2. El aparato abre el TCP contra ese ingress, que es compartido y encamina por
   SNI.
3. En el 443 de ese nodo no hay nada público, así que el ingress **cierra**.
4. El aparato dice `mbedtls_ssl_handshake returned -0x7280`, que es
   `MBEDTLS_ERR_SSL_CONN_EOF`: «el otro lado colgó a mitad del saludo».

No hay nada que arreglar en el firmware, y ningún ajuste de TLS lo iba a
arreglar. Lo que hay que hacer es darle **la puerta pública y con su puerto**:

```sh
-provision-url https://<tu-nombre>.ts.net:8443
```

**Y publicar `/v1/sync` es seguro**, que es la pregunta que toca hacerse antes
de abrir nada. `/v1/sync/ops` comprueba el HMAC del sobre con el secreto de 32
bytes de ESE aparato antes de mirar nada más, y lleva antirreplay por
`envelope_seq`. Quien no tiene el secreto no pasa de la primera comprobación.
Es, de hecho, una puerta más dura que la consola, que lo único que tiene es una
contraseña.

**`/v1/content` va sin firma, y es a propósito.** Lo decidió el autor el
22-12-2026: todo lo que el aparato necesita de la Pi se tiene que poder bajar
fuera de casa. Solo sirve `GET /v1/content/<hash>`: no hay forma de pedir una
lista, y el nombre es un SHA-256 que solo se conoce por el registro firmado. Pero
quien tenga el hash tiene el banco, así que **ahí no va nada secreto**.

### Consecuencia: el móvil necesita Tailscale encendido

Es el síntoma que más despista, porque parece un fallo de la app:

> El ordenador entra y el móvil no, con «Safari no puede establecer una
> conexión segura».

No es la app ni es el servidor. El ordenador está en la tailnet y le resuelve a
la IP interna; el móvil, con Tailscale apagado, sale a internet y en el 443
público no hay nada. **Con Tailscale encendido en el móvil, entra.**

`tailscale status` lo dice de un vistazo: si el móvil sale en la lista, es un
nodo de la tailnet y solo hay que tenerlo conectado.

### Y además, la Retransmisión privada de iCloud lo rompe

Con Tailscale encendido y aun así el mismo error de TLS: es la **Retransmisión
privada** (iCloud Private Relay). Manda el tráfico de Safari por los relés de
Apple **con el resolvedor de Apple**, así que se salta MagicDNS y un nombre
`.ts.net` que solo existe dentro de la tailnet deja de resolverse. No es un
fallo de nitr0S ni de Tailscale: son dos cosas que quieren decidir por dónde
sale el tráfico.

Se apaga **por red**, que es mejor que apagarla del todo:

* **Wi-Fi:** Ajustes › Wi-Fi › la (i) de tu red › **Limitar seguimiento de la
  dirección IP** › apagar.
* **Datos móviles:** Ajustes › Datos móviles › Opciones › **Limitar seguimiento
  de la dirección IP** › apagar.

Hacen falta las dos si quieres que funcione dentro y fuera de casa. Es por red,
así que en una red nueva hay que repetirlo. En el resto de sitios la
Retransmisión privada sigue encendida.

La alternativa, si no quieres tocar nada del móvil, es publicar el servidor
—`tailscale funnel --bg 8080`—, y entonces el nombre es público y la
Retransmisión privada deja de importar porque ya no hace falta la tailnet. El
precio está dicho arriba: la consola queda en internet.

### Si lo quieres abierto sin Tailscale

```sh
sudo tailscale funnel --bg 8080     # abrir: https://<tu-nombre>.ts.net
sudo tailscale serve  --bg 8080     # volver a cerrarlo: la misma dirección, solo tailnet
```

El número es el puerto del servidor en la Pi, no el público: el público es el 443
si no se dice otro. El 8443 del aparato y del agente no se toca.

Lo que hay delante de la consola entonces (`servidor/internal/consola/puerta.go`):

* **Contraseña con tope.** Cinco fallos desde una dirección y espera un cuarto de
  hora; cuarenta entre todo internet y se cierra una hora **para internet**. Desde
  casa o con Tailscale se sigue entrando, y quien ya tenía la sesión abierta no se
  entera. Los fallos quedan en `journalctl -u nitr0sd`.
* **La cookie es `Secure`** cuando se entra por HTTPS, y **los formularios de otra
  página se rechazan**.
* **Cambiar la contraseña cierra las sesiones abiertas.** Es el mismo `-add-user`
  de siempre, con el mismo nombre.

Lo que no hay es segundo factor: que la contraseña sea larga y no se use en otro
sitio es la mitad del trabajo.

Piénsalo antes: eso publica **la consola entera** en internet, y entonces lo
único que la protege es la contraseña. Mientras sea solo para tu móvil, la
tailnet es mejor puerta —no hay nada que adivinar desde fuera.

## Qué hace el servicio

* Escucha en `127.0.0.1:8080`: API y consola en el mismo puerto.
* Corre como usuario `nitr0s`, sin privilegios, con `ProtectSystem=strict` y
  acceso de escritura solo a `/var/lib/nitr0s`.
* `MemoryMax=256M`: una Pi 3 tiene 1 GB, así que si algo se desmadra lo paga el
  servicio y no el sistema.
* Se reinicia solo si falla, con 5 segundos de espera.

## El esquema de la base se pone al día solo

Al abrir el almacén, el servicio compara la forma que tiene la base con la que
declara el código y **añade las columnas que falten**. Hace falta porque
`CREATE TABLE IF NOT EXISTS` no toca una tabla que ya existe: sin esto, una
columna nueva la tienen las bases recién creadas y no la de la Pi, y el fallo
no sale al desplegar sino días después, en la página que la lee.

Si hubo que tocar algo, lo dice al arrancar y se queda en el registro:

```
ESQUEMA: agentes.ambitos: columna añadida
```

Se ve con `journalctl -u nitr0sd -n 50`. Lo normal es que no diga nada.

Lo que **no** hace solo, y hay que escribir a mano cuando toque:

* Transformar datos. Renombrar una columna o cambiar qué significa un valor
  guardado no es forma, es contenido.
* Añadir una columna `NOT NULL` sin valor por defecto. No existe el dato que
  habría que poner en las filas que ya están, así que el servicio **no arranca**
  y dice qué columna es, en vez de arrancar a medias.
* Borrar columnas que sobran. Si la base es de una versión más nueva que el
  binario —una vuelta atrás a medias—, tirar datos sería el daño de verdad. Se
  avisa y se sigue.

## La copia de seguridad

La Pi guarda en una microSD la única copia de las listas, los bancos de preguntas y las
respuestas. En el Mac:

```sh
./despliegue/copia.sh --cada-dia usuario@pi    # una ahora, y luego una al día
./despliegue/copia.sh usuario@pi               # solo una, ahora
./despliegue/copia.sh --quitar                 # deja de hacerlas; no borra ninguna
```

Quedan en `~/nitr0S-copias`: las 30 últimas y la primera de cada mes. Si el Mac no llega
a la Pi, lo vuelve a intentar cada tres horas, y a la semana sin una copia buena sale un
aviso.

**No llevan secretos.** Ni los de los aparatos, ni la contraseña de la consola, ni los
tokens, ni las claves de los certificados, que no salen de la Pi. Por eso restaurar
acaba con un alta.

### Restaurar en una Pi nueva

1. `./despliegue/desplegar.sh usuario@pi`
2. Lleva la copia a la Pi (`scp`) y, en ella, con `copia.db` ya descomprimida:

   ```sh
   sudo systemctl stop nitr0sd
   sudo mkdir -p /var/lib/nitr0s/antes
   sudo find /var/lib/nitr0s -maxdepth 1 -name 'nitr0s.db*' -exec mv {} /var/lib/nitr0s/antes/ \;
   sudo install -o nitr0s -g nitr0s -m 0640 copia.db /var/lib/nitr0s/nitr0s.db
   sudo systemctl start nitr0sd
   ```

3. Crea el usuario de la consola y los tokens que uses.
4. El aparato, por cable: la Pi nueva tiene otra CA, así que hay que copiar su `ca.crt`
   al firmware, grabar, y darlo de alta con `herramientas/aprovisionar.py`.

La copia lleva los contadores adelantados, así que el aparato no toma por repetido lo
que la Pi escriba a partir de ahí. **Lo que el aparato subió entre la copia y la avería
sigue en el aparato, pero no vuelve a subir solo** hasta que se cambie.

## Entrar desde el móvil

La aplicación del móvil **no está en la raíz**. La raíz es la consola web, que
es otra cosa: la de escribir con teclado. La del móvil es:

```
https://<tu-nombre>.ts.net/aparato/
```

La barra final importa. Todo `/aparato/` va **detrás de la sesión de la
consola**, así que la primera vez hay que entrar en `/login` en ese mismo
navegador del móvil; luego ya se abre directa.

Para tenerla como una app: abrirla en Safari y **Compartir › Añadir a pantalla
de inicio**. Desde ahí arranca a pantalla completa y funciona sin cobertura.

### Si el móvil no coge una versión recién desplegada

Casi siempre es la **sesión caducada**. Sin sesión, el servidor contesta a
`/aparato/` con una redirección al formulario de entrada; el trabajador de
servicio no guarda ni sirve esa redirección —soltar a alguien en una pantalla
de contraseña sin contexto es peor que el aviso— así que sirve **la copia
guardada**. La app se abre, parece normal, y puede ser de hace tres despliegues.

Cuando pasa, la app lo dice con un cartel que **no se borra solo**: «sin sesión
· toca aquí para entrar en la consola». Se toca, se entra, y al volver a
`/aparato/` llega la versión nueva.

Para comprobar qué versión tienes delante: **Ajustes**, abajo del todo. Dice
`nitr0S 0.1.0+<commit>`, y ese commit es el que desplegaste.

### Si el móvil enseña una versión de hace semanas

Distinto del caso de arriba: aquí la app se abre entera, pero es **otra**
—otras apps, otros nombres, otros avisos— mientras el ordenador ve la buena.

Es el trabajador de servicio del móvil. Si el instalado ahí es anterior a que
la página pasara a pedirse **a la red primero**, sirve la página de su propia
caché y desplegar no cambia nada de lo que se ve.

Desde `d769c3a` la página se da cuenta sola: pregunta a `/hello` —la única ruta
que el trabajador no toca— y si la versión que sirve la Pi no es la suya, tira
todas las cachés, desregistra el trabajador y se recarga. Al abrirla se arregla
sin hacer nada.

**Pero una copia anterior a ese commit no puede hacer esa comprobación**,
porque no la lleva dentro. Esa hay que borrarla a mano **una vez**:

* **iPhone:** Ajustes › Safari › Avanzado › Datos de sitios web › buscar
  `ts.net` › deslizar y borrar. (O Ajustes › Safari › Borrar historial y datos
  de sitios web, que borra todo lo de todos los sitios.)
* Si está en la pantalla de inicio, **borrar también el icono** y volver a
  añadirlo después: el icono arrastra su propia copia.
* **Android/Chrome:** Ajustes › Privacidad › Configuración de sitios ›
  Datos almacenados › el sitio › Borrar.

Después, entrar en `/login` y abrir `/aparato/`. Para confirmar que ha llegado:
**Ajustes**, abajo del todo, tiene que poner el commit que desplegaste.

### Si Funnel no sirve y hay prisa: servir en la LAN

**Cuándo.** Cuando el aparato no consigue sincronizar y el fallo es de TLS
—`mbedtls_ssl_handshake returned -0x7280`— y desde el ordenador pasa lo mismo
contra la IP pública del Funnel. Entonces el problema no son los datos del
aparato ni su identidad: la petición se muere en el apretón de manos, antes de
que viaje un solo byte de la aplicación. **El Funnel no está sirviendo**, y eso
no se arregla desde el aparato.

**Qué cambia.** En `nitr0sd.service`, la dirección de escucha:

```
-listen 127.0.0.1:8080   →   -listen 0.0.0.0:8080
```

```sh
sudo systemctl daemon-reload && sudo systemctl restart nitr0sd
curl -sS http://<ip-de-la-pi>:8080/hello   # desde OTRO equipo de la red
```

Y en el aparato, la URL: `http://<ip-de-la-pi>:8080`. **Se cambia desde el
propio aparato**, sin reflashear, en la ventana de tres segundos que se abre
por consola en el arranque en frío.

**No hace falta tocar el firmware.** Comprobado en el código de ESP-IDF, no
supuesto: `esp_http_client` elige el transporte por el esquema de la URL, y el
paquete de certificados que le pasamos solo se aplica a la rama SSL, así que
con `http://` sobra sin estorbar. Y `ajustes.c` no valida el esquema: acepta la
URL tal cual se escriba.

**Lo que se pierde, dicho claro.** Esto deja la consola accesible a cualquiera
que esté en el WiFi, detrás de su login, y **el tráfico de sincronización en
claro**. El sobre con HMAC sigue garantizando que un mensaje es del aparato y
que nadie lo ha tocado por el camino —autenticidad e integridad— pero **no
confidencialidad**: quien esté en la red puede leer las notas. En una red de
casa puede ser un cambio razonable durante un rato; como estado permanente no
lo es. Lo correcto sigue siendo arreglar el Funnel, o poner TLS delante.

> Mientras esto esté puesto, la contraseña del WiFi importa el doble. Y está
> en claro en `XTCache/ota_config.json` de la tarjeta de fábrica (dossier
> F-19), así que conviene haberla cambiado antes.

### «Safari no puede establecer una conexión segura»

Esto **no es la app**: es que no se llega al servidor. El servicio escucha solo
en `127.0.0.1:8080` a propósito, y quien lo expone con TLS es **Funnel**. Si
Funnel no está sirviendo, el nombre `ts.net` resuelve pero el TLS no se
completa, y eso es exactamente lo que dice ese mensaje.

Se apaga solo más de lo que parece: un reinicio de la Pi, una sesión de
Tailscale que caduca.

**Partir el problema en dos**, que es lo primero:

* ¿El ordenador tampoco entra? Entonces es la Pi, y es Funnel.
* ¿El ordenador sí y el móvil no? Entonces es el móvil: casi siempre la app de
  Tailscale instalada ahí, que resuelve el nombre a la IP de la tailnet
  (`100.x`) en vez de a la pública. Apagar Tailscale en el móvil y probar.

Y la prueba que de verdad reproduce lo que ve el aparato: **apagar Tailscale en
el ordenador** y probar desde ahí. Con Tailscale apagado el ordenador es un
cliente de internet cualquiera, igual que el ESP32 y que el reloj del agente.
Si así falla, falla para ellos, y no hay que tocar ningún firmware:

```sh
tailscale down
curl -sS -o /dev/null -w '%{http_code}\n' https://<tu-nombre>.ts.net:8443/v1/agente/salud
tailscale up
```

En la Pi:

```sh
tailscale funnel status     # qué está sirviendo, si es que sirve algo
tailscale funnel --bg 8080  # encenderlo otra vez
curl -sS localhost:8080/hello   # el servidor, por dentro: esto es otra cosa
```

Si `localhost:8080/hello` contesta y desde fuera no se llega, el servidor está
bien y el problema es Funnel. Son dos capas distintas y conviene no mezclarlas.

Desde `c5c778b` el propio despliegue lo comprueba y avisa al terminar, en vez
de decir «hecho» sobre algo a lo que no se puede llegar. Y comprueba también
que la versión que sirve el servicio es la que se acaba de copiar: el servicio
puede reiniciar con el binario de antes y el despliegue no enterarse.
