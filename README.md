# nitr0S

**Un sistema para salir de casa sin el móvil: firmware propio para un lector de tinta electrónica de
bolsillo, y un servidor en una Raspberry Pi que lo mantiene al día.**

La lista de la compra, los recordatorios, el calendario, las notas, los apuntes para repasar y un
libro, en una pantalla que no brilla, no avisa y no tiene nada que deslizar. Escribes con comodidad
desde el ordenador o el teléfono, y lo llevas encima sin depender de la conexión.

<p align="center">
  <img src="capturas/aparato-inicio.png" width="250" alt="La pantalla de inicio: la hora, el tiempo, los recordatorios pendientes y las aplicaciones">
  <img src="capturas/aparato-calendario.png" width="250" alt="El calendario: el mes, con un punto en los días que tienen algo, y debajo lo de hoy">
  <img src="capturas/aparato-compra.png" width="250" alt="La lista de la compra, con lo tachado en negro">
</p>

[Qué hace](#qué-hace) ·
[Qué tiene de particular](#qué-tiene-de-particular) ·
[Cómo funciona](#cómo-funciona) ·
[Probarlo sin el aparato](#probarlo-sin-el-aparato) ·
[Instalarlo](#instalarlo) ·
[Limitaciones](#limitaciones) ·
[Colaborar](#colaborar)

> [!WARNING]
> Esto cambia el firmware de un aparato comercial. Está probado en **una sola unidad** del Xteink X4
> Classic (ESP32-S3) y **no vale para el X4 normal** (ESP32-C3). El proyecto no tiene relación con
> Xteink. El firmware de fábrica se conserva y se puede volver a él, pero lo grabas bajo tu
> responsabilidad.

nitr0S se usa a diario y va por la versión 0.9: funciona entero, pero todavía puede cambiar.

## Qué hace

### En el aparato

Doce aplicaciones, siete botones y ninguna pantalla táctil.

| | |
| --- | --- |
| **Compra** | La lista. Lo que marcas pasa a completados, con cinco segundos para arrepentirte |
| **Recordatorios** | Los de hoy al abrir, y aparte los de los próximos días. Se repiten cada día, semana o mes, y a su hora llenan la pantalla hasta que pulsas algo |
| **Calendario** y **Horario** | El mes de un vistazo, con los eventos y los recordatorios, y el día hora a hora con lo que toca ahora |
| **Test** | Preguntas que se corrigen al contestar o al final, como en un examen. Las que fallas vuelven antes |
| **Tarjetas** | Mazos para repasar: ves el anverso, piensas y das la vuelta |
| **Libros** | Los que subes al panel, y los EPUB que ya tuviera la tarjeta. Con su portada y por donde los dejaste |
| **Noticias** | La edición que le mandes, para leer entera sin conexión |
| **Notas** | Escritas en el panel, a mano en el aparato |
| **Clima** | Ahora, por horas y la semana, con la previsión de AEMET |
| **Pomodoro** | Los minutos en grande |
| **Ajustes** | Temas, wifi, batería, botones, teclado y versión, con lo que trae cada una. Y dos apartados más: **App Store**, que pone y quita las demás aplicaciones, y **Estadísticas**, que dice cuánto lees al día, qué libros has terminado y lo mismo con los test, el Pomodoro y lo demás |

<p align="center">
  <img src="capturas/aparato-tests.png" width="190" alt="Una pregunta de test recién contestada, con una cruz en la elegida y un visto en la buena">
  <img src="capturas/aparato-libros.png" width="190" alt="Una página de un libro">
  <img src="capturas/aparato-horario.png" width="190" alt="El horario de hoy, con lo que toca ahora destacado">
  <img src="capturas/aparato-pomodoro.png" width="190" alt="El Pomodoro contando">
</p>
<p align="center">
  <img src="capturas/aparato-noticias.png" width="190" alt="Las noticias, con la primera en grande">
  <img src="capturas/aparato-clima.png" width="190" alt="El tiempo de hoy, por horas y la semana">
  <img src="capturas/aparato-tarjetas.png" width="190" alt="Una tarjeta de repaso dada la vuelta">
  <img src="capturas/aparato-tienda.png" width="190" alt="La App Store, con las aplicaciones por categorías">
</p>

También eliges qué enseña el inicio, en qué orden van las aplicaciones y qué se queda en la pantalla
al apagarlo. La tinta no gasta por estar quieta, así que apagado puede seguir enseñando la compra.

### Diez temas

No cambian solo la letra: cambian cómo se dibuja cada pantalla. nitr0S, Limpio, Papel, Clásico,
Cupertino, Windows 95, Outer Wilds, Abisal, Vinilo y Alhambra.

<p align="center">
  <img src="capturas/aparato-temas.png" width="100%" alt="La pantalla de inicio en los diez temas">
</p>

### En el panel web

Lo sirve la Raspberry Pi. Desde ahí escribes la compra, los recordatorios, las notas, el calendario y
el horario, publicas preguntas y noticias, ves tus resultados, las estadísticas y la batería, y pones y quitas
aplicaciones. Lleva el mismo tema que el aparato y se maneja igual de bien desde el móvil.

De dónde es el tiempo también se elige ahí: buscas tu municipio y lo pulsas, o activas la ubicación en
*Ajustes* y pasa a ser el de donde estés con el móvil o el ordenador.

Se puede instalar como una aplicación más. En el iPhone, desde Safari: *Compartir › Añadir a pantalla de
inicio*. En Android y en el ordenador, con *Instalar* en el menú de Chrome. En el móvil las filas se
deslizan, a la derecha para completar y a la izquierda para borrar; en el ordenador, `⌘K` o `Ctrl+K`
lleva a cualquier página, busca en todo y apunta cosas.

<p align="center">
  <img src="capturas/consola-inicio.png" width="74%" alt="El inicio del panel web: lo que queda de hoy, la compra y los recordatorios">
  <img src="capturas/consola-movil-inicio.png" width="22%" alt="El mismo inicio en un teléfono">
</p>

<details>
<summary><b>Más capturas</b></summary>
<br>
<p align="center">
  <img src="capturas/consola-calendario.png" width="49%" alt="El calendario en el panel">
  <img src="capturas/consola-horario.png" width="49%" alt="El horario en el panel">
</p>
<p align="center">
  <img src="capturas/consola-recordatorios.png" width="49%" alt="Los recordatorios en el panel">
  <img src="capturas/consola-tienda.png" width="49%" alt="La App Store en el panel">
</p>
<p align="center">
  <img src="capturas/consola-estadisticas.png" width="70%" alt="Las estadísticas en el panel: lo leído, los libros terminados, el Pomodoro y los test">
</p>
<p align="center">
  <img src="capturas/consola-temas.png" width="70%" alt="Los temas en el panel">
</p>
<p align="center">
  <img src="capturas/aparato-widgets.png" width="100%" alt="El inicio con distintos widgets y la pantalla de apagado con distintas cosas">
</p>
<p align="center">
  <img src="capturas/aparato-temas-apps.png" width="100%" alt="Otras aplicaciones vistas en varios temas">
</p>
<p align="center">
  <img src="capturas/aparato-ajustes.png" width="190" alt="Los ajustes del aparato">
  <img src="capturas/aparato-teclado.png" width="190" alt="El teclado, con las palabras que sugiere">
  <img src="capturas/aparato-notas.png" width="190" alt="Una nota abierta">
  <img src="capturas/aparato-bateria.png" width="190" alt="La batería de los últimos días">
</p>
</details>

## Qué tiene de particular

* **Funciona sin conexión.** Los datos están en el aparato. La wifi se enciende para sincronizar y se
  apaga.
* **Se pone al día solo**: al cargarlo, por la mañana aunque esté apagado, y cuando encuentra una
  wifi que conoce, más a menudo si es la de casa. Tú eliges la hora y cada cuánto. Si quieres
  forzarlo, son dos teclas a la vez.
* **Nada se pierde en silencio.** Si cambias lo mismo en los dos sitios, uno gana según de qué se
  trate y el otro queda apuntado en *Conflictos*.
* **Es tuyo de punta a punta.** El servidor está en tu casa y no hay telemetría. Hacia fuera solo se
  pregunta la hora, y el tiempo a [AEMET](https://www.aemet.es).
* **Se escribe con los botones.** Se elige cada letra con el cursor y, mientras, el teclado sugiere
  palabras de un diccionario de casi 33 000: con un par de letras suele bastar.
* **Tu asistente de IA puede tomar el control.** La [API para agentes](diseno/api-del-agente.md) deja que un
  programa tuyo añada recordatorios, eventos o noticias. Cada uno lleva su propio token, todo lo que
  hace queda registrado y se le puede cortar el paso al momento.
* **Las versiones nuevas llegan sin cable**, y las instalas tú cuando quieras. Se puede volver a la
  anterior, y si una no arranca bien, vuelve sola.
* **El firmware de fábrica sigue ahí.** nitr0S ocupa la mitad libre de la memoria y no toca la otra.
* **Se puede desarrollar sin el aparato.** Un simulador de escritorio ejecuta el mismo código y saca
  las mismas pantallas, píxel a píxel. Todas las capturas del aparato de esta página salen de él.

## Cómo funciona

```mermaid
flowchart LR
    A["<b>Aparato</b><br>C, ESP32-S3<br>datos en su memoria"]
    P["<b>Raspberry Pi</b><br>Go y SQLite<br>un solo programa"]
    N["Tu navegador"]
    G["Tus agentes"]
    A <-->|"operaciones firmadas"| P
    P --- N
    G -->|"API con token"| P
```

El aparato y la Pi no se copian los datos: se mandan **los cambios**, y cada lado los fusiona campo a
campo con las mismas reglas. Por eso da igual quién llevara días sin conexión. Las reglas están
escritas dos veces, en C y en Go, y una prueba exige que den el mismo resultado carácter a carácter.

En casa hablan por la red local, con un certificado propio de tu Pi. Fuera, a través de
[Tailscale](https://tailscale.com). En los dos casos, el servidor solo acepta los cambios que vienen
firmados con el secreto de tu aparato.

Dentro del aparato, una aplicación no dibuja: describe qué hay en la pantalla, y el tema decide cómo
se ve. Y hay una sola pieza que puede dormirlo, así que ninguna aplicación puede dejarse la batería
encendida.

El detalle está en [`diseno/`](#documentación).

## Probarlo sin el aparato

Con un ordenador basta.

**Las pantallas.** Hacen falta un compilador de C, `make` y Go 1.24 o posterior:

```sh
git clone https://github.com/aitorTD/nitr0S.git
cd nitr0S/firmware
make sim
mkdir -p /tmp/pantallas
./nitr0sim /tmp/pantallas

cd ../herramientas/pbm2png
go run . -escala 1 /tmp/pantallas/*.pbm
```

En `/tmp/pantallas` quedan las pantallas de muestra de los diez temas, en PNG.

**El panel web**, desde la carpeta del proyecto:

```sh
cd servidor
go run ./cmd/nitr0sd -db /tmp/nitr0s.db -add-user tu-nombre    # te pide una contraseña de doce o más
go run ./cmd/nitr0sd -db /tmp/nitr0s.db
```

Ábrelo en <http://127.0.0.1:8080>.

## Instalarlo

### Qué hace falta

* Un **Xteink X4 Classic** (ESP32-S3), su cable y una tarjeta microSD para los libros, los tests y
  las noticias.
* Una **Raspberry Pi** con Raspberry Pi OS. Está probado en una Pi 3 con el sistema de 64 bits.
* Un ordenador con **Go 1.24** y, para grabar el aparato, **ESP-IDF 6.1**. Grabar se hace desde macOS o
  Linux; el servidor se puede desplegar también desde Windows.
* Una cuenta de [Tailscale](https://tailscale.com), si quieres sincronizar fuera de casa.

### 1. El servidor

```sh
./despliegue/desplegar.sh usuario@nitr0s.local
```

Compila en tu ordenador, lo copia a la Pi y lo deja como servicio. Para actualizar, el mismo comando.

* ¿Pi sin estrenar? [De la tarjeta en blanco al panel abierto](despliegue/primera-vez.md), paso a paso.
* ¿Ya tienes una? [Desplegar, crear tu usuario y abrirlo fuera de casa](despliegue/README.md).

### 2. El aparato

Sigue **[la guía para grabarlo](firmware/esp32/README.md)** entera y en orden. En resumen:

```sh
herramientas/aparato.sh respaldo         # una copia de lo que trae, antes de nada
herramientas/aparato.sh nitr0s           # compila y graba en la mitad libre
python3 herramientas/aprovisionar.py usuario@nitr0s.local --device-id 1 --puerto <puerto>
```

Los libros se suben en el panel, en *Libros* (`.epub` o `.txt`), y el aparato los descarga en la
tarjeta microSD al sincronizar; caben 300. También lee los que haya en `Pushed Books`, la carpeta del firmware de
fábrica, y ahí no escribe ni borra nada. En el panel salen todos, con lo que llevas leído de cada uno.

### 3. Después

```sh
herramientas/aparato.sh publicar usuario@nitr0s.local      # una versión nueva, sin cable
./despliegue/copia.sh --cada-dia usuario@nitr0s.local      # una copia de seguridad al día, en un Mac
herramientas/aparato.sh fabrica                            # volver al firmware de fábrica
```

La versión publicada aparece en *Ajustes › Versión* la próxima vez que el aparato sincroniza.

## Limitaciones

* **Solo está en español**, el aparato y el panel.
* **El tiempo es de un solo municipio, y de España**, que es lo que cubre AEMET. Por horas llega hasta
  mañana; el resto de la semana va por días.
* **Es para una persona y un aparato.** No hay cuentas separadas ni listas compartidas.
* **Las noticias no se buscan solas.** Las escribes en el panel o las manda un agente.
* **No avisa.** No suena ni vibra: enseña lo que toca cuando lo miras.
* **La tinta es lenta.** Cambiar de pantalla lleva algo más de medio segundo.
* **Libros en EPUB o en texto**, sin protección anticopia. De un EPUB se leen el texto y la portada.
* **El secreto y las claves wifi están sin cifrar en la memoria del aparato.** Quien lo tenga en la mano
  y sepa leerla puede sacarlos. [Qué hacer si lo pierdes](despliegue/README.md#si-pierdes-el-aparato).
* **Un apagón en plena actualización** deja el aparato en el firmware de fábrica, y hay que volver a
  grabar nitr0S con el cable. Son unos segundos, y siempre los empiezas tú.

## Qué hay en el repositorio

| Carpeta | Qué es |
| --- | --- |
| [`firmware/`](firmware/README.md) | El núcleo y las aplicaciones en C, el simulador y las pruebas |
| [`firmware/esp32/`](firmware/esp32/README.md) | Lo propio del aparato, y cómo grabarlo |
| [`servidor/`](servidor/README.md) | El servidor y el panel web, en Go |
| [`despliegue/`](despliegue/README.md) | Instalar en la Pi, abrirlo fuera de casa y copias de seguridad |
| [`web/`](web/README.md) | La página del proyecto, con el firmware corriendo en el navegador |
| `herramientas/` | Grabar, dar de alta, publicar, y generar letras y capturas |
| `diseno/` | Las decisiones, con su porqué y lo que se midió |
| `disenos/` | Las láminas con las que se diseñaron los temas |

### Documentación

* [Qué hace cada aplicación](diseno/las-ocho-apps.md) y
  [la línea de diseño](diseno/linea-de-diseno.md), con los temas
* [Los botones](diseno/botones-del-aparato.md) y [el teclado](diseno/teclado-en-el-aparato.md)
* [La sincronización](diseno/registro-de-operaciones-y-sincronizacion.md) y
  [los repasos](diseno/registro-de-repasos-y-planificador.md)
* [La API para agentes](diseno/api-del-agente.md)
* [El hardware, medido](diseno/dossier-hardware.md), y
  [por qué la tinta deja fantasmas](diseno/fantasmas-y-refresco.md)
* [El documento con el que empezó todo](concepts_brief.md), que ya es historia

## Colaborar

Los avisos y los cambios son bienvenidos en
[Issues](https://github.com/aitorTD/nitr0S/issues) y en pull requests. Si tienes un X4 Classic,
contar si te funciona ya ayuda mucho. Para un error, di la versión, qué hiciste y qué salió en la
pantalla.

Antes de mandar un cambio:

```sh
cd firmware && make          # simulador, núcleo, botones, libros y la fusión cruzada
make e2e                     # el panel, el servidor y el aparato, hablando de verdad
cd ../servidor && go vet ./... && go test ./...
```

* El código, los comentarios y los commits van en español.
* El núcleo es C11 sin bibliotecas de fuera, y el servidor, Go sin cgo.
* Para una aplicación nueva, sigue
  [estos pasos](firmware/README.md#añadir-una-app).
* **No subas** el firmware del fabricante, tu copia de la flash, certificados ni direcciones de tu red.

## Licencia

[MIT](LICENSE). Las tipografías son de sus autores (OFL 1.1), las palabras que sugiere el teclado van con
CC BY-SA 4.0 y los datos de los municipios, con CC BY 4.0: el inventario está en
[TERCEROS.md](TERCEROS.md). Los temas que recuerdan a Windows 95, a
Apple o a Outer Wilds imitan un estilo y no llevan material suyo; las marcas son de sus dueños.
