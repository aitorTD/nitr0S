// Package consola es la web de la Pi.
//
// SOBRE SU ASPECTO: durante mucho tiempo estas plantillas fueron HTML
// semántico sin ninguna hoja de estilo, y era a propósito. La sección 12.3 del
// brief fija el orden de la fase visual —primero el inventario de pantallas,
// después la pantalla del aparato, y "la consola se hace después, tomando los
// mismos tokens"—, así que inventar aquí una tipografía o unos espaciados
// habría sido decidir por omisión lo que el autor se reservaba.
//
// Ya hay tokens, y son los suyos: la consola es un TERMINAL —blanco sobre
// negro, ángulos rectos, bordes de 2 px, sombra dura y rótulos
// monoespaciados—, que es el reverso exacto del aparato, que es papel. Las
// dos caras del mismo sistema: lo que se lleva encima está impreso, lo que lo
// administra es una terminal.
//
// El estilo va EMPOTRADO en la propia página, no en un fichero aparte. La
// consola se abre desde la Pi, muchas veces desde fuera de casa y con mala
// cobertura, y una hoja de estilo que no llega deja la pantalla de entrada
// irreconocible. Son unos kilobytes y se acabó la petición de más.
//
// La web es un cliente de la MISMA API, con las mismas reglas y los mismos
// datos: todo lo que escribe pasa por el registro de operaciones.
package consola

import (
	"embed"
	"encoding/binary"
	"encoding/hex"
	"errors"
	"fmt"
	"html/template"
	"net/http"
	"net/url"
	"os"
	"runtime"
	"strconv"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/banco"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

//go:embed plantillas/*.html
var plantillas embed.FS

const (
	cookieNombre = "nitr0s_sesion"
	sesionTTL    = 30 * 24 * time.Hour

	// Tipos de entidad, de la tabla de propiedad del estado.
	TipoItem         uint16 = 10
	TipoRecordatorio uint16 = 12
	CampoCuando      uint16 = 4
	TipoBanco        uint16 = 20
	// Campos del puntero de un banco: dónde están sus bytes, cómo se llama y
	// de qué es.
	CampoHash   uint16 = 1
	CampoNombre uint16 = 2
	// LA CATEGORÍA VA EN LA ENTIDAD Y NO EN EL JSON DEL BANCO, a propósito.
	//
	// Meterla en el JSON habría obligado a tocar banco.Validar, que es el
	// contrato que el aparato también aplica, y la regla del manifiesto §6.4 es
	// que la consola nunca acepte datos que el aparato rechazaría. Un campo
	// nuevo en el JSON convierte en inválido todo banco escrito antes, que es
	// exactamente lo que la política «solo hacia delante y solo aditiva» quiere
	// evitar.
	//
	// Y hay una razón de fondo mejor: la categoría NO es una propiedad del
	// contenido. El mismo banco de preguntas podría servir para dos sitios, y
	// mover un banco de TAI a Psicología no debería cambiar sus bytes ni, por
	// tanto, su hash. Es una propiedad del PUNTERO, que es donde está.
	CampoCategoria uint16 = 3
	// Campos del ítem de lista.
	CampoTexto   uint16 = 1
	CampoHecho   uint16 = 2
	CampoLista   uint16 = 3
	campoBorrado        = opfmt.FieldDeleted
)

type Config struct {
	// Version es la del sistema, la que estampa el despliegue. La consola la
	// enseña en el pie, y es la de verdad: ver una versión en pantalla sirve
	// para saber qué tienes delante cuando algo falla, y un número escrito a
	// mano deja de servir para eso en cuanto envejece.
	Version string
	// DBPath es el fichero del registro, solo para poder decir cuánto ocupa.
	DBPath       string
	ServerID     uint64
	Schema       merge.Schema
	DeviceID     uint64 // el aparato cuyos estados de entrega se muestran
	Now          func() time.Time
	SecureCookie bool
}

type Consola struct {
	cfg       Config
	db        *store.DB
	tmpl      *template.Template
	webDir    string
	datasetID uint64
	tiempoSrv *tiempo.Servicio
	noticias  *noticias.Servicio
}

func New(db *store.DB, cfg Config) (*Consola, error) {
	if cfg.Now == nil {
		cfg.Now = time.Now
	}
	t, err := template.New("").Funcs(template.FuncMap{
		"fecha": func(ts int64) string {
			if ts == 0 {
				return "nunca"
			}
			return time.Unix(ts, 0).Format("2006-01-02 15:04")
		},
		"texto": func(b []byte) string { return string(b) },
	}).ParseFS(plantillas, "plantillas/*.html")
	if err != nil {
		return nil, err
	}
	return &Consola{cfg: cfg, db: db, tmpl: t,
		noticias: noticias.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now)}, nil
}

