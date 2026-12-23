# Terceros

El código de nitr0S es **MIT** ([`LICENSE`](LICENSE)). Esto es el inventario de
lo que hay en el repositorio y **no** es del autor, con los términos que lleva
cada cosa.

Está aquí porque un `LICENSE` que diga «MIT» a secas sobre un árbol que lleva
tipografías de otros afirma algo que no es verdad. El brief ya dejó dicho que
esta cuestión se acota y se inventaría, no se reparte por el árbol (§14).

---

## Tipografías de la consola

`servidor/internal/consola/letra/*.woff2`. Van dentro del binario y las sirve la Pi, no
un CDN.

| Fichero | Familia | Licencia |
| --- | --- | --- |
| `JetBrainsMono.woff2` | JetBrains Mono | SIL Open Font License 1.1 |
| `SpaceGrotesk.woff2` | Space Grotesk | SIL Open Font License 1.1 |
| `Geist.woff2` | Geist | SIL Open Font License 1.1 |
| `GeistPixel.woff2` | Geist (variante de píxel) | SIL Open Font License 1.1 |
| `Inter.woff2` | Inter | SIL Open Font License 1.1 |
| `Literata.woff2` | Literata | SIL Open Font License 1.1 |
| `Jersey15.woff2` | Jersey 15 | SIL Open Font License 1.1 |
| `AoboshiOne.woff2` | Aoboshi One | SIL Open Font License 1.1 |
| `SpaceMono.woff2`, `SpaceMonoBold.woff2` | Space Mono | SIL Open Font License 1.1 |

Las seis últimas son las de los temas: recortes al alfabeto latino de las de
<https://github.com/google/fonts>. Windows 95 no trae ninguna: usa la Arial de quien mira.

La OFL permite empotrarlas y redistribuirlas. Su obligación viva es la
**cláusula de nombre reservado**: una versión modificada no puede seguir
llamándose igual.

## Tipografías de mapa de bits del aparato

`firmware/nucleo/fuente_pequena.c`, `fuente_cuerpo.c`, `fuente_titulo.c`,
`fuente_reloj.c` y `fuente_logo.c`.

Son tablas de glifos de 1 bit generadas por `herramientas/genfuente` a partir
de **JetBrains Mono** —la misma `JetBrainsMono.woff2` de la tabla de arriba, en
los pesos Regular, Medium y Bold—, así que son obra derivada y les vale la
OFL 1.1 de la fuente original, con su cláusula de nombre reservado. La
herramienta no lo es: es código del autor y es MIT.

`firmware/nucleo/fuente_fuerte.c` sale igual, pero de **Space Grotesk Bold**
(<https://github.com/floriankarsten/space-grotesk>), también OFL 1.1.

`firmware/nucleo/fuente_mes.c` y `fuente_mes_titulo.c`, los números y el mes del
Calendario, salen de **Inter** (<https://github.com/rsms/inter>), OFL 1.1.

`firmware/nucleo/fuente_lectura.c`, la letra de los libros, la genera
`herramientas/genlectura.py` a partir de **Literata**
(<https://github.com/googlefonts/literata>), OFL 1.1.

`firmware/nucleo/fuente_temas.c`, las letras de los temas, la genera
`herramientas/gentemas.py` a partir de **Literata**, **Inter**, **Jersey 10** y
**Jersey 15** (<https://github.com/scfried/soft-type-jersey>), **Liberation Sans**
(<https://github.com/liberationfonts/liberation-fonts>), **Aoboshi One**
(<https://github.com/matsuba723/Aoboshi>) y **Space Mono**
(<https://github.com/googlefonts/spacemono>), todas OFL 1.1.

`firmware/nucleo/fuente_propuesta.c`, el logotipo y las letras del rediseño de los temas, sale
de **Geist Pixel**, **Literata**, **Inter** y **Jersey 15**; y `fuente_mar.c`, las de Inmersión,
de **Geist** (<https://github.com/vercel/geist-font>). También OFL 1.1.

Los temas Cupertino, Windows 95 y Outer Wilds imitan un estilo. No llevan gráficos,
logotipos ni letras de Apple, Microsoft o Mobius Digital; las marcas son de sus dueños.

Hasta el 16-12-2026 salían de **DejaVu Sans**, como marcadores de posición.
Ya no: la familia del aparato está decidida y es la de la maqueta.

## Abrir imágenes en el aparato

`firmware/esp32/nitr0s/main/terceros/stb_image.h`, versión 2.34, de Sean Barrett
(<https://github.com/nothings/stb>), dominio público o MIT, a elegir. Está tal cual
se publicó, con su licencia al final del fichero. Abre las portadas de los libros.

## Las palabras del teclado rápido

`firmware/nucleo/palabras_datos.c` lo escribe `herramientas/palabras.py` a partir de
**wordfreq**, de Robyn Speer (<https://github.com/rspeer/wordfreq>): qué palabras hay en
español y cuánto se usa cada una. Los datos de wordfreq son
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/deed.es), así que **ese
fichero también lo es, y no lo cubre el MIT del proyecto**. Los cambios: se quedan las
32 944 más corrientes, se quitan las que no son español y se añaden a mano unos cuantos
nombres propios.

Para quitarlas se usa el diccionario `es_ES` de hunspell, que solo criba: nada de él queda
en el repositorio.

## Dependencias que no están en el repositorio

No se vendorizan: las baja `go mod`. Mantienen sus propios términos y no las
cubre el MIT de este proyecto.

* `modernc.org/sqlite` y sus dependencias — BSD-3-Clause. SQLite traducido a Go
  puro, que es lo que permite compilar para la Pi **sin cgo**.
* `golang.org/x/image` — BSD-3-Clause. La usa `herramientas/genfuente` para
  rasterizar.

---

## Lo que todavía no está aquí, y lo estará

Cuando llegue el aparato y haya firmware para el ESP32-S3, entra en el
repositorio una cosa que **el MIT no puede cubrir**:

**Las tablas de forma de onda del panel.** Las del X4 y las del Classic están
extraídas del firmware de fábrica por ingeniería inversa —hay direcciones DROM
y nombres de Ghidra en los comentarios del SDK de donde vienen—. Quien las
publica no tiene derechos que ceder sobre ellas, así que **ningún MIT las
cubre**, ni el suyo ni el de este proyecto.

Eso no es un problema que se resuelva escribiendo mejor el `LICENSE`. Se
resuelve confinándolas: el brief fija que el código prestado viva en la capa de
abstracción de hardware (L0) y en ningún otro sitio, precisamente para que esta
cuestión esté **acotada en vez de repartida**. Cuando entren, entran ahí, con su
propia entrada en este fichero diciendo lo que son.

Está escrito ahora, antes de que existan, porque la hora de decidir dónde va
algo que no se puede licenciar es antes de tenerlo dentro.
