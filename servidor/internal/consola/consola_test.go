package consola_test

import (
	"fmt"
	"io"
	"net/http"
	"net/http/cookiejar"
	"net/http/httptest"
	"net/url"
	"path/filepath"
	"regexp"
	"strconv"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/consola"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

const (
	serverID uint64 = 1
	devID    uint64 = 0xD0
	clave           = "contraseña-larga"
)

type fix struct {
	t   *testing.T
	db  *store.DB
	srv *httptest.Server
	cl  *http.Client
}

func nuevo(t *testing.T) *fix {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "c.db"))
	if err != nil {
		t.Fatal(err)
	}
	if err := db.AddUser("aitor", clave); err != nil {
		t.Fatal(err)
	}
	c, err := consola.New(db, consola.Config{
		ServerID: serverID, DeviceID: devID,
		Schema: merge.MapSchema{consola.TipoItem: merge.OwnerShared},
		Now:    func() time.Time { return time.Unix(1764300000, 0) },
	})
	if err != nil {
		t.Fatal(err)
	}
	mux := http.NewServeMux()
	c.Rutas(mux)
	srv := httptest.NewServer(mux)
	jar, _ := cookiejar.New(nil)
	t.Cleanup(func() { srv.Close(); db.Close() })
	return &fix{t: t, db: db, srv: srv, cl: &http.Client{Jar: jar}}
}

func (f *fix) get(ruta string) (*http.Response, string) {
	f.t.Helper()
	resp, err := f.cl.Get(f.srv.URL + ruta)
	if err != nil {
		f.t.Fatal(err)
	}
	defer resp.Body.Close()
	// El cuerpo ENTERO. Antes se leía con un solo Read a un buffer de 1 MiB,
	// que devuelve lo que haya llegado en el primer trozo y no el documento:
	// funcionaba de chiripa mientras las páginas eran diminutas, y dejó de
	// funcionar en cuanto la consola llevó su hoja de estilo dentro. Un test
	// que mira media respuesta puede fallar —o pasar— por dónde parta la red.
	b, err := io.ReadAll(resp.Body)
	if err != nil {
		f.t.Fatal(err)
	}
	return resp, string(b)
}

func (f *fix) post(ruta string, vals url.Values) (*http.Response, string) {
	f.t.Helper()
	resp, err := f.cl.PostForm(f.srv.URL+ruta, vals)
	if err != nil {
		f.t.Fatal(err)
	}
	defer resp.Body.Close()
	// El cuerpo ENTERO. Antes se leía con un solo Read a un buffer de 1 MiB,
	// que devuelve lo que haya llegado en el primer trozo y no el documento:
	// funcionaba de chiripa mientras las páginas eran diminutas, y dejó de
	// funcionar en cuanto la consola llevó su hoja de estilo dentro. Un test
	// que mira media respuesta puede fallar —o pasar— por dónde parta la red.
	b, err := io.ReadAll(resp.Body)
	if err != nil {
		f.t.Fatal(err)
	}
	return resp, string(b)
}

func (f *fix) entrar() {
	f.t.Helper()
	resp, _ := f.post("/login", url.Values{"usuario": {"aitor"}, "clave": {clave}})
	if resp.Request.URL.Path != "/" {
		f.t.Fatalf("tras entrar debería estar en /, está en %s", resp.Request.URL.Path)
	}
}

// --- Sesión -------------------------------------------------------------------

func TestSinSesionTodoRedirigeALogin(t *testing.T) {
	f := nuevo(t)
	// Sin seguir redirecciones, para ver el 303.
	f.cl.CheckRedirect = func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }
	for _, ruta := range []string{"/", "/listas", "/conflictos", "/bancos"} {
		resp, _ := f.get(ruta)
		if resp.StatusCode != http.StatusSeeOther {
			t.Fatalf("%s sin sesión debería redirigir, salió %d", ruta, resp.StatusCode)
		}
		if loc := resp.Header.Get("Location"); loc != "/login" {
			t.Fatalf("%s debería ir a /login, va a %s", ruta, loc)
		}
	}
}

func TestClaveMalaNoAbreSesion(t *testing.T) {
	f := nuevo(t)
	resp, cuerpo := f.post("/login", url.Values{"usuario": {"aitor"}, "clave": {"equivocada"}})
	if resp.Request.URL.Path != "/login" {
		t.Fatalf("debería seguir en /login, está en %s", resp.Request.URL.Path)
	}
	if !strings.Contains(cuerpo, "incorrectos") {
		t.Fatal("debería decir que son incorrectos")
	}
}

