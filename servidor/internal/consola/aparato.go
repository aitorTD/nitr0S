package consola

// El aparato servido desde la Pi: la misma página de wasm, y un extremo que le
// da credenciales propias.
//
// Por qué credenciales PROPIAS y no las del Xteink: dos clientes con el mismo
// device_id generarían operaciones distintas con el mismo op_id y corromperían
// el registro. El móvil es otro aparato, no una copia.
//
// Quién puede pedirlas: cualquiera con sesión de consola abierta. En un sistema
// de un solo usuario eso es exactamente el criterio correcto —quien puede
// escribir en la consola ya puede escribir en los datos—, y evita inventar un
// segundo mecanismo de aprovisionamiento para el navegador.

import (
	"crypto/rand"
	"encoding/hex"
	"encoding/json"
	"net/http"
	"os"
	"path/filepath"
	"strconv"

	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

type credenciales struct {
	DeviceID  uint64 `json:"device_id"`
	SecretHex string `json:"secret_hex"`
	DatasetID uint64 `json:"dataset_id"`
	Nuevo     bool   `json:"nuevo"`
}

// RutasAparato las registra aparte porque necesitan el directorio donde viven
// la página y el .wasm, que el servidor recibe por bandera.
func (c *Consola) RutasAparato(mux *http.ServeMux, dir string, datasetID uint64, clima *tiempo.Servicio) {
	c.webDir = dir
	c.datasetID = datasetID
	c.tiempoSrv = clima

	// Las tipografías van SIN sesión, y es la única excepción de todo
	// /aparato/. La pantalla de entrada las necesita para pintarse, y en la
	// pantalla de entrada todavía no hay sesión: servidas detrás de la
	// cookie, el navegador pedía la letra, le contestaba una redirección al
	// formulario y la consola se dibujaba con la del sistema. Una tipografía
	// no es un dato de nadie —son ficheros OFL públicos— así que no hay nada
	// que proteger, y la lista es cerrada: solo estos nombres.
	mux.HandleFunc("GET /letra/{fichero}", c.letra)
	mux.HandleFunc("GET /aparato/credenciales", c.proteger(c.credenciales))
	mux.HandleFunc("GET /aparato/tiempo", c.proteger(c.tiempo))
	mux.HandleFunc("GET /aparato/{fichero...}", c.proteger(c.estatico))
	mux.HandleFunc("GET /aparato", func(w http.ResponseWriter, r *http.Request) {
		http.Redirect(w, r, "/aparato/", http.StatusSeeOther)
	})
}

// Las únicas tipografías que se sirven sin sesión: las que usa la consola.
// Cerrada a mano y no por extensión, para que meter un fichero en el
// directorio web nunca lo deje servido sin querer.
var letras = map[string]bool{
	"GeistPixel.woff2":    true,
	"Geist.woff2":         true,
	"SpaceGrotesk.woff2":  true,
	"JetBrainsMono.woff2": true,
}

func (c *Consola) letra(w http.ResponseWriter, r *http.Request) {
	nombre := filepath.Base(r.PathValue("fichero"))
	if c.webDir == "" || !letras[nombre] {
		http.NotFound(w, r)
		return
	}
	datos, err := os.ReadFile(filepath.Join(c.webDir, nombre))
	if err != nil {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("Content-Type", "font/woff2")
	// Son inmutables mientras no cambie el despliegue, y el despliegue cambia
	// la página entera: guardarlas un año de caché ahorra una petición en
	// cada visita a la consola.
	w.Header().Set("Cache-Control", "public, max-age=31536000, immutable")
	_, _ = w.Write(datos)
}

func (c *Consola) credenciales(w http.ResponseWriter, r *http.Request) {
	var id uint64
	nuevo := false
	if v := r.URL.Query().Get("device_id"); v != "" {
		id, _ = strconv.ParseUint(v, 10, 64)
	}
	if id != 0 {
		secs, err := c.db.Secrets(id)
		if err == nil && len(secs) > 0 {
			escribirJSON(w, credenciales{id, hex.EncodeToString(secs[0]), c.datasetID, false})
			return
		}
		// Pidió un identificador que no existe o fue revocado: se le da uno
		// nuevo en vez de dejarlo sin poder sincronizar nunca.
		id = 0
	}
	if id == 0 {
		// Identificador alto y aleatorio para no chocar nunca con el del
		// Xteink, que se da de alta a mano con números bajos.
		var b [6]byte
		if _, err := rand.Read(b[:]); err != nil {
			c.fallo(w, err)
			return
		}
		id = 0x01000000 | (uint64(b[0])<<16 | uint64(b[1])<<8 | uint64(b[2]))
		nuevo = true
	}
	sec := make([]byte, 32)
	if _, err := rand.Read(sec); err != nil {
		c.fallo(w, err)
		return
	}
	if err := c.db.AddSecret(id, sec); err != nil {
		c.fallo(w, err)
		return
	}
	escribirJSON(w, credenciales{id, hex.EncodeToString(sec), c.datasetID, nuevo})
}

// tiempo da el clima de Granada que la Pi tiene guardado.
//
// Es el único extremo del aparato que habla con un tercero, y lo hace desde
// AQUÍ y no desde el navegador por dos motivos: el Xteink no puede —solo sabe
// hablar con la Pi—, y si lo pidiera cada móvil, el origen vería una petición
// por cada vez que alguien abre la pantalla de inicio en vez de una cada
// media hora.
//
// Un fallo del origen no es un 500: si hay una medida vieja se devuelve, y
// la pantalla ya sabe decir su edad. Solo cuando no se ha podido bajar nada
// nunca se responde con un error, porque enseñar 0 °C sería mentir.
func (c *Consola) tiempo(w http.ResponseWriter, r *http.Request) {
	if c.tiempoSrv == nil {
		c.fallo2(w, http.StatusNotFound, "SYS-08",
			"el servidor se arrancó sin servicio de clima")
		return
	}
	d, err := c.tiempoSrv.Actual(r.Context())
	if err != nil {
		c.fallo2(w, http.StatusServiceUnavailable, "NET-05",
			"todavía no se ha podido bajar el clima")
		return
	}
	escribirJSON(w, d)
}

func escribirJSON(w http.ResponseWriter, v any) {
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	_ = json.NewEncoder(w).Encode(v)
}

// estatico sirve la página y el .wasm. Va detrás de la sesión igual que el
// resto de la consola: no hay motivo para que el aparato del móvil sea más
// accesible que las listas que muestra.
func (c *Consola) estatico(w http.ResponseWriter, r *http.Request) {
	if c.webDir == "" {
		c.fallo2(w, http.StatusNotFound, "SYS-06",
			"el servidor no se arrancó con -web-dir, así que no hay página del aparato")
		return
	}
	nombre := r.PathValue("fichero")
	if nombre == "" {
		nombre = "aparato.html"
	}
	// filepath.Base corta cualquier intento de salirse del directorio.
	ruta := filepath.Join(c.webDir, filepath.Base(nombre))
	datos, err := os.ReadFile(ruta)
	if err != nil {
		c.fallo2(w, http.StatusNotFound, "SYS-07", "no está "+filepath.Base(nombre))
		return
	}
	switch filepath.Ext(ruta) {
	case ".wasm":
		w.Header().Set("Content-Type", "application/wasm")
	case ".html":
		w.Header().Set("Content-Type", "text/html; charset=utf-8")
	case ".json":
		w.Header().Set("Content-Type", "application/manifest+json")
	case ".js":
		w.Header().Set("Content-Type", "text/javascript; charset=utf-8")
	case ".png":
		w.Header().Set("Content-Type", "image/png")
	case ".jpg":
		w.Header().Set("Content-Type", "image/jpeg")
	case ".woff2":
		w.Header().Set("Content-Type", "font/woff2")
	}
	// El trabajador de servicio se sirve SIN caché del navegador. Si se
	// quedara guardado, una versión nueva del aparato no llegaría nunca al
	// móvil: el trabajador viejo seguiría sirviendo el armazón viejo de su
	// propia caché, y desplegar no cambiaría nada de lo que se ve.
	if filepath.Base(ruta) == "sw.js" {
		w.Header().Set("Cache-Control", "no-cache")
	}
	_, _ = w.Write(datos)
}

func (c *Consola) fallo2(w http.ResponseWriter, status int, code, msg string) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(map[string]string{"code": code, "message": msg})
}
