package consola

// Lo que la consola sirve además de sus páginas: las tipografías, el tiempo y la
// despedida de la app del móvil.

import (
	"bytes"
	"embed"
	"encoding/json"
	"hash/fnv"
	"net/http"
	"path"
	"strconv"
	"sync"

	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

//go:embed letra/*.woff2
var letras embed.FS

// Va SIN sesión: la pantalla de entrada las necesita y ahí todavía no hay sesión. Son
// ficheros públicos (OFL), y solo se sirve lo que hay en letra/.
func letra(w http.ResponseWriter, r *http.Request) {
	datos, err := letras.ReadFile("letra/" + path.Base(r.PathValue("fichero")))
	if err != nil {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("Content-Type", "font/woff2")
	w.Header().Set("Cache-Control", "public, max-age=31536000, immutable")
	_, _ = w.Write(datos)
}

// Las hojas de estilo, sus dibujos y el guion. También van sin sesión: son iguales para todos.
//
//go:embed estatico/*.css estatico/*.js estatico/*.png
var estaticos embed.FS

// versionEstatica va en su dirección, y así el navegador los guarda para siempre y pide los
// nuevos en cuanto cambian.
var versionEstatica = resumen(estaticos, "estatico")

func resumen(de embed.FS, carpeta string) string {
	h := fnv.New64a()
	fs, _ := de.ReadDir(carpeta)
	for _, f := range fs {
		b, _ := de.ReadFile(carpeta + "/" + f.Name())
		_, _ = h.Write(b)
	}
	return strconv.FormatUint(h.Sum64(), 36)
}

// Con el dedo no hay :hover que valga: el teléfono lo deja puesto en lo último que se tocó. Se
// quita de todas las reglas a la vez, y sin cambiar cuánto pesa cada una.
const sinPegar = ":hover:where(:not(.dedo *))"

type fichero struct {
	tipo            string
	datos, apretado []byte
}

// ficheros es lo que hay en estatico/, ya como se sirve: no cambia, así que se aprieta una vez.
var ficheros = sync.OnceValue(func() map[string]fichero {
	m := map[string]fichero{}
	fs, _ := estaticos.ReadDir("estatico")
	for _, f := range fs {
		b, _ := estaticos.ReadFile("estatico/" + f.Name())
		switch path.Ext(f.Name()) {
		case ".css":
			b = bytes.ReplaceAll(b, []byte(":hover"), []byte(sinPegar))
			m[f.Name()] = fichero{"text/css; charset=utf-8", b, apretar(b)}
		case ".js":
			m[f.Name()] = fichero{"text/javascript; charset=utf-8", b, apretar(b)}
		case ".png":
			m[f.Name()] = fichero{"image/png", b, nil}
		}
	}
	return m
})

func estatico(w http.ResponseWriter, r *http.Request) {
	f, hay := ficheros()[path.Base(r.PathValue("fichero"))]
	if !hay {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("Content-Type", f.tipo)
	w.Header().Set("X-Content-Type-Options", "nosniff")
	w.Header().Set("Cache-Control", "public, max-age=31536000, immutable")
	datos := f.datos
	if f.apretado != nil {
		w.Header().Set("Vary", "Accept-Encoding")
		if aceptaGzip(r) {
			w.Header().Set("Content-Encoding", "gzip")
			datos = f.apretado
		}
	}
	_, _ = w.Write(datos)
}

// verTiempo da el clima que la Pi tiene guardado, el mismo que le llega al aparato. Si no
// se ha podido bajar nunca lo dice: enseñar 0 °C sería mentir.
func (c *Consola) verTiempo(w http.ResponseWriter, r *http.Request) {
	if c.cfg.Tiempo == nil {
		http.NotFound(w, r)
		return
	}
	d, err := c.cfg.Tiempo.Actual(r.Context())
	if err != nil {
		http.Error(w, "todavía no se ha podido bajar el tiempo", http.StatusServiceUnavailable)
		return
	}
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	_ = json.NewEncoder(w).Encode(struct {
		tiempo.Dato
		Cielo  byte   `json:"cielo"`
		Dibujo string `json:"dibujo"`
		Nombre string `json:"nombre"`
	}{d, d.Cielo, dibujo(d.Cielo, d.Prevision.Noche(c.cfg.Now())), nombreCielo(d.Cielo)})
}

// LA APP DEL MÓVIL SE QUITÓ EL 23-12-2026: nitr0S es el aparato y la Pi. Pero un teléfono
// que la tenga instalada guarda una copia que se abre sin preguntar a nadie. Al abrirla, el
// navegador pide su trabajador de servicio, y le llega este: borra la copia, se quita y
// deja al que esté delante en la consola. Va sin sesión, porque no hay nada que proteger y
// una redirección al formulario no la daría por buena.
const despedida = `self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', e => e.waitUntil((async () => {
  for (const k of await caches.keys()) await caches.delete(k);
  await self.clients.claim();
  for (const c of await self.clients.matchAll({ type: 'window' })) await c.navigate('/').catch(() => {});
  await self.registration.unregister();
})()));
`

func despedirMovil(w http.ResponseWriter, _ *http.Request) {
	w.Header().Set("Content-Type", "text/javascript; charset=utf-8")
	w.Header().Set("Cache-Control", "no-cache")
	_, _ = w.Write([]byte(despedida))
}

func aLaConsola(w http.ResponseWriter, r *http.Request) {
	http.Redirect(w, r, "/", http.StatusSeeOther)
}
