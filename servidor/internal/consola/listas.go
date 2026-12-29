package consola

import (
	"encoding/binary"
	"errors"
	"fmt"
	"net/http"
	"net/url"
	"sort"
	"strconv"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/repetir"
)

// --- La compra y los recordatorios ------------------------------------------------
//
// Son la misma página: cosas con texto que se marcan. Los recordatorios, además, tienen
// hora. Como en el aparato, lo marcado se va a Completados y la lista se va limpiando.

type lista struct {
	Ruta, Titulo string
	Nuevo        string // lo que pone en el campo de añadir
	Vacia        string
	ConHora      bool
	tipo         uint16
}

var (
	compra = lista{Ruta: "/listas", Titulo: "Compra", tipo: TipoItem,
		Nuevo: "Añadir un artículo", Vacia: "No hay artículos pendientes."}
	tareas = lista{Ruta: "/recordatorios", Titulo: "Recordatorios", tipo: TipoRecordatorio,
		Nuevo: "Añadir un recordatorio", Vacia: "No hay recordatorios pendientes.", ConHora: true}
)

// PorPagina es cuántos artículos trae una página de la lista.
const PorPagina = 30

// maxTexto son los bytes que el aparato enseña de cada cosa: MAX_TEXTO, menos el cero
// final, en firmware/apps/listas.c y tareas.c.
const maxTexto = 47

func (c *Consola) rutasLista(mux *http.ServeMux, l lista) {
	pon := func(accion string, h func(http.ResponseWriter, *http.Request, lista)) {
		mux.HandleFunc(accion, c.proteger(func(w http.ResponseWriter, r *http.Request) { h(w, r, l) }))
	}
	pon("GET "+l.Ruta, c.verLista)
	pon("POST "+l.Ruta+"/crear", c.crearEn)
	pon("POST "+l.Ruta+"/editar", c.editarEn)
	pon("POST "+l.Ruta+"/hecho", c.marcarEn)
	pon("POST "+l.Ruta+"/borrar", c.borrarEn)
	pon("POST "+l.Ruta+"/recuperar", c.recuperarEn)
	pon("POST "+l.Ruta+"/vaciar", c.vaciarEn)
}

type fila struct {
	Clave, Texto    string
	Hecho, Borrado  bool
	Entregado       bool
	DeAgente        bool
	Vencido         bool
	Hora            string // para leer
	CampoHora       string // para el <input type="datetime-local">
	Repite, Cada    string // «semanal» y «cada semana», o nada
	Grupo           string // con él empieza un apartado: «Hoy», «Sin fecha»
	cuando, tocadoA int64
	modo            repetir.Modo
	diaMes          int // el que se pidió, si es mensual
}

// enSuDia da el minuto y el día en que toca. Sin hora, un día que no existe.
func (f fila) enSuDia() (minuto int, dia horario.Fecha) {
	if f.cuando == 0 {
		return 0, -1
	}
	t := time.Unix(f.cuando, 0).Local()
	return t.Hour()*60 + t.Minute(), horario.FechaDe(t)
}

func (c *Consola) filas(set *merge.Set, l lista, acked uint64) []fila {
	ahora := c.cfg.Now()
	var out []fila
	for _, e := range set.Entities() {
		// Sin texto no hay qué enseñar: es una edición que llegó antes que su creación.
		v, ok := e.Field(CampoTexto)
		if e.Type != l.tipo || !ok {
			continue
		}
		f := fila{Clave: clave(e.ID), Texto: string(v), Borrado: e.Deleted(), Entregado: !pendiente(e, acked),
			DeAgente: e.CreateOp != nil && e.CreateOp.AuthorKind == opfmt.AuthorAgent}
		if v, ok := e.Field(CampoHecho); ok {
			f.Hecho = len(v) > 0 && v[0] == 1
			f.tocadoA = e.Fields[CampoHecho].WallClock
		}
		if f.Borrado {
			f.tocadoA = e.Fields[campoBorrado].WallClock
		}
		if v, ok := e.Field(CampoCuando); ok && len(v) == 8 && l.ConHora {
			t := time.Unix(int64(binary.BigEndian.Uint64(v)), 0)
			f.cuando = t.Unix()
			f.Hora, f.CampoHora = cuando(ahora, t), t.Local().Format("2006-01-02T15:04")
			f.Vencido = !f.Hecho && t.Before(ahora)
		}
		if v, ok := e.Field(repetir.Campo); ok && l.ConHora {
			f.modo, f.diaMes = repetir.De(v)
			f.Repite, f.Cada = f.modo.Clave(), f.modo.Nombre()
		}
		out = append(out, f)
	}
	return out
}

