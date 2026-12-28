# El servidor en una Raspberry Pi

Probado en una **Raspberry Pi 3 con Raspberry Pi OS Lite de 64 bits**. También se compila para las
de 32.

> **¿Tarjeta en blanco?** Empieza por [primera-vez.md](primera-vez.md): de grabar la tarjeta a tener
> el panel abierto, con una comprobación en cada paso.

## 1. Desplegar

Hacen falta Go 1.24 en tu ordenador y entrar por SSH en la Pi con un usuario que pueda usar `sudo`.
Desde la raíz del repositorio:

```sh
./despliegue/desplegar.sh usuario@nitr0s.local      # macOS o Linux
```

```powershell
.\despliegue\desplegar.ps1 usuario@nitr0s.local     # Windows
```

Mira qué Pi es, compila para ella, copia el programa (unos 14 MB, sin nada más que instalar) y lo
deja como servicio. **Para actualizar, el mismo comando.** Al terminar comprueba que la versión que
responde es la que acaba de copiar.

## 2. Crear tu usuario

En la Pi:

```sh
sudo -u nitr0s nitr0sd -db /var/lib/nitr0s/nitr0s.db -add-user <usuario>
```

Pide la contraseña por la entrada estándar, así que no queda en el historial. Doce caracteres como
mínimo. Con el mismo nombre se cambia, y cambiarla cierra las sesiones abiertas.

En el panel, *Ajustes › Seguridad* activa la **verificación en dos pasos** con cualquier app de
autenticación, y enseña qué sesiones hay abiertas y quién ha entrado. Al activarla da diez códigos de
recuperación, que valen una vez cada uno: guárdalos fuera del teléfono. Si pierdes las dos cosas, se
quita desde la Pi:

```sh
sudo -u nitr0s nitr0sd -db /var/lib/nitr0s/nitr0s.db -quitar-dos-pasos <usuario>
```

## 3. Abrirlo con Tailscale

