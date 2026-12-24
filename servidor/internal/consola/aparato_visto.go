package consola

import (
	"fmt"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/ajustes"
	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/calendario"
	"github.com/aitorTD/nitr0S/servidor/internal/firmware"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/libros"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- De qué aparato habla la consola, y qué le falta -----------------------------

// La app del móvil, que se quitó el 23-12-2026, se daba de alta sola con números de este
// tramo, y en la base siguen los de entonces: no son el aparato.
const baseMovil uint64 = 0x01000000

func esMovil(id uint64) bool { return id&^0xFFFFFF == baseMovil }

// aparato es el Xteink. Sale de quién se ha conectado y no de un número puesto en el
// servicio: el del aparato lo pone él a partir de su MAC, y con el que venía de fábrica
// en la bandera —el 1, que además es el de la propia Pi— la consola decía que no se había
// conectado nunca. Con ID cero es que de verdad no lo ha hecho.
func (c *Consola) aparato() store.Par {
	ps, _ := c.db.Pares()
	fijo := c.cfg.DeviceID
	if fijo == c.cfg.ServerID {
		fijo = 0
	}
	for _, p := range ps {
		if p.ID == fijo || fijo == 0 && p.ID != c.cfg.ServerID && !esMovil(p.ID) {
			return p
		}
	}
	return store.Par{ID: fijo}
}

// pendiente dice si algo de lo que hay en esta entidad lo ha escrito la Pi —la consola o
// un agente, que comparten contador— y el aparato no lo tiene todavía.
func pendiente(e *merge.Entity, acked uint64) bool {
	falta := func(op *opfmt.Op) bool {
		return op != nil && op.AuthorKind != opfmt.AuthorDevice && op.Lamport > acked
	}
	if e.Deleted() {
		op := e.Fields[opfmt.FieldDeleted]
		// Lo que nació y murió sin que el aparato lo viera no le falta.
		return falta(&op) && !falta(e.CreateOp)
	}
	for _, op := range e.Fields {
		if falta(&op) {
			return true
		}
	}
	return falta(e.CreateOp)
}

type espera struct {
	N           int
	Uno, Varios string
}

// porEntregar cuenta los cambios que esperan a la próxima sincronización, por clases. El
// parte del tiempo no entra: la Pi escribe uno cada poco, así que siempre faltaría algo.
func porEntregar(set *merge.Set, acked uint64) (total int, clases []espera) {
	todas := []struct {
		tipo uint16
		espera
	}{
		{TipoItem, espera{Uno: "artículo de la compra", Varios: "artículos de la compra"}},
		{TipoRecordatorio, espera{Uno: "recordatorio", Varios: "recordatorios"}},
		{notas.Tipo, espera{Uno: "nota", Varios: "notas"}},
		{horario.Tipo, espera{Uno: "horario", Varios: "horarios"}},
		{calendario.Tipo, espera{Uno: "calendario", Varios: "calendarios"}},
		{noticias.Tipo, espera{Uno: "edición de noticias", Varios: "ediciones de noticias"}},
		{libros.Tipo, espera{Uno: "lista de libros", Varios: "listas de libros"}},
		{bancos.Tipo, espera{Uno: "banco de preguntas", Varios: "bancos de preguntas"}},
		{ajustes.Tipo, espera{Uno: "ajuste", Varios: "ajustes"}},
		{firmware.Tipo, espera{Uno: "versión de nitr0S", Varios: "versiones de nitr0S"}},
	}
	for _, e := range set.Entities() {
		for i := range todas {
			if todas[i].tipo == e.Type && pendiente(e, acked) {
				todas[i].N++
				total++
			}
		}
	}
	for _, t := range todas {
		if t.N > 0 {
			clases = append(clases, t.espera)
		}
	}
	return total, clases
}

func (c *Consola) estado() (*merge.Set, int, error) {
	ops, err := c.db.Ops()
	if err != nil {
		return nil, 0, err
	}
	set := merge.New(c.cfg.Schema)
	set.ApplyAll(ops)
	return set, len(ops), nil
}

// --- Fechas, escritas igual en todas las páginas ---------------------------------

func fecha(ts int64) string {
	if ts == 0 {
		return "nunca"
	}
	return time.Unix(ts, 0).Format("02-01-2006 15:04")
}

// dias que van de una fecha a otra por el calendario, no por horas.
func dias(de, a time.Time) int {
	d := func(t time.Time) time.Time { return time.Date(t.Year(), t.Month(), t.Day(), 12, 0, 0, 0, time.UTC) }
	return int(d(a.Local()).Sub(d(de.Local())).Hours() / 24)
}

// hace dice cuánto hace de algo que ya ha pasado.
func hace(ahora, t time.Time) string {
	switch d := ahora.Sub(t); {
	case t.Unix() <= 0:
		return "nunca"
	case d < 2*time.Minute:
		return "ahora mismo"
	case d < time.Hour:
		return fmt.Sprintf("hace %d min", int(d.Minutes()))
	case dias(t, ahora) == 0:
		return fmt.Sprintf("hace %d h", int(d.Hours()))
	case dias(t, ahora) == 1:
		return "ayer a las " + t.Local().Format("15:04")
	case dias(t, ahora) < 7:
		return fmt.Sprintf("hace %d días", dias(t, ahora))
	}
	return "el " + t.Local().Format("02-01-2006")
}

var semana = [...]string{"dom", "lun", "mar", "mié", "jue", "vie", "sáb"}

// cuando dice para qué día y hora es algo, pasado o por venir.
func cuando(ahora, t time.Time) string {
	t = t.Local()
	hora := t.Format("15:04")
	switch n := dias(ahora, t); {
	case n == 0:
		return "hoy, " + hora
	case n == 1:
		return "mañana, " + hora
	case n == -1:
		return "ayer, " + hora
	case t.Year() == ahora.Local().Year():
		return semana[t.Weekday()] + " " + t.Format("02-01") + ", " + hora
	}
	return t.Format("02-01-2006") + ", " + hora
}

// limpio deja un texto en una línea y sin espacios de más.
func limpio(s string) string { return strings.Join(strings.Fields(s), " ") }
