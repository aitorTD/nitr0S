package consola_test

import (
	"fmt"
	"io"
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
	"github.com/aitorTD/nitr0S/servidor/internal/versiones"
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

func nuevo(t *testing.T) *fix { return conTiempo(t, nil) }

func conTiempo(t *testing.T, cielo consola.Cielo) *fix {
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
		Schema: merge.MapSchema{consola.TipoItem: merge.OwnerShared, 30: merge.OwnerShared},
		Now:    func() time.Time { return time.Unix(1764300000, 0) }, Tiempo: cielo,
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
	for _, ruta := range []string{"/", "/listas", "/conflictos", "/bancos", "/versiones"} {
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
	if !strings.Contains(cuerpo, "no son correctos") {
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
	if !strings.Contains(c, "Borrados<span>1</span>") {
		t.Fatal("y la página tiene que decir que los hay, no esconderlos sin más")
	}
	// Pero no desaparece del sistema: sigue estando y se puede ver.
	_, v := f.get("/listas?ver=borrados")
	if !strings.Contains(v, "leche entera") {
		t.Fatal("el borrado debe seguir ahí al pedirlo: es un valor, no una ausencia")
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
	if !strings.Contains(c, "1 sin enviar") {
		t.Fatalf("recién escrito, el aparato no lo tiene y hay que decirlo:\n%s", c)
	}
	if strings.Contains(c, "sin enviar</span>") {
		t.Fatal("si todo está sin enviar, la insignia por artículo sobra")
	}
	if err := f.db.SetPeerAcked(devID, 0); err != nil { // se ha conectado, y aún no lo tiene
		t.Fatal(err)
	}
	_, p := f.get("/")
	if !strings.Contains(p, "1 cambio sin enviar") {
		t.Fatalf("el panel debe decir cuántas están guardadas sin enviar:\n%s", p)
	}

	// El aparato confirma hasta el lamport 2.
	if err := f.db.SetPeerAcked(devID, 2); err != nil {
		t.Fatal(err)
	}
	_, c2 := f.get("/listas")
	if strings.Contains(c2, "sin enviar") {
		t.Fatal("confirmado por el aparato, debe salir como entregado")
	}
	_, p2 := f.get("/")
	if !strings.Contains(p2, "Todo sincronizado") {
		t.Fatalf("ya no debe quedar nada sin enviar:\n%s", p2)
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
	set := merge.New(merge.MapSchema{consola.TipoItem: merge.OwnerShared, 30: merge.OwnerShared})
	set.ApplyAll(ops)
	if err := f.db.PutConflicts(set.Conflicts); err != nil {
		t.Fatal(err)
	}

	_, c := f.get("/conflictos")
	if !strings.Contains(c, "leche entera") || !strings.Contains(c, "leche") {
		t.Fatal("el panel debe mostrar lo que se intentó escribir y lo que quedó")
	}
	if !strings.Contains(c, "Valor descartado, del panel") {
		t.Fatalf("debe decir de quién era lo que se perdió:\n%s", c)
	}

	cs, _ := f.db.Conflicts(10)
	f.post("/conflictos/visto", url.Values{"id": {strconv.FormatInt(cs[0].ID, 10)}})
	if _, c2 := f.get("/conflictos"); !strings.Contains(c2, "No hay conflictos sin revisar") {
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
// Se escriben aquí porque aquí hay teclado de verdad, que es la misma razón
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
	if !strings.Contains(c, "Pendientes<span>2</span>") {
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
	if !strings.Contains(c, "Escribe un texto") {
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
	if _, c := f.get("/recordatorios"); !strings.Contains(c, "Pendientes<span>0</span>") {
		t.Error("marcado, no debería quedar ninguno pendiente")
	}
	f.post("/recordatorios/hecho", url.Values{"id": {id}, "hecho": {"0"}})
	if _, c := f.get("/recordatorios"); !strings.Contains(c, "Pendientes<span>1</span>") {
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
	f.get("/recordatorios") // el aviso de «borrado, deshacer» lleva el texto y sale una vez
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

// Todos pueden lo mismo, pase lo que pase en el formulario. El selector ya no
// existe, así que un «ambito» que llegue por cualquier vía no es una petición:
// es ruido, y el ruido no decide permisos.
func TestLoQueDigaElFormularioNoRecortaLosPermisos(t *testing.T) {
	f := nuevo(t)
	f.entrar()

	f.post("/agentes/crear", url.Values{"nombre": {"Mirón"}, "ambito": {"leer"}})
	ags, _ := f.db.Agentes()
	if len(ags) != 1 {
		t.Fatalf("debería haber un agente, hay %d", len(ags))
	}
	if ags[0].Ambito != store.AmbitoCompleto() {
		t.Fatalf("todos los tokens pueden lo mismo (%q), y este tiene %q",
			store.AmbitoCompleto(), ags[0].Ambito)
	}
}

// Y no hay nada que elegir en la página: ni radios, ni select, ni la palabra
// del ámbito suelta como etiqueta de cada token —que era lo que ponía
// «Borrar» arriba y no significaba nada para quien lo leía.
func TestLaPaginaNoOfreceElegirPermisos(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/agentes/crear", url.Values{"nombre": {"Instinct"}})

	_, body := f.get("/ajustes")
	body = body[strings.Index(body, "<h2>Agentes"):strings.Index(body, "<h2>Dispositivo")]
	for _, rastro := range []string{`name="ambito"`, "<select", "details class=\"ambitos\""} {
		if strings.Contains(body, rastro) {
			t.Errorf("la página sigue ofreciendo elegir el alcance: aparece %q", rastro)
		}
	}
	// Y el nombre del ámbito no se enseña como etiqueta del token.
	if strings.Contains(body, ">borrar<") {
		t.Error("el ámbito se sigue enseñando como etiqueta, y no dice nada a nadie")
	}
}

// --- Borrar un token revocado -------------------------------------------------

func TestUnTokenRevocadoSePuedeBorrar(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	// Un nombre que no aparezca en ningún otro sitio de la página: el campo de
	// alta lleva «p. ej. Instinct» de marca de agua, así que buscar «Instinct»
	// en el cuerpo lo encuentra siempre y la prueba pasaría por donde no es.
	id, _, err := f.db.CrearAgente("Zarzamora", store.AmbitoCompleto())
	if err != nil {
		t.Fatal(err)
	}

	// Activo no se borra: revocar apaga el token, borrar quita el nombre, y
	// confundirlos es creerse que se ha quitado un acceso que sigue abierto.
	f.post("/agentes/borrar", url.Values{"id": {strconv.FormatUint(id, 10)}})
	if ags, _ := f.db.Agentes(); len(ags) != 1 {
		t.Fatal("un agente activo no se tenía que poder borrar")
	}

	f.post("/agentes/revocar", url.Values{"id": {strconv.FormatUint(id, 10)}})
	_, body := f.post("/agentes/borrar", url.Values{"id": {strconv.FormatUint(id, 10)}})
	ags, _ := f.db.Agentes()
	if len(ags) != 0 {
		t.Fatalf("tras revocarlo tenía que poder borrarse, y queda %+v", ags)
	}
	if strings.Contains(body, "Zarzamora") {
		t.Error("el agente borrado sigue saliendo en la lista")
	}
}

// Borrar el agente NO borra lo que escribió: son hechos, y un hecho no se borra
// porque se borre quien lo contó. Lo que cambia es que se queda sin nombre, y
// eso se DICE: un hueco en blanco no se lee como «no se sabe», se lee como un
// fallo.
func TestBorrarUnAgenteDejaSusEscriturasEnLaAuditoria(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	id, _, err := f.db.CrearAgente("Instinct", store.AmbitoCompleto())
	if err != nil {
		t.Fatal(err)
	}
	// Una escritura suya, como la haría por la API.
	ops := []opfmt.Op{{
		Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField,
		AuthorID: id, AuthorKind: opfmt.AuthorAgent, Lamport: 1,
		Entity:     opfmt.EntityID{CreatorID: id, CreatorSeq: 1},
		EntityType: consola.TipoItem, FieldID: 1, FieldVersion: 1,
		WallClock: 1764300000, Value: []byte("Lentejas"),
	}}
	if _, err := f.db.PutOps(ops); err != nil {
		t.Fatal(err)
	}
	if ags, _ := f.db.Agentes(); ags[0].Escrituras != 1 {
		t.Fatalf("tenía que contar una escritura, cuenta %d", ags[0].Escrituras)
	}

	f.post("/agentes/revocar", url.Values{"id": {strconv.FormatUint(id, 10)}})
	f.post("/agentes/borrar", url.Values{"id": {strconv.FormatUint(id, 10)}})

	ap, err := f.db.Auditoria(0, 50)
	if err != nil {
		t.Fatal(err)
	}
	if len(ap) != 1 {
		t.Fatalf("la escritura tenía que seguir en la auditoría, y hay %d apuntes", len(ap))
	}
	if !ap[0].Borrado {
		t.Error("el apunte tenía que venir marcado como de un agente borrado")
	}
	if ap[0].Valor != "Lentejas" {
		t.Errorf("lo escrito tenía que seguir siendo legible, y es %q", ap[0].Valor)
	}

	// Y la página lo dice con el identificador, no con un hueco.
	_, body := f.get("/agentes")
	if !strings.Contains(body, "borrado") {
		t.Error("la auditoría no dice que el agente esté borrado")
	}
}

// --- Versiones -----------------------------------------------------------------

func TestVersiones(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, body := f.get("/versiones")
	for _, q := range []string{"<h2>" + versiones.Todas[0].Numero + "</h2>", versiones.Todas[0].Aparato[0], `href="/ajustes" aria-current="page"`, "</html>"} {
		if !strings.Contains(body, q) {
			t.Errorf("la página de versiones no lleva %q", q)
		}
	}
	if n := strings.Count(body, `<section class="marco" id="v`); n != len(versiones.Todas) {
		t.Errorf("salen %d versiones de %d", n, len(versiones.Todas))
	}
	if _, body := f.get("/ajustes"); strings.Count(body, `href="/versiones"`) != 2 {
		t.Error("desde Ajustes no se llega a las versiones")
	}
}

// --- Bancos y sus dos categorías ---------------------------------------------

// El JSON mínimo que el validador acepta. Se escribe aquí entero y no se genera
// desde banco.Banco a propósito: lo que hay que probar es lo que una persona
// pega en el formulario, y un JSON construido con la misma estructura que el
// decodificador nunca descubre que el contrato cambió.
const bancoJSON = `{
  "bank_id": 7,
  "nombre": "Organización del Estado, tema 1",
  "preguntas": [
    {"question_id": 7001, "bank_id": 7,
     "enunciado": "¿Cuántos miembros tiene el Congreso de los Diputados?",
     "opciones": ["300", "350", "400", "los que diga la ley"], "correcta": 3}
  ]
}`

func TestUnBancoSinCategoriaNoSePublica(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, cuerpo := f.post("/bancos", url.Values{"json": {bancoJSON}})
	if !strings.Contains(cuerpo, "Test TAI, Test Psicología o Tarjetas") {
		t.Fatal("debería pedir la categoría")
	}
	// Y no debería haber publicado nada: un banco sin categoría no saldría por
	// ninguna de las dos puertas del aparato, así que estaría publicado y
	// escondido a la vez.
	if p, err := f.db.Publicados("banco"); err != nil || len(p) != 0 {
		t.Fatalf("no debería haber publicado nada, hay %d (err %v)", len(p), err)
	}
}

func TestUnaCategoriaInventadaNoSePublica(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, cuerpo := f.post("/bancos", url.Values{
		"json": {bancoJSON}, "categoria": {"oposiciones"}})
	if !strings.Contains(cuerpo, "Test TAI, Test Psicología o Tarjetas") {
		t.Fatal("debería rechazar una categoría que no existe")
	}
	if p, _ := f.db.Publicados("banco"); len(p) != 0 {
		t.Fatalf("no debería haber publicado nada, hay %d", len(p))
	}
}

func TestUnBancoSePublicaConSuCategoria(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, cuerpo := f.post("/bancos", url.Values{
		"json": {bancoJSON}, "categoria": {"tai"}})
	if !strings.Contains(cuerpo, "publicado en Test TAI") {
		t.Fatalf("debería decir dónde lo ha publicado; dijo: %s", recorta(cuerpo))
	}
	p, err := f.db.Publicados("banco")
	if err != nil || len(p) != 1 {
		t.Fatalf("debería haber un banco publicado, hay %d (err %v)", len(p), err)
	}

	// Y la categoría tiene que haber viajado como OPERACIÓN, que es lo que
	// llega al aparato. Que la página lo enseñe no prueba que se haya emitido:
	// la página podría estar leyendo el formulario.
	ops, err := f.db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	cat, hash := "", ""
	for _, op := range ops {
		if op.EntityType != consola.TipoBanco {
			continue
		}
		switch op.FieldID {
		case consola.CampoCategoria:
			cat = string(op.Value)
		case consola.CampoHash:
			hash = string(op.Value)
		}
	}
	if cat != "tai" {
		t.Fatalf("la categoría emitida debería ser «tai», es %q", cat)
	}
	if hash == "" {
		t.Fatal("el banco no lleva hash")
	}
}

// Los que publicó el agente antes de que se le exigiera la categoría se colocan desde la
// consola, sin volver a pegar el JSON ni que el aparato tenga que bajarlo otra vez.
func TestLaListaMueveUnBanco(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/bancos", url.Values{"json": {bancoJSON}, "categoria": {"tai"}})
	p, _ := f.db.Publicados("banco")
	_, cuerpo := f.post("/bancos/nombre", url.Values{"hash": {p[0].Hash}, "nombre": {p[0].Nombre}, "categoria": {"psicologia"}})
	if q, _ := f.db.Publicados("banco"); len(q) != 1 {
		t.Errorf("moverlo ha publicado otra versión: hay %d", len(q))
	}
	if !strings.Contains(cuerpo, `value="psicologia" selected`) {
		t.Errorf("no se ha movido: %s", recorta(cuerpo))
	}
}

func TestMoverUnBancoDeCategoriaNoCambiaSusBytes(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/bancos", url.Values{"json": {bancoJSON}, "categoria": {"tai"}})
	antes, _ := f.db.Publicados("banco")
	if len(antes) != 1 {
		t.Fatalf("debería haber un banco, hay %d", len(antes))
	}
	f.post("/bancos", url.Values{"json": {bancoJSON}, "categoria": {"psicologia"}})
	despues, _ := f.db.Publicados("banco")

	// Es la propiedad que justifica que la categoría viva en el puntero: el
	// contenido no cambia, así que su hash tampoco, así que el aparato no
	// tiene que volver a bajarse nada por haberlo movido de sitio.
	if len(despues) != 1 {
		t.Fatalf("el mismo contenido no debería duplicarse, hay %d", len(despues))
	}
	if despues[0].Hash != antes[0].Hash {
		t.Fatalf("el hash no debería cambiar: era %s, es %s", antes[0].Hash, despues[0].Hash)
	}
	// Y la lista tiene que enseñar dónde está AHORA. El hash es el mismo, así
	// que si la página leyera solo el almacén de contenido seguiría diciendo
	// TAI: lo que se comprueba aquí es que la categoría se lee del puntero.
	_, pagina := f.get("/bancos")
	if !strings.Contains(pagina, "Test Psicología") {
		t.Fatalf("la lista debería decir que está en Psicología; dijo: %s", recorta(pagina))
	}
}

func recorta(s string) string {
	if len(s) > 300 {
		return s[:300] + "…"
	}
	return s
}