func TestSalirCierraLaSesion(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	if _, c := f.get("/"); !strings.Contains(c, "Inicio") {
		t.Fatal("debería ver la pantalla de inicio")
	}
	f.post("/logout", nil)
	f.cl.CheckRedirect = func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }
	resp, _ := f.get("/")
	if resp.StatusCode != http.StatusSeeOther {
		t.Fatalf("tras salir debería redirigir, salió %d", resp.StatusCode)
	}
}

// --- Escribir pasa por el registro de operaciones -----------------------------

func TestCrearEditarYBorrarEmitenOperaciones(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	f.post("/listas/crear", url.Values{"texto": {"leche"}})
	ops, err := f.db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	if len(ops) != 2 { // create + set_field(texto)
		t.Fatalf("crear debe emitir 2 operaciones, emitió %d", len(ops))
	}
	for _, op := range ops {
		if op.AuthorKind != opfmt.AuthorConsole || op.AuthorID != serverID {
			t.Fatal("las escrituras de la consola deben ir firmadas como de la consola")
		}
	}

	_, cuerpo := f.get("/listas")
	if !strings.Contains(cuerpo, "leche") {
		t.Fatal("el ítem debería aparecer en la lista")
	}

	// La clave de la entidad es (creator_id, creator_seq).
	id := "1-1"
	f.post("/listas/editar", url.Values{"id": {id}, "texto": {"leche entera"}})
	if _, c := f.get("/listas"); !strings.Contains(c, "leche entera") {
		t.Fatal("la edición debería verse")
	}

	f.post("/listas/borrar", url.Values{"id": {id}})
	// Un borrado SE VA de la lista: una lista de la compra que sigue
	// enseñando lo que ya tachaste estorba para ir a comprar.
	_, c := f.get("/listas")
	if strings.Contains(c, "leche entera") {
		t.Fatal("un artículo borrado no debe seguir en la lista")
	}
	if !strings.Contains(c, "borrado") {
		t.Fatal("y la página tiene que decir que los hay, no esconderlos sin más")
	}
	// Pero no desaparece del sistema: sigue estando y se puede ver.
	_, v := f.get("/listas?borrados=1")
	if !strings.Contains(v, "leche entera") {
		t.Fatal("el borrado debe seguir ahí al pedirlo: es un valor, no una ausencia")
	}
	// Y mirar los borrados no puede hacer reaparecer las insignias de entrega:
	// un borrado no está ni entregado ni sin entregar, así que no cuenta.
	if strings.Contains(v, "entrega no") {
		t.Fatal("ver los borrados no debe encender la insignia en todos los demás")
	}

	// Y el borrado es una operación más, no una fila que se va.
	ops, _ = f.db.Ops()
	var borrados int
	for _, op := range ops {
		if op.Kind == opfmt.OpDelete {
			borrados++
		}
	}
	if borrados != 1 {
		t.Fatalf("debería haber 1 operación de borrado, hay %d", borrados)
	}
}

// Las versiones de campo tienen que subir solas, o la segunda edición no gana.
func TestLasEdicionesSucesivasSubenLaVersionDeCampo(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/listas/crear", url.Values{"texto": {"uno"}})
	for _, v := range []string{"dos", "tres", "cuatro"} {
		f.post("/listas/editar", url.Values{"id": {"1-1"}, "texto": {v}})
	}
	_, c := f.get("/listas")
	if !strings.Contains(c, "cuatro") {
		t.Fatal("debe quedar la última edición")
	}
	ops, _ := f.db.Ops()
	var maxVer uint64
	for _, op := range ops {
		if op.FieldID == consola.CampoTexto && op.FieldVersion > maxVer {
			maxVer = op.FieldVersion
		}
	}
	if maxVer != 4 {
		t.Fatalf("cuatro escrituras del campo texto deben llegar a la versión 4, llegó a %d", maxVer)
	}
}

// --- Los dos estados de entrega ----------------------------------------------

func TestEstadosDeEntrega(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/listas/crear", url.Values{"texto": {"pan"}})

	// Con TODO sin entregar lo dice la cabecera una vez y las filas se quedan
	// limpias: repetir la misma insignia en cada fila no distingue nada.
	_, c := f.get("/listas")
	if !strings.Contains(c, "1 sin entregar") {
		t.Fatalf("recién escrito, el aparato no lo tiene y hay que decirlo:\n%s", c)
	}
	if strings.Contains(c, "entrega no") {
		t.Fatal("si todo está sin entregar, la insignia por artículo sobra")
	}
	_, p := f.get("/")
	if !strings.Contains(p, "2 operaciones") {
		t.Fatalf("el panel debe decir cuántas están guardadas sin entregar:\n%s", p)
	}

	// El aparato confirma hasta el lamport 2.
	if err := f.db.SetPeerAcked(devID, 2); err != nil {
		t.Fatal(err)
	}
	_, c2 := f.get("/listas")
	if strings.Contains(c2, "sin entregar") {
		t.Fatal("confirmado por el aparato, debe salir como entregado")
	}
	_, p2 := f.get("/")
	if !strings.Contains(p2, "0 operaciones") {
		t.Fatalf("ya no debe quedar nada sin entregar:\n%s", p2)
	}
}