// Las tres vistas de una lista.
const (
	verPendientes = ""
	verHechos     = "hechos"
	verBorrados   = "borrados"
)

func vista(fs []fila, ver string) []fila {
	var out []fila
	for _, f := range fs {
		if ver == verBorrados && f.Borrado || !f.Borrado && (ver == verHechos && f.Hecho || ver == verPendientes && !f.Hecho) {
			out = append(out, f)
		}
	}
	sort.SliceStable(out, func(i, j int) bool {
		a, b := out[i], out[j]
		if ver != verPendientes {
			return a.tocadoA > b.tocadoA // lo último, arriba
		}
		if (a.cuando == 0) != (b.cuando == 0) {
			return a.cuando != 0
		}
		return a.cuando < b.cuando
	})
	return out
}

// agrupar parte los recordatorios por lo cerca que están.
func agrupar(fs []fila, ahora time.Time) {
	antes := ""
	for i := range fs {
		g := "Más adelante"
		switch n := dias(ahora, time.Unix(fs[i].cuando, 0)); {
		case fs[i].cuando == 0:
			g = "Sin fecha"
		case fs[i].Vencido:
			g = "Vencidos"
		case n == 0:
			g = "Hoy"
		case n == 1:
			g = "Mañana"
		case n < 7:
			g = "Próximos días"
		}
		if g != antes {
			fs[i].Grupo, antes = g, g
		}
	}
}

func (c *Consola) verLista(w http.ResponseWriter, r *http.Request, l lista) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	todas := c.filas(set, l, c.aparato().Acked)
	q := r.URL.Query()
	ver := q.Get("ver")
	if ver != verHechos && ver != verBorrados {
		ver = verPendientes
	}
	fs := vista(todas, ver)

	sin, conEntrega := 0, 0
	for _, f := range fs {
		if !f.Entregado {
			sin++
		}
	}
	// La insignia por fila solo cuando distingue: si falta todo, lo dice la cabecera.
	if sin < len(fs) {
		conEntrega = sin
	}

	paginas := max(1, (len(fs)+PorPagina-1)/PorPagina)
	p, _ := strconv.Atoi(q.Get("p"))
	// Lo que se acaba de tocar se busca, para acabar en su página.
	mira := q.Get("mira")
	for i, f := range fs {
		if mira != "" && f.Clave == mira {
			p = i/PorPagina + 1
		}
	}
	p = min(max(p, 1), paginas)
	ini := (p - 1) * PorPagina
	pag := fs[ini:min(ini+PorPagina, len(fs))]
	if l.ConHora && ver == verPendientes {
		agrupar(pag, c.cfg.Now())
	}
	c.render(w, r, "listas.html", map[string]any{
		"Titulo": l.Titulo, "L": l, "Ver": ver, "Mira": mira, "Seguir": q.Get("seguir") == "1",
		"Filas":       pag,
		"NPend":       len(vista(todas, verPendientes)),
		"NHechos":     len(vista(todas, verHechos)),
		"NBorrado":    len(vista(todas, verBorrados)),
		"SinEntregar": sin, "MarcarEntrega": conEntrega > 0, "MaxTexto": maxTexto,
		"Pagina": p, "Paginas": paginas, "Anterior": p - 1, "Siguiente": p + 1,
	})
}

func clave(e opfmt.EntityID) string {
	return fmt.Sprintf("%d-%d", e.CreatorID, e.CreatorSeq)
}