func (c *Consola) Rutas(mux *http.ServeMux) {
	mux.HandleFunc("GET /login", c.loginForm)
	mux.HandleFunc("POST /login", c.login)
	mux.HandleFunc("POST /logout", c.logout)
	mux.HandleFunc("GET /{$}", c.proteger(c.panel))
	mux.HandleFunc("GET /listas", c.proteger(c.listas))
	mux.HandleFunc("POST /listas/crear", c.proteger(c.crearItem))
	mux.HandleFunc("POST /listas/editar", c.proteger(c.editarItem))
	mux.HandleFunc("POST /listas/borrar", c.proteger(c.borrarItem))
	mux.HandleFunc("GET /recordatorios", c.proteger(c.recordatorios))
	mux.HandleFunc("POST /recordatorios/crear", c.proteger(c.crearRecordatorio))
	mux.HandleFunc("POST /recordatorios/editar", c.proteger(c.editarRecordatorio))
	mux.HandleFunc("POST /recordatorios/hecho", c.proteger(c.marcarRecordatorio))
	mux.HandleFunc("POST /recordatorios/borrar", c.proteger(c.borrarRecordatorio))
	mux.HandleFunc("GET /noticias", c.proteger(c.verNoticias))
	mux.HandleFunc("POST /noticias/crear", c.proteger(c.crearNoticia))
	mux.HandleFunc("POST /noticias/editar", c.proteger(c.editarNoticia))
	mux.HandleFunc("POST /noticias/borrar", c.proteger(c.borrarNoticias))
	mux.HandleFunc("GET /conflictos", c.proteger(c.conflictos))
	mux.HandleFunc("POST /conflictos/visto", c.proteger(c.conflictoVisto))
	mux.HandleFunc("GET /ajustes", c.proteger(c.ajustes))
	mux.HandleFunc("POST /agentes/crear", c.proteger(c.crearAgente))
	mux.HandleFunc("POST /agentes/revocar", c.proteger(c.revocarAgente))
	mux.HandleFunc("POST /agentes/borrar", c.proteger(c.borrarAgente))
	mux.HandleFunc("GET /agentes", c.proteger(c.auditoria))
	mux.HandleFunc("GET /bancos", c.proteger(c.bancosForm))
	mux.HandleFunc("POST /bancos", c.proteger(c.bancosPublicar))
}

// --- Sesión ------------------------------------------------------------------

func (c *Consola) proteger(h http.HandlerFunc) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		ck, err := r.Cookie(cookieNombre)
		if err != nil {
			http.Redirect(w, r, "/login", http.StatusSeeOther)
			return
		}
		tok, err := hex.DecodeString(ck.Value)
		if err != nil {
			http.Redirect(w, r, "/login", http.StatusSeeOther)
			return
		}
		if _, ok := c.db.Session(tok); !ok {
			http.Redirect(w, r, "/login", http.StatusSeeOther)
			return
		}
		h(w, r)
	}
}

func (c *Consola) loginForm(w http.ResponseWriter, r *http.Request) {
	c.render(w, r, "login.html", map[string]any{"Error": r.URL.Query().Get("error")})
}

func (c *Consola) login(w http.ResponseWriter, r *http.Request) {
	tok, err := c.db.Login(r.FormValue("usuario"), r.FormValue("clave"), sesionTTL)
	if errors.Is(err, store.ErrBadLogin) {
		http.Redirect(w, r, "/login?error=1", http.StatusSeeOther)
		return
	}
	if err != nil {
		c.fallo(w, err)
		return
	}
	// MaxAge y no Expires: una fecha absoluta se compara contra el reloj del
	// NAVEGADOR, así que un reloj desviado en el portátil tiraría una sesión
	// perfectamente válida. MaxAge es relativo y no depende de ningún reloj.
	http.SetCookie(w, &http.Cookie{
		Name: cookieNombre, Value: hex.EncodeToString(tok), Path: "/",
		HttpOnly: true, Secure: c.cfg.SecureCookie, SameSite: http.SameSiteLaxMode,
		MaxAge: int(sesionTTL.Seconds()),
	})
	http.Redirect(w, r, "/", http.StatusSeeOther)
}

func (c *Consola) logout(w http.ResponseWriter, r *http.Request) {
	if ck, err := r.Cookie(cookieNombre); err == nil {
		if tok, err := hex.DecodeString(ck.Value); err == nil {
			_ = c.db.Logout(tok)
		}
	}
	http.SetCookie(w, &http.Cookie{Name: cookieNombre, Value: "", Path: "/", MaxAge: -1})
	http.Redirect(w, r, "/login", http.StatusSeeOther)
}

// --- Panel -------------------------------------------------------------------

func (c *Consola) panel(w http.ResponseWriter, r *http.Request) {
	ops, err := c.db.Ops()
	if err != nil {
		c.fallo(w, err)
		return
	}
	conf, _ := c.db.Conflicts(1000)
	ev, _ := c.db.CountEvents()
	visto, _ := c.db.PeerLastSeen(c.cfg.DeviceID)
	pendientes, acked, err := c.sinEntregar()
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "panel.html", map[string]any{
		"Operaciones":  len(ops),
		"Conflictos":   len(conf),
		"Eventos":      ev,
		"Pendientes":   pendientes,
		"AckedThrough": acked,
		"UltimaSync":   visto,
		"DeviceID":     c.cfg.DeviceID,
	})
}