// --- Conflictos ---------------------------------------------------------------

func TestLosConflictosSeVenYSePuedenMarcar(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	// Un empate que el aparato gana, con la edición de la consola perdiendo.
	e := opfmt.EntityID{CreatorID: serverID, CreatorSeq: 1}
	mk := func(a uint64, ak opfmt.AuthorKind, lam, ver uint64, v string) opfmt.Op {
		return opfmt.Op{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: a,
			AuthorKind: ak, Lamport: lam, EntityType: consola.TipoItem, Entity: e,
			FieldID: consola.CampoTexto, FieldVersion: ver, Value: []byte(v)}
	}
	ops := []opfmt.Op{
		mk(serverID, opfmt.AuthorConsole, 1, 7, "leche entera"),
		mk(devID, opfmt.AuthorDevice, 1, 7, "leche"),
	}
	if _, err := f.db.PutOps(ops); err != nil {
		t.Fatal(err)
	}
	set := merge.New(merge.MapSchema{consola.TipoItem: merge.OwnerShared})
	set.ApplyAll(ops)
	if err := f.db.PutConflicts(set.Conflicts); err != nil {
		t.Fatal(err)
	}

	_, c := f.get("/conflictos")
	if !strings.Contains(c, "leche entera") || !strings.Contains(c, "leche") {
		t.Fatal("la consola debe mostrar lo que se intentó escribir y lo que quedó")
	}
	if !strings.Contains(c, "gana el lado dueño") {
		t.Fatalf("debe explicar por qué se perdió:\n%s", c)
	}

	cs, _ := f.db.Conflicts(10)
	f.post("/conflictos/visto", url.Values{"id": {strconv.FormatInt(cs[0].ID, 10)}})
	if _, c2 := f.get("/conflictos"); !strings.Contains(c2, "No hay ningún conflicto") {
		t.Fatal("marcado como visto debería desaparecer de la lista")
	}
}

// --- Paginación ---------------------------------------------------------------
//
// En una lista de la compra se mira "lo que queda", con el móvil en la mano
// delante de la estantería. Para eso hace falta saber dónde estás y poder
// volver; un rollo sin fin no lo da.
func TestLaListaSePagina(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	const n = consola.PorPagina + 3
	for i := 0; i < n; i++ {
		f.post("/listas/crear", url.Values{"texto": {fmt.Sprintf("cosa-%02d", i)}})
	}

	_, p1 := f.get("/listas")
	if !strings.Contains(p1, "cosa-00") {
		t.Fatal("la primera página debe empezar por el primero")
	}
	if strings.Contains(p1, fmt.Sprintf("cosa-%02d", n-1)) {
		t.Fatalf("la primera página no debe traer los %d de golpe", n)
	}
	if !strings.Contains(p1, "Página 1 de 2") {
		t.Fatalf("la página debe decir dónde estás:\n%s", p1)
	}

	_, p2 := f.get("/listas?p=2")
	if !strings.Contains(p2, fmt.Sprintf("cosa-%02d", n-1)) {
		t.Fatal("el último artículo tiene que estar en la segunda página")
	}
	if strings.Contains(p2, "cosa-00") {
		t.Fatal("la segunda página no debe repetir la primera")
	}

	// Una página fuera de rango no puede dar una pantalla en blanco ni un
	// error: se queda en el extremo, que es lo que esperaría cualquiera.
	if _, c := f.get("/listas?p=99"); !strings.Contains(c, "Página 2 de 2") {
		t.Fatal("una página de más debe quedarse en la última")
	}
	if _, c := f.get("/listas?p=-4"); !strings.Contains(c, "Página 1 de 2") {
		t.Fatal("una página de menos debe quedarse en la primera")
	}
}

// Una columna, no dos. Partir la lista por la mitad en "columna A" y
// "columna B" obligaba a leer en zigzag y a buscar en dos sitios.
func TestLaListaVaEnUnaSolaColumna(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/listas/crear", url.Values{"texto": {"leche"}})
	_, c := f.get("/listas")
	for _, prohibido := range []string{"Columna A", "Columna B", "rejilla dos"} {
		if strings.Contains(c, prohibido) {
			t.Fatalf("la lista no debe partirse en columnas, y sale %q", prohibido)
		}
	}
}

