# Terceros

El código de nitr0S es **MIT** ([`LICENSE`](LICENSE)). Esto es el inventario de
lo que hay en el repositorio y **no** es del autor, con los términos que lleva
cada cosa.

Está aquí porque un `LICENSE` que diga «MIT» a secas sobre un árbol que lleva
tipografías de otros afirma algo que no es verdad.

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

`Calamo.woff2`, la de los títulos de Alhambra, no es de nadie más: la dibuja
`herramientas/calamo.py` y es MIT.

Las siete últimas son las de los temas: recortes al alfabeto latino de las de
<https://github.com/google/fonts>. Windows 95 no trae ninguna: usa la Arial de quien mira.

La OFL permite empotrarlas y redistribuirlas. Su obligación viva es la
**cláusula de nombre reservado**: una versión modificada no puede seguir
llamándose igual.

## Tipografías de la página del proyecto

`web/publico/letra/*.woff2`. Las sirve la propia página, no un CDN.

| Fichero | Familia | Licencia |
| --- | --- | --- |
| `GeistPixel.woff2` | Geist (variante de píxel), solo para el logotipo | SIL Open Font License 1.1 |

## Tipografías de mapa de bits del aparato

Las de abajo están en `firmware/crudo/`. `herramientas/prensa.py` las junta, comprimidas, en
`firmware/nucleo/fuentes_datos.c`, que es obra derivada de todas ellas y se rige por lo mismo.

`firmware/crudo/fuente_pequena.c`, `fuente_cuerpo.c`, `fuente_titulo.c`,
`fuente_reloj.c` y `fuente_pila.c`.

Son tablas de glifos de 1 bit generadas por `herramientas/genfuente` a partir
de **JetBrains Mono** —la misma `JetBrainsMono.woff2` de la tabla de arriba, en
los pesos Regular, Medium y Bold—, así que son obra derivada y les vale la
OFL 1.1 de la fuente original, con su cláusula de nombre reservado. La
herramienta no lo es: es código del autor y es MIT.

