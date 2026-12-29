package consola_test

import (
	"bufio"
	"net/http"
	"net/http/httptest"
	"net/url"
	"regexp"
	"strings"
	"testing"
	"time"
)

var marcaDe = regexp.MustCompile(`data-marca="([^"]+)"`)

func TestLaPaginaSeEnteraDeLosCambios(t *testing.T) {
	f := nuevo(t)
	if resp, _ := f.get("/cambios"); resp.Request.URL.Path != "/login" {
		t.Fatalf("sin entrar se oyen los cambios: %s", resp.Request.URL)
	}
	// Con un plazo de lectura corto, como el de verdad pero en pequeño: no puede cortarla.
	corto := httptest.NewUnstartedServer(f.srv.Config.Handler)
	corto.Config.ReadTimeout, corto.Config.WriteTimeout = 200*time.Millisecond, 200*time.Millisecond
	corto.Start()
	defer corto.Close()
	f.entrar()
	_, h := f.get("/listas")
	m := marcaDe.FindStringSubmatch(h)
	if m == nil {
		t.Fatal("la página no dice de cuándo es")
	}

	resp, err := f.cl.Get(corto.URL + "/cambios")
	if err != nil {
		t.Fatal(err)
	}
	defer resp.Body.Close()
	if k := resp.Header.Get("Content-Type"); k != "text/event-stream" {
		t.Fatalf("Content-Type %q", k)
	}
	marcas := make(chan string, 8)
	go func() {
		defer close(marcas)
		for s := bufio.NewScanner(resp.Body); s.Scan(); {
			if v, ok := strings.CutPrefix(s.Text(), "data: "); ok {
				marcas <- v
			}
		}
	}()
	oye := func() string {
		t.Helper()
		select {
		case v, ok := <-marcas:
			if !ok {
				t.Fatal("se ha cortado")
			}
			return v
		case <-time.After(5 * time.Second):
			t.Fatal("no dice nada")
		}
		return ""
	}
	if v := oye(); v != m[1] {
		t.Errorf("recién pintada ya es vieja: %s y %s", m[1], v)
	}
	time.Sleep(500 * time.Millisecond)

	// Quien guarda se queda con una página que ya cuenta su cambio; las demás se enteran.
	_, h = f.post("/listas/crear", url.Values{"texto": {"Pan"}})
	v := oye()
	if v == m[1] {
		t.Error("guardar no cambia la marca")
	}
	if n := marcaDe.FindStringSubmatch(h); n == nil || n[1] != v {
		t.Errorf("la página de quien guarda: %v, y se avisa de %s", n, v)
	}
}

// Una página que se pone al día sola no se lleva el aviso que espera otra.
func TestPonerseAlDiaNoGastaElAviso(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.cl.CheckRedirect = func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }
	f.post("/listas/crear", url.Values{"texto": {" "}})
	req, _ := http.NewRequest("GET", f.srv.URL+"/listas", nil)
	req.Header.Set("X-Callado", "1")
	resp, err := f.cl.Do(req)
	if err != nil {
		t.Fatal(err)
	}
	b := new(strings.Builder)
	_, _ = bufio.NewReader(resp.Body).WriteTo(b)
	resp.Body.Close()
	noDebe(t, b.String(), "Escribe un texto")
	_, h := f.get("/listas")
	debe(t, h, "Escribe un texto")
}