// ajustes enseña lo que esta consola PUEDE decir de sí misma y del enlace con
// el aparato. Nada de lo que la maqueta pinta sobre el hardware —wifi,
// bluetooth, microSD, particiones OTA, refresco del e-ink, reiniciar o apagar
// el aparato— está aquí: la Pi no sabe nada de eso y el aparato no acepta
// órdenes, se conecta él cuando puede. Un panel lleno de interruptores que no
// mueven nada es peor que un panel corto.
func (c *Consola) ajustes(w http.ResponseWriter, r *http.Request) {
	pendientes, acked, err := c.sinEntregar()
	if err != nil {
		c.fallo(w, err)
		return
	}
	agentes, err := c.db.Agentes()
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "ajustes.html", map[string]any{
		"Pendientes":   pendientes,
		"AckedThrough": acked,
		"TamanoDB":     c.tamanoDB(),
		"Agentes":      agentes,
		// El token EN CLARO solo viaja aquí, una vez, justo después de
		// crearlo. De él solo se guarda una huella, así que si se pierde no
		// hay forma de recuperarlo: hay que hacer otro.
		"TokenNuevo":  r.URL.Query().Get("token"),
		"AgenteNuevo": r.URL.Query().Get("agente"),
		"ErrorAgente": r.URL.Query().Get("error"),
	})
}

// crearAgente da de alta un escritor de fuera y enseña su token UNA vez.
func (c *Consola) crearAgente(w http.ResponseWriter, r *http.Request) {
	nombre := strings.TrimSpace(r.FormValue("nombre"))
	if nombre == "" {
		http.Redirect(w, r, "/ajustes?error="+url.QueryEscape("ponle nombre: hace falta para saber a quién revocas"),
			http.StatusSeeOther)
		return
	}
	// TODOS los agentes pueden lo mismo: leer, añadir, editar y borrar, en
	// todas las apps. No se pregunta y no se lee nada del formulario.
	//
	// El selector se quitó porque no era una decisión: era un trámite con una
	// respuesta casi siempre igual, y la que venía marcada —solo leer— era justo
	// la que no sirve para lo que se da de alta un agente. Un ajuste que todo el
	// mundo pone en el mismo sitio no es un ajuste, es una pregunta de más.
	//
	// El mecanismo de ámbitos se queda debajo: cada ruta sigue diciendo qué
	// pide, y ahí está la red por si algún día hace falta un token corto. Lo que
	// desaparece es la pregunta, no la defensa.
	_, token, err := c.db.CrearAgente(nombre, store.AmbitoCompleto())
	if err != nil {
		http.Redirect(w, r, "/ajustes?error="+url.QueryEscape(err.Error()), http.StatusSeeOther)
		return
	}
	http.Redirect(w, r, "/ajustes?agente="+url.QueryEscape(nombre)+"&token="+url.QueryEscape(token),
		http.StatusSeeOther)
}

// auditoria enseña qué han escrito los escritores de fuera y qué fue de ello.
//
// Lo segundo no es un adorno: en la lista de la compra manda el aparato, así
// que parte de lo que escriba un agente puede haber perdido. Enseñar lo
// escrito sin decir que perdió sería enseñar media verdad.
func (c *Consola) auditoria(w http.ResponseWriter, r *http.Request) {
	var soloID uint64
	if v := r.URL.Query().Get("agente"); v != "" {
		_, _ = fmt.Sscanf(v, "%d", &soloID)
	}
	apuntes, err := c.db.Auditoria(soloID, 200)
	if err != nil {
		c.fallo(w, err)
		return
	}
	agentes, err := c.db.Agentes()
	if err != nil {
		c.fallo(w, err)
		return
	}
	perdidos := 0
	for _, a := range apuntes {
		if a.Perdio {
			perdidos++
		}
	}
	c.render(w, r, "agentes.html", map[string]any{
		"Apuntes": apuntes, "Agentes": agentes,
		"Perdidos": perdidos, "SoloID": soloID,
	})
}

func (c *Consola) revocarAgente(w http.ResponseWriter, r *http.Request) {
	var id uint64
	if _, err := fmt.Sscanf(r.FormValue("id"), "%d", &id); err != nil {
		http.Redirect(w, r, "/ajustes?error="+url.QueryEscape("identificador no válido"), http.StatusSeeOther)
		return
	}
	if err := c.db.RevocarAgente(id); err != nil {
		http.Redirect(w, r, "/ajustes?error="+url.QueryEscape(err.Error()), http.StatusSeeOther)
		return
	}
	http.Redirect(w, r, "/ajustes", http.StatusSeeOther)
}

