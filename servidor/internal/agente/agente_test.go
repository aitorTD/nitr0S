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

var esquema = merge.MapSchema{
	agente.TipoItem:         merge.OwnerShared,
	agente.TipoRecordatorio: merge.OwnerShared,
	agente.TipoBanco:        merge.OwnerServer,
}

const bancoBueno = `{
  "bank_id": 1001,
  "nombre": "Farmacología, tema 3",
  "preguntas": [
    {"question_id": 1, "bank_id": 1001, "enunciado": "¿Vida media?", "opciones": ["2 h","6 h"], "correcta": 1}
  ]
}`

type fix struct {
	t     *testing.T
	db    *store.DB
	srv   *httptest.Server
	token string
	id    uint64
}

func nuevo(t *testing.T) *fix { return conAmbito(t, store.AmbitoBorrar) }

func conAmbito(t *testing.T, amb store.Ambito) *fix {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "a.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	id, token, err := db.CrearAgente("Instinct", amb)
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
	elems, _ := lista["elementos"].([]any)
	if len(elems) != 1 {
		t.Fatalf("debería verse un artículo, hay %d", len(elems))
	}
	it, _ := elems[0].(map[string]any)
	campos, _ := it["campos"].(map[string]any)
	if campos["texto"] != "pilas AAA" || it["mio"] != true {
		t.Fatalf("el artículo leído no cuadra: %v", it)
	}
}

func TestEditarMarcarYBorrar(t *testing.T) {
	f := nuevo(t)
	clave := f.ok("POST", "/v1/agente/items", `{"texto":"pan"}`)["clave"].(string)

	f.ok("PATCH", "/v1/agente/items/"+clave, `{"texto":"pan de centeno","hecho":true}`)
	c := campos(t, f.ok("GET", "/v1/agente/items", ""))
	if c["texto"] != "pan de centeno" || c["hecho"] != true {
		t.Fatalf("la edición no se ve: %v", c)
	}

	f.ok("DELETE", "/v1/agente/items/"+clave, "")
	if n := len(f.ok("GET", "/v1/agente/items", "")["elementos"].([]any)); n != 0 {
		t.Fatalf("el borrado debe salir de la lista, siguen %d", n)
	}
	// Pero el borrado es un valor: sigue estando si se pide.
	con := f.ok("GET", "/v1/agente/items?borrados=1", "")
	if n := len(con["elementos"].([]any)); n != 1 {
		t.Fatalf("el borrado debe seguir ahí al pedirlo, hay %d", n)
	}
	// Y borrar dos veces no es un error: el resultado es el que se pedía.
	if cod, _ := f.pide("DELETE", "/v1/agente/items/"+clave, "", f.token); cod != http.StatusOK {
		t.Fatalf("borrar lo ya borrado devolvió %d", cod)
	}
}

