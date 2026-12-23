# nitr0S

**Firmware propio para un lector de tinta electrónica de bolsillo, y el servidor que lo mantiene al día.**

El objetivo es concreto y poco ambicioso: **dejar el móvil en el coche** y seguir llevando encima la lista de la compra, los recordatorios y los tests de la carrera. Un aparato que se enciende, dice lo que tiene que decir y se vuelve a dormir.

<p align="center">
  <img src="capturas/aparato-inicio.png" width="300" alt="Pantalla de inicio en el panel de tinta electrónica: la hora, los recordatorios pendientes y las apps en una rejilla">
</p>

<p align="center"><em>El panel, de 480×800 a 1 bit. No es una maqueta: lo pinta el mismo C que corre en el aparato.</em></p>

---

## Estado

**Funciona en el aparato, y va camino de la 1.0.** Se construyó al revés a propósito: primero el formato de sincronización, el servidor, la fusión de datos y un simulador de escritorio; después el hardware. Cuando llegó la caja, portar fue medir contra software ya probado.

| Parte | Dónde corre | Estado |
| --- | --- | --- |
| Núcleo (C) | el aparato y un simulador de escritorio | **funciona** |
| Servidor y consola (Go) | Raspberry Pi 3 | **funciona, desplegado** |
| API para agentes | la misma Pi | **funciona** |
| Firmware en el ESP32-S3 | Xteink X4 Classic | **funciona** |

---

## Las dos caras de lo mismo

### El aparato

Botones físicos, sin táctil, 480×800 a un bit. La interfaz no se dibuja: se **describe**. Cada pantalla es un árbol de nodos —pantalla, lista, fila, barra, acción, estado vacío…— y un renderizador en C lo convierte en píxeles. Las apps no saben de letras ni de cajas, y por eso cambiar de tema es cambiar una tabla.

<p align="center">
  <img src="capturas/aparato-calendario.png" width="235" alt="El calendario: el mes con un punto en los días que tienen algo, y lo de hoy debajo">
  <img src="capturas/aparato-horario.png" width="235" alt="El horario de hoy: qué toca ahora, qué viene después y el día hora a hora">
  <img src="capturas/aparato-compra.png" width="235" alt="Lista de la compra en el aparato">
</p>
<p align="center">
  <img src="capturas/aparato-tests.png" width="235" alt="Una pregunta de test, corregida al contestarla">
  <img src="capturas/aparato-libros.png" width="235" alt="Leyendo un libro EPUB">
  <img src="capturas/aparato-clima.png" width="235" alt="El tiempo: hoy, por horas y la semana">
</p>
<p align="center">
  <img src="capturas/aparato-noticias.png" width="235" alt="Las noticias, con la primera en grande y las demás con su entradilla">
  <img src="capturas/aparato-pomodoro.png" width="235" alt="Pomodoro contando">
  <img src="capturas/aparato-bateria.png" width="235" alt="La batería de los últimos días y lo que queda">
</p>
<p align="center">
  <img src="capturas/aparato-tienda.png" width="235" alt="La App Store: las apps por categorías, cada una con su botón de obtener o abrir">
  <img src="capturas/aparato-tarjetas.png" width="235" alt="Una tarjeta de estudio dada la vuelta: la pregunta arriba y la respuesta debajo">
  <img src="capturas/aparato-notas.png" width="235" alt="Una nota abierta">
</p>
<p align="center">
  <img src="capturas/aparato-ajustes.png" width="200" alt="Los ajustes: cada fila con su icono y cómo está">
  <img src="capturas/aparato-teclado.png" width="200" alt="El teclado rápido: las opciones del diccionario y, en la barra, las letras de cada tecla">
  <img src="capturas/aparato-vacia.png" width="200" alt="Estado vacío: dice qué falta y qué hacer">
  <img src="capturas/aparato-error.png" width="200" alt="Pantalla de error con código, frase humana y qué hacer">
</p>

Las apps se ponen y se quitan en su **App Store**. Vienen todas dentro del firmware, así que obtener una es al momento y sin wifi, y quitarla no borra sus datos.

