# Pantalla 01 — Arranque

**Estado: propuesta.** Diseñada a partir del boceto del 28-11-2026 y **no
aplicada a nada**: no toca el firmware, ni la app del móvil, ni las maquetas.
Las imágenes de esta carpeta están renderizadas con las tipografías reales a
la resolución real del panel, así que son lo que se verá, no una idea de lo
que se vería.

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

Efecto secundario que hay que saber: **el cero sale barrado**, así que el logo
se lee `nitrØS`. Queda bien y es coherente con un aparato, pero es una decisión
que conviene tomar a sabiendas.

---

## Variantes

### Con algo que decir

![Con aviso](arranque-aparato-aviso.png)

El arranque de este aparato puede tardar y puede ir mal: no hay tarjeta, no
está aprovisionado, el reloj se perdió. El §13 del brief dice que ninguna
pantalla puede dejarte sin saber qué pasa, así que la propuesta **reserva una
línea abajo** que normalmente está vacía y que solo aparece cuando hay algo
que decir.

Es una franja, no un texto fijo: en el arranque normal no se ve nada y la
pantalla es exactamente la del boceto.

Caben unos **22 caracteres** en Michroma a 20 px, así que el texto tiene que
ser corto: «LEYENDO LA TARJETA», «SIN TARJETA», «SIN APROVISIONAR».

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

## Lo que queda abierto

1. **`nitr0S` o `NitrOS`.** El boceto escribe `NitrOS`; el proyecto entero
   —repositorio, documentos, código, la propia consola— escribe `nitr0S`, con
   cero. En Geist Pixel la diferencia se ve, porque el cero va barrado.

   ![Nombre](arranque-nombre.png)

2. **¿La línea de aviso entra o no?** Si no entra, hay que decidir qué ve
   alguien cuando el arranque se atasca.

3. **¿Esta pantalla es también la de apagado?**

4. **Michroma es ancha.** Medido sobre 456 px útiles: a 26 px caben **27**
   caracteres en Michroma frente a **33** en Cantata One. Para títulos cortos
   —«Compra», «Pregunta 3 de 10»— sobra sitio; para textos secundarios largos
   —«nunca se ha sincronizado»— va justa y obligará a textos más cortos o a
   bajarla a 20–22 px. No es un impedimento, es una restricción que conviene
   tener presente al diseñar las pantallas de lista.
