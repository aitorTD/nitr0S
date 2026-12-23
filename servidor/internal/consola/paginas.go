package consola

import (
	"encoding/binary"
	"fmt"
	"net/http"
	"os"
	"runtime"
	"strconv"
	"strings"
	"time"
	"unicode/utf8"

	"github.com/aitorTD/nitr0S/servidor/internal/bateria"
	"github.com/aitorTD/nitr0S/servidor/internal/firmware"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/repasos"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- Inicio ------------------------------------------------------------------

func primeras(fs []fila, n int) []fila { return fs[:min(n, len(fs))] }

func (c *Consola) panel(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	ap := c.aparato()
	faltan, clases := porEntregar(set, ap.Acked)
	com := vista(c.filas(set, compra, ap.Acked), verPendientes)
	rec := vista(c.filas(set, tareas, ap.Acked), verPendientes)
	datos := map[string]any{
		"Faltan": faltan, "Clases": clases,
		"Compra": primeras(com, 5), "NCompra": len(com),
		"Recordatorios": primeras(rec, 5), "NRecordatorios": len(rec),
	}
	if ns, err := c.noticias.Lista(); err == nil {
		sin := 0
		for _, n := range ns {
			if !n.Leida {
				sin++
			}
		}
		datos["Noticias"], datos["SinLeer"] = len(ns), sin
	}
	if h, err := c.horario.Leer(); err == nil {
		// Lo que queda de hoy.
		quedan := c.cosasDe(h, c.horario.Hoy())
		for len(quedan) > 0 && quedan[0].Cuando == "pasado" {
			quedan = quedan[1:]
		}
		datos["Horario"], datos["NHorario"] = quedan[:min(len(quedan), 5)], len(quedan)
	}
	if es, err := c.calendario.Leer(); err == nil {
		datos["Eventos"] = vistos(es, c.calendario.Hoy())
	}
	if res, err := repasos.Resumir(c.db, c.cfg.Now(), 0); err == nil {
		datos["Tests"] = res
	}
	if b, err := bateria.Resumir(c.db, ap.ID, c.cfg.Now().AddDate(0, 0, -diasGrafica)); err == nil && len(b.Muestras) > 0 {
		u := b.Ultima()
		datos["Bateria"] = &u
	}
	c.render(w, r, "panel.html", datos)
}

// --- Ajustes -----------------------------------------------------------------

// ajustes enseña lo que la Pi sabe de sí misma y del enlace. Del wifi, la tarjeta o la
// pantalla del aparato no sabe nada, y no puede darle órdenes: se conecta él.
func (c *Consola) ajustes(w http.ResponseWriter, r *http.Request) {
	set, ops, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	agentes, err := c.db.Agentes()
	if err != nil {
		c.fallo(w, err)
		return
	}
	ps, _ := c.db.Pares()
	moviles, visto := 0, int64(0)
	for _, p := range ps {
		if esMovil(p.ID) {
			moviles++
			visto = max(visto, p.Visto)
		}
	}
	ev, _ := c.db.CountEvents()
	datos := map[string]any{
		"TamanoDB": c.tamanoDB(), "Agentes": agentes, "Operaciones": ops, "Eventos": ev,
		"Moviles": moviles, "MovilVisto": visto, "Arch": runtime.GOOS + "/" + runtime.GOARCH,
	}
	for _, e := range set.Entities() {
		if v, ok := e.Field(firmware.CampoVersion); ok && e.Type == firmware.Tipo && !e.Deleted() {
			datos["Firmware"] = string(v)
		}
	}
	c.render(w, r, "ajustes.html", datos)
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
	// Lo último está en el diario de SQLite, que pasa al fichero de vez en cuando.
	if wal, err := os.Stat(c.cfg.DBPath + "-wal"); err == nil {
		n += float64(wal.Size())
	}
	switch {
	case n >= 1<<20:
		return fmt.Sprintf("%.1f MB", n/(1<<20))
	case n >= 1<<10:
		return fmt.Sprintf("%.0f kB", n/(1<<10))
	}
	return fmt.Sprintf("%.0f B", n)
}

// --- Agentes -----------------------------------------------------------------

// crearAgente da de alta un escritor de fuera y enseña su token UNA vez. Todos pueden lo
// mismo —leer, añadir, editar y borrar en todas las apps—, así que no se pregunta nada.
func (c *Consola) crearAgente(w http.ResponseWriter, r *http.Request) {
	nombre := limpio(r.FormValue("nombre"))
	if nombre == "" {
		c.ir(w, r, "/ajustes", "Ponle nombre: hace falta para saber a quién revocas.")
		return
	}
	_, token, err := c.db.CrearAgente(nombre, store.AmbitoCompleto())
	if err != nil {
		c.ir(w, r, "/ajustes", err.Error())
		return
	}
	c.avisar(r, aviso{Agente: nombre, Token: token})
	c.ir(w, r, "/ajustes", "")
}

func (c *Consola) revocarAgente(w http.ResponseWriter, r *http.Request) {
	c.conAgente(w, r, c.db.RevocarAgente)
}

// borrarAgente quita la fila de uno ya revocado. Lo que escribió sigue en el registro,
// pero pasa a enseñarse sin nombre.
func (c *Consola) borrarAgente(w http.ResponseWriter, r *http.Request) {
	c.conAgente(w, r, c.db.BorrarAgente)
}

func (c *Consola) conAgente(w http.ResponseWriter, r *http.Request, haz func(uint64) error) {
	malo := ""
	if id, err := strconv.ParseUint(r.FormValue("id"), 10, 64); err != nil {
		malo = "Identificador no válido."
	} else if err := haz(id); err != nil {
		malo = err.Error()
	}
	c.ir(w, r, "/ajustes", malo)
}

// auditoria enseña qué han escrito los agentes y qué fue de ello: en las listas manda el
// aparato, así que parte de lo suyo puede haber perdido.
func (c *Consola) auditoria(w http.ResponseWriter, r *http.Request) {
	soloID, _ := strconv.ParseUint(r.URL.Query().Get("agente"), 10, 64)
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
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "agentes.html", map[string]any{
		"Apuntes": juntar(apuntes, set), "Agentes": agentes, "SoloID": soloID,
	})
}