// --- Recordatorios desde la web ----------------------------------------------
//
// Se escriben aquí porque solo la consola tiene teclado, que es la misma razón
// por la que el texto de la compra se escribe aquí. Y se marcan aquí mientras
// el aparato no sepa pintarlos: si no, lo que escriba un agente no lo podría
// completar nadie.

func TestCrearRecordatorioConYSinHora(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	f.post("/recordatorios/crear", url.Values{"texto": {"Llamar al taller"}})
	f.post("/recordatorios/crear", url.Values{
		"texto": {"Medicamento"}, "cuando": {"2026-12-24T09:00"}})

	// La hora se enseña DENTRO del campo editable, no como texto aparte: la
	// fila se edita en el sitio, así que lo que se busca es su «value».
	_, c := f.get("/recordatorios")
	for _, q := range []string{"Llamar al taller", "Medicamento", `value="2026-12-24T09:00"`} {
		if !strings.Contains(c, q) {
			t.Errorf("debería verse %q:\n%s", q, c)
		}
	}
	if !strings.Contains(c, "2 pendientes de 2") {
		t.Error("la cabecera debe contar los pendientes")
	}

	// La hora viaja como entero de ocho bytes, no como texto: es lo que hace
	// que el C del aparato y el Go del servidor den el mismo resultado.
	ops, _ := f.db.Ops()
	var horas int
	for _, op := range ops {
		if op.EntityType == consola.TipoRecordatorio && op.FieldID == consola.CampoCuando {
			horas++
			if len(op.Value) != 8 {
				t.Errorf("la hora debe ocupar 8 bytes y ocupa %d", len(op.Value))
			}
		}
	}
	if horas != 1 {
		t.Errorf("solo uno lleva hora, y se escribieron %d", horas)
	}
}

// Un recordatorio sin texto no se crea, y no deja nada a medias en el registro.
func TestUnRecordatorioSinTextoNoSeCrea(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	// El aviso viaja en la redirección, así que se mira la respuesta del POST
	// y no un GET posterior, que ya no lo lleva.
	_, c := f.post("/recordatorios/crear", url.Values{"texto": {"   "}})
	if ops, _ := f.db.Ops(); len(ops) != 0 {
		t.Fatalf("no debería haber escrito nada, y hay %d operaciones", len(ops))
	}
	if !strings.Contains(c, "sin texto") {
		t.Errorf("y tiene que decir por qué:\n%s", c)
	}
}

// Una hora que no se entiende se rechaza entera: un recordatorio con una fecha
// inventada es peor que uno sin fecha.
func TestUnaHoraIlegibleNoCreaNada(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/recordatorios/crear", url.Values{
		"texto": {"Médico"}, "cuando": {"el martes"}})
	if ops, _ := f.db.Ops(); len(ops) != 0 {
		t.Fatalf("no debería haber escrito nada, y hay %d operaciones", len(ops))
	}
}

func TestMarcarEditarYBorrarUnRecordatorio(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/recordatorios/crear", url.Values{"texto": {"Pagar el recibo"}})
	id := "1-1"

	f.post("/recordatorios/hecho", url.Values{"id": {id}, "hecho": {"1"}})
	if _, c := f.get("/recordatorios"); !strings.Contains(c, "0 pendientes de 1") {
		t.Error("marcado, no debería quedar ninguno pendiente")
	}
	f.post("/recordatorios/hecho", url.Values{"id": {id}, "hecho": {"0"}})
	if _, c := f.get("/recordatorios"); !strings.Contains(c, "1 pendientes de 1") {
		t.Error("desmarcado, debería volver a estar pendiente")
	}

	// Editar puede añadir una hora que antes no estaba...
	f.post("/recordatorios/editar", url.Values{
		"id": {id}, "texto": {"Pagar el recibo del agua"}, "cuando": {"2026-12-02T10:30"}})
	_, c := f.get("/recordatorios")
	if !strings.Contains(c, "Pagar el recibo del agua") ||
		!strings.Contains(c, `value="2026-12-02T10:30"`) {
		t.Fatalf("la edición no se ve:\n%s", c)
	}
	// ...y quitarla, que es escribir vacío y no dejar de escribir: si no, el
	// campo no cambiaría de versión y el cambio no viajaría.
	f.post("/recordatorios/editar", url.Values{
		"id": {id}, "texto": {"Pagar el recibo del agua"}, "cuando": {""}})
	if _, c := f.get("/recordatorios"); strings.Contains(c, "2026-12-02T10:30") {
		t.Error("quitar la hora debe quitarla de verdad")
	}

	f.post("/recordatorios/borrar", url.Values{"id": {id}})
	if _, c := f.get("/recordatorios"); strings.Contains(c, "Pagar el recibo") {
		t.Error("el borrado debe salir de la lista")
	}
}