func parseClave(s string) (opfmt.EntityID, error) {
	a, b, ok := strings.Cut(s, "-")
	x, err1 := strconv.ParseUint(a, 10, 64)
	y, err2 := strconv.ParseUint(b, 10, 64)
	if !ok || err1 != nil || err2 != nil {
		return opfmt.EntityID{}, fmt.Errorf("identificador no válido: %q", s)
	}
	return opfmt.EntityID{CreatorID: x, CreatorSeq: y}, nil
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
		if op.FieldVersion, err = c.db.NextFieldVersion(e, field); err != nil {
			return err
		}
	}
	_, err = c.db.PutOps([]opfmt.Op{op})
	return err
}

type cambio struct {
	campo uint16
	valor []byte
}

// nueva crea una cosa en la lista con esos campos.
func (c *Consola) nueva(l lista, campos []cambio) (opfmt.EntityID, error) {
	seq, err := c.db.NextCreatorSeq(c.cfg.ServerID)
	if err != nil {
		return opfmt.EntityID{}, err
	}
	e := opfmt.EntityID{CreatorID: c.cfg.ServerID, CreatorSeq: seq}
	if err := c.emitir(opfmt.OpCreate, e, l.tipo, 0, nil); err != nil {
		return e, err
	}
	for _, k := range campos {
		if err := c.emitir(opfmt.OpSetField, e, l.tipo, k.campo, k.valor); err != nil {
			return e, err
		}
	}
	return e, nil
}

// buscar la cosa que dice el formulario. Solo si es de esa lista y sigue existiendo: con
// la página abierta un rato, el aparato ha podido borrarla entre medias.
func (c *Consola) buscar(r *http.Request, l lista) (*merge.Entity, error) {
	id, err := parseClave(r.FormValue("id"))
	if err != nil {
		return nil, err
	}
	set, _, err := c.estado()
	if err != nil {
		return nil, err
	}
	e, ok := set.Entity(id)
	if !ok || e.Type != l.tipo {
		return nil, errors.New("Ese elemento ya no está en la lista.")
	}
	return e, nil
}

func texto(e *merge.Entity) string {
	v, _ := e.Field(CampoTexto)
	return string(v)
}

// enInicio es el `a` de los formularios que están en el inicio y vuelven a él.
const enInicio = "inicio"

// volver a la vista y la página desde las que se mandó el formulario.
func volver(r *http.Request, l lista, mas url.Values) string {
	if mas == nil {
		mas = url.Values{}
	}
	if r.FormValue("a") == enInicio {
		return "/"
	}
	if v := r.FormValue("ver"); v == verHechos || v == verBorrados {
		mas.Set("ver", v)
	}
	if p, _ := strconv.Atoi(r.FormValue("p")); p > 1 && mas.Get("mira") == "" {
		mas.Set("p", strconv.Itoa(p))
	}
	if len(mas) == 0 {
		return l.Ruta
	}
	return l.Ruta + "?" + mas.Encode()
}

// horaDeFormulario convierte lo que da un <input type="datetime-local"> en segundos desde
// la época, en la hora de la Pi: quien escribe «las nueve» quiere decir las de aquí.
// Vacío es «sin hora», que también vale.
func horaDeFormulario(v string) ([]byte, error) {
	v = strings.TrimSpace(v)
	if v == "" {
		return nil, nil
	}
	t, err := time.ParseInLocation("2006-01-02T15:04", v, time.Local)
	if err != nil {
		return nil, err
	}
	return binary.BigEndian.AppendUint64(nil, uint64(t.Unix())), nil
}

// leer lo que trae el formulario de crear o de editar. Si algo no vale, dice qué. Un texto
// largo que ya estaba (`actual`) se deja: cambiarle la hora no obliga a acortarlo.
func leer(r *http.Request, l lista, actual string) (txt string, hora []byte, rep repetir.Modo, malo string) {
	txt = limpio(r.FormValue("texto"))
	switch {
	case txt == "":
		return "", nil, rep, "No se ha guardado. Escribe un texto."
	case len(txt) > maxTexto && txt != actual:
		return "", nil, rep, "No se ha guardado. El texto supera el máximo que admite el dispositivo."
	}
	if l.ConHora {
		var err error
		if hora, err = horaDeFormulario(r.FormValue("cuando")); err != nil {
			return "", nil, rep, "No se ha guardado. La fecha o la hora no son válidas."
		}
		rep, _ = repetir.Leer(r.FormValue("repetir"))
		if rep != repetir.No && hora == nil {
			return "", nil, rep, "No se ha guardado. Para repetir un recordatorio, indica la fecha y la hora de la primera vez."
		}
	}
	return txt, hora, rep, ""
}