// juntar deja en una línea lo que fue un solo gesto: crear un recordatorio son tres
// operaciones —nace, tiene texto, tiene hora—. Y le pone nombre a lo que no lo lleva.
func juntar(as []store.Apunte, set *merge.Set) []store.Apunte {
	var out []store.Apunte
	for _, a := range as {
		if a.Valor == "" {
			if id, err := parseClave(a.Clave); err == nil {
				if e, ok := set.Entity(id); ok {
					a.Valor = nombreDe(e)
				}
			}
		}
		if n := len(out); n > 0 {
			u := &out[n-1]
			if u.Clave == a.Clave && u.AuthorID == a.AuthorID && u.Cuando.Sub(a.Cuando) <= 2*time.Second && !u.Creo {
				// Vienen de la más nueva a la más vieja: la que da nombre al gesto es la primera.
				if a.Creo || a.Campo < u.Campo {
					u.Accion, u.Campo, u.Creo = a.Accion, a.Campo, a.Creo
				}
				if a.Perdio {
					u.Perdio, u.GanoOtro = true, a.GanoOtro
				}
				continue
			}
		}
		out = append(out, a)
	}
	return out
}

// nombreDe es cómo se llama una entidad para una persona, o "" si no hay cómo.
func nombreDe(e *merge.Entity) string {
	campo := CampoTexto
	switch e.Type {
	case TipoBanco:
		campo = CampoNombre
	case TipoItem, TipoRecordatorio:
	default:
		return ""
	}
	v, _ := e.Field(campo)
	return string(v)
}

// --- Conflictos ---------------------------------------------------------------

const topeConflictos = 200

type choque struct {
	ID            int64
	Que, Campo    string
	Perdio, Quedo string
	Quien         string // de quién es lo que se perdió
	Cuando        int64
	SePuedeVolver bool
}

