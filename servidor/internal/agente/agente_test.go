package agente_test

import (
	"bytes"
	"encoding/json"
	"fmt"
	"io"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/agente"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

const (
	serverID uint64 = 1
	devID    uint64 = 0xD0
)

var esquema = merge.MapSchema{agente.TipoItem: merge.OwnerShared}

type fix struct {
	t     *testing.T
	db    *store.DB
	srv   *httptest.Server
	token string
	id    uint64
}

func nuevo(t *testing.T) *fix {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "a.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	id, token, err := db.CrearAgente("Instinct")
	if err != nil {
		t.Fatal(err)
	}
	mux := http.NewServeMux()
	agente.New(db, agente.Config{Schema: esquema}).Rutas(mux)
	srv := httptest.NewServer(mux)
	t.Cleanup(srv.Close)
	return &fix{t: t, db: db, srv: srv, token: token, id: id}
}

func (f *fix) pide(metodo, ruta, cuerpo, token string) (int, map[string]any) {
	f.t.Helper()
	var r io.Reader
	if cuerpo != "" {
		r = strings.NewReader(cuerpo)
	}
	req, err := http.NewRequest(metodo, f.srv.URL+ruta, r)
	if err != nil {
		f.t.Fatal(err)
	}
	if token != "" {
		req.Header.Set("Authorization", "Bearer "+token)
	}
	resp, err := http.DefaultClient.Do(req)
	if err != nil {
		f.t.Fatal(err)
	}
	defer resp.Body.Close()
	var out map[string]any
	b, _ := io.ReadAll(resp.Body)
	_ = json.Unmarshal(b, &out)
	return resp.StatusCode, out
}

func (f *fix) ok(metodo, ruta, cuerpo string) map[string]any {
	f.t.Helper()
	cod, out := f.pide(metodo, ruta, cuerpo, f.token)
	if cod < 200 || cod > 299 {
		f.t.Fatalf("%s %s devolvió %d: %v", metodo, ruta, cod, out)
	}
	return out
}

// --- La puerta ----------------------------------------------------------------

func TestSinTokenNoSeEntra(t *testing.T) {
	f := nuevo(t)
	for _, c := range []struct{ metodo, ruta string }{
		{"GET", "/v1/agente/items"},
		{"POST", "/v1/agente/items"},
		{"GET", "/v1/agente/salud"},
	} {
		if cod, _ := f.pide(c.metodo, c.ruta, `{"texto":"x"}`, ""); cod != http.StatusUnauthorized {
			t.Errorf("%s %s sin token devolvió %d, debería ser 401", c.metodo, c.ruta, cod)
		}
	}
	if cod, _ := f.pide("GET", "/v1/agente/items", "", "nitr0s_inventado"); cod != http.StatusUnauthorized {
		t.Errorf("un token inventado devolvió %d, debería ser 401", cod)
	}
}

// Revocar tiene que cortar de verdad, y en el acto: es lo único que se puede
// hacer cuando un token se escapa.
func TestRevocarCortaElPaso(t *testing.T) {
	f := nuevo(t)
	f.ok("GET", "/v1/agente/salud", "")
	if err := f.db.RevocarAgente(f.id); err != nil {
		t.Fatal(err)
	}
	if cod, _ := f.pide("GET", "/v1/agente/salud", "", f.token); cod != http.StatusUnauthorized {
		t.Fatalf("tras revocar, el token devolvió %d; tiene que ser 401", cod)
	}
	// Pero el agente sigue listado: lo que escribió lleva su identificador y
	// hace falta poder decir de quién era.
	ags, err := f.db.Agentes()
	if err != nil || len(ags) != 1 || !ags[0].Revocado {
		t.Fatalf("el agente revocado debe seguir en la lista, marcado: %v %v", ags, err)
	}
}

// --- Escribir -----------------------------------------------------------------

func TestInstinctEscribeConSuPropioIdentificador(t *testing.T) {
	f := nuevo(t)
	out := f.ok("POST", "/v1/agente/items", `{"texto":"pilas AAA"}`)
	clave, _ := out["clave"].(string)
	if clave == "" {
		t.Fatalf("crear debe devolver la clave del artículo: %v", out)
	}

	ops, err := f.db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	if len(ops) != 2 {
		t.Fatalf("crear un artículo son dos operaciones (crear y poner el texto), hubo %d", len(ops))
	}
	for _, op := range ops {
		if op.AuthorKind != opfmt.AuthorAgent {
			t.Errorf("la operación debe ir firmada como agente, fue %d", op.AuthorKind)
		}
		if op.AuthorID != f.id {
			t.Errorf("author_id %d, debería ser el del agente (%d)", op.AuthorID, f.id)
		}
		if op.Entity.CreatorID != f.id {
			t.Errorf("la entidad la crea el agente, así que su creator_id debe ser %d y es %d",
				f.id, op.Entity.CreatorID)
		}
	}
	// Y se lee de vuelta, marcado como suyo.
	lista := f.ok("GET", "/v1/agente/items", "")
	items, _ := lista["items"].([]any)
	if len(items) != 1 {
		t.Fatalf("debería verse un artículo, hay %d", len(items))
	}
	it, _ := items[0].(map[string]any)
	if it["texto"] != "pilas AAA" || it["mio"] != true {
		t.Fatalf("el artículo leído no cuadra: %v", it)
	}
}

func TestEditarMarcarYBorrar(t *testing.T) {
	f := nuevo(t)
	clave := f.ok("POST", "/v1/agente/items", `{"texto":"pan"}`)["clave"].(string)

	f.ok("PATCH", "/v1/agente/items/"+clave, `{"texto":"pan de centeno","hecho":true}`)
	it := primerItem(t, f.ok("GET", "/v1/agente/items", ""))
	if it["texto"] != "pan de centeno" || it["hecho"] != true {
		t.Fatalf("la edición no se ve: %v", it)
	}

	f.ok("DELETE", "/v1/agente/items/"+clave, "")
	if n := len(f.ok("GET", "/v1/agente/items", "")["items"].([]any)); n != 0 {
		t.Fatalf("el borrado debe salir de la lista, siguen %d", n)
	}
	// Pero el borrado es un valor: sigue estando si se pide.
	con := f.ok("GET", "/v1/agente/items?borrados=1", "")
	if n := len(con["items"].([]any)); n != 1 {
		t.Fatalf("el borrado debe seguir ahí al pedirlo, hay %d", n)
	}
	// Y borrar dos veces no es un error: el resultado es el que se pedía.
	if cod, _ := f.pide("DELETE", "/v1/agente/items/"+clave, "", f.token); cod != http.StatusOK {
		t.Fatalf("borrar lo ya borrado devolvió %d", cod)
	}
}

func primerItem(t *testing.T, out map[string]any) map[string]any {
	t.Helper()
	items, _ := out["items"].([]any)
	if len(items) == 0 {
		t.Fatal("no hay ningún artículo")
	}
	m, _ := items[0].(map[string]any)
	return m
}

// --- Lo que NO puede hacer ----------------------------------------------------

func TestNoSeTraganLasPeticionesMalas(t *testing.T) {
	f := nuevo(t)
	casos := []struct {
		nombre, metodo, ruta, cuerpo string
		esperado                     int
	}{
		{"texto vacío", "POST", "/v1/agente/items", `{"texto":"   "}`, http.StatusBadRequest},
		{"texto larguísimo", "POST", "/v1/agente/items",
			`{"texto":"` + strings.Repeat("x", agente.MaxTexto+1) + `"}`, http.StatusBadRequest},
		{"campo que no existe", "POST", "/v1/agente/items",
			`{"texto":"pan","prioridad":3}`, http.StatusBadRequest},
		{"clave inventada", "PATCH", "/v1/agente/items/9-9", `{"texto":"x"}`, http.StatusNotFound},
		{"clave con mala forma", "PATCH", "/v1/agente/items/abc", `{"texto":"x"}`, http.StatusBadRequest},
		{"editar sin pedir nada", "PATCH", "/v1/agente/items/1-1", `{}`, http.StatusBadRequest},
	}
	for _, c := range casos {
		cod, out := f.pide(c.metodo, c.ruta, c.cuerpo, f.token)
		if cod != c.esperado {
			t.Errorf("%s: devolvió %d y se esperaba %d (%v)", c.nombre, cod, c.esperado, out)
		}
		if _, hay := out["error"]; !hay {
			t.Errorf("%s: un rechazo tiene que explicarse, y no trae error: %v", c.nombre, out)
		}
	}
	// Un campo desconocido no puede colarse en silencio: al otro lado hay un
	// asistente que no puede preguntar por qué no pasó nada.
	if n, _ := f.db.Ops(); len(n) != 0 {
		t.Fatalf("ninguna petición mala debería haber escrito, y hay %d operaciones", len(n))
	}
}

// salud tiene que decir también lo que NO se puede, que es lo que un asistente
// no puede averiguar probando sin hacer destrozos.
func TestSaludDiceQueSePuedeYQueNo(t *testing.T) {
	f := nuevo(t)
	out := f.ok("GET", "/v1/agente/salud", "")
	if out["agente"] != "Instinct" {
		t.Errorf("salud debe decir quién eres: %v", out["agente"])
	}
	if _, hay := out["no_puedo"]; !hay {
		t.Error("salud debe decir también lo que no se puede")
	}
	if p, _ := out["puedo"].([]any); len(p) < 4 {
		t.Errorf("salud debe listar las rutas: %v", out["puedo"])
	}
}

// --- El criterio del brief ----------------------------------------------------
//
// «un ítem escrito por Instinct que sobrevive o aparece en el registro de
// conflictos». Las dos mitades, porque son las dos verdaderas: lo que no choca
// sobrevive, y lo que choca con el aparato no se pierde en silencio.

func TestUnItemDeInstinctSobrevive(t *testing.T) {
	f := nuevo(t)
	f.ok("POST", "/v1/agente/items", `{"texto":"cuchillas de afeitar"}`)

	// El aparato manda lo suyo, que no toca lo del agente.
	ops, _ := f.db.Ops()
	ent := opfmt.EntityID{CreatorID: devID, CreatorSeq: 1}
	delAparato := []opfmt.Op{
		{Schema: opfmt.SchemaVersion, Kind: opfmt.OpCreate, AuthorID: devID,
			AuthorKind: opfmt.AuthorDevice, Lamport: 1, EntityType: agente.TipoItem, Entity: ent},
		{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: devID,
			AuthorKind: opfmt.AuthorDevice, Lamport: 2, EntityType: agente.TipoItem,
			Entity: ent, FieldID: agente.CampoTexto, FieldVersion: 1, Value: []byte("leche")},
	}
	if _, err := f.db.PutOps(delAparato); err != nil {
		t.Fatal(err)
	}

	set := merge.New(esquema)
	todas, _ := f.db.Ops()
	set.ApplyAll(todas)
	if len(todas) != len(ops)+2 {
		t.Fatalf("deberían convivir las operaciones de los dos: %d", len(todas))
	}
	var visto bool
	for _, e := range set.Entities() {
		if v, ok := e.Field(agente.CampoTexto); ok && string(v) == "cuchillas de afeitar" {
			visto = true
			if e.ID.CreatorID != f.id {
				t.Errorf("el artículo debe seguir siendo del agente, y su creador es %d", e.ID.CreatorID)
			}
		}
	}
	if !visto {
		t.Fatal("el artículo de Instinct tiene que sobrevivir a la fusión")
	}
}

func TestSiChocaConElAparatoGanaElAparatoYQuedaConstancia(t *testing.T) {
	f := nuevo(t)
	clave := f.ok("POST", "/v1/agente/items", `{"texto":"detergente"}`)["clave"].(string)

	var ent opfmt.EntityID
	if _, err := fmtSscan(clave, &ent); err != nil {
		t.Fatal(err)
	}

	// El aparato toca EL MISMO campo de la MISMA entidad, con el mismo tiempo
	// lógico: ahí es donde «gana el dispositivo» deja de ser una frase.
	delAparato := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: devID,
		AuthorKind: opfmt.AuthorDevice, Lamport: 2, EntityType: agente.TipoItem,
		Entity: ent, FieldID: agente.CampoTexto, FieldVersion: 1, Value: []byte("lavavajillas"),
	}
	if _, err := f.db.PutOps([]opfmt.Op{delAparato}); err != nil {
		t.Fatal(err)
	}

	set := merge.New(esquema)
	todas, _ := f.db.Ops()
	set.ApplyAll(todas)
	en, ok := set.Entity(ent)
	if !ok {
		t.Fatal("la entidad tiene que existir")
	}
	v, _ := en.Field(agente.CampoTexto)
	if !bytes.Equal(v, []byte("lavavajillas")) {
		t.Fatalf("en la lista de la compra manda el aparato, y quedó %q", v)
	}
	if len(set.Conflicts) == 0 {
		t.Fatal("perder no puede ser en silencio: tiene que quedar en el registro de conflictos")
	}
}

// fmtSscan parsea «creador-número», que es como viaja la clave de un artículo.
func fmtSscan(s string, e *opfmt.EntityID) (int, error) {
	return fmt.Sscanf(s, "%d-%d", &e.CreatorID, &e.CreatorSeq)
}