// borrarAgente quita la fila de uno ya revocado.
//
// Es distinto de revocar y va después a propósito: revocar apaga el token y
// deja el nombre; borrar quita el nombre. Lo que escribió SIGUE en el registro
// —son hechos, y un hecho no se borra porque se borre quien lo contó—, pero
// pasa a enseñarse con su identificador y nada más.
func (c *Consola) borrarAgente(w http.ResponseWriter, r *http.Request) {
	id, err := strconv.ParseUint(r.FormValue("id"), 10, 64)
	if err != nil {
		http.Redirect(w, r, "/ajustes?error="+url.QueryEscape("identificador ilegible"),
			http.StatusSeeOther)
		return
	}
	if err := c.db.BorrarAgente(id); err != nil {
		http.Redirect(w, r, "/ajustes?error="+url.QueryEscape(err.Error()), http.StatusSeeOther)
		return
	}
	http.Redirect(w, r, "/ajustes", http.StatusSeeOther)
}

// sinEntregar cuenta lo que el servidor ha escrito y el aparato todavía no ha
// confirmado, y devuelve también la marca de agua. Vive aquí y no en cada
// pantalla porque el inicio y los ajustes enseñan EL MISMO número: calculado
// en dos sitios, acaban discrepando, y un contador que se contradice consigo
// mismo no sirve para decidir nada.
func (c *Consola) sinEntregar() (int, uint64, error) {
	ops, err := c.db.Ops()
	if err != nil {
		return 0, 0, err
	}
	acked, _ := c.db.PeerAcked(c.cfg.DeviceID)
	n := 0
	for _, op := range ops {
		if op.AuthorID == c.cfg.ServerID && op.Lamport > acked {
			n++
		}
	}
	return n, acked, nil
}

// tamanoDB es el registro en disco. Si no se puede medir se dice, en vez de
// enseñar un cero que parecería un registro vacío.
func (c *Consola) tamanoDB() string {
	if c.cfg.DBPath == "" {
		return "sin medir"
	}
	fi, err := os.Stat(c.cfg.DBPath)
	if err != nil {
		return "sin medir"
	}
	n := float64(fi.Size())
	switch {
	case n >= 1<<20:
		return fmt.Sprintf("%.1f MB", n/(1<<20))
	case n >= 1<<10:
		return fmt.Sprintf("%.0f kB", n/(1<<10))
	}
	return fmt.Sprintf("%.0f B", n)
}

// --- Listas ------------------------------------------------------------------

type fila struct {
	ID        opfmt.EntityID
	Clave     string
	Texto     string
	Hecho     bool
	Borrado   bool
	Entregado bool // los dos estados de entrega que el brief exige mostrar
}

func (c *Consola) estado(r *http.Request) (*merge.Set, uint64, error) {
	ops, err := c.db.Ops()
	if err != nil {
		return nil, 0, err
	}
	set := merge.New(c.cfg.Schema)
	set.ApplyAll(ops)
	acked, err := c.db.PeerAcked(c.cfg.DeviceID)
	return set, acked, err
}

// PorPagina es cuántos artículos trae una página de la lista.
//
// La lista de la compra se mira con el móvil en la mano delante de la
// estantería, así que lo que importa es cuántos caben sin arrastrar. Con la
// fila compacta son diez; con la fila de dos renglones que había antes, tres.
const PorPagina = 10

func (c *Consola) listas(w http.ResponseWriter, r *http.Request) {
	set, acked, err := c.estado(r)
	if err != nil {
		c.fallo(w, err)
		return
	}
	verBorrados := r.URL.Query().Get("borrados") == "1"

	var filas []fila
	var nBorrados, nVivos, nPendientes, nSinEntregar int
	for _, e := range set.Entities() {
		if e.Type != TipoItem {
			continue
		}
		f := fila{ID: e.ID, Clave: clave(e.ID), Borrado: e.Deleted(), Entregado: true}
		if v, ok := e.Field(CampoTexto); ok {
			f.Texto = string(v)
		}
		if v, ok := e.Field(CampoHecho); ok && len(v) > 0 && v[0] == 1 {
			f.Hecho = true
		}
		// Entregado = toda operación del servidor sobre esta entidad está por
		// debajo de la marca de agua que el aparato confirmó.
		for _, op := range e.Fields {
			if op.AuthorID == c.cfg.ServerID && op.Lamport > acked {
				f.Entregado = false
			}
		}
		if e.CreateOp != nil && e.CreateOp.AuthorID == c.cfg.ServerID && e.CreateOp.Lamport > acked {
			f.Entregado = false
		}
		if f.Borrado {
			nBorrados++
			// Un borrado es un valor y se queda en el registro para siempre,
			// porque sin él los dos lados no convergen. Pero eso es asunto del
			// registro, no de esta pantalla: una lista de la compra que sigue
			// enseñando lo que ya tachaste estorba para ir a comprar. Se
			// esconde, no se pierde: ahí abajo está el enlace para verlos.
			if !verBorrados {
				continue
			}
		} else {
			nVivos++
			if !f.Hecho {
				nPendientes++
			}
			if !f.Entregado {
				nSinEntregar++
			}
		}
		filas = append(filas, f)
	}

	// Paginación, no un rollo sin fin: en una lista de la compra se mira "lo
	// que queda", y para eso hace falta saber dónde estás y poder volver.
	paginas := (len(filas) + PorPagina - 1) / PorPagina
	if paginas == 0 {
		paginas = 1
	}
	p, _ := strconv.Atoi(r.URL.Query().Get("p"))
	if p < 1 {
		p = 1
	}
	if p > paginas {
		p = paginas
	}
	ini := (p - 1) * PorPagina
	fin := ini + PorPagina
	if fin > len(filas) {
		fin = len(filas)
	}

	c.render(w, r, "listas.html", map[string]any{
		"Filas":      filas[ini:fin],
		"Pendientes": nPendientes,
		"Total":      len(filas),
		"Borrados":   nBorrados,
		// La insignia de entrega por artículo solo se pinta cuando distingue.
		// Si TODO está sin entregar, repetirla diez veces no dice nada: lo
		// dice una vez la cabecera y las filas se quedan limpias.
		//
		// Se compara contra los artículos VIVOS, no contra las filas de la
		// página: un borrado no está ni entregado ni sin entregar, y contarlo
		// hacía que al mirar los borrados reaparecieran todas las insignias.
		"MarcarEntrega": nSinEntregar > 0 && nSinEntregar < nVivos,
		"SinEntregar":   nSinEntregar,
		"VerBorrados":   verBorrados,
		"Pagina":        p,
		"Paginas":       paginas,
		"Anterior":      p - 1,
		"Siguiente":     p + 1,
		"HayAnterior":   p > 1,
		"HaySiguiente":  p < paginas,
		"Desde":         ini + 1,
		"Hasta":         fin,
		"Error":         r.URL.Query().Get("error"),
	})
}