func (c *Consola) conflictos(w http.ResponseWriter, r *http.Request) {
	cs, err := c.db.Conflicts(topeConflictos)
	if err != nil {
		c.fallo(w, err)
		return
	}
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	var out []choque
	for _, k := range cs {
		x := choque{ID: k.ID, Que: "Algo que ya no existe", Campo: "Un dato", Cuando: k.CreatedAt,
			Perdio: legible(0, 0, k.LoserValue), Quedo: legible(0, 0, k.WinnerVal), Quien: "la consola"}
		switch k.LoserKind {
		case opfmt.AuthorDevice:
			x.Quien = "el aparato"
		case opfmt.AuthorAgent:
			x.Quien = "un agente"
		}
		if e, ok := set.Entity(k.Entity); ok {
			if n := nombreDe(e); n != "" {
				x.Que = n
			}
			x.Campo = nombreCampo(e.Type, k.FieldID)
			x.Perdio, x.Quedo = legible(e.Type, k.FieldID, k.LoserValue), legible(e.Type, k.FieldID, k.WinnerVal)
			x.SePuedeVolver = !e.Deleted() && k.FieldID != campoBorrado && (e.Type == TipoItem || e.Type == TipoRecordatorio)
		}
		out = append(out, x)
	}
	c.render(w, r, "conflictos.html", map[string]any{"Conflictos": out})
}

func nombreCampo(tipo, campo uint16) string {
	if campo == campoBorrado {
		return "Si está borrado"
	}
	if tipo == TipoItem || tipo == TipoRecordatorio {
		switch campo {
		case CampoTexto:
			return "El texto"
		case CampoHecho:
			return "Si está hecho"
		case CampoCuando:
			return "La hora"
		}
	}
	return "Un dato"
}

func legible(tipo, campo uint16, v []byte) string {
	lista := tipo == TipoItem || tipo == TipoRecordatorio
	si := len(v) > 0 && v[0] == 1
	switch {
	case lista && campo == campoBorrado && si:
		return "Borrado"
	case lista && campo == campoBorrado:
		return "Sin borrar"
	case lista && campo == CampoHecho && si:
		return "Hecho"
	case lista && campo == CampoHecho:
		return "Pendiente"
	case lista && campo == CampoCuando && len(v) == 8:
		return fecha(int64(binary.BigEndian.Uint64(v)))
	case lista && campo == CampoCuando:
		return "Sin hora"
	case len(v) == 0:
		return "Vacío"
	case !utf8.Valid(v) || strings.ContainsFunc(string(v), func(c rune) bool { return c < ' ' }):
		return fmt.Sprintf("%d bytes", len(v))
	}
	return string(v)
}

// conflictoVisto quita uno de la lista, o todos.
func (c *Consola) conflictoVisto(w http.ResponseWriter, r *http.Request) {
	var ids []int64
	if r.FormValue("id") == "todos" {
		cs, err := c.db.Conflicts(topeConflictos)
		if err != nil {
			c.fallo(w, err)
			return
		}
		for _, k := range cs {
			ids = append(ids, k.ID)
		}
	} else if id, err := strconv.ParseInt(r.FormValue("id"), 10, 64); err == nil {
		ids = append(ids, id)
	}
	for _, id := range ids {
		if err := c.db.AckConflict(id); err != nil {
			c.fallo(w, err)
			return
		}
	}
	c.ir(w, r, "/conflictos", "")
}

// conflictoRecuperar pone lo que se perdió, como una edición más.
func (c *Consola) conflictoRecuperar(w http.ResponseWriter, r *http.Request) {
	id, _ := strconv.ParseInt(r.FormValue("id"), 10, 64)
	cs, err := c.db.Conflicts(topeConflictos)
	if err != nil {
		c.fallo(w, err)
		return
	}
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	for _, k := range cs {
		e, ok := set.Entity(k.Entity)
		if k.ID != id || !ok || k.FieldID == campoBorrado || e.Type != TipoItem && e.Type != TipoRecordatorio {
			continue
		}
		if err := c.emitir(opfmt.OpSetField, e.ID, e.Type, k.FieldID, k.LoserValue); err != nil {
			c.fallo(w, err)
			return
		}
		if err := c.db.AckConflict(id); err != nil {
			c.fallo(w, err)
			return
		}
		c.avisar(r, aviso{Texto: "«" + nombreDe(e) + "» cambiado. El aparato lo tendrá al sincronizar."})
	}
	c.ir(w, r, "/conflictos", "")
}