El servicio no está en internet: quien lo publica, con su certificado, es
[Tailscale](https://tailscale.com). Hay dos puertas y conviene no mezclarlas:

| Puerta | Qué se ve | Quién llega |
| --- | --- | --- |
| **443** | El panel | Solo tus dispositivos con Tailscale, o todo internet si tú lo abres |
| **8443** | Las rutas del aparato y de los agentes, y nada más | Todo internet |

La segunda tiene que ser pública: ni el aparato ni un asistente de fuera pueden entrar en tu red de
Tailscale.

```sh
sudo tailscale serve  --bg 8080
sudo tailscale funnel --bg --https=8443 --set-path=/v1/sync/ops    http://127.0.0.1:8080/v1/sync/ops
sudo tailscale funnel --bg --https=8443 --set-path=/v1/sync/events http://127.0.0.1:8080/v1/sync/events
sudo tailscale funnel --bg --https=8443 --set-path=/v1/content     http://127.0.0.1:8080/v1/content
sudo tailscale funnel --bg --https=8443 --set-path=/v1/agente      http://127.0.0.1:8080/v1/agente
tailscale funnel status
```

El panel queda en `https://<tu-nombre>.ts.net`, y la dirección para el aparato y los agentes es
`https://<tu-nombre>.ts.net:8443`. Si no usas agentes, sáltate la última ruta.

* **La ruta va también en el destino.** Tailscale quita el punto de montaje antes de reenviar: sin
  repetirla, desde fuera todo da 404
  ([tailscale#12413](https://github.com/tailscale/tailscale/issues/12413)).
* **`--https=8443` no se puede quitar.** Sin él se publica en el 443, que es el del panel.

### Qué protege cada ruta pública

* `/v1/sync/…` comprueba la firma con el secreto de ese aparato antes de mirar nada más, y no
  acepta dos veces el mismo sobre.
* `/v1/agente` pide un token, que se crea y se revoca en *Ajustes* del panel.
* `/v1/content/<hash>` **no lleva firma**. Son los bancos de preguntas, las noticias y las versiones
  del aparato, y para pedir algo hay que saber su SHA-256. No pongas ahí nada secreto.

### Entrar en el panel sin Tailscale

```sh
sudo tailscale funnel --bg 8080     # lo abre a internet
sudo tailscale serve  --bg 8080     # lo vuelve a cerrar: la misma dirección, solo tus dispositivos
```

**Antes de abrirlo, activa la verificación en dos pasos** ([paso 2](#2-crear-tu-usuario)). A los cinco
fallos hay que esperar un cuarto de hora, y si se juntan cuarenta se cierra una hora para internet; en
casa y con Tailscale se sigue entrando. Con los códigos, diez fallos al día desde internet.

## 4. Dar de alta el aparato

Se hace por el cable, desde tu ordenador. Los pasos están en
[nitr0S en el aparato](../firmware/esp32/README.md#grabarlo). De la Pi necesita dos cosas: el
certificado, que `instalar.sh` deja en `/etc/nitr0s/ca.crt`, y `nitr0s-alta`, que crea el secreto.

En casa el aparato habla directamente con la Pi por el puerto 9443, sin salir a internet. Si la Pi
cambia de dirección, el certificado deja de valer para la nueva: resérvale una fija en el router.

### Si pierdes el aparato

En la Pi, con su número (`1` si seguiste la guía):

```sh
sudo -u nitr0s nitr0sd -db /var/lib/nitr0s/nitr0s.db -baja 1
```

Deja de poder sincronizar en el acto. Cambia también la clave de tu wifi, que la lleva guardada sin
cifrar. Si lo recuperas, dalo de alta otra vez. Un alta nueva retira el secreto de antes en cuanto el
aparato usa el suyo.

## Qué queda instalado

* El servicio `nitr0sd`, con su propio usuario y sin ningún permiso especial. Solo puede escribir en
  `/var/lib/nitr0s`, no ve los demás procesos y no puede pasar de 256 MB. Si falla, se reinicia.
* Escucha en `127.0.0.1:8080` y, con su propio certificado, en `0.0.0.0:9443`. Las claves no
  salen de la Pi, y la de la CA solo la puede leer root.
* Tres comandos que quien desplegó puede usar sin contraseña: `nitr0s-alta` (dar de alta un
  aparato), `nitr0s-copia` (una copia sin secretos) y `nitr0s-firmware` (publicar una versión). Para
  quitarlos, borra `/etc/sudoers.d/nitr0s-*`.

## El esquema de la base se pone al día solo

Al abrir la base, el servicio compara la forma que tiene la base con la que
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
respuestas. Desde un Mac:

```sh
./despliegue/copia.sh --cada-dia usuario@pi    # una ahora, y luego una al día
./despliegue/copia.sh usuario@pi               # solo una, ahora
./despliegue/copia.sh --quitar                 # deja de hacerlas; no borra ninguna
```

Quedan en `~/nitr0S-copias`: las 30 últimas y la primera de cada mes. Si el Mac no llega
a la Pi, lo vuelve a intentar cada tres horas, y a la semana sin una copia buena sale un
aviso.

**No llevan los libros**, que son lo que más pesa y tienes el fichero del que salieron. Al restaurar,
vuelve a subirlos.

**No llevan secretos.** Ni los de los aparatos, ni la contraseña de la consola, ni la
verificación en dos pasos, ni los tokens, ni las claves de los certificados, que no salen de la Pi.
Por eso restaurar acaba con un alta.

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

3. Crea el usuario del panel, activa la verificación en dos pasos y crea los tokens que uses.
4. El aparato, por cable: la Pi nueva tiene otro certificado, así que hay que copiar su
   `ca.crt` al firmware, grabar y darlo de alta con `herramientas/aprovisionar.py`. Los pasos,
   en [su documento](../firmware/esp32/README.md).

La copia lleva los contadores adelantados, así que el aparato no toma por repetido lo
que la Pi escriba a partir de ahí. Las respuestas de los tests que falten las vuelve a subir él al
sincronizar. **Lo demás que subiera entre la copia y la avería sigue en el aparato, pero no vuelve a
subir solo** hasta que se cambie.

## Si algo no va

```sh
journalctl -u nitr0sd -n 50        # qué dice el servicio
curl -sS localhost:8080/hello      # ¿contesta por dentro?
tailscale funnel status            # ¿está publicado?
```

Si contesta por dentro y no desde fuera, el servidor está bien y el problema es Tailscale. A veces
se apaga solo, por un reinicio o una sesión que caduca.

| Qué pasa | Qué es |
| --- | --- |
| «Safari no puede establecer una conexión segura» | No hay nada publicado en el 443, o tienes Tailscale apagado en el teléfono |
| Lo mismo, con Tailscale encendido | La Retransmisión privada de iCloud. *Ajustes › Wi-Fi › (i) › Limitar seguimiento de la dirección IP*, apagado |
| El panel va y el aparato no sincroniza fuera de casa | Falta alguna ruta del 8443, o su dirección no lleva `:8443` |
| El aparato dice «no autorizado» | El servidor no conoce su secreto: `herramientas/aprovisionar.py` le pone otro |

Para ver lo mismo que ve el aparato, apaga Tailscale en tu ordenador y prueba. Un 401 es buena señal:
ha llegado y pide el token.

```sh
curl -sS -o /dev/null -w '%{http_code}\n' https://<tu-nombre>.ts.net:8443/v1/agente/salud
```