En *Ajustes › Pantalla* se elige qué enseña el inicio y qué se queda puesto al apagarlo —la compra, el horario, los recordatorios, el calendario o el tiempo—, que llenan el sitio que haya, en qué orden van las aplicaciones, y uno de sus **siete temas**: Nitro, Limpio, Papel, Clásico, Cupertino, Windows 95 y Outer Wilds.

<p align="center">
  <img src="capturas/aparato-widgets.png" width="100%" alt="El inicio con el horario solo y con el horario y la compra, y la pantalla de apagado con el tiempo solo y con tres cosas">
</p>

<p align="center">
  <img src="capturas/aparato-temas.png" width="100%" alt="La pantalla de inicio en los siete temas: Nitro, Limpio, Papel, Clásico, Cupertino, Windows 95 y Outer Wilds">
</p>

El tema viste también las apps y la pantalla de apagado. Lo que no cambia es dónde está cada cosa.

<p align="center">
  <img src="capturas/aparato-temas-apps.png" width="100%" alt="El calendario, el Pomodoro y la pantalla de apagado en los siete temas">
</p>

Se conecta solo a las redes que conoce: al llegar a casa se pone al día en menos de media hora sin tocar nada, y apaga la radio al acabar. También al enchufarlo, cada mañana a las siete y cuando se le pide. Sin red sigue funcionando entero: lo que se escribe se guarda en él y sube después.

Las dos últimas no son de relleno. Un **estado vacío** dice qué falta *y* qué hacer; una **pantalla de error** lleva código, frase en castellano y salida. Están en el mismo guion de capturas que las pantallas normales, porque son pantallas normales: se ven tanto como las otras y se cuidan igual.

### La consola

Donde se escribe. Es la única parte con teclado, así que es la que crea artículos y recordatorios, lleva el calendario y el horario, escribe y corrige las preguntas de los tests y da de alta a los escritores de fuera. En el inicio está lo que queda de hoy, venga del calendario, del horario o de un recordatorio, y desde ahí mismo se marca y se añade.

<p align="center">
  <img src="capturas/consola-inicio.png" width="95%" alt="El inicio de la consola: qué le falta al aparato, lo que queda de hoy por horas y la compra">
</p>

<p align="center">
  <img src="capturas/consola-compra.png" width="47%" alt="Lista de la compra en la consola web">
  <img src="capturas/consola-calendario.png" width="47%" alt="El calendario en la consola">
  <img src="capturas/consola-horario.png" width="47%" alt="La semana en la consola, con lo que se repite y lo de cada día">
  <img src="capturas/consola-recordatorios.png" width="47%" alt="Recordatorios en la consola, uno de ellos escrito por un agente">
</p>

<p align="center">
  <img src="capturas/consola-movil-inicio.png" width="235" alt="La portada de la consola en el teléfono: qué le falta al aparato, la compra y los recordatorios">
</p>

Se abre también desde el teléfono, con el navegador. Marcar o añadir algo no recarga la página. Si está abierta se pone al día sola en cuanto el aparato sincroniza, un agente escribe o se cambia algo desde otro sitio, salvo que haya algo a medio escribir: entonces espera. Si no hay guiones sigue funcionando con formularios de siempre. La hoja de estilo, el guion y las letras los sirve la propia Pi.

Lleva puesto el tema del aparato, y se cambia en cualquiera de los dos: Limpio, Papel, Clásico, Cupertino, Windows 95 y Outer Wilds, además de Nitro, que es el de arriba.

<p align="center">
  <img src="capturas/consola-temas.png" width="95%" alt="El inicio de la consola en los otros seis temas: Limpio, Papel, Clásico, Cupertino, Windows 95 y Outer Wilds">
</p>

Y tiene la misma App Store que el aparato: lo que se obtiene o se quita aquí cambia allí al sincronizar.

<p align="center">
  <img src="capturas/consola-tienda.png" width="80%" alt="La App Store en la consola, con las aplicaciones por categorías y su botón de Obtener o Quitar">
</p>

Fíjate en el último recordatorio, *«de un agente»*: lo escribió un asistente externo por la API, y se sabe suyo. Y en *«sin entregar»*: lo que se cambia aquí llega al Xteink en la próxima sincronización, no antes. La consola nunca finge que algo ya ha pasado.

---

## Cómo se sincroniza

Esta es la parte que decide si un aparato de listas se gana la confianza o se convierte en una lista encantada donde la leche resucita.

