package consola_test

import (
	"net/http"
	"net/url"
	"os"
	"regexp"
	"strconv"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/ajustes"
)

func TestElTemaSeCambiaYSeVeEnTodasPartes(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	hoja, err := os.ReadFile("estatico/temas.css")
	if err != nil {
		t.Fatal(err)
	}
	vistas := map[string]bool{}
	for i, nombre := range ajustes.Temas {
		f.post("/temas", url.Values{"tema": {strconv.Itoa(i)}})
		_, html := f.get("/temas")
		m := regexp.MustCompile(`<html lang="es" data-piel="(\w+)"`).FindStringSubmatch(html)
		if m == nil || vistas[m[1]] {
			t.Fatalf("%s: no tiene piel propia: %v", nombre, m)
		}
		vistas[m[1]] = true
		if i > 0 && !strings.Contains(string(hoja), ":root[data-piel="+m[1]+"]") {
			t.Errorf("%s: temas.css no tiene %q", nombre, m[1])
		}
		if n := strings.Count(html, `aria-pressed="true"`); n != 1 {
			t.Errorf("%s: %d puestos", nombre, n)
		}
		// Del que el firmware aún no trae hay que decirlo, y del que trae, no.
		if solo := i >= ajustes.EnElAparato; strings.Contains(html, "En uso, solo en el panel") != solo || strings.Contains(html, "todavía no tiene este tema") != solo {
			t.Errorf("%s: no dice bien dónde se ve", nombre)
		}
	}
	// Y la entrada, sin sesión, también lo lleva.
	r, err := http.Get(f.srv.URL + "/login")
	if err != nil {
		t.Fatal(err)
	}
	defer r.Body.Close()
	b := make([]byte, 400)
	n, _ := r.Body.Read(b)
	if !strings.Contains(string(b[:n]), `data-piel="alhambra"`) { // el último de la lista
		t.Errorf("la entrada: %s", b[:n])
	}
	for _, malo := range []string{strconv.Itoa(len(ajustes.Temas)), "-1", "", "x"} {
		if _, html := f.post("/temas", url.Values{"tema": {malo}}); !strings.Contains(html, "Ese tema no existe") {
			t.Errorf("tema %q: no lo rechaza", malo)
		}
	}
}

func TestLaAppStorePoneYQuita(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, html := f.get("/apps")
	for _, a := range ajustes.Apps {
		if !strings.Contains(html, `href="/apps?app=`+a.ID+`"`) {
			t.Errorf("no sale %s", a.ID)
		}
		_, ficha := f.get("/apps?app=" + a.ID)
		if !strings.Contains(ficha, "<h1>"+a.Nombre+"</h1>") || !strings.Contains(ficha, "/captura/"+a.ID+"-0.png") {
			t.Errorf("%s: ficha a medias", a.ID)
		}
		// Su dibujo, en la página y no solo nombrado.
		m := regexp.MustCompile(`app-ico"><svg[^>]*><use href="#(i-\w+)"`).FindStringSubmatch(ficha)
		if m == nil || !strings.Contains(ficha, `<symbol id="`+m[1]+`"`) {
			t.Errorf("%s: sin dibujo %v", a.ID, m)
		}
	}
	quitar, obtener := `aria-label="Quitar Notas"`, `aria-label="Añadir Notas"`
	if !strings.Contains(html, obtener) {
		t.Error("Notas no viene puesta")
	}
	_, html = f.post("/apps/poner", url.Values{"id": {"notas"}, "hecho": {"1"}, "a": {"lista"}})
	if !strings.Contains(html, quitar) || !strings.Contains(html, " se añadirá al dispositivo al sincronizar.") || !strings.Contains(html, "Deshacer") {
		t.Error("no la ha puesto, o no lo dice")
	}
	// El Deshacer del aviso desde la ficha vuelve a la ficha.
	r, html := f.post("/apps/poner", url.Values{"id": {"notas"}, "hecho": {"0"}, "a": {"ficha"}})
	if !strings.Contains(html, obtener) || r.Request.URL.String() != f.srv.URL+"/apps?app=notas" {
		t.Errorf("no la ha quitado, o acaba en %s", r.Request.URL)
	}
	for _, mala := range []string{"ajustes", "tienda", "", "../x"} {
		if _, html := f.post("/apps/poner", url.Values{"id": {mala}, "hecho": {"0"}}); !strings.Contains(html, "Esa aplicación no existe") {
			t.Errorf("%q no se puede quitar", mala)
		}
	}
}

func TestLasCapturasPidenSesionYNoSalenDeSuCarpeta(t *testing.T) {
	f := nuevo(t)
	cl := &http.Client{CheckRedirect: func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }}
	r, err := cl.Get(f.srv.URL + "/captura/inicio-0.png")
	if err != nil || r.StatusCode == http.StatusOK {
		t.Errorf("sin sesión: %v %v", r, err)
	}
	f.entrar()
	if r, b := f.get("/captura/inicio-6.png"); r.StatusCode != 200 || r.Header.Get("Content-Type") != "image/png" || len(b) < 500 {
		t.Errorf("captura: %d", r.StatusCode)
	}
	for _, x := range []string{"inicio-99.png", "..%2fcatalogo.json", "..%2f..%2fajustes.go"} {
		if r, _ := f.get("/captura/" + x); r.StatusCode != http.StatusNotFound {
			t.Errorf("%s: %d", x, r.StatusCode)
		}
	}
}