// --- Alta de agentes: todos los permisos por defecto ---------------------------

// Dar de alta un agente sin decir nada del alcance da TODOS los permisos.
// Es el caso normal —se da de alta para que trabaje— y pedir que se elija
// antes era hacer pasar a todo el mundo por una decisión que casi siempre
// tiene la misma respuesta.
func TestUnAgenteSinAmbitoLosRecibeTodos(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	resp, _ := f.post("/agentes/crear", url.Values{"nombre": {"Instinct"}})
	if resp.StatusCode != http.StatusOK {
		t.Fatalf("el alta debería acabar en /ajustes, salió %d", resp.StatusCode)
	}

	ags, err := f.db.Agentes()
	if err != nil {
		t.Fatal(err)
	}
	if len(ags) != 1 {
		t.Fatalf("debería haber un agente, hay %d", len(ags))
	}
	if ags[0].Ambito != store.AmbitoCompleto() {
		t.Fatalf("sin decir nada tiene que recibir el ámbito completo (%q), tiene %q",
			store.AmbitoCompleto(), ags[0].Ambito)
	}
	// Y «completo» quiere decir completo: alcanza los tres, no solo el suyo.
	for _, a := range store.Ambitos {
		if !ags[0].Puede(a) {
			t.Fatalf("un agente con todos los permisos tiene que alcanzar %q, y no llega", a)
		}
	}
}

// Acotar sigue siendo posible: el valor por defecto no es el único.
func TestUnAgenteConAmbitoAcotadoSeRespeta(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	f.post("/agentes/crear", url.Values{"nombre": {"Mirón"}, "ambito": {"leer"}})
	ags, _ := f.db.Agentes()
	if len(ags) != 1 || ags[0].Ambito != store.AmbitoLeer {
		t.Fatalf("el ámbito pedido tiene que respetarse, y hay %+v", ags)
	}
	if ags[0].Puede(store.AmbitoEscribir) {
		t.Fatal("un agente de solo leer no puede escribir")
	}
}

// Un ámbito que NO se reconoce sigue siendo un error, y NO cae en el valor por
// defecto. Vacío es «lo de siempre»; raro es una equivocación, y un «escrbir»
// mal escrito no puede acabar en acceso total por el camino del por defecto.
func TestUnAmbitoMalEscritoNoDaAccesoTotal(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	_, body := f.post("/agentes/crear", url.Values{"nombre": {"Torpe"}, "ambito": {"escrbir"}})
	if !strings.Contains(body, "no es un ámbito") {
		t.Fatal("tenía que avisar de que el ámbito no se reconoce, y la página no lo dice")
	}
	ags, _ := f.db.Agentes()
	if len(ags) != 0 {
		t.Fatalf("no se tenía que crear nada, y hay %+v", ags)
	}
}

// La página y el manejador tienen que estar de acuerdo: si el formulario viene
// con otro ámbito marcado, el por defecto del servidor no es el que se da, y
// entonces el de por defecto es una cosa distinta según por dónde entres.
func TestLaPaginaTraeMarcadoElAmbitoCompleto(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	_, body := f.get("/ajustes")

	// Se buscan los radios y se mira cuál viene marcado, en vez de comparar un
	// trozo de HTML con sus espacios: un test que se rompe al reindentar la
	// plantilla falla por donde no es, y el siguiente que lo vea lo arreglará
	// cambiando lo que no estaba mal.
	radios := regexp.MustCompile(`<input type="radio" name="ambito"[^>]*>`).FindAllString(body, -1)
	if len(radios) != len(store.Ambitos) {
		t.Fatalf("tenían que salir %d ámbitos en el formulario, salen %d",
			len(store.Ambitos), len(radios))
	}
	var marcados []string
	valor := regexp.MustCompile(`value="([^"]+)"`)
	for _, r := range radios {
		if strings.Contains(r, "checked") {
			marcados = append(marcados, valor.FindStringSubmatch(r)[1])
		}
	}
	// Exactamente uno: con dos marcados, el que vale depende del orden del
	// documento, y eso no es una decisión, es una casualidad.
	if len(marcados) != 1 || marcados[0] != string(store.AmbitoCompleto()) {
		t.Fatalf("tenía que venir marcado solo el ámbito completo (%q), y vienen %v",
			store.AmbitoCompleto(), marcados)
	}
}
