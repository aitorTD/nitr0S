package consola_test

import (
	"compress/gzip"
	"crypto/sha256"
	"encoding/base64"
	"encoding/json"
	"io"
	"net/http"
	"net/url"
	"regexp"
	"strings"
	"testing"
)

// Los guiones van en su fichero: el único que va dentro de la página es el del tema, y la CSP lo
// deja pasar por su huella. Un guion metido en un dato no se ejecuta.
func TestLaCSPSoloDejaElGuionDelTema(t *testing.T) {
	f := nuevo(t)
	dentro := regexp.MustCompile(`(?s)<script>(.*?)</script>`)
	atributo := regexp.MustCompile(`<[a-z][^>]*\son[a-z]+=`)
	mira := func(ruta string) {
		t.Helper()
		resp, h := f.get(ruta)
		csp := resp.Header.Get("Content-Security-Policy")
		guiones := dentro.FindAllStringSubmatch(h, -1)
		if len(guiones) != 1 {
			t.Fatalf("%s: %d guiones dentro de la página, y tiene que haber uno", ruta, len(guiones))
		}
		s := sha256.Sum256([]byte(guiones[0][1]))
		if !strings.Contains(csp, "'sha256-"+base64.StdEncoding.EncodeToString(s[:])+"'") {
			t.Errorf("%s: la CSP no lleva la huella del guion", ruta)
		}
		de, _, _ := strings.Cut(csp[strings.Index(csp, "script-src"):], ";")
		if strings.Contains(de, "unsafe") {
			t.Errorf("%s: %s", ruta, de)
		}
		if a := atributo.FindString(h); a != "" {
			t.Errorf("%s: lleva un guion en un atributo, que la CSP no deja correr: %s", ruta, a)
		}
	}
	mira("/login")
	f.entrar()
	for _, r := range []string{"/", "/listas", "/recordatorios", "/calendario", "/horario", "/notas", "/clima", "/noticias", "/libros",
		"/estadisticas", "/bancos", "/resultados", "/apps", "/temas", "/bateria", "/conflictos", "/ajustes", "/agentes", "/versiones", "/buscar?q=a", "/cascaron"} {
		mira(r)
	}
}

// El armazón se queda guardado en el navegador: ni un dato, ni siquiera cuándo sincronizó el
// aparato. Y hay que haber entrado para pedirlo.
func TestElCascaronNoLlevaDatos(t *testing.T) {
	f := nuevo(t)
	if resp, _ := f.get("/cascaron"); resp.Request.URL.Path != "/login" {
		t.Errorf("sin sesión acaba en %s", resp.Request.URL.Path)
	}
	f.entrar()
	f.post("/listas/crear", url.Values{"texto": {"Algo privado"}})
	f.post("/notas/crear", url.Values{"texto": {"Otra cosa mía"}})
	_, h := f.get("/cascaron")
	debe(t, h, `class="marco hueco"`, `href="/listas"`)
	noDebe(t, h, "privado", "cosa mía", "incronizado", `class="n"`)
}

func TestLoQueSeInstala(t *testing.T) {
	f := nuevo(t)
	resp, h := f.get("/app.webmanifest")
	if c := resp.Header.Get("Content-Type"); c != "application/manifest+json" {
		t.Errorf("Content-Type %q", c)
	}
	var m struct {
		Name, Display, Start_url string
		Icons                    []struct{ Src, Type string }
	}
	if err := json.Unmarshal([]byte(h), &m); err != nil {
		t.Fatal(err)
	}
	if m.Name != "nitr0S" || m.Display != "standalone" || m.Start_url != "/" || len(m.Icons) < 2 {
		t.Errorf("%+v", m)
	}
	for _, i := range m.Icons {
		if resp, _ := f.get(i.Src); resp.StatusCode != 200 || resp.Header.Get("Content-Type") != i.Type {
			t.Errorf("%s: %d %s", i.Src, resp.StatusCode, resp.Header.Get("Content-Type"))
		}
	}
	resp, h = f.get("/sw.js")
	if resp.Header.Get("Cache-Control") != "no-cache" {
		t.Error("el trabajador tiene que poder cambiar con cada versión")
	}
	paginas := regexp.MustCompile(strings.ReplaceAll(regexp.MustCompile(`PAGINAS = /(.*?)\$/,`).FindStringSubmatch(h)[1], `\/`, "/") + "$")
	for r, va := range map[string]bool{"/": true, "/listas": true, "/versiones": true, "/login": false, "/logout": false, "/v1/agente": false, "/cascaron": false, "/listas/crear": false} {
		if paginas.MatchString(r) != va {
			t.Errorf("%s: el armazón lo abre=%v", r, !va)
		}
	}
}

func TestLasPaginasVanComprimidas(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, claro := f.get("/ajustes")
	pide := func(ruta, acepta string) (*http.Response, []byte) {
		t.Helper()
		q, _ := http.NewRequest("GET", f.srv.URL+ruta, nil)
		q.Header.Set("Accept-Encoding", acepta)
		resp, err := f.cl.Do(q)
		if err != nil {
			t.Fatal(err)
		}
		defer resp.Body.Close()
		b, _ := io.ReadAll(resp.Body)
		return resp, b
	}
	resp, b := pide("/ajustes", "gzip, br")
	if resp.Header.Get("Content-Encoding") != "gzip" || !strings.Contains(resp.Header.Get("Vary"), "Accept-Encoding") {
		t.Fatalf("cabeceras: %v", resp.Header)
	}
	if len(b)*3 > len(claro) {
		t.Errorf("%d bytes de %d", len(b), len(claro))
	}
	z, err := gzip.NewReader(strings.NewReader(string(b)))
	if err != nil {
		t.Fatal(err)
	}
	if h, err := io.ReadAll(z); err != nil || !strings.Contains(string(h), "<h1>Ajustes</h1>") {
		t.Errorf("no se descomprime en la página: %v", err)
	}
	if resp, b = pide("/ajustes", "identity"); resp.Header.Get("Content-Encoding") != "" || !strings.Contains(string(b), "<h1>Ajustes</h1>") {
		t.Error("a quien no lo acepta le llega comprimida")
	}
	if resp, _ = pide("/estatico/consola.css", "gzip"); resp.Header.Get("Content-Encoding") != "gzip" {
		t.Error("la hoja de estilo va sin comprimir")
	}
}
