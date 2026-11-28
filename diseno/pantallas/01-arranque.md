# Pantalla 01 — Arranque

**Estado: diseño cerrado, sin aplicar.** Del boceto del 28-11-2026, con las
dos decisiones del autor de ese mismo día: **el logo es `nitr0S`, con cero**, y
**la línea de aviso entra**. Sigue **sin aplicarse a nada**: no toca el
firmware, ni la app del móvil, ni las maquetas.

Las imágenes están renderizadas con las tipografías reales, a la resolución
real del panel y umbralizadas a un bit, que es lo que hace el e-ink: son lo
que se verá, no una idea de lo que se vería.

---

Para regenerarlas: `python3 render.py` desde esta carpeta, con las tres
tipografías descargadas de Google Fonts (familias `Geist Pixel`, `Cantata One`
y `Michroma`). No se versionan los `.ttf`: son 960 KB y se bajan en un
segundo.

## Lo que dice el boceto

* Pantalla entera en **negro**.
* Letras en **blanco**.
* Fuente del logo: **Geist Pixel**.

## Tipografías generales (del mismo boceto)

| Uso | Familia | Licencia |
| --- | --- | --- |
| Logo nitr0S | **Geist Pixel** | OFL |
| Títulos y textos secundarios | **Michroma** | OFL |
| Resto de textos | **Cantata One** | OFL |

Las tres están en Google Fonts y las tres son **OFL**, comprobado en los
`METADATA.pb` del repositorio de Google Fonts. La OFL permite empotrarlas y
redistribuirlas, incluso dentro de un binario, con una condición que aquí sí
aplica: **no venderlas por separado** y **no usar los nombres reservados en
una versión modificada**. El aparato no embarca la fuente sino un mapa de bits
generado a partir de ella, que es obra derivada: hay que conservar el aviso de
copyright y la licencia junto a los ficheros generados, como ya se hace en
`firmware/nucleo/fuente_*.c`.

---

## El aparato (480 × 800, 1 bit)

![Arranque](arranque-aparato.png)

| Elemento | Valor |
| --- | --- |
| Fondo | negro, los 480 × 800 píxeles |
| Logo | `nitr0S` en Geist Pixel, blanco |
| Tamaño del logo | **112 px** (1,3 mm por punto a 217 PPI) |
| Ancho que ocupa | 336 px — el 70 % del panel, 72 px libres a cada lado |
| Centro óptico | **46 %** del alto (y ≈ 368), no el centro geométrico |
| Línea de aviso | Michroma 20 px, blanca, centrada, base en y = 742 |

### Por qué 112 px

Es una medición, no un gusto. A 96 px el logo ocupa el 60 % del ancho y se
queda pequeño para una pantalla que no tiene nada más; a 128 px deja solo
48 px de margen y se siente apretado. A 112 px los puntos de la matriz caen
enteros y el conjunto se lee como una pantalla encendida.

![Tamaños](arranque-tamanos.png)

### Geist Pixel es matricial, y eso decide el logo

No es una fuente «de píxel» en el sentido de bloques macizos: sus trazos son
**puntos cuadrados separados**. En positivo (negro sobre blanco) y a tamaño
grande se ve como un contorno punteado. **En negativo —blanco sobre negro, que
es justo lo que pide el boceto— los puntos se cierran y forman un trazo
sólido.** Dicho de otro modo: esta fuente está pensada para lo que aquí se va a
hacer con ella, y se vería peor al revés.

Efecto secundario, aceptado a sabiendas: **el cero sale barrado**, así que el
logo se lee `nitrØS`. El nombre es `nitr0S` con cero —como en todo el
proyecto— y en esta tipografía el cero se dibuja así.

---

## La línea de aviso

![Con aviso](arranque-aparato-aviso.png)

El arranque puede tardar, y el §13 del brief dice que ninguna pantalla puede
dejarte sin saber qué pasa. Así que la pantalla **reserva una línea abajo**,
normalmente vacía: en el arranque normal no se ve nada y queda exactamente la
del boceto.

### Qué puede decir, y qué no

La línea dice **qué está pasando**, nunca un error. Un error necesita código,
frase humana y **qué hacer**, y eso no cabe en una línea: para eso está la
pantalla de error, que ya existe y ya exige las tres cosas. Si algo falla, el
arranque entrega a esa pantalla; no intenta resumirlo aquí.

