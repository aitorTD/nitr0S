package consola_test

import (
	"bytes"
	"encoding/hex"
	"io"
	"mime/multipart"
	"net/http"
	"net/url"
	"regexp"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/libros"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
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
	for _, q := range []string{"«El &lt;perro&gt;» se ha subido", "No se ha subido «foto.jpg». El archivo debe ser EPUB o TXT.", "1 KB", "Se descarga al sincronizar"} {
		if !strings.Contains(html, q) {
			t.Errorf("no dice %q", q)
		}
	}
	if html = f.sube(); !strings.Contains(html, "Selecciona al menos un libro") {
		t.Error("sin fichero no dice nada")
	}
	if html = f.sube("a.txt", "b.txt"); !strings.Contains(html, "Se han subido 2 libros") || !strings.Contains(html, "3 libros") {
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

// El aparato dice qué hay en su tarjeta: el segundo de los subidos, a medias, y otros dos.
func (f *fix) tarjeta(hash string) {
	f.t.Helper()
	b := []byte{1}
	h, _ := hex.DecodeString(hash[:8])
	for _, l := range []struct {
		pct           byte
		hash          []byte
		titulo, autor string
	}{{43, h, "a", ""}, {100, make([]byte, 4), "Secretos y <mentiras>", "Nativel Preciado"}, {0, make([]byte, 4), "La sombra del viento que nunca se acaba de leer del todo", ""}} {
		b = append(append(b, l.pct), l.hash...)
		b = append(append(b, byte(len(l.titulo))), l.titulo...)
		b = append(append(b, byte(len(l.autor))), l.autor...)
	}
	if _, err := f.db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: devID, AuthorKind: opfmt.AuthorDevice, Lamport: 900,
		EntityType: libros.TipoEstante, Entity: opfmt.EntityID{CreatorID: 0x03000000, CreatorSeq: 1000}, FieldID: libros.CampoEstante, FieldVersion: 1, Value: b}}); err != nil {
		f.t.Fatal(err)
	}
}

func TestLibrosSalenLosDeLaTarjeta(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	html := f.sube("a.txt", "b.txt")
	if strings.Contains(html, "barra-nota") {
		t.Error("dice por dónde va un libro del que el aparato no ha dicho nada")
	}
	f.tarjeta(regexp.MustCompile(`name="hash" value="([0-9a-f]{64})">\s*<button type="submit" aria-label="Quitar a"`).FindStringSubmatch(html)[1])
	_, html = f.get("/libros")
	for _, q := range []string{"4 libros", "43%", "100%", "Secretos y &lt;mentiras&gt;", "Nativel Preciado · En la SD", "1 por descargar", "width:43%"} {
		if !strings.Contains(html, q) {
			t.Errorf("no dice %q", q)
		}
	}
	if n := strings.Count(html, `action="/libros/quitar"`); n != 2 {
		t.Errorf("se pueden quitar %d, y son dos los subidos aquí", n)
	}
	if _, html = f.get("/buscar?q=nativel"); !strings.Contains(html, `href="/libros"`) {
		t.Error("los de la tarjeta no se encuentran al buscar")
	}
}
