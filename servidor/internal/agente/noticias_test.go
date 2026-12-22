package agente_test

import (
	"encoding/binary"
	"fmt"
	"net/http"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// puntero es lo que vería el aparato: la entidad y el documento al que apunta.
func (f *fix) puntero() (*merge.Entity, string) {
	f.t.Helper()
	ops, err := f.db.Ops()
	if err != nil {
		f.t.Fatal(err)
	}
	set := merge.New(esquema)
	set.ApplyAll(ops)
	var e *merge.Entity
	for _, x := range set.Entities() {
		if x.Type == noticias.Tipo {
			if e != nil {
				f.t.Fatal("hay dos entidades de noticias: el aparato solo mira una")
			}
			e = x
		}
	}
	if e == nil {
		return nil, ""
	}
	h, _ := e.Field(noticias.CampoHash)
	b, _, ok := f.db.Bajar(string(h))
	if !ok {
		f.t.Fatalf("el puntero apunta a %q, que no existe", h)
	}
	return e, string(b)
}

// leer hace lo que hace el aparato al acabar una noticia.
func (f *fix) leer(lam uint64, ids ...uint64) {
	f.t.Helper()
	e, _ := f.puntero()
	var v []byte
	for _, id := range ids {
		v = binary.BigEndian.AppendUint32(v, uint32(id))
	}
	if _, err := f.db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField,
		AuthorID: devID, AuthorKind: opfmt.AuthorDevice, Lamport: lam, EntityType: noticias.Tipo,
		Entity: e.ID, FieldID: noticias.CampoLeidas, FieldVersion: lam, Value: v}}); err != nil {
		f.t.Fatal(err)
	}
}

func lista(out map[string]any) []map[string]any {
	var r []map[string]any
	for _, x := range out["noticias"].([]any) {
		r = append(r, x.(map[string]any))
	}
	return r
}

func TestNoticiasDeUnDiaAOtro(t *testing.T) {
	f := nuevo(t)
	f.ok("POST", "/v1/agente/noticias",
		`{"titular":"Sube el pan","contenido":"## Precio\n\nEl **pan** sube. [Más](http://x.es)","fuente":"El País","fecha":"2026-12-22"}`)
	f.ok("POST", "/v1/agente/noticias", `[{"titular":"Llueve","contenido":"Mucho.","fecha":"2026-12-22"}]`)
	_, doc := f.puntero()
	quiere := "1 11 18 57\nSube el panEl País · 22 dic\x01Sube el pan\nEl País · 22 dic\n\x01Precio\nEl pan sube. Más\n"
	if !strings.HasPrefix(doc, "nitr0s-noticias 1\n"+quiere) {
		t.Fatalf("el documento no es el que lee el aparato:\n%q", doc)
	}

	f.leer(1, 1)
	out := f.ok("GET", "/v1/agente/noticias", "")
	if ns := lista(out); len(ns) != 2 || ns[0]["leida"] != true || ns[1]["leida"] != false || out["sin_leer"] != 1.0 {
		t.Fatalf("la leída no se ve: %v", out)
	}
	if ns := lista(f.ok("GET", "/v1/agente/noticias?pendientes=1", "")); len(ns) != 1 {
		t.Errorf("pendientes debería traer una: %v", ns)
	}

	// Mañana: una repetida, que sigue leída, y una nueva, que no lo está.
	f.ok("PUT", "/v1/agente/noticias",
		`[{"titular":"Sube el pan","contenido":"Otra vez.","fecha":"2026-12-23"},{"titular":"Nieva","contenido":"Poco.","fecha":"2026-12-23"}]`)
	ns := lista(f.ok("GET", "/v1/agente/noticias", ""))
	if len(ns) != 2 || ns[0]["titular"] != "Sube el pan" || ns[0]["leida"] != true ||
		ns[0]["contenido"] != "Otra vez." || ns[1]["titular"] != "Nieva" || ns[1]["leida"] != false {
		t.Fatalf("la edición nueva no es la que se pidió: %v", ns)
	}
	if _, doc := f.puntero(); strings.Contains(doc, "Llueve") {
		t.Error("lo que no venía en la edición nueva sigue en el aparato")
	}

	f.ok("DELETE", "/v1/agente/noticias?cuales=leidas", "")
	if ns := lista(f.ok("GET", "/v1/agente/noticias", "")); len(ns) != 1 || ns[0]["titular"] != "Nieva" {
		t.Fatalf("borrar las leídas dejó %v", ns)
	}
	f.ok("PATCH", "/v1/agente/noticias/"+ns[1]["clave"].(string), `{"contenido":"Mucho."}`)
	if _, doc := f.puntero(); !strings.Contains(doc, "Mucho.") {
		t.Error("la corrección no llegó al documento")
	}
	f.ok("DELETE", "/v1/agente/noticias/"+ns[1]["clave"].(string), "")
	if _, doc := f.puntero(); doc != "nitr0s-noticias 1\n" {
		t.Errorf("sin noticias el documento es solo la cabecera: %q", doc)
	}
}