**No se sincronizan filas: se sincronizan operaciones.** Cada lado —aparato, servidor, consola, agente— escribe en un registro de operaciones (`crear`, `poner campo`, `borrar`) selladas con autor y reloj lógico. La fusión es **por campo**, y el borrado **es un valor**, no una ausencia: así hay algo que comparar.

De ahí salen tres reglas que se notan al usarlo:

- **Crear nunca es un conflicto.** Si el otro lado no lo había visto nunca, entra. Esta línea sola es la que salva lo que escribe el agente.
- **La propiedad se declara por tipo de dato.** Los bancos de preguntas son del servidor; los resultados de test, del aparato; la compra y los recordatorios son compartidos y, en un empate, manda el aparato. Porque *«está hecho»* quiere autoridad del aparato y *«se llama así»* quiere autoridad de la consola, que es la que tiene teclado.
- **Nunca se descarta en silencio una escritura perdedora.** La que pierde se guarda en un registro de conflictos y la consola lo enseña. Una sincronización que se come cosas calladamente parece, simplemente, rota.

Y hay **tres clases de sincronización, no una**: contenido que se reemplaza entero y se direcciona por hash (bancos de preguntas), ítems que se fusionan (compra, recordatorios) y eventos que solo se añaden (intentos de test). Diseñar una sola para las tres falla en las tres direcciones.

> El mismo juego de operaciones se aplica en el núcleo en C y en el servidor en Go, y hay una prueba cruzada que comprueba que **los dos llegan al mismo estado** — y que un corte a mitad de fichero deja siempre un prefijo válido.

---

## Una versión nueva, sin cable

`herramientas/aparato.sh publicar usuario@pi` compila el firmware y lo deja en la Pi. El aparato se lo baja solo —al enchufarlo, por la mañana o sincronizando a mano— y avisa en *Ajustes > Versión*, donde se pone o se vuelve a la anterior. Nunca se pone sola.

El anuncio llega dentro de la sincronización firmada y lleva el hash de la imagen; lo que no coincida se tira. El firmware de fábrica no se toca: las tres copias de nitr0S (la puesta, la que espera y la anterior) viven en la otra ranura. Si la nueva se reinicia tres veces sin aguantar en pie, al cuarto arranque vuelve la de antes.

---

## Los escritores de fuera

Un asistente externo —en este caso, el que el autor ya usa desde el reloj— puede escribir por HTTP con un token. No es un parche: tiene su **propio identificador de autor**, así que lo que escriba se sabrá suyo dentro de un año, y la consola tiene una pantalla de auditoría que enseña qué ha escrito y qué fue de ello.

<p align="center">
  <img src="capturas/consola-auditoria.png" width="80%" alt="Auditoría: qué ha escrito cada agente, cuándo, y si alguna de sus escrituras perdió un conflicto">
</p>

Todos los tokens pueden lo mismo: leer, añadir, editar y borrar, en todas las apps. Hubo un selector de permisos y se quitó — no era una decisión, era un trámite con una respuesta casi siempre igual. El mecanismo sigue debajo por si algún día hace falta un token corto.

Documentación completa: [`diseno/api-del-agente.md`](diseno/api-del-agente.md).

---

## Probarlo sin tener el aparato

Todo esto funciona hoy, en un portátil.

```sh
# El núcleo en C: pruebas y capturas del panel real (PBM de 480×800 a 1 bit)
cd firmware && make todo

# Las pantallas sueltas en ./*.pbm, y un guion de navegación completo
./nitr0sim . && ./nitr0sim . -guion

# Para mirarlas
cd ../herramientas/pbm2png && go run . -escala 2 ../../firmware/*.pbm
```

```sh
# El servidor y la consola
cd servidor && go test ./...
go run ./cmd/nitr0sd -db /tmp/nitr0s.db -add-user tu-nombre
go run ./cmd/nitr0sd -db /tmp/nitr0s.db -listen 127.0.0.1:8080
```

La consola queda en `http://127.0.0.1:8080`.

Para desplegarlo en una Raspberry Pi hay un guion que detecta su arquitectura, compila lo que toca y lo instala: [`despliegue/README.md`](despliegue/README.md).

---

## El repositorio

