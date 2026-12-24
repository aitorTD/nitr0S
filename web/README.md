# La página de nitr0S

Es <https://nitr0s.vercel.app>. HTML, CSS y JavaScript a mano, sin dependencias ni paso de
construcción. El aparato que se ve no es un vídeo: es el núcleo de `firmware/` compilado a
WebAssembly, con datos de ejemplo, y corre entero en el navegador.

| Ruta | Qué es |
| --- | --- |
| `publico/` | Lo que se publica, tal cual |
| `publico/docs/` | La página de Docs: comprarlo, instalarlo y cómo es por dentro |
| `aparato/` | Lo que convierte el firmware en `publico/nitr0s.wasm` |
| `iconos.py` | Dibuja el icono de la pestaña y el del iPhone |

## Verla en local

```bash
python3 -m http.server -d web/publico 8000
```

## Rehacer el WebAssembly

Hace falta cuando cambia algo de `firmware/nucleo` o `firmware/apps` que deba verse en la página.
Basta con el `clang` de macOS y Python: el enlazador (`enlazar.py`) y la biblioteca mínima de C
(`libc.c`) van en la carpeta.

```bash
web/aparato/construir.sh
```

Los datos de ejemplo están en `aparato/puente.c`, junto con las funciones que llama la página.

## Poner Docs al día

`docs/index.html` se edita a mano. Lleva cifras que caducan: los precios, la versión, lo que pesa el
firmware y cuántas aplicaciones y temas hay. Las pantallas de `docs/img` son las del simulador
(`./nitr0sim <carpeta> -guion 0`), sin cambiar de tamaño y en PNG de 1 bit.

## Publicarla

Solo se sube `publico/`:

```bash
cd web/publico && npx vercel deploy --prod
```

`vercel.json` pone las cabeceras: la política de contenido solo deja cargar lo que es de la página.