func clave(e opfmt.EntityID) string {
	return fmt.Sprintf("%d-%d", e.CreatorID, e.CreatorSeq)
}

func parseClave(s string) (opfmt.EntityID, error) {
	var a, b uint64
	if _, err := fmt.Sscanf(s, "%d-%d", &a, &b); err != nil {
		return opfmt.EntityID{}, err
	}
	return opfmt.EntityID{CreatorID: a, CreatorSeq: b}, nil
}

// emitir escribe una operación de la consola en el registro. Es el único camino
// de escritura: la web no toca el estado, añade al registro como todo el mundo.
func (c *Consola) emitir(kind opfmt.OpKind, e opfmt.EntityID, tipo uint16,
	field uint16, valor []byte) error {
	lam, err := c.db.NextLamport(c.cfg.ServerID)
	if err != nil {
		return err
	}
	op := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: kind,
		AuthorID: c.cfg.ServerID, AuthorKind: opfmt.AuthorConsole,
		Lamport: lam, WallClock: c.cfg.Now().Unix(),
		EntityType: tipo, Entity: e, FieldID: field, Value: valor,
	}
	if kind != opfmt.OpCreate {
		f := field
		if kind == opfmt.OpDelete {
			f = campoBorrado
		}
		ver, err := c.db.NextFieldVersion(e, f)
		if err != nil {
			return err
		}
		op.FieldVersion = ver
	}
	_, err = c.db.PutOps([]opfmt.Op{op})
	return err
}

func (c *Consola) crearItem(w http.ResponseWriter, r *http.Request) {
	texto := r.FormValue("texto")
	if texto == "" {
		http.Redirect(w, r, "/listas?error=el+texto+no+puede+estar+vac%C3%ADo", http.StatusSeeOther)
		return
	}
	seq, err := c.db.NextCreatorSeq(c.cfg.ServerID)
	if err != nil {
		c.fallo(w, err)
		return
	}
	e := opfmt.EntityID{CreatorID: c.cfg.ServerID, CreatorSeq: seq}
	if err := c.emitir(opfmt.OpCreate, e, TipoItem, 0, nil); err != nil {
		c.fallo(w, err)
		return
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoItem, CampoTexto, []byte(texto)); err != nil {
		c.fallo(w, err)
		return
	}
	http.Redirect(w, r, "/listas", http.StatusSeeOther)
}

func (c *Consola) editarItem(w http.ResponseWriter, r *http.Request) {
	e, err := parseClave(r.FormValue("id"))
	if err != nil {
		http.Error(w, "identificador no válido", http.StatusBadRequest)
		return
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoItem, CampoTexto, []byte(r.FormValue("texto"))); err != nil {
		c.fallo(w, err)
		return
	}
	http.Redirect(w, r, "/listas", http.StatusSeeOther)
}

func (c *Consola) borrarItem(w http.ResponseWriter, r *http.Request) {
	e, err := parseClave(r.FormValue("id"))
	if err != nil {
		http.Error(w, "identificador no válido", http.StatusBadRequest)
		return
	}
	// Un borrado es un valor, no una ausencia.
	if err := c.emitir(opfmt.OpDelete, e, TipoItem, campoBorrado, []byte{1}); err != nil {
		c.fallo(w, err)
		return
	}
	http.Redirect(w, r, "/listas", http.StatusSeeOther)
}

// --- Conflictos ---------------------------------------------------------------