| | |
| --- | --- |
| [`concepts_brief.md`](concepts_brief.md) | El documento que manda. Concepto, riesgos y decisiones, revisado antes de escribir código. |
| `firmware/nucleo/` | El núcleo en C: árbol de vista, renderizador, fuentes, fusión, sincronización, árbitro de sueño. Sin dependencias. |
| `firmware/apps/` | Las apps de la pantalla principal. |
| `firmware/sim/` | Simulador de escritorio: el mismo núcleo, sacado a PBM. |
| `firmware/esp32/` | Lo que es del aparato: panel, botones, reloj, batería, wifi, tarjeta, sueño. |
| `servidor/` | Servidor de sincronización, consola web y API de agentes (Go, sin cgo). |
| `diseno/` | Los documentos de diseño: formato de operaciones, API del agente, planificador de repasos, las apps, y el **dossier de hardware** con lo medido en la unidad. |
| `despliegue/` | Guiones y servicio systemd para la Pi. |
| `herramientas/` | Generador de fuentes de mapa de bits y conversor de PBM a PNG. |

### Qué se comprueba

```
71347  comprobaciones del núcleo (vista, fusión, almacén, sobres, tipografía, apps)
19408  comprobaciones del árbitro de sueño
7901   comprobaciones de panel, reloj, botones, portadas y EPUB
       prueba cruzada C ↔ Go: convergen al mismo estado, y es idempotente
       make e2e: consola → servidor → aparato → servidor → consola
       go test: los paquetes del servidor
```

---

## Algunas decisiones, y por qué

**Sin Lua, sin generador de CRUD.** Eran las dos piezas que más complejidad inventaban para un proyecto de un autor con cuatro pantallas de lista. Se cayeron en la revisión del concepto, antes de escribir una línea.

**El árbitro de sueño es el único código que puede dormir el aparato.** Los subsistemas piden cerrojos de vigilia con nombre, dueño y caducidad; al expirar, el árbitro los libera por la fuerza, anota quién fue y duerme igual. Eso convierte *«alguien se acuerda de dormir»* —indemostrable— en *«se duerme salvo que alguien lo impida, de forma identificable y acotada»* — demostrable, y con 19 408 comprobaciones detrás.

**Nada se inventa en pantalla.** Si no hay lectura de batería, no hay medidor. Si el servicio del tiempo no contesta, pone `--` y no un número verosímil.

---

## Lo que falta

Dicho en claro, porque un README que solo enseña lo que funciona es un folleto:

- **Unos días de uso seguido.** La estimación de batería, la sincronización de las siete y las respuestas de los tests están probadas con pruebas automáticas, todavía no en la vida diaria.
- **La repetición espaciada es una primera versión.** El aparato decide qué pregunta toca cada día (SM-2), probado con días simulados. Falta ver si acierta con semanas de estudio de verdad, y que editar una pregunta reinicie su progreso.
- **Más actualizaciones sin cable.** La primera de verdad se hizo el 23-12-2026: veinte segundos de descarga y seis de copia. La vuelta atrás automática solo está probada con pruebas, no en el aparato. Si se va la luz durante la copia, arranca el firmware de fábrica y hace falta el cable.

---

## Licencia

**MIT** — [`LICENSE`](LICENSE). Cógelo, úsalo, cámbialo y véndelo si quieres;
lo único que pide es que el aviso de copyright viaje con el código.

Con una salvedad que merece una línea y no una nota al pie: **el MIT cubre el
código del autor, no lo que el repositorio lleva de otros.** Las tipografías
del móvil son OFL y las de mapa de bits del aparato derivan de JetBrains Mono,
que también es OFL, así que mantienen sus propios términos. El inventario, con qué es cada cosa y qué
obliga, está en [`TERCEROS.md`](TERCEROS.md).

Ahí está también lo que todavía no ha entrado y no podrá ser MIT: las tablas
de forma de onda del panel están extraídas del firmware de fábrica por
ingeniería inversa, y nadie tiene derechos que ceder sobre ellas. Por eso el
código prestado tiene sitio asignado —la capa de abstracción de hardware— desde
antes de existir: para que esa cuestión esté acotada en vez de repartida por
todo el árbol.

---

<sub>Proyecto personal de aitorTD. Un solo desarrollador, sin plazo y con presupuesto recurrente cero.</sub>
