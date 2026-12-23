package consola_test

import (
	"net/http"
	"regexp"
	"strings"
	"testing"
)

// Las letras que piden las páginas están, y se sirven antes de entrar.
func TestLasLetrasSeSirvenSinSesion(t *testing.T) {
	f := nuevo(t)
	_, h := f.get("/login")
	hoja := regexp.MustCompile(`/estatico/consola\.(css|js)\?v=[a-z0-9]+`).FindAllString(h, -1)
	if len(hoja) != 2 {
		t.Fatalf("la página pide %v", hoja)
	}
	if resp, js := f.get(hoja[1]); !strings.HasPrefix(resp.Header.Get("Content-Type"), "text/javascript") || !strings.Contains(js, "fetch(") {
		t.Errorf("el guion no llega: %d", resp.StatusCode)
	}
	resp, h := f.get(hoja[0])
	if !strings.HasPrefix(resp.Header.Get("Content-Type"), "text/css") {
		t.Errorf("la hoja no llega: %d", resp.StatusCode)
	}
	pide := regexp.MustCompile(`/letra/[A-Za-z]+\.woff2`).FindAllString(h, -1)
	if len(pide) != 4 {
		t.Fatalf("la página pide %v", pide)
	}
	for _, ruta := range pide {
		resp, cuerpo := f.get(ruta)
		if resp.StatusCode != http.StatusOK || resp.Header.Get("Content-Type") != "font/woff2" ||
			!strings.HasPrefix(cuerpo, "wOF2") {
			t.Errorf("%s: %d, %q", ruta, resp.StatusCode, resp.Header.Get("Content-Type"))
		}
	}
	for _, ruta := range []string{"/letra/nada.woff2", "/letra/..%2Fletra.go", "/letra/", "/estatico/", "/estatico/letra.go"} {
		if resp, _ := f.get(ruta); resp.StatusCode != http.StatusNotFound {
			t.Errorf("%s da %d", ruta, resp.StatusCode)
		}
	}
}

// La app del móvil ya no está: su dirección lleva a la consola y su trabajador se quita solo.
func TestLaAppDelMovilSeDespide(t *testing.T) {
	f := nuevo(t)
	resp, js := f.get("/aparato/sw.js")
	if resp.StatusCode != http.StatusOK || !strings.HasPrefix(resp.Header.Get("Content-Type"), "text/javascript") ||
		resp.Header.Get("Cache-Control") != "no-cache" || !strings.Contains(js, "unregister()") {
		t.Errorf("el trabajador: %d %v", resp.StatusCode, resp.Header)
	}
	if resp, _ := f.get("/tiempo"); resp.Request.URL.Path != "/login" {
		t.Errorf("el tiempo sin sesión acaba en %s", resp.Request.URL.Path)
	}
	f.entrar()
	for _, ruta := range []string{"/aparato", "/aparato/", "/aparato/aparato.wasm", "/aparato/credenciales"} {
		if resp, _ := f.get(ruta); resp.Request.URL.Path != "/" {
			t.Errorf("%s acaba en %s", ruta, resp.Request.URL.Path)
		}
	}
	if resp, _ := f.get("/tiempo"); resp.StatusCode != http.StatusNotFound {
		t.Errorf("sin servicio de tiempo da %d", resp.StatusCode)
	}
}