// recordatorios: lo que hay apuntado, con su hora si la tiene.
//
// Existe desde el minuto en que un agente pudo escribirlos. Dejar que Instinct
// escriba en un sitio que nadie puede mirar sería un agujero: lo escrito
// tendría que existir en algún lado visible desde el principio, aunque el
// aparato todavía no sepa pintarlos.
func (c *Consola) recordatorios(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado(r)
	if err != nil {
		c.fallo(w, err)
		return
	}
	type recordatorio struct {
		Clave, Texto string
		// La hora, en el formato que quiere <input type="datetime-local">. No
		// hay una segunda versión «bonita» para enseñar: la fila se edita en
		// el sitio, así que el campo ES la vista, y dos formatos del mismo
		// dato son dos sitios que pueden discrepar.
		Cuando   string
		Hecho    bool
		DeAgente bool
	}
	var filas []recordatorio
	pendientes := 0
	for _, e := range set.Entities() {
		if e.Type != TipoRecordatorio || e.Deleted() {
			continue
		}
		f := recordatorio{Clave: clave(e.ID), DeAgente: e.ID.CreatorID >= store.BaseAgentes}
		if v, ok := e.Field(CampoTexto); ok {
			f.Texto = string(v)
		}
		if v, ok := e.Field(CampoHecho); ok && len(v) > 0 && v[0] == 1 {
			f.Hecho = true
		}
		if v, ok := e.Field(CampoCuando); ok && len(v) == 8 {
			f.Cuando = time.Unix(int64(binary.BigEndian.Uint64(v)), 0).Local().
				Format("2006-01-02T15:04")
		}
		if !f.Hecho {
			pendientes++
		}
		filas = append(filas, f)
	}
	c.render(w, r, "recordatorios.html", map[string]any{
		"Filas": filas, "Pendientes": pendientes, "Total": len(filas),
		"Error": r.URL.Query().Get("error"),
	})
}

// --- Escribir recordatorios desde la consola ---------------------------------
//
// La hora se escribe aquí y no en el aparato por la misma razón que el texto:
// aquí hay teclado de verdad. (Antes esto decía «solo la consola tiene
// teclado»; el aparato va a tener uno, acotado al apaño de añadir algo corto,
// y la razón pasa a ser la comodidad y no la imposibilidad. Ver
// diseno/teclado-en-el-aparato.md.) El aparato pondrá el «hecho» cuando sepa
// pintarlos; hasta entonces también se marca aquí, porque si no, lo que
// escriba un agente no lo puede completar nadie.

// horaDeFormulario convierte lo que da un <input type="datetime-local"> en
// segundos desde la época. Vacío es «sin hora», que es un estado válido: un
// recordatorio sin hora es una nota, y una nota sirve.
//
// Se interpreta en la hora LOCAL de la Pi a propósito: quien escribe «las
// nueve» quiere decir las nueve de aquí, no UTC.
func horaDeFormulario(v string) ([]byte, bool, error) {
	v = strings.TrimSpace(v)
	if v == "" {
		return nil, false, nil
	}
	t, err := time.ParseInLocation("2006-01-02T15:04", v, time.Local)
	if err != nil {
		return nil, false, err
	}
	var b [8]byte
	binary.BigEndian.PutUint64(b[:], uint64(t.Unix()))
	return b[:], true, nil
}

func (c *Consola) aRecordatorios(w http.ResponseWriter, r *http.Request, err string) {
	destino := "/recordatorios"
	if err != "" {
		destino += "?error=" + url.QueryEscape(err)
	}
	http.Redirect(w, r, destino, http.StatusSeeOther)
}

func (c *Consola) crearRecordatorio(w http.ResponseWriter, r *http.Request) {
	texto := strings.TrimSpace(r.FormValue("texto"))
	if texto == "" {
		c.aRecordatorios(w, r, "un recordatorio sin texto no es un recordatorio")
		return
	}
	hora, hay, err := horaDeFormulario(r.FormValue("cuando"))
	if err != nil {
		c.aRecordatorios(w, r, "esa hora no se entiende")
		return
	}
	seq, err := c.db.NextCreatorSeq(c.cfg.ServerID)
	if err != nil {
		c.fallo(w, err)
		return
	}
	e := opfmt.EntityID{CreatorID: c.cfg.ServerID, CreatorSeq: seq}
	if err := c.emitir(opfmt.OpCreate, e, TipoRecordatorio, 0, nil); err != nil {
		c.fallo(w, err)
		return
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoRecordatorio, CampoTexto, []byte(texto)); err != nil {
		c.fallo(w, err)
		return
	}
	if hay {
		if err := c.emitir(opfmt.OpSetField, e, TipoRecordatorio, CampoCuando, hora); err != nil {
			c.fallo(w, err)
			return
		}
	}
	c.aRecordatorios(w, r, "")
}