`firmware/crudo/fuente_fuerte.c` sale igual, pero de **Space Grotesk Bold**
(<https://github.com/floriankarsten/space-grotesk>), también OFL 1.1.

`firmware/crudo/fuente_mes.c` y `fuente_mes_titulo.c`, los números y el mes del
Calendario, salen de **Inter** (<https://github.com/rsms/inter>), OFL 1.1.

`firmware/crudo/fuente_contador.c`, los minutos del Pomodoro, sale de **Big Shoulders**
(<https://github.com/xotypeco/big_shoulders>), OFL 1.1.

`firmware/crudo/fuente_lectura.c`, la letra de los libros, la genera
`herramientas/genlectura.py` a partir de **Literata**
(<https://github.com/googlefonts/literata>), OFL 1.1.

`firmware/crudo/fuente_temas.c`, las letras de los temas, la genera
`herramientas/gentemas.py` a partir de **Literata**, **Inter**, **Jersey 10** y
**Jersey 15** (<https://github.com/scfried/soft-type-jersey>), **Liberation Sans**
(<https://github.com/liberationfonts/liberation-fonts>), **Aoboshi One**
(<https://github.com/matsuba723/Aoboshi>) y **Space Mono**
(<https://github.com/googlefonts/spacemono>), y de la JetBrains Mono de arriba, todas OFL 1.1.

`firmware/crudo/fuente_propuesta.c`, el logotipo y las letras del rediseño de los temas, sale
de **Geist Pixel**, **Literata**, **Inter** y **Jersey 15**; y `fuente_mar.c`, las de Abisal,
de **Geist** (<https://github.com/vercel/geist-font>). También OFL 1.1.

`firmware/crudo/fuente_aviso.c`, la letra grande de los avisos, la genera
`herramientas/genaviso.py` a partir de **Space Grotesk**, **Inter**, **Literata**, **Jersey 15**,
**Liberation Sans** y **Aoboshi One**, todas OFL 1.1, y del dibujo propio de Alhambra.

El tema Alhambra está inspirado en la de Granada. Los patios, los adornos y la letra de los
títulos los dibujan `herramientas/alhambra.py` y `herramientas/calamo.py`, y no salen de ninguna
foto, de ningún juego ni de ninguna inscripción. El texto va en Literata, como en Papel.

Los temas Cupertino, Windows 95 y Outer Wilds imitan un estilo. No llevan gráficos,
logotipos ni letras de Apple, Microsoft o Mobius Digital; las marcas son de sus dueños.

## Abrir imágenes en el aparato

`firmware/esp32/nitr0s/main/terceros/stb_image.h`, versión 2.34, de Sean Barrett
(<https://github.com/nothings/stb>), dominio público o MIT, a elegir. Está tal cual
se publicó, con su licencia al final del fichero. Abre las portadas de los libros.

## Las palabras que sugiere el teclado

`firmware/crudo/palabras.txt` lo escribe `herramientas/palabras.py`, y `firmware/nucleo/palabras_datos.c`
es lo mismo comprimido. Salen de
**wordfreq**, de Robyn Speer (<https://github.com/rspeer/wordfreq>): qué palabras hay en
español y cuánto se usa cada una. Los datos de wordfreq son
[CC BY-SA 4.0](https://creativecommons.org/licenses/by-sa/4.0/deed.es), así que **esos dos
ficheros también lo son, y no los cubre el MIT del proyecto**. Los cambios: se quedan las
32 944 más corrientes, se quitan las que no son español y se añaden a mano unos cuantos
nombres propios.

Para quitarlas se usa el diccionario `es_ES` de hunspell, que solo criba: nada de él queda
en el repositorio.

## Los dibujos del tiempo en el panel

En `servidor/internal/consola/clima.go`. La nube, el sol con nube, la luna, la luna con nube y la calima
son de **Lucide** (<https://lucide.dev>), con licencia ISC, y su luna viene de **Feather**, que es MIT. Los
demás se han hecho aquí con esa misma nube.

> Copyright (c) 2026 Lucide Icons and Contributors
>
> Permission to use, copy, modify, and/or distribute this software for any purpose with or without fee is
> hereby granted, provided that the above copyright notice and this permission notice appear in all copies.
>
> THE SOFTWARE IS PROVIDED "AS IS" AND THE AUTHOR DISCLAIMS ALL WARRANTIES WITH REGARD TO THIS SOFTWARE
> INCLUDING ALL IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS. IN NO EVENT SHALL THE AUTHOR BE LIABLE FOR
> ANY SPECIAL, DIRECT, INDIRECT, OR CONSEQUENTIAL DAMAGES OR ANY DAMAGES WHATSOEVER RESULTING FROM LOSS OF
> USE, DATA OR PROFITS, WHETHER IN AN ACTION OF CONTRACT, NEGLIGENCE OR OTHER TORTIOUS ACTION, ARISING OUT OF
> OR IN CONNECTION WITH THE USE OR PERFORMANCE OF THIS SOFTWARE.

## Los municipios

`servidor/internal/tiempo/municipios.tsv` lo escribe `herramientas/municipios.py` con tres fuentes:

| De dónde | Qué | Licencia |
| --- | --- | --- |
| [spain-postal-codes](https://github.com/codecruz/spain-postal-codes) | Los códigos y los nombres oficiales. Fuente: Instituto Nacional de Estadística (INE) | MIT; los datos, [CC BY 4.0](https://creativecommons.org/licenses/by/4.0/deed.es) |
| [aemet-client](https://github.com/jocarrd/aemet-client) | Dónde está cada pueblo y su nombre en castellano | MIT |
| [geonamescache](https://github.com/yaph/geonamescache), con datos de [GeoNames](https://www.geonames.org) | Los habitantes, y lo que le falta a la anterior | MIT; los datos, CC BY 4.0 |

Los cambios: se juntan por el código, se corrige la posición de nueve, se añaden nombres en otras lenguas y los
de pueblos que se han separado hace poco, y de los habitantes queda solo cuánto se extiende cada uno.

La licencia MIT de las tres y la de Feather:

> Copyright (c) 2013-present Cole Bemis \
> Copyright (c) 2021 Ramiro Gómez \
> Copyright (c) 2024-2026 codecruz \
> Copyright (c) 2026 Jorge Carrera
>
> Permission is hereby granted, free of charge, to any person obtaining a copy of this software and associated
> documentation files (the "Software"), to deal in the Software without restriction, including without
> limitation the rights to use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies of the
> Software, and to permit persons to whom the Software is furnished to do so, subject to the following
> conditions:
>
> The above copyright notice and this permission notice shall be included in all copies or substantial portions
> of the Software.
>
> THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR IMPLIED, INCLUDING BUT NOT LIMITED
> TO THE WARRANTIES OF MERCHANTABILITY, FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL
> THE AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN ACTION OF
> CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER
> DEALINGS IN THE SOFTWARE.

## La previsión del tiempo

No está en el repositorio: la baja la Pi. Es de la **Agencia Estatal de Meteorología**
(<https://www.aemet.es>), que [autoriza su uso y su reproducción](https://www.aemet.es/es/nota_legal) si se la
cita como autora. El panel y el aparato la citan y dicen de cuándo es. Este proyecto no tiene relación con ella.

## Dependencias que no están en el repositorio

No se vendorizan: las baja `go mod`. Mantienen sus propios términos y no las
cubre el MIT de este proyecto.

* `modernc.org/sqlite` y sus dependencias — BSD-3-Clause. SQLite traducido a Go
  puro, que es lo que permite compilar para la Pi **sin cgo**.
* `golang.org/x/image` — BSD-3-Clause. La usa `herramientas/genfuente` para
  rasterizar.

---

## Lo que no está, y por qué

**Las tablas de forma de onda del panel.** Las que circulan para esta pantalla están sacadas del
firmware de fábrica por ingeniería inversa. Quien las publica no tiene derechos que ceder sobre
ellas, así que ninguna licencia MIT las cubre, tampoco la de este proyecto. nitr0S usa la que el
panel trae grabada: es más lenta y no hay que copiar nada de nadie.

**El firmware del fabricante.** Se queda en tu aparato y en tu copia de seguridad. No lo subas a
ningún sitio.
