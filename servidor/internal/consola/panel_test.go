package consola_test

import (
	"net/http"
	"net/http/cookiejar"
	"net/http/httptest"
	"net/url"
	"path/filepath"
	"strconv"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/consola"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// El servicio llevaba «-device-id 1», que es el identificador de la propia Pi, y la
// consola decía que el aparato no se había conectado nunca. Ahora sale de quién se conecta.
func TestElAparatoEsElQueSeConecta(t *testing.T) {
	const x4, movil uint64 = 18393673183936731, 0x01000000 | 77
	for _, fijo := range []uint64{0, serverID} {
		db, err := store.Open(filepath.Join(t.TempDir(), "c.db"))
		if err != nil {
			t.Fatal(err)
		}
		_ = db.AddUser("aitor", clave)
		c, err := consola.New(db, consola.Config{ServerID: serverID, DeviceID: fijo,
			Schema: merge.MapSchema{}, Now: time.Now})
		if err != nil {
			t.Fatal(err)
		}
		mux := http.NewServeMux()
		c.Rutas(mux)
		srv := httptest.NewServer(mux)
		jar, _ := cookiejar.New(nil)
		f := &fix{t: t, db: db, srv: srv, cl: &http.Client{Jar: jar}}
		f.entrar()
		if _, h := f.get("/"); !strings.Contains(h, "Aún no se ha conectado") {
			t.Error("sin nadie conectado, tiene que decirlo")
		}
		if err := db.SetPeerAcked(movil, 0); err != nil {
			t.Fatal(err)
		}
		if _, h := f.get("/"); !strings.Contains(h, "Aún no se ha conectado") {
			t.Error("el móvil no es el aparato")
		}
		f.post("/listas/crear", url.Values{"texto": {"pan"}})
		if err := db.SetPeerAcked(x4, 2); err != nil {
			t.Fatal(err)
		}
		_, h := f.get("/")
		if !strings.Contains(h, "Todo sincronizado") || !strings.Contains(h, "Última sincronización: ahora mismo") {
			t.Errorf("con -device-id %d no ve al aparato", fijo)
		}
		srv.Close()
		db.Close()
	}
}

// El parte del tiempo lo escribe la Pi sola cada poco: si contara, siempre faltaría algo.
func TestElParteDelTiempoNoCuentaComoPorEntregar(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	e := opfmt.EntityID{CreatorID: serverID, CreatorSeq: 1}
	if _, err := f.db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: opfmt.OpCreate, AuthorID: serverID,
		AuthorKind: opfmt.AuthorConsole, Lamport: 9, EntityType: 40, Entity: e}}); err != nil {
		t.Fatal(err)
	}
	if err := f.db.SetPeerAcked(devID, 1); err != nil {
		t.Fatal(err)
	}
	if _, h := f.get("/"); !strings.Contains(h, "Todo sincronizado") {
		t.Error("el parte del tiempo sale como pendiente de entregar")
	}
}

func escribe(t *testing.T, f *fix, autor uint64, clase opfmt.AuthorKind, lam, seq, ver uint64, tipo, campo uint16, v string) {
	t.Helper()
	k := opfmt.OpSetField
	if ver == 0 {
		k = opfmt.OpCreate
	}
	if _, err := f.db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: k, AuthorID: autor, AuthorKind: clase,
		Lamport: lam, EntityType: tipo, Entity: opfmt.EntityID{CreatorID: devID, CreatorSeq: seq},
		FieldID: campo, FieldVersion: ver, Value: []byte(v)}}); err != nil {
		t.Fatal(err)
	}
}

func fusionar(t *testing.T, f *fix) {
	t.Helper()
	ops, _ := f.db.Ops()
	set := merge.New(merge.MapSchema{consola.TipoItem: merge.OwnerShared})
	set.ApplyAll(ops)
	if err := f.db.PutConflicts(set.Conflicts); err != nil {
		t.Fatal(err)
	}
}

// Corregir lo que ya se había visto no es un conflicto, aunque sea de otro.
func TestUnaCorreccionNoEsUnConflicto(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	escribe(t, f, devID, opfmt.AuthorDevice, 1, 1, 0, consola.TipoItem, 0, "")
	escribe(t, f, devID, opfmt.AuthorDevice, 2, 1, 1, consola.TipoItem, 1, "pan")
	escribe(t, f, serverID, opfmt.AuthorConsole, 50, 1, 2, consola.TipoItem, 1, "pan integral")
	fusionar(t, f)
	if _, h := f.get("/conflictos"); !strings.Contains(h, "No hay conflictos sin revisar") {
		t.Error("una edición normal sale como conflicto")
	}
	// Y dos que escriben a la vez, sí. Lo que se perdió se puede poner.
	escribe(t, f, devID, opfmt.AuthorDevice, 3, 1, 2, consola.TipoItem, 1, "pan de molde")
	fusionar(t, f)
	cs, _ := f.db.Conflicts(10)
	if len(cs) != 1 {
		t.Fatalf("hay %d conflictos y tenía que haber uno", len(cs))
	}
	f.post("/conflictos/recuperar", url.Values{"id": {strconv.FormatInt(cs[0].ID, 10)}})
	if _, h := f.get("/listas"); !strings.Contains(h, "pan integral") {
		t.Error("no ha puesto lo que se perdió")
	}
	if cs, _ := f.db.Conflicts(10); len(cs) != 0 {
		t.Error("el conflicto sigue ahí")
	}
}