func (c *Consola) editarRecordatorio(w http.ResponseWriter, r *http.Request) {
	e, err := parseClave(r.FormValue("id"))
	if err != nil {
		c.aRecordatorios(w, r, "identificador no válido")
		return
	}
	texto := strings.TrimSpace(r.FormValue("texto"))
	if texto == "" {
		c.aRecordatorios(w, r, "un recordatorio sin texto no es un recordatorio")
		return
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoRecordatorio, CampoTexto, []byte(texto)); err != nil {
		c.fallo(w, err)
		return
	}
	hora, hay, err := horaDeFormulario(r.FormValue("cuando"))
	if err != nil {
		c.aRecordatorios(w, r, "esa hora no se entiende")
		return
	}
	// Quitar la hora es escribir un valor vacío, no dejar de escribir: el
	// campo tiene que cambiar de versión para que el cambio viaje.
	if !hay {
		hora = nil
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoRecordatorio, CampoCuando, hora); err != nil {
		c.fallo(w, err)
		return
	}
	c.aRecordatorios(w, r, "")
}

func (c *Consola) marcarRecordatorio(w http.ResponseWriter, r *http.Request) {
	e, err := parseClave(r.FormValue("id"))
	if err != nil {
		c.aRecordatorios(w, r, "identificador no válido")
		return
	}
	v := byte(0)
	if r.FormValue("hecho") == "1" {
		v = 1
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoRecordatorio, CampoHecho, []byte{v}); err != nil {
		c.fallo(w, err)
		return
	}
	c.aRecordatorios(w, r, "")
}

func (c *Consola) borrarRecordatorio(w http.ResponseWriter, r *http.Request) {
	e, err := parseClave(r.FormValue("id"))
	if err != nil {
		c.aRecordatorios(w, r, "identificador no válido")
		return
	}
	if err := c.emitir(opfmt.OpDelete, e, TipoRecordatorio, campoBorrado, []byte{1}); err != nil {
		c.fallo(w, err)
		return
	}
	c.aRecordatorios(w, r, "")
}

func (c *Consola) conflictos(w http.ResponseWriter, r *http.Request) {
	cs, err := c.db.Conflicts(200)
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "conflictos.html", map[string]any{"Conflictos": cs})
}

func (c *Consola) conflictoVisto(w http.ResponseWriter, r *http.Request) {
	id, err := strconv.ParseInt(r.FormValue("id"), 10, 64)
	if err != nil {
		http.Error(w, "identificador no válido", http.StatusBadRequest)
		return
	}
	if err := c.db.AckConflict(id); err != nil {
		c.fallo(w, err)
		return
	}
	http.Redirect(w, r, "/conflictos", http.StatusSeeOther)
}

// --- Bancos -------------------------------------------------------------------

// Las dos categorías de test, pedidas el 21-12-2026: las oposiciones y la
// carrera. Son dos sitios distintos a los que se entra por separado en el
// aparato, y no una etiqueta libre: una etiqueta libre se escribe mal una vez y
// deja un banco invisible en una tercera categoría que nadie quería.
//
// La clave es lo que viaja al aparato y lo que no se traduce nunca; el rótulo
// es lo que se lee. Separarlos es lo que permite cambiar el rótulo sin
// invalidar lo publicado.
type Categoria struct {
	Clave  string
	Rotulo string
}

var Categorias = []Categoria{
	{Clave: "tai", Rotulo: "Test TAI"},
	{Clave: "psicologia", Rotulo: "Test Psicología"},
}

func categoriaValida(clave string) bool {
	for _, k := range Categorias {
		if k.Clave == clave {
			return true
		}
	}
	return false
}

func rotuloCategoria(clave string) string {
	for _, k := range Categorias {
		if k.Clave == clave {
			return k.Rotulo
		}
	}
	// Un banco publicado antes de que existieran las categorías. No se inventa
	// una: se dice que no la tiene, que es la verdad y además se ve en la lista.
	if clave == "" {
		return "sin categoría"
	}
	return clave
}

func (c *Consola) bancosForm(w http.ResponseWriter, r *http.Request) {
	c.render(w, r, "bancos.html", map[string]any{
		"Publicados": c.publicados(), "Categorias": Categorias})
}

func (c *Consola) bancosPublicar(w http.ResponseWriter, r *http.Request) {
	crudo := []byte(r.FormValue("json"))
	cat := r.FormValue("categoria")
	b, errs := banco.Validar(crudo, nil)
	// La categoría se comprueba JUNTO a lo demás y no antes, para que quien
	// pega un JSON malo y además se deja la categoría vea los dos problemas de
	// una vez. Es la misma razón por la que Validar devuelve todos los errores
	// y no el primero.
	if !categoriaValida(cat) {
		errs = append(errs, "hay que elegir de qué son estas preguntas: Test TAI o Test Psicología")
	}
	if errs != nil {
		c.render(w, r, "bancos.html", map[string]any{
			"Errores": errs, "JSON": string(crudo), "Categoria": cat,
			"Categorias": Categorias, "Publicados": c.publicados()})
		return
	}
	// Publicar de verdad, no solo validar. Los BYTES van al almacén de
	// contenido —clase C1, direccionada por hash y sin fusión— y lo que va al
	// registro es el puntero que le dice al aparato dónde buscarlos.
	hash, err := c.db.Publicar("banco", b.Nombre, crudo, c.cfg.ServerID)
	if err != nil {
		c.render(w, r, "bancos.html", map[string]any{
			"Errores": []string{err.Error()}, "JSON": string(crudo), "Categoria": cat,
			"Categorias": Categorias, "Publicados": c.publicados()})
		return
	}
	e := opfmt.EntityID{CreatorID: c.cfg.ServerID, CreatorSeq: uint64(b.BankID)}
	if _, ok := c.entidad(e); !ok {
		if err := c.emitir(opfmt.OpCreate, e, TipoBanco, 0, nil); err != nil {
			c.fallo(w, err)
			return
		}
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoBanco, CampoHash, []byte(hash)); err != nil {
		c.fallo(w, err)
		return
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoBanco, CampoNombre, []byte(b.Nombre)); err != nil {
		c.fallo(w, err)
		return
	}
	if err := c.emitir(opfmt.OpSetField, e, TipoBanco, CampoCategoria, []byte(cat)); err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "bancos.html", map[string]any{
		"Ok": fmt.Sprintf("banco %d («%s») publicado en %s: %d preguntas, hash %s…",
			b.BankID, b.Nombre, rotuloCategoria(cat), len(b.Preguntas), hash[:12]),
		"Publicados": c.publicados(), "Categorias": Categorias,
	})
}

