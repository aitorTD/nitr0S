package consola_test

import (
	"net/http"
	"net/http/cookiejar"
	"net/http/httptest"
	"os"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/consola"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// El directorio de verdad del aparato web. Se usa el real y no uno inventado a
// propósito: así esta prueba comprueba que lo que se despliega está completo,
// no que el servidor sepa servir ficheros que alguien le ponga delante.
const dirWeb = "../../../firmware/wasm"

func nuevoAparato(t *testing.T) *fix {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "a.db"))
	if err != nil {
		t.Fatal(err)
	}
	if err := db.AddUser("aitor", clave); err != nil {
		t.Fatal(err)
	}
	c, err := consola.New(db, consola.Config{
		ServerID: serverID, DeviceID: devID,
		Schema: merge.MapSchema{consola.TipoItem: merge.OwnerShared},
		Now:    func() time.Time { return time.Unix(1764300000, 0) },
	})
	if err != nil {
		t.Fatal(err)
	}
	mux := http.NewServeMux()
	c.Rutas(mux)
	c.RutasAparato(mux, dirWeb, 2001, nil)
	srv := httptest.NewServer(mux)
	jar, _ := cookiejar.New(nil)
	t.Cleanup(func() { srv.Close(); db.Close() })
	return &fix{t: t, db: db, srv: srv, cl: &http.Client{Jar: jar}}
}

// El armazón que el trabajador de servicio mete en caché. Si uno de estos no
// se sirve, instalarlo en la pantalla de inicio da una app que no abre sin
// red, y eso solo se descubriría con el móvil en la mano y sin cobertura.
var armazon = []struct{ ruta, tipo string }{
	{"/aparato/aparato.html", "text/html"},
	{"/aparato/aparato.wasm", "application/wasm"},
	{"/aparato/sw.js", "text/javascript"},
	{"/aparato/manifiesto.json", "application/manifest+json"},
	{"/aparato/icono-192.png", "image/png"},
	{"/aparato/icono-512.png", "image/png"},
	{"/aparato/icono-apple.png", "image/png"},
}

func TestElArmazonDelAparatoSeSirveEntero(t *testing.T) {
	f := nuevoAparato(t)
	f.entrar()
	for _, c := range armazon {
		resp, cuerpo := f.get(c.ruta)
		if resp.StatusCode != http.StatusOK {
			t.Errorf("%s: %d, debería ser 200", c.ruta, resp.StatusCode)
			continue
		}
		if ct := resp.Header.Get("Content-Type"); !strings.HasPrefix(ct, c.tipo) {
			t.Errorf("%s: se sirve como %q y debería ser %q", c.ruta, ct, c.tipo)
		}
		if len(cuerpo) == 0 {
			t.Errorf("%s: viene vacío", c.ruta)
		}
	}
}

// El trabajador de servicio no se puede guardar en la caché del navegador: si
// se guardara, una versión nueva del aparato no llegaría nunca al móvil.
func TestElTrabajadorDeServicioNoSeCachea(t *testing.T) {
	f := nuevoAparato(t)
	f.entrar()
	resp, _ := f.get("/aparato/sw.js")
	if cc := resp.Header.Get("Cache-Control"); cc != "no-cache" {
		t.Errorf("sw.js se sirve con Cache-Control %q, debería ser \"no-cache\"", cc)
	}
}

// Lo que el manifiesto promete tiene que existir, y lo que el trabajador dice
// que guarda también. Las dos listas se escriben a mano en ficheros distintos
// y es justo el sitio donde se queda una ruta vieja sin que nadie lo note.
func TestLoQueElManifiestoYElTrabajadorPrometenExiste(t *testing.T) {
	f := nuevoAparato(t)
	f.entrar()
	for _, fichero := range []string{"manifiesto.json", "sw.js"} {
		b, err := os.ReadFile(filepath.Join(dirWeb, fichero))
		if err != nil {
			t.Fatal(err)
		}
		citadas := rutasCitadas(string(b))
		// Si el extractor dejara de encontrar rutas, la prueba pasaría sin
		// comprobar nada. Se exige que encuentre las que de verdad hay.
		if len(citadas) < 3 {
			t.Fatalf("%s: solo se encontraron %d rutas citadas (%v); el extractor está roto",
				fichero, len(citadas), citadas)
		}
		for _, ruta := range citadas {
			if ruta == "/aparato/" {
				continue // es la propia página; se cubre más abajo
			}
			if resp, _ := f.get(ruta); resp.StatusCode != http.StatusOK {
				t.Errorf("%s cita %s y da %d", fichero, ruta, resp.StatusCode)
			}
		}
	}
	if resp, _ := f.get("/aparato/"); resp.StatusCode != http.StatusOK {
		t.Errorf("/aparato/ da %d", resp.StatusCode)
	}
}

// rutasCitadas saca las rutas "/aparato/..." que aparezcan entre comillas.
func rutasCitadas(s string) []string {
	var out []string
	vistas := map[string]bool{}
	for _, trozo := range strings.Split(s, "'") {
		for _, t2 := range strings.Split(trozo, "\"") {
			if strings.HasPrefix(t2, "/aparato/") && !vistas[t2] {
				vistas[t2] = true
				out = append(out, t2)
			}
		}
	}
	return out
}

// Sin sesión no se sirve nada del aparato: tener el enlace no puede ser
// suficiente, porque detrás están las listas y los tests de verdad.
func TestElAparatoNoSeSirveSinSesion(t *testing.T) {
	f := nuevoAparato(t)
	for _, c := range armazon {
		resp, _ := f.get(c.ruta)
		if resp.Request.URL.Path != "/login" {
			t.Errorf("%s sin sesión acaba en %s, debería acabar en /login",
				c.ruta, resp.Request.URL.Path)
		}
	}
}