func segundos(hora []byte) int64 {
	if len(hora) != 8 {
		return 0
	}
	return int64(binary.BigEndian.Uint64(hora))
}

func (c *Consola) crearEn(w http.ResponseWriter, r *http.Request, l lista) {
	txt, hora, rep, malo := leer(r, l, "")
	if malo != "" {
		c.ir(w, r, volver(r, l, nil), malo)
		return
	}
	campos := []cambio{{CampoTexto, []byte(txt)}}
	if hora != nil {
		campos = append(campos, cambio{CampoCuando, hora})
	}
	if rep != repetir.No {
		campos = append(campos, cambio{repetir.Campo, repetir.Anclar(rep, segundos(hora), nil, 0, time.Local)})
	}
	e, err := c.nueva(l, campos)
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.ir(w, r, volver(r, l, url.Values{"seguir": {"1"}, "mira": {clave(e)}}), "")
}

func (c *Consola) editarEn(w http.ResponseWriter, r *http.Request, l lista) {
	e, err := c.buscar(r, l)
	if err != nil {
		c.ir(w, r, volver(r, l, nil), err.Error())
		return
	}
	txt, hora, rep, malo := leer(r, l, texto(e))
	if malo != "" {
		c.ir(w, r, volver(r, l, nil), malo)
		return
	}
	// Solo lo que cambia: escribir lo mismo subiría la versión del campo y ganaría a lo
	// que se haya cambiado en el aparato sin haber cambiado nada aquí.
	if txt != texto(e) {
		err = c.emitir(opfmt.OpSetField, e.ID, l.tipo, CampoTexto, []byte(txt))
	}
	era, _ := e.Field(CampoCuando)
	if err == nil && l.ConHora && string(era) != string(hora) {
		err = c.emitir(opfmt.OpSetField, e.ID, l.tipo, CampoCuando, hora)
	}
	habia, _ := e.Field(repetir.Campo)
	if v := repetir.Anclar(rep, segundos(hora), habia, segundos(era), time.Local); err == nil && l.ConHora && string(v) != string(habia) {
		err = c.emitir(opfmt.OpSetField, e.ID, l.tipo, repetir.Campo, v)
	}
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.ir(w, r, volver(r, l, url.Values{"mira": {clave(e.ID)}}), "")
}

func (c *Consola) marcarEn(w http.ResponseWriter, r *http.Request, l lista) {
	e, err := c.buscar(r, l)
	if err != nil {
		c.ir(w, r, volver(r, l, nil), err.Error())
		return
	}
	if c.marcarRepetido(w, r, l, e) {
		return
	}
	v, contrario, dice := byte(0), "1", "marcado como pendiente"
	if r.FormValue("hecho") == "1" {
		v, contrario, dice = 1, "0", "completado"
	}
	if err := c.emitir(opfmt.OpSetField, e.ID, l.tipo, CampoHecho, []byte{v}); err != nil {
		c.fallo(w, err)
		return
	}
	c.avisar(r, aviso{Texto: "«" + texto(e) + "»: " + dice + ".",
		Volver: &deshacer{Ruta: l.Ruta + "/hecho", ID: clave(e.ID), Hecho: contrario, A: r.FormValue("a")}})
	c.ir(w, r, volver(r, l, nil), "")
}