// Un banco publicado, tal y como se enseña en la lista: los bytes vienen del
// almacén de contenido y la categoría de la entidad que los apunta, porque son
// cosas distintas guardadas en sitios distintos a propósito.
type BancoPublicado struct {
	store.Contenido
	Categoria string
}

func (c *Consola) publicados() []BancoPublicado {
	p, err := c.db.Publicados("banco")
	if err != nil {
		return nil
	}
	// De hash a categoría, leído de las entidades. Se construye el mapa de una
	// vez en vez de buscar por cada fila: son los mismos datos y una sola
	// pasada.
	cats := map[string]string{}
	if set, _, err := c.estado(nil); err == nil {
		for _, e := range set.Entities() {
			if e.Type != TipoBanco || e.Deleted() {
				continue
			}
			h, ok := e.Field(CampoHash)
			if !ok {
				continue
			}
			if v, ok := e.Field(CampoCategoria); ok {
				cats[string(h)] = string(v)
			}
		}
	}
	out := make([]BancoPublicado, 0, len(p))
	for _, k := range p {
		out = append(out, BancoPublicado{Contenido: k, Categoria: rotuloCategoria(cats[k.Hash])})
	}
	return out
}

func (c *Consola) entidad(e opfmt.EntityID) (*merge.Entity, bool) {
	set, _, err := c.estado(nil)
	if err != nil {
		return nil, false
	}
	return set.Entity(e)
}

// --- Utilidades ---------------------------------------------------------------

// El título de cada página, en un sitio: lo usan la pestaña del navegador y
// la pestaña marcada de la navegación, y si cada plantilla llevara el suyo
// las dos podrían acabar diciendo cosas distintas.
var titulos = map[string]string{
	"login.html":         "Entrar",
	"panel.html":         "Inicio",
	"listas.html":        "Lista de la compra",
	"conflictos.html":    "Conflictos",
	"bancos.html":        "Bancos",
	"ajustes.html":       "Ajustes",
	"recordatorios.html": "Recordatorios",
	"noticias.html":      "Noticias",
	"agentes.html":       "Agentes",
}

// render pinta una página. Mete en TODAS la versión y el host, que son de la
// cabecera y del pie y no de ninguna pantalla en concreto: si cada handler
// tuviera que acordarse de pasarlos, antes o después uno se olvidaría y esa
// página mentiría sobre qué versión está corriendo.
func (c *Consola) render(w http.ResponseWriter, r *http.Request, nombre string, datos map[string]any) {
	if datos == nil {
		datos = map[string]any{}
	}
	datos["Version"] = c.cfg.Version
	datos["Host"] = r.Host
	datos["Titulo"] = titulos[nombre]
	datos["Arch"] = runtime.GOOS + "/" + runtime.GOARCH
	datos["DatasetID"] = c.datasetID
	if _, hay := datos["DeviceID"]; !hay {
		datos["DeviceID"] = c.cfg.DeviceID
	}
	// La barra de arriba enseña la última sincronización en TODAS las
	// páginas, así que el dato se busca aquí y no en cada handler. Si falla,
	// se queda en cero y la plantilla dice «nunca»: una barra que no se pinta
	// por no poder leer un contador sería peor que un contador sin leer.
	if _, hay := datos["UltimaSync"]; !hay {
		visto, _ := c.db.PeerLastSeen(c.cfg.DeviceID)
		datos["UltimaSync"] = visto
	}
	datos["Entrar"] = nombre == "login.html" // la entrada se centra, no lleva nav
	w.Header().Set("Content-Type", "text/html; charset=utf-8")
	if err := c.tmpl.ExecuteTemplate(w, nombre, datos); err != nil {
		http.Error(w, "no se pudo pintar la página", http.StatusInternalServerError)
	}
}

func (c *Consola) fallo(w http.ResponseWriter, err error) {
	http.Error(w, "SYS-01: "+err.Error(), http.StatusInternalServerError)
}
