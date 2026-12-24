package consola_test

import (
	"bytes"
	"io"
	"mime/multipart"
	"net/http"
	"net/url"
	"regexp"
	"strings"
	"testing"
)

func (f *fix) sube(nombres ...string) string {
	f.t.Helper()
	var b bytes.Buffer
	m := multipart.NewWriter(&b)
	for _, n := range nombres {
		p, _ := m.CreateFormFile("libro", n)
		_, _ = p.Write([]byte("Texto de " + n))
	}
	m.Close()
	r, err := f.cl.Post(f.srv.URL+"/libros/subir", m.FormDataContentType(), &b)
	if err != nil {
		f.t.Fatal(err)
	}
	defer r.Body.Close()
	html, _ := io.ReadAll(r.Body)
	return string(html)
}

func TestLibrosSeSubenYSeQuitan(t *testing.T) {
	f := nuevo(t)
	if r, err := f.cl.Post(f.srv.URL+"/libros/subir", "multipart/form-data; boundary=x", strings.NewReader("--x--")); err != nil || r.Request.URL.Path != "/login" {
		t.Fatal("sin entrar se pueden subir libros")
	}
	f.entrar()
	html := f.sube("El <perro>.txt", "foto.jpg")
	for _, q := range []string{"«El &lt;perro&gt;» se descarga", "«foto.jpg» tiene que ser", "1 KB", "Se descarga al sincronizar"} {
		if !strings.Contains(html, q) {
			t.Errorf("no dice %q", q)
		}
	}
	if html = f.sube(); !strings.Contains(html, "Elige antes") {
		t.Error("sin fichero no dice nada")
	}
	if html = f.sube("a.txt", "b.txt"); !strings.Contains(html, "2 libros subidos") || !strings.Contains(html, "3 libros") {
		t.Error("varios a la vez")
	}
	hash := regexp.MustCompile(`name="hash" value="([0-9a-f]{64})"`).FindStringSubmatch(html)
	if hash == nil {
		t.Fatal("no se puede quitar ninguno")
	}
	if r, err := http.Get(f.srv.URL + "/libros"); err != nil || r.Request.URL.Path != "/login" {
		t.Error("la lista se ve sin entrar")
	}
	if _, html = f.post("/libros/quitar", url.Values{"hash": {hash[1]}}); !strings.Contains(html, "«b» quitado") || strings.Contains(html, hash[1]) {
		t.Error("no se quita")
	}
	if _, html = f.get("/buscar?q=perro"); !strings.Contains(html, `href="/libros"`) || !strings.Contains(html, "El &lt;") {
		t.Error("no se encuentra al buscar")
	}
}
