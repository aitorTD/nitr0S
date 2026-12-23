# Terceros

El código de nitr0S es **MIT** ([`LICENSE`](LICENSE)). Esto es el inventario de
lo que hay en el repositorio y **no** es del autor, con los términos que lleva
cada cosa.

Está aquí porque un `LICENSE` que diga «MIT» a secas sobre un árbol que lleva
tipografías de otros afirma algo que no es verdad. El brief ya dejó dicho que
esta cuestión se acota y se inventaría, no se reparte por el árbol (§14).

---

## Tipografías del móvil y de la consola

`firmware/wasm/*.woff2`. Se sirven desde la Pi y no desde un CDN, para que la
aplicación se vea igual sin cobertura.

| Fichero | Familia | Licencia |
| --- | --- | --- |
| `Inter.woff2` | Inter | SIL Open Font License 1.1 |
| `JetBrainsMono.woff2` | JetBrains Mono | SIL Open Font License 1.1 |
| `SpaceGrotesk.woff2` | Space Grotesk | SIL Open Font License 1.1 |
| `SpaceMono.woff2` | Space Mono | SIL Open Font License 1.1 |
| `Michroma.woff2` | Michroma | SIL Open Font License 1.1 |
| `Geist.woff2` | Geist | SIL Open Font License 1.1 |
| `GeistPixel.woff2` | Geist (variante de píxel) | SIL Open Font License 1.1 |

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

Hasta el 16-12-2026 salían de **DejaVu Sans**, como marcadores de posición.
Ya no: la familia del aparato está decidida y es la de la maqueta.

## Abrir imágenes en el aparato

`firmware/esp32/nitr0s/main/terceros/stb_image.h`, versión 2.34, de Sean Barrett
(<https://github.com/nothings/stb>), dominio público o MIT, a elegir. Está tal cual
se publicó, con su licencia al final del fichero. Abre las portadas de los libros.

## Fondo

`firmware/wasm/relieve.jpg`, el relieve topográfico al 30 % del fondo. Entró
con las maquetas del propio autor. **Si resultara venir de un banco de
imágenes, le falta su línea aquí**: queda anotado para que se compruebe antes
de publicar nada que lo lleve dentro.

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