// marcarRepetido atiende lo que se repite, que no se queda hecho: pasa a la vez siguiente,
// como en el aparato. Deshacerlo le devuelve la hora que tenía.
func (c *Consola) marcarRepetido(w http.ResponseWriter, r *http.Request, l lista, e *merge.Entity) bool {
	rep, _ := e.Field(repetir.Campo)
	hora, _ := e.Field(CampoCuando)
	hecho, _ := e.Field(CampoHecho)
	modo, dia := repetir.De(rep)
	if !l.ConHora || modo == repetir.No || len(hora) != 8 || len(hecho) > 0 && hecho[0] == 1 {
		return false
	}
	era := segundos(hora)
	t, dice := int64(0), ""
	var atras *deshacer
	if r.FormValue("hecho") == "1" {
		t = repetir.Siguiente(modo, dia, era, c.cfg.Now().Unix(), time.Local)
		dice = "completado. Se repetirá " + cuando(c.cfg.Now(), time.Unix(t, 0))
		atras = &deshacer{Ruta: l.Ruta + "/hecho", ID: clave(e.ID), Hecho: "0", Cuando: era, A: r.FormValue("a")}
	} else {
		var err error
		if t, err = strconv.ParseInt(r.FormValue("cuando"), 10, 64); err != nil || t <= 0 {
			return false
		}
		dice = "se ha restaurado la hora anterior"
	}
	if err := c.emitir(opfmt.OpSetField, e.ID, l.tipo, CampoCuando, binary.BigEndian.AppendUint64(nil, uint64(t))); err != nil {
		c.fallo(w, err)
		return true
	}
	c.avisar(r, aviso{Texto: "«" + texto(e) + "»: " + dice + ".", Volver: atras})
	c.ir(w, r, volver(r, l, nil), "")
	return true
}

func (c *Consola) borrarEn(w http.ResponseWriter, r *http.Request, l lista) {
	e, err := c.buscar(r, l)
	if err != nil {
		c.ir(w, r, volver(r, l, nil), err.Error())
		return
	}
	if err := c.emitir(opfmt.OpDelete, e.ID, l.tipo, campoBorrado, []byte{1}); err != nil {
		c.fallo(w, err)
		return
	}
	c.avisar(r, aviso{Texto: "«" + texto(e) + "» borrado.",
		Volver: &deshacer{Ruta: l.Ruta + "/recuperar", ID: clave(e.ID)}})
	c.ir(w, r, volver(r, l, nil), "")
}

// recuperar vuelve a crear lo borrado, con otro identificador. No se le quita la marca de
// borrado al de antes porque el aparato puede haberlo soltado ya de su registro, y le
// llegarían cambios sobre algo que no sabe qué es.
func (c *Consola) recuperarEn(w http.ResponseWriter, r *http.Request, l lista) {
	e, err := c.buscar(r, l)
	if err != nil || !e.Deleted() {
		c.ir(w, r, l.Ruta, "Ese elemento no estaba borrado.")
		return
	}
	var campos []cambio
	for _, id := range []uint16{CampoTexto, CampoHecho, CampoCuando, repetir.Campo} {
		if v, ok := e.Field(id); ok {
			campos = append(campos, cambio{id, v})
		}
	}
	n, err := c.nueva(l, campos)
	if err != nil {
		c.fallo(w, err)
		return
	}
	q := url.Values{"mira": {clave(n)}}
	if v, _ := e.Field(CampoHecho); len(v) > 0 && v[0] == 1 {
		q.Set("ver", verHechos)
	}
	c.avisar(r, aviso{Texto: "«" + texto(e) + "» recuperado."})
	c.ir(w, r, l.Ruta+"?"+q.Encode(), "")
}

// vaciarEn borra todo lo completado.
func (c *Consola) vaciarEn(w http.ResponseWriter, r *http.Request, l lista) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	n := 0
	for _, f := range vista(c.filas(set, l, 0), verHechos) {
		id, _ := parseClave(f.Clave)
		if err := c.emitir(opfmt.OpDelete, id, l.tipo, campoBorrado, []byte{1}); err != nil {
			c.fallo(w, err)
			return
		}
		n++
	}
	c.avisar(r, aviso{Texto: fmt.Sprintf("Completados borrados: %d.", n)})
	c.ir(w, r, l.Ruta, "")
}