func campos(t *testing.T, out map[string]any) map[string]any {
	t.Helper()
	elems, _ := out["elementos"].([]any)
	if len(elems) == 0 {
		t.Fatal("no hay ningún elemento")
	}
	m, _ := elems[0].(map[string]any)
	c, _ := m["campos"].(map[string]any)
	return c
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
		{"campo de otra app", "POST", "/v1/agente/items",
			`{"texto":"pan","cuando":"2026-12-24T09:00:00Z"}`, http.StatusBadRequest},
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

// --- Ámbitos ------------------------------------------------------------------
//
// El brief pide que el contrato de la API lleve «sus ámbitos». Un ámbito que
// no se comprueba en cada ruta no es un ámbito: es una etiqueta.
func TestElAmbitoAcotaDeVerdad(t *testing.T) {
	casos := []struct {
		ambito store.Ambito
		crear  int // lo que debe devolver POST /items
		borrar int // y DELETE
	}{
		{store.AmbitoLeer, http.StatusForbidden, http.StatusForbidden},
		{store.AmbitoEscribir, http.StatusCreated, http.StatusForbidden},
		{store.AmbitoBorrar, http.StatusCreated, http.StatusOK},
	}
	for _, c := range casos {
		f := conAmbito(t, c.ambito)
		// Leer lo puede cualquiera de los tres: es el escalón de abajo.
		if cod, _ := f.pide("GET", "/v1/agente/items", "", f.token); cod != http.StatusOK {
			t.Errorf("ámbito %s: leer devolvió %d", c.ambito, cod)
		}
		cod, out := f.pide("POST", "/v1/agente/items", `{"texto":"pan"}`, f.token)
		if cod != c.crear {
			t.Errorf("ámbito %s: crear devolvió %d y se esperaba %d (%v)", c.ambito, cod, c.crear, out)
		}
		clave := "1-1"
		if cod == http.StatusCreated {
			clave, _ = out["clave"].(string)
		}
		if cod, _ := f.pide("DELETE", "/v1/agente/items/"+clave, "", f.token); cod != c.borrar {
			t.Errorf("ámbito %s: borrar devolvió %d y se esperaba %d", c.ambito, cod, c.borrar)
		}
	}
}

// Quedarse corto de ámbito es 403 y no 401: el token vale, lo que no alcanza
// es el permiso. Dicho así, al otro lado se sabe que reintentar no sirve.
func TestFaltarAmbitoNoEsFaltarToken(t *testing.T) {
	f := conAmbito(t, store.AmbitoLeer)
	cod, out := f.pide("POST", "/v1/agente/items", `{"texto":"pan"}`, f.token)
	if cod != http.StatusForbidden {
		t.Fatalf("devolvió %d, debería ser 403", cod)
	}
	e, _ := out["error"].(map[string]any)
	if e["codigo"] != "SIN-AMBITO" {
		t.Fatalf("el código debe decir que es el ámbito: %v", out)
	}
	// Y no ha escrito nada.
	if ops, _ := f.db.Ops(); len(ops) != 0 {
		t.Fatalf("un rechazo por ámbito no puede escribir, y hay %d operaciones", len(ops))
	}
}

// salud tiene que enseñar lo que ESTE token puede, no la lista de rutas que
// existen: un asistente que lee una ruta que luego le dan con un 403 la
// intentará igual.
func TestSaludSoloEnseñaLoQueEsteTokenPuede(t *testing.T) {
	f := conAmbito(t, store.AmbitoEscribir)
	out := f.ok("GET", "/v1/agente/salud", "")
	if out["ambito"] != string(store.AmbitoEscribir) {
		t.Errorf("salud debe decir el ámbito: %v", out["ambito"])
	}
	puedo, _ := out["puedo"].([]any)
	for _, r := range puedo {
		if strings.HasPrefix(r.(string), "DELETE") {
			t.Errorf("con ámbito «escribir», borrar no debe salir en «puedo»: %v", puedo)
		}
	}
	vedadas, _ := out["no_puedo_por_ambito"].([]any)
	if len(vedadas) == 0 {
		t.Error("debería decir que borrar le está vedado")
	}
	for _, v := range vedadas {
		if !strings.HasPrefix(v.(string), "DELETE") {
			t.Errorf("con ámbito «escribir» lo único vedado es borrar, y sale %q", v)
		}
	}
}

// --- Auditoría ----------------------------------------------------------------
//
// La otra mitad de lo que el brief pide. El dato ya estaba en el registro; lo
// que hacía falta era poder mirarlo, y que dijera también qué fue de ello.
func TestLaAuditoriaCuentaQueEscribioYQuePerdio(t *testing.T) {
	f := nuevo(t)
	clave := f.ok("POST", "/v1/agente/items", `{"texto":"detergente"}`)["clave"].(string)

	ap, err := f.db.Auditoria(0, 50)
	if err != nil {
		t.Fatal(err)
	}
	if len(ap) != 2 {
		t.Fatalf("crear son dos operaciones y la auditoría trae %d", len(ap))
	}
	var vioTexto bool
	for _, a := range ap {
		if a.Agente != "Instinct" {
			t.Errorf("el apunte debe decir de quién es, y dice %q", a.Agente)
		}
		if a.Accion == "cambió el texto" && a.Valor == "detergente" {
			vioTexto = true
		}
		if a.Perdio {
			t.Errorf("todavía no ha perdido nada: %v", a)
		}
	}
	if !vioTexto {
		t.Fatalf("la auditoría debe decir qué escribió, en palabras: %v", ap)
	}

	// Ahora el aparato le pisa el texto, y la auditoría tiene que decirlo.
	var ent opfmt.EntityID
	if _, err := fmtSscan(clave, &ent); err != nil {
		t.Fatal(err)
	}
	if _, err := f.db.PutOps([]opfmt.Op{{
		Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: devID,
		AuthorKind: opfmt.AuthorDevice, Lamport: 2, EntityType: agente.TipoItem,
		Entity: ent, FieldID: agente.CampoTexto, FieldVersion: 1, Value: []byte("lavavajillas"),
	}}); err != nil {
		t.Fatal(err)
	}
	// La fusión es la que anota el conflicto, así que hay que pasar por ella.
	set := merge.New(esquema)
	todas, _ := f.db.Ops()
	set.ApplyAll(todas)
	if err := f.db.PutConflicts(set.Conflicts); err != nil {
		t.Fatal(err)
	}

	ap, _ = f.db.Auditoria(0, 50)
	var vioPerdida bool
	for _, a := range ap {
		if a.Perdio {
			vioPerdida = true
			if a.GanoOtro != "lavavajillas" {
				t.Errorf("debe decir con qué se quedó el sistema, y dice %q", a.GanoOtro)
			}
		}
	}
	if !vioPerdida {
		t.Fatal("lo que perdió contra el aparato tiene que verse en la auditoría")
	}
}

// --- Recordatorios ------------------------------------------------------------
//
// La segunda app que el agente sabe escribir. Son objetivo de v1 desde la
// primera línea del brief y hasta ahora no existían: la portada del móvil
// decía literalmente «todavía no hay app de recordatorios».
func TestRecordatoriosConHora(t *testing.T) {
	f := nuevo(t)
	out := f.ok("POST", "/v1/agente/recordatorios",
		`{"texto":"Medicamento","cuando":"2026-12-24T09:00:00Z"}`)
	clave, _ := out["clave"].(string)
	if clave == "" {
		t.Fatalf("crear debe devolver la clave: %v", out)
	}

	c := campos(t, f.ok("GET", "/v1/agente/recordatorios", ""))
	if c["texto"] != "Medicamento" {
		t.Fatalf("el texto no cuadra: %v", c)
	}
	if c["cuando"] != "2026-12-24T09:00:00Z" {
		t.Fatalf("la hora tiene que volver tal cual se puso, y vuelve %v", c["cuando"])
	}

	// Y viaja como ENTERO, no como texto: el documento del planificador fija
	// que la aritmética con fechas sea entera para que el C del aparato y el
	// Go del servidor den el mismo resultado.
	ops, _ := f.db.Ops()
	var vioHora bool
	for _, op := range ops {
		if op.FieldID == agente.CampoCuando {
			vioHora = true
			if len(op.Value) != 8 {
				t.Errorf("la hora debe ocupar 8 bytes y ocupa %d", len(op.Value))
			}
			if op.EntityType != agente.TipoRecordatorio {
				t.Errorf("tipo de entidad %d, debería ser recordatorio", op.EntityType)
			}
		}
	}
	if !vioHora {
		t.Fatal("no se escribió la hora")
	}
}

// Una hora mal escrita se rechaza y no escribe nada. Un recordatorio con una
// fecha inventada es peor que un recordatorio sin fecha.
func TestUnaHoraMalPuestaNoPasa(t *testing.T) {
	f := nuevo(t)
	cod, out := f.pide("POST", "/v1/agente/recordatorios",
		`{"texto":"Médico","cuando":"el martes que viene"}`, f.token)
	if cod != http.StatusBadRequest {
		t.Fatalf("devolvió %d, debería ser 400", cod)
	}
	e, _ := out["error"].(map[string]any)
	if !strings.Contains(e["mensaje"].(string), "cuando") {
		t.Errorf("el error debe señalar el campo: %v", e)
	}
	if ops, _ := f.db.Ops(); len(ops) != 0 {
		t.Fatalf("una hora mal puesta no puede escribir nada, y hay %d operaciones", len(ops))
	}
}

// Las apps no se mezclan: un artículo no sale listado entre los recordatorios
// aunque las dos cosas vivan en el mismo registro.
func TestCadaAppVeLoSuyo(t *testing.T) {
	f := nuevo(t)
	f.ok("POST", "/v1/agente/items", `{"texto":"leche"}`)
	f.ok("POST", "/v1/agente/recordatorios", `{"texto":"Medicamento"}`)

	for _, c := range []struct{ ruta, espera string }{
		{"items", "leche"}, {"recordatorios", "Medicamento"},
	} {
		out := f.ok("GET", "/v1/agente/"+c.ruta, "")
		elems, _ := out["elementos"].([]any)
		if len(elems) != 1 {
			t.Fatalf("%s: debería verse uno y hay %d", c.ruta, len(elems))
		}
		m, _ := elems[0].(map[string]any)
		cam, _ := m["campos"].(map[string]any)
		if cam["texto"] != c.espera {
			t.Errorf("%s: se ve %v y debería ser %q", c.ruta, cam["texto"], c.espera)
		}
	}
}

// --- Bancos de preguntas: la clase C1 -----------------------------------------
//
// Hasta hoy no los publicaba NADIE: la consola solo validaba y /v1/content era
// un 404 escrito a mano. Aquí se comprueba el camino entero.
func TestPublicarUnBancoYBajarloPorSuHash(t *testing.T) {
	f := nuevo(t)
	out := f.ok("POST", "/v1/agente/bancos", bancoBueno)
	hash, _ := out["hash"].(string)
	if len(hash) != 64 {
		t.Fatalf("un hash sha-256 son 64 caracteres y salió %q", hash)
	}
	if out["preguntas"] != float64(1) {
		t.Errorf("debería decir cuántas preguntas tiene: %v", out)
	}

	// Los BYTES no van al registro: van al almacén de contenido. Lo que va al
	// registro es el puntero, y eso son tres operaciones como mucho.
	datos, tipo, ok := f.db.Bajar(hash)
	if !ok || tipo != "banco" {
		t.Fatal("el banco tiene que estar en el almacén de contenido")
	}
	if string(datos) != bancoBueno {
		t.Error("tiene que guardarse TAL CUAL: el hash es de lo que se publicó")
	}

	// Y el puntero está en el registro, con el nombre y el hash.
	set := merge.New(esquema)
	todas, _ := f.db.Ops()
	set.ApplyAll(todas)
	var vioPuntero bool
	for _, e := range set.Entities() {
		if e.Type != agente.TipoBanco {
			continue
		}
		vioPuntero = true
		if v, _ := e.Field(agente.CampoHash); string(v) != hash {
			t.Errorf("el puntero debe apuntar al hash publicado, y apunta a %q", v)
		}
		if e.ID.CreatorSeq != 1001 {
			t.Errorf("la entidad del banco la identifica su bank_id, y es %d", e.ID.CreatorSeq)
		}
	}
	if !vioPuntero {
		t.Fatal("tiene que quedar un puntero en el registro para que el aparato se entere")
	}
}

// Publicar lo mismo dos veces es el mismo objeto: el contenido ES la
// identidad. Y la segunda no crea otra entidad, sustituye a la primera, que es
// lo que «se reemplaza entero» quiere decir.
func TestPublicarDosVecesNoDuplica(t *testing.T) {
	f := nuevo(t)
	h1 := f.ok("POST", "/v1/agente/bancos", bancoBueno)["hash"].(string)
	h2 := f.ok("POST", "/v1/agente/bancos", bancoBueno)["hash"].(string)
	if h1 != h2 {
		t.Fatalf("el mismo contenido debe dar el mismo hash: %s vs %s", h1, h2)
	}
	pub, _ := f.db.Publicados("banco")
	if len(pub) != 1 {
		t.Fatalf("no debe duplicarse, y hay %d", len(pub))
	}
	set := merge.New(esquema)
	todas, _ := f.db.Ops()
	set.ApplyAll(todas)
	n := 0
	for _, e := range set.Entities() {
		if e.Type == agente.TipoBanco {
			n++
		}
	}
	if n != 1 {
		t.Fatalf("el mismo banco es UNA entidad, y hay %d", n)
	}
}

// Un banco que el aparato rechazaría no se publica. La regla del manifiesto
// §6.4 vale igual para un agente que para la consola: publicarlo roto es peor
// que no publicarlo, porque se queda publicado.
func TestUnBancoInvalidoNoSePublica(t *testing.T) {
	f := nuevo(t)
	malo := `{"bank_id":1,"nombre":"Malo","preguntas":[
	  {"question_id":1,"bank_id":1,"enunciado":"¿?","opciones":["sola"],"correcta":0}]}`
	cod, out := f.pide("POST", "/v1/agente/bancos", malo, f.token)
	if cod != http.StatusUnprocessableEntity {
		t.Fatalf("devolvió %d, debería ser 422", cod)
	}
	errores, _ := out["errores"].([]any)
	if len(errores) == 0 {
		t.Fatal("tiene que decir QUÉ está mal, no solo que está mal")
	}
	if pub, _ := f.db.Publicados("banco"); len(pub) != 0 {
		t.Fatal("un banco inválido no puede quedar publicado")
	}
	if ops, _ := f.db.Ops(); len(ops) != 0 {
		t.Fatal("ni dejar puntero en el registro")
	}
}