El conjunto es **cerrado**:

| | |
| --- | --- |
| *(vacía)* | arranque normal |
| `LEYENDO LA TARJETA` | el paso lento, el único que se nota |
| `APROVISIONANDO` | primera vez: se está importando `provision.json` |
| `INSTALANDO` | se está instalando o actualizando una app desde la tarjeta |

![Avisos](arranque-avisos.png)

Cerrado **a propósito**, y aquí está lo bueno: siendo cuatro, cada uno puede
ir **pre-renderizado en flash** como una tira de 480 × 28, igual que el fondo.
Entonces el arranque puede decir qué está haciendo **sin tener levantado el
renderizador de texto**, que es justo el momento en que todavía no lo está.
Un conjunto abierto obligaría a lo contrario.

Medido sobre los 456 px útiles: a 20 px en Michroma y en mayúsculas caben unos
**24 caracteres**. Los cuatro mensajes entran con holgura — el más largo,
`LEYENDO LA TARJETA`, mide 315 px.

---

## Variante descartada

### Con regla bajo el logo

![Con regla](arranque-aparato-regla.png)

Una regla blanca del ancho del logo. Añade un punto de apoyo y hace el
conjunto menos flotante. **No la recomiendo**: el boceto no la pide y en un
arranque la limpieza vale más.

---

## El móvil

![Móvil](arranque-movil.png)

La misma pantalla mientras carga el WebAssembly, con el logo al mismo peso
relativo (91 px en 390 de ancho). En el móvil la tipografía va suavizada, así
que los puntos de la matriz se ven más blandos que en el panel; es la
diferencia inevitable entre una pantalla de un bit y una de 24.

Encaja con lo que ya hay: el manifiesto declara `background_color` negro, así
que la pantalla de carga del sistema **ya es negra** y el logo aparece sobre
ella sin salto.

---

## Notas técnicas que afectan al diseño

**Esta es la pantalla que más pide ir pre-renderizada en flash.** El brief ya
lo plantea para las pantallas siguientes; aquí es más claro todavía, porque en
el arranque puede que ni siquiera esté levantado el renderizador. Son 48 000
bytes en crudo a 1 bpp, leíbles con `esp_partition_read` en 2–5 ms, sin tocar
la tarjeta ni FATFS.

**Pantalla entera en negro es el refresco más caro que tiene un e-ink**: hay
que empujar tinta en los 384 000 píxeles. No es un problema —pasa una vez por
arranque— pero sí la razón por la que no debería usarse este fondo en ninguna
pantalla de uso diario.

**Un e-ink conserva la imagen sin corriente.** Lo que quede en pantalla al
apagarse se queda ahí. Eso convierte esta pantalla en candidata natural también
para el estado «apagado», y es honesto: el aparato apagado enseñaría
literalmente lo último que pintó. **No lo decido aquí**, pero conviene
decidirlo junto con esta pantalla y no después.

---

## Decidido

* **El logo es `nitr0S`, con cero.** En Geist Pixel el cero va barrado y se
  lee `nitrØS`; se acepta.
* **La línea de aviso entra**, con el conjunto cerrado de cuatro estados de
  arriba.

## Lo que queda abierto

1. **¿Esta pantalla es también la de apagado?** Un e-ink conserva la imagen sin
   corriente, así que lo último que se pinte se queda ahí. Conviene decidirlo
   junto con esta pantalla y no después.

2. **Michroma es ancha, y eso condiciona las pantallas de lista.** Medido sobre
   456 px útiles: a 26 px y en minúsculas caben **27** caracteres en Michroma
   frente a **33** en Cantata One. Para títulos cortos —«Compra», «Pregunta 3
   de 10»— sobra sitio; para textos secundarios largos —«nunca se ha
   sincronizado»— va justa y obligará a acortarlos o a bajarla a 20–22 px. No
   impide nada, pero hay que tenerlo delante al diseñar las listas.

   (En **mayúsculas** rinde bastante mejor —unos 24 caracteres a 20 px—, que es
   por lo que la línea de aviso va en mayúsculas y entra sin apreturas.)