func TestLoCreadoEnElAparatoNoEsDeUnAgente(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	const x4 uint64 = 18393673183936731 // más alto que cualquier agente
	for i, op := range []opfmt.Op{{Kind: opfmt.OpCreate}, {Kind: opfmt.OpSetField, FieldID: 1, FieldVersion: 1, Value: []byte("Sacar la basura")}} {
		op.Schema, op.AuthorID, op.AuthorKind, op.Lamport = opfmt.SchemaVersion, x4, opfmt.AuthorDevice, uint64(i+1)
		op.EntityType, op.Entity = consola.TipoRecordatorio, opfmt.EntityID{CreatorID: x4, CreatorSeq: 1}
		if _, err := f.db.PutOps([]opfmt.Op{op}); err != nil {
			t.Fatal(err)
		}
	}
	_, h := f.get("/recordatorios")
	if !strings.Contains(h, "Sacar la basura") || strings.Contains(h, "añadido por un agente") {
		t.Error("lo escrito en el aparato sale como de un agente")
	}
}

func TestMarcarBorrarYDeshacer(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/listas/crear", url.Values{"texto": {"  pan   de molde "}})
	_, h := f.post("/listas/hecho", url.Values{"id": {"1-1"}, "hecho": {"1"}})
	if !strings.Contains(h, "Deshacer") || !strings.Contains(h, "Completados<span>1</span>") {
		t.Error("marcado, tiene que irse a Completados y poderse deshacer")
	}
	f.post("/listas/hecho", url.Values{"id": {"1-1"}, "hecho": {"0"}})
	f.post("/listas/borrar", url.Values{"id": {"1-1"}})
	_, h = f.post("/listas/recuperar", url.Values{"id": {"1-1"}})
	if !strings.Contains(h, `<span class="nombre">pan de molde</span>`) || !strings.Contains(h, "Pendientes<span>1</span>") {
		t.Error("lo borrado no vuelve")
	}
	// Vacío, o de otra lista: no escribe nada.
	antes, _ := f.db.Ops()
	f.post("/listas/editar", url.Values{"id": {"1-2"}, "texto": {"  "}})
	f.post("/listas/editar", url.Values{"id": {"1-2"}, "texto": {"pan de molde"}})
	f.post("/recordatorios/borrar", url.Values{"id": {"1-2"}})
	f.post("/listas/borrar", url.Values{"id": {"1-99"}})
	if ops, _ := f.db.Ops(); len(ops) != len(antes) {
		t.Errorf("se han escrito %d operaciones de más", len(ops)-len(antes))
	}
}

func TestElTokenSeEnsenaUnaVezYNoVaEnLaURL(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	resp, h := f.post("/agentes/crear", url.Values{"nombre": {"Instinct"}})
	if resp.Request.URL.RawQuery != "" {
		t.Errorf("la URL lleva %q", resp.Request.URL.RawQuery)
	}
	if !strings.Contains(h, `id="token"`) {
		t.Fatal("no enseña el token")
	}
	if _, h := f.get("/ajustes"); strings.Contains(h, `id="token"`) {
		t.Error("lo enseña dos veces")
	}
}

func TestRetirarUnBanco(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	resp, _ := f.post("/bancos", url.Values{"json": {bancoJSON}, "categoria": {"tai"}})
	if resp.Request.Method != http.MethodGet {
		t.Error("recargar la página lo publicaría otra vez")
	}
	p, _ := f.db.Publicados("banco")
	if _, h := f.get("/bancos?editar=" + p[0].Hash); !strings.Contains(h, "Congreso de los Diputados") {
		t.Error("editar no trae sus preguntas")
	}
	f.post("/bancos/retirar", url.Values{"hash": {p[0].Hash}})
	f.get("/bancos")
	if _, h := f.get("/bancos"); !strings.Contains(h, "No hay bancos de preguntas ni mazos") {
		t.Error("sigue en la lista")
	}
}

// Un agente puede escribir más de lo que cabe: cambiarle la hora no obliga a acortarlo.
func TestLoLargoQueYaEstabaSeDejaCambiarDeHora(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	largo := strings.Repeat("largo ", 12) + "fin"
	escribe(t, f, devID, opfmt.AuthorDevice, 1, 1, 0, consola.TipoRecordatorio, 0, "")
	escribe(t, f, devID, opfmt.AuthorDevice, 2, 1, 1, consola.TipoRecordatorio, 1, largo)
	id := strconv.FormatUint(devID, 10) + "-1"
	_, h := f.post("/recordatorios/editar", url.Values{"id": {id}, "texto": {largo}, "cuando": {"2099-01-04T10:30"}})
	if !strings.Contains(h, "04-01-2099, 10:30") {
		t.Error("no ha guardado la hora")
	}
	if _, h = f.post("/recordatorios/crear", url.Values{"texto": {largo}}); !strings.Contains(h, "supera el máximo") {
		t.Error("lo nuevo que no cabe tiene que avisar")
	}
}
