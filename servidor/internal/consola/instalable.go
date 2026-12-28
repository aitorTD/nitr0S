package consola

// Lo que hace del panel una aplicación: se instala, se abre al momento y, si la Pi no contesta, lo
// dice ella y no el navegador.

import (
	"bytes"
	"compress/gzip"
	"encoding/json"
	"fmt"
	"net/http"
	"strings"
	"sync"
)

// Cómo se llama y de qué color se abre, que es el del tema.
func (c *Consola) manifiesto(w http.ResponseWriter, _ *http.Request) {
	type icono struct {
		Src     string `json:"src"`
		Sizes   string `json:"sizes"`
		Type    string `json:"type"`
		Purpose string `json:"purpose,omitempty"`
	}
	type atajo struct {
		Name string `json:"name"`
		URL  string `json:"url"`
	}
	p, v := c.piel(), "?v="+versionEstatica
	w.Header().Set("Content-Type", "application/manifest+json")
	w.Header().Set("Cache-Control", "no-cache")
	_ = json.NewEncoder(w).Encode(struct {
		ID         string  `json:"id"`
		Name       string  `json:"name"`
		ShortName  string  `json:"short_name"`
		Lang       string  `json:"lang"`
		StartURL   string  `json:"start_url"`
		Scope      string  `json:"scope"`
		Display    string  `json:"display"`
		Background string  `json:"background_color"`
		Theme      string  `json:"theme_color"`
		Icons      []icono `json:"icons"`
		Shortcuts  []atajo `json:"shortcuts"`
	}{"/", "nitr0S", "nitr0S", "es", "/", "/", "standalone", p.Fondo, p.Fondo,
		[]icono{
			{"/estatico/icono-192.png" + v, "192x192", "image/png", ""},
			{"/estatico/icono-512.png" + v, "512x512", "image/png", ""},
			{"/estatico/icono-512.png" + v, "512x512", "image/png", "maskable"},
		},
		[]atajo{{"Compra", "/listas"}, {"Recordatorios", "/recordatorios"}, {"Calendario", "/calendario"}, {"Notas", "/notas"}},
	})
}

// EL TRABAJADOR DE SERVICIO. Al abrir la app contesta con el armazón —el menú y el tema, sin
// ningún dato— y a la vez le pide la página a la Pi. Así se ve algo desde el primer instante, y sin
// conexión también. Lo que guarda lo decide consola.js; aquí solo se sirve. Las páginas, con lo que
// hay dentro, no se guardan nunca.
const trabajador = `const PAGINAS = /^(%s)$/, yendo = new Map();
self.addEventListener('install', () => self.skipWaiting());
self.addEventListener('activate', e => e.waitUntil(self.clients.claim()));
self.addEventListener('fetch', e => {
  const r = e.request, u = new URL(r.url);
  if (r.method !== 'GET' || u.origin !== location.origin) return;
  if (/^\/(estatico|letra)\//.test(u.pathname)) {
    e.respondWith(caches.match(r).then(m => m || fetch(r)));
  } else if (r.mode === 'navigate' && PAGINAS.test(u.pathname)) {
    e.respondWith(caches.match('/cascaron').then(m => {
      if (!m) return fetch(r);
      const k = u.pathname + u.search, p = fetch(k, { credentials: 'same-origin' });
      p.catch(() => {});
      yendo.set(k, p);
      setTimeout(() => yendo.delete(k), 10000);
      return m;
    }));
  } else if (r.headers.get('X-Cascaron')) {
    const k = u.pathname + u.search, p = yendo.get(k);
    yendo.delete(k);
    e.respondWith(p || fetch(r));
  }
});
`

// Con el armazón solo se abren las páginas que se sabe que lo son; lo demás va a la Pi.
var trabajadorListo = func() []byte {
	rutas := []string{"/buscar", "/bancos/ver", "/agentes", "/versiones", "/seguridad"}
	for _, e := range navegacion("", 0) {
		rutas = append(rutas, e.Ruta)
	}
	return fmt.Appendf(nil, trabajador, strings.ReplaceAll(strings.Join(rutas, "|"), "/", `\/`))
}()

func servirTrabajador(w http.ResponseWriter, _ *http.Request) {
	w.Header().Set("Content-Type", "text/javascript; charset=utf-8")
	w.Header().Set("Cache-Control", "no-cache")
	_, _ = w.Write(trabajadorListo)
}

// cascaron es la página sin nada dentro.
func (c *Consola) cascaron(w http.ResponseWriter, r *http.Request) {
	c.render(w, r, "cascaron.html", map[string]any{"Titulo": "nitr0S"})
}

// --- Comprimir ------------------------------------------------------------------

var compresores = sync.Pool{New: func() any { return gzip.NewWriter(nil) }}

func aceptaGzip(r *http.Request) bool {
	return strings.Contains(r.Header.Get("Accept-Encoding"), "gzip")
}

// comprimir manda los bytes apretados si el navegador los quiere así. La Pi se abre muchas veces
// desde la calle, y el HTML se queda en la quinta parte.
func comprimir(w http.ResponseWriter, r *http.Request, codigo int, datos []byte) {
	w.Header().Add("Vary", "Accept-Encoding")
	if !aceptaGzip(r) || len(datos) < 1024 {
		w.WriteHeader(codigo)
		_, _ = w.Write(datos)
		return
	}
	w.Header().Set("Content-Encoding", "gzip")
	w.WriteHeader(codigo)
	z := compresores.Get().(*gzip.Writer)
	defer compresores.Put(z)
	z.Reset(w)
	_, _ = z.Write(datos)
	_ = z.Close()
}

// apretar es para lo que no cambia: tarda más y ocupa menos.
func apretar(datos []byte) []byte {
	var b bytes.Buffer
	z, _ := gzip.NewWriterLevel(&b, gzip.BestCompression)
	_, _ = z.Write(datos)
	_ = z.Close()
	return b.Bytes()
}
