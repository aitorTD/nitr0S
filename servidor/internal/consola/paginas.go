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

	"github.com/aitorTD/nitr0S/servidor/internal/ajustes"
	"github.com/aitorTD/nitr0S/servidor/internal/firmware"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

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
	ev, _ := c.db.CountEvents()
	datos := map[string]any{
		"TamanoDB": c.tamanoDB(), "Agentes": agentes, "Operaciones": ops, "Eventos": ev,
		"Arch": runtime.GOOS + "/" + runtime.GOARCH,
	}
	q := deQuien(r)
	secreto, _ := c.db.DosPasos(q.usuario)
	abiertas, _, _ := c.db.Sesiones(q.usuario, q.token)
	datos["DosPasos"], datos["Abiertas"] = secreto != nil, len(abiertas)
	if c.cfg.Tiempo != nil {
		datos["Lugar"] = c.cfg.Tiempo.Lugar()
	}
	var sinc []sincVista
	for k, s := range ajustes.Sinc {
		if s.Opciones != nil {
			sinc = append(sinc, sincVista{s, ajustes.ValorSinc(set, k)})
		}
	}
	acked := c.aparato().Acked
	datos["SincHora"], datos["SincCada"] = ajustes.HoraSinc(set)
	datos["Sinc"], datos["SincEspera"] = sinc, ajustes.EsperaSinc(set, func(e *merge.Entity) bool { return pendiente(e, acked) })
	for _, e := range set.Entities() {
		if v, ok := e.Field(firmware.CampoVersion); ok && e.Type == firmware.Tipo && !e.Deleted() {
			datos["Firmware"] = string(v)
		}
	}
	c.render(w, r, "ajustes.html", datos)
}

type sincVista struct {
	ajustes.Sincro
	Puesto int
}

// ponerSinc guarda cuándo se sincroniza solo el aparato. Lo que no venga se queda como está.
func (c *Consola) ponerSinc(w http.ResponseWriter, r *http.Request) {
	for k, s := range ajustes.Sinc {
		txt := r.FormValue(s.Clave)
		if txt == "" || s.Opciones == nil {
			continue
		}
		v, err := strconv.Atoi(txt)
		if err == nil {
			err = c.ajustesAparato.PonerSinc(k, v)
		}
		if err != nil {
			c.ir(w, r, "/ajustes", s.Nombre+": no se ha podido guardar.")
			return
		}
	}
	if cada := r.FormValue("cada"); cada != "" {
		hora := r.FormValue("hora")
		if cada == "0" {
			hora = ""
		} else if hora == "" {
			c.ir(w, r, "/ajustes", "Falta la hora.")
			return
		}
		if err := c.ajustesAparato.PonerHoraSinc(hora); err != nil {
			c.ir(w, r, "/ajustes", "Todos los días: "+err.Error()+".")
			return
		}
	}
	c.ir(w, r, "/ajustes", "")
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
		c.ir(w, r, "/ajustes", "Escribe un nombre. Permite identificar al agente cuando se revoca.")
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
	case notas.Tipo:
		return notas.Titulo(notas.Texto(e))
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
	Quien         string // de quién es lo que se perdió, con su preposición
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
		x := choque{ID: k.ID, Que: "Elemento eliminado", Campo: "Un dato", Cuando: k.CreatedAt,
			Perdio: legible(0, 0, k.LoserValue), Quedo: legible(0, 0, k.WinnerVal), Quien: "del panel"}
		switch k.LoserKind {
		case opfmt.AuthorDevice:
			x.Quien = "del dispositivo"
		case opfmt.AuthorAgent:
			x.Quien = "de un agente"
		}
		if e, ok := set.Entity(k.Entity); ok {
			if n := nombreDe(e); n != "" {
				x.Que = n
			}
			x.Campo = nombreCampo(e.Type, k.FieldID)
			x.Perdio, x.Quedo = legible(e.Type, k.FieldID, k.LoserValue), legible(e.Type, k.FieldID, k.WinnerVal)
			x.SePuedeVolver = !e.Deleted() && k.FieldID != campoBorrado && deLista(e.Type)
		}
		out = append(out, x)
	}
	c.render(w, r, "conflictos.html", map[string]any{"Conflictos": out})
}

// deLista dice si es de lo que se escribe en los dos sitios, y gana el aparato.
func deLista(tipo uint16) bool {
	return tipo == TipoItem || tipo == TipoRecordatorio || tipo == notas.Tipo
}

func nombreCampo(tipo, campo uint16) string {
	if campo == campoBorrado {
		return "Si está borrado"
	}
	if tipo == notas.Tipo {
		return "La nota"
	}
	if deLista(tipo) {
		switch campo {
		case CampoTexto:
			return "El texto"
		case CampoHecho:
			return "Estado"
		case CampoCuando:
			return "La hora"
		}
	}
	return "Un dato"
}

func legible(tipo, campo uint16, v []byte) string {
	lista := deLista(tipo)
	si := len(v) > 0 && v[0] == 1
	switch {
	case tipo == notas.Tipo && campo == notas.CampoTexto:
		return string(v)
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
		if k.ID != id || !ok || k.FieldID == campoBorrado || !deLista(e.Type) {
			continue
		}
		if err := c.emitir(opfmt.OpSetField, e.ID, e.Type, k.FieldID, k.LoserValue); err != nil {
			c.fallo(w, err)
			return
		}
		if e.Type == notas.Tipo {
			if err := c.emitir(opfmt.OpSetField, e.ID, e.Type, notas.CampoTocada, notas.Ahora(c.cfg.Now())); err != nil {
				c.fallo(w, err)
				return
			}
		}
		if err := c.db.AckConflict(id); err != nil {
			c.fallo(w, err)
			return
		}
		c.avisar(r, aviso{Texto: "«" + nombreDe(e) + "» guardado. El dispositivo lo aplicará al sincronizar."})
	}
	c.ir(w, r, "/conflictos", "")
}