func TestNoticiasQueNoEntran(t *testing.T) {
	f := nuevo(t)
	f.ok("POST", "/v1/agente/noticias", `{"titular":"La de antes","contenido":"x"}`)
	var muchas, gordas []string
	for i := 0; i <= noticias.MaxNoticias; i++ {
		muchas = append(muchas, fmt.Sprintf(`{"titular":"n%d","contenido":"x"}`, i))
	}
	for i := 0; i < 10; i++ {
		gordas = append(gordas, fmt.Sprintf(`{"titular":"g%d","contenido":"%s"}`, i, strings.Repeat("a", 11000)))
	}
	for _, c := range []struct {
		metodo, ruta, cuerpo, codigo string
		estado                       int
	}{
		{"POST", "", `{"contenido":"x"}`, "SIN-TITULAR", 400},
		{"POST", "", `{"titular":"x"}`, "SIN-CONTENIDO", 400},
		{"POST", "", `{"titular":"x","contenido":"y","foto":"z"}`, "CUERPO", 400},
		{"POST", "", `{"titular":"x","contenido":"y","fecha":"ayer"}`, "CUERPO", 400},
		{"POST", "", `{"titular":"` + strings.Repeat("a", 161) + `","contenido":"y"}`, "DEMASIADO-LARGO", 400},
		{"POST", "", `[{"titular":"x","contenido":"1"},{"titular":"x","contenido":"2"}]`, "REPETIDA", 409},
		{"PUT", "", "[" + strings.Join(muchas, ",") + "]", "NO-CABE", 409},
		{"PUT", "", "[" + strings.Join(gordas, ",") + "]", "NO-CABE", 409},
		{"PUT", "", `[]`, "LISTA-VACIA", 400},
		{"PUT", "", `null`, "SIN-TITULAR", 400},
		{"DELETE", "", "", "CUALES", 400},
		{"PATCH", "/99", `{"titular":"x"}`, "NO-ESTA", 404},
		{"PATCH", "/1", `{}`, "SIN-CAMBIOS", 400},
	} {
		cod, out := f.pide(c.metodo, "/v1/agente/noticias"+c.ruta, c.cuerpo, f.token)
		e, _ := out["error"].(map[string]any)
		if cod != c.estado || e["codigo"] != c.codigo {
			t.Errorf("%s %.40s: %d %v, se esperaba %d %s", c.metodo, c.cuerpo, cod, out, c.estado, c.codigo)
		}
	}
	if ns := lista(f.ok("GET", "/v1/agente/noticias", "")); len(ns) != 1 || ns[0]["titular"] != "La de antes" {
		t.Errorf("una petición rechazada ha cambiado algo: %v", ns)
	}
}

// Reemplazar la edición borra, así que un token de escribir no puede.
func TestReemplazarNoticiasPideBorrar(t *testing.T) {
	f := conAmbito(t, store.AmbitoEscribir)
	c := `[{"titular":"x","contenido":"y"}]`
	f.ok("POST", "/v1/agente/noticias", c)
	if cod, _ := f.pide("PUT", "/v1/agente/noticias", c, f.token); cod != http.StatusForbidden {
		t.Errorf("PUT con ámbito escribir devolvió %d", cod)
	}
}
