// Package horario lleva lo que toca a cada hora: una SEMANA que se repite y, encima, lo que
// tenga cada FECHA.
//
// CÓMO SE MEZCLAN. Lo de una fecha se pone sobre la semana, y donde se pisan gana la fecha:
// con clase de 9 a 11 y médico a las 10, quedan clase, médico y clase. Así un agente que
// rellena el día puede mandar solo lo de ese día, y si manda también las clases no salen
// dos veces. Para un festivo, el día dice que no sigue la semana.
//
// CÓMO LLEGA AL APARATO. En el registro, en dos campos de una entidad que se reutiliza: la
// semana, y los próximos días que tienen algo suyo, YA MEZCLADOS. El aparato no decide nada:
// un día que venga con su fecha es ese, y los demás son los de la semana. Va en el registro
// y no como contenido por su hash, como las noticias, porque ocupa poco y porque el
// contenido se baja sin firmar: dónde va a estar alguien a cada hora no debe salir por ahí.
package horario

import (
	"bytes"
	"context"
	"encoding/binary"
	"encoding/json"
	"fmt"
	"log"
	"regexp"
	"sort"
	"strconv"
	"strings"
	"sync"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Los mismos números que firmware/nucleo/almacen.c.
const (
	Tipo        uint16 = 70
	CampoSemana uint16 = 1
	CampoDias   uint16 = 2
)

// Los topes los pone el aparato: ver firmware/nucleo/horario.h.
const (
	MaxTitulo  = 60
	MaxLugar   = 40
	MaxBloques = 16 // los que se escriben en un día
	MaxDia     = 24 // los que salen, ya mezclados y partidos
	Medianoche = 24 * 60
	// Cuánto se puede escribir por delante.
	MaxDias = 366
	// Lo que ve el aparato: esta semana y las tres siguientes.
	semanas = 4
	// Un trozo de clase más corto que esto, entre dos cosas, no se enseña.
	minTrozo = 10
)

// Error es un «no» con código, para que la API lo pueda contar tal cual.
type Error struct{ Codigo, Mensaje string }

func (e *Error) Error() string { return e.Mensaje }

func no(codigo, f string, a ...any) error { return &Error{codigo, fmt.Sprintf(f, a...)} }

// --- Fechas y horas ---------------------------------------------------------------

// Fecha son días desde 1970, como en el aparato: sin husos ni horas de verano.
type Fecha int32

func FechaDe(t time.Time) Fecha {
	a, m, d := t.Date()
	return Fecha(time.Date(a, m, d, 0, 0, 0, 0, time.UTC).Unix() / 86400)
}

func (f Fecha) Time() time.Time { return time.Unix(int64(f)*86400, 0).UTC() }
func (f Fecha) String() string  { return f.Time().Format("2006-01-02") }

// Semana es el día de la semana, con 0 en el lunes.
func (f Fecha) Semana() int  { return (int(f.Time().Weekday()) + 6) % 7 }
func (f Fecha) Lunes() Fecha { return f - Fecha(f.Semana()) }

var NombresDias = [7]string{"lunes", "martes", "miércoles", "jueves", "viernes", "sábado", "domingo"}

var sinTildes = strings.NewReplacer("á", "a", "é", "e", "í", "i", "ó", "o", "ú", "u", "ñ", "n")

// DiaDeSemana entiende «miércoles», «Miercoles»…
func DiaDeSemana(s string) (int, bool) {
	s = sinTildes.Replace(strings.ToLower(strings.TrimSpace(s)))
	for i, n := range NombresDias {
		if sinTildes.Replace(n) == s {
			return i, true
		}
	}
	return 0, false
}

// LeerFecha entiende 2026-12-24, «hoy» y «mañana».
func LeerFecha(s string, hoy Fecha) (Fecha, error) {
	switch sinTildes.Replace(strings.ToLower(s)) {
	case "hoy":
		return hoy, nil
	case "manana":
		return hoy + 1, nil
	}
	t, err := time.Parse("2006-01-02", s)
	if err != nil {
		return 0, no("FECHA", "la fecha es un día como 2026-12-24, o «hoy», o «mañana»")
	}
	return FechaDe(t), nil
}

var reHora = regexp.MustCompile(`^(\d{1,2}):(\d{2})$`)

// Minuto lee «9:30». Con `fin`, las 00:00 son las 24:00: el final del día.
func Minuto(s string, fin bool) (int, error) {
	p := reHora.FindStringSubmatch(strings.TrimSpace(s))
	if p == nil {
		return 0, no("HORA", "«%s» no es una hora: se escribe 09:30", s)
	}
	h, _ := strconv.Atoi(p[1])
	m, _ := strconv.Atoi(p[2])
	n := h*60 + m
	if m > 59 || n > Medianoche || (n == Medianoche && !fin) {
		return 0, no("HORA", "«%s» no es una hora del día", s)
	}
	if fin && n == 0 {
		n = Medianoche
	}
	return n, nil
}

func Hora(min int) string { return fmt.Sprintf("%02d:%02d", min/60, min%60) }

// --- Lo que se guarda ---------------------------------------------------------------

type Bloque struct {
	Inicio int    `json:"i"` // minutos desde medianoche
	Fin    int    `json:"f"`
	Titulo string `json:"t"`
	Lugar  string `json:"l,omitempty"`
}

func (b Bloque) Horas() string { return Hora(b.Inicio) + "-" + Hora(b.Fin) }

// Dia es lo que tiene una fecha por su cuenta.
type Dia struct {
	SinSemana bool // ese día la semana no cuenta
	Bloques   []Bloque
}

// Horario es todo lo escrito.
type Horario struct {
	Semana [7][]Bloque
	Dias   map[Fecha]Dia
}

// Visto es un bloque de un día ya mezclado.
type Visto struct {
	Bloque
	DeSemana bool
}

// Dia mezcla la semana con lo de esa fecha.
func (h *Horario) Dia(f Fecha) []Visto {
	d := h.Dias[f]
	var out []Visto
	for _, b := range d.Bloques {
		out = append(out, Visto{b, false})
	}
	if !d.SinSemana {
		for _, b := range h.Semana[f.Semana()] {
			trozos := []Bloque{b}
			for _, x := range d.Bloques {
				var quedan []Bloque
				for _, t := range trozos {
					if x.Fin <= t.Inicio || x.Inicio >= t.Fin {
						quedan = append(quedan, t)
						continue
					}
					antes, despues := t, t
					antes.Fin, despues.Inicio = x.Inicio, x.Fin
					for _, r := range []Bloque{antes, despues} {
						if r.Fin-r.Inicio >= minTrozo {
							quedan = append(quedan, r)
						}
					}
				}
				trozos = quedan
			}
			for _, t := range trozos {
				out = append(out, Visto{t, true})
			}
		}
	}
	sort.Slice(out, func(i, j int) bool { return out[i].Inicio < out[j].Inicio })
	return out
}

func (h *Horario) copia() Horario {
	c := Horario{Dias: map[Fecha]Dia{}}
	for i := range h.Semana {
		c.Semana[i] = append([]Bloque(nil), h.Semana[i]...)
	}
	for f, d := range h.Dias {
		c.Dias[f] = Dia{d.SinSemana, append([]Bloque(nil), d.Bloques...)}
	}
	return c
}

// Autor es quién firma la operación.
type Autor struct {
	ID   uint64
	Tipo opfmt.AuthorKind
}

type Servicio struct {
	db       *store.DB
	esquema  merge.Schema
	serverID uint64
	ahora    func() time.Time
}

func Nuevo(db *store.DB, esquema merge.Schema, serverID uint64, ahora func() time.Time) *Servicio {
	if ahora == nil {
		ahora = time.Now
	}
	if serverID == 0 {
		serverID = 1
	}
	return &Servicio{db: db, esquema: esquema, serverID: serverID, ahora: ahora}
}

// Uno para todos: la consola, la API y el bucle tienen cada uno su Servicio sobre la misma
// base, y leer-decidir-escribir no puede cruzarse entre ellos.
var cerrojo sync.Mutex

func (s *Servicio) Hoy() Fecha { return FechaDe(s.ahora().Local()) }

// Minuto es el de ahora, desde medianoche.
func (s *Servicio) Minuto() int { t := s.ahora().Local(); return t.Hour()*60 + t.Minute() }

func claveSemana(d int) string { return "semana-" + strconv.Itoa(d+1) }

func (s *Servicio) Leer() (*Horario, error) {
	filas, err := s.db.Horario()
	if err != nil {
		return nil, err
	}
	h := &Horario{Dias: map[Fecha]Dia{}}
	for _, f := range filas {
		var bs []Bloque
		if err := json.Unmarshal([]byte(f.Bloques), &bs); err != nil {
			return nil, fmt.Errorf("horario de %s: %w", f.Clave, err)
		}
		if n, ok := strings.CutPrefix(f.Clave, "semana-"); ok {
			if d, err := strconv.Atoi(n); err == nil && d >= 1 && d <= 7 {
				h.Semana[d-1] = bs
			}
			continue
		}
		if t, err := time.Parse("2006-01-02", f.Clave); err == nil {
			h.Dias[FechaDe(t)] = Dia{f.SinSemana, bs}
		}
	}
	return h, nil
}

// Cambiar deja que `f` toque el horario y guarda lo que haya cambiado, o nada: lo que no
// vale o no cabe en el aparato se dice antes de escribir.
func (s *Servicio) Cambiar(a Autor, f func(*Horario) error) error {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	antes, err := s.Leer()
	if err != nil {
		return err
	}
	h := antes.copia()
	if err := f(&h); err != nil {
		return err
	}
	hoy := s.Hoy()
	var poner []store.FilaHorario
	var quitar []string
	fila := func(clave string, sin bool, bs []Bloque) error {
		j, err := json.Marshal(bs)
		poner = append(poner, store.FilaHorario{Clave: clave, SinSemana: sin, Bloques: string(j), Autor: a.ID})
		return err
	}
	for d := range h.Semana {
		if h.Semana[d], err = preparar(h.Semana[d]); err != nil {
			return donde(NombresDias[d], err)
		}
		if iguales(h.Semana[d], antes.Semana[d]) {
			continue
		}
		if err := fila(claveSemana(d), false, h.Semana[d]); err != nil {
			return err
		}
	}
	for dia, d := range h.Dias {
		if d.Bloques, err = preparar(d.Bloques); err != nil {
			return donde(dia.String(), err)
		}
		h.Dias[dia] = d
		if v, hay := antes.Dias[dia]; hay && v.SinSemana == d.SinSemana && iguales(v.Bloques, d.Bloques) {
			continue
		}
		if len(d.Bloques) == 0 && !d.SinSemana {
			// Una fecha sin nada suyo es la de la semana.
			delete(h.Dias, dia)
			if _, hay := antes.Dias[dia]; hay {
				quitar = append(quitar, dia.String())
			}
			continue
		}
		if dia < hoy {
			return no("PASADA", "el %s ya ha pasado", dia)
		}
		if dia > hoy+MaxDias {
			return no("LEJOS", "el %s queda a más de un año", dia)
		}
		if err := fila(dia.String(), d.SinSemana, d.Bloques); err != nil {
			return err
		}
	}
	for dia := range antes.Dias {
		if _, sigue := h.Dias[dia]; !sigue && dia >= hoy && !contiene(quitar, dia.String()) {
			quitar = append(quitar, dia.String())
		}
	}
	for dia := range h.Dias {
		if n := len(h.Dia(dia)); dia >= hoy && n > MaxDia {
			return no("NO-CABE", "el %s se quedaría en %d cosas, contando las de la semana, y al aparato le caben %d", dia, n, MaxDia)
		}
	}
	if n := len(h.componerSemana()); n > opfmt.MaxValueLen {
		return no("NO-CABE", "la semana entera ocuparía %d bytes y al aparato le caben %d: acorta los textos", n, opfmt.MaxValueLen)
	}
	if len(poner) == 0 && len(quitar) == 0 {
		return nil
	}
	if err := s.db.CambiarHorario(poner, quitar, s.ahora()); err != nil {
		return err
	}
	return s.publicar(a, &h)
}

func donde(dia string, err error) error {
	if e, ok := err.(*Error); ok {
		return &Error{e.Codigo, dia + ": " + e.Mensaje}
	}
	return err
}

func contiene(l []string, s string) bool {
	for _, x := range l {
		if x == s {
			return true
		}
	}
	return false
}

func iguales(a, b []Bloque) bool {
	if len(a) != len(b) {
		return false
	}
	for i := range a {
		if a[i] != b[i] {
			return false
		}
	}
	return true
}

// preparar limpia, ordena y comprueba los bloques de un día.
func preparar(bs []Bloque) ([]Bloque, error) {
	if len(bs) > MaxBloques {
		return nil, no("NO-CABE", "son %d cosas en un día y caben %d", len(bs), MaxBloques)
	}
	out := make([]Bloque, 0, len(bs))
	for _, b := range bs {
		b.Titulo = strings.ReplaceAll(noticias.Limpiar(b.Titulo), "\n", " ")
		b.Lugar = strings.ReplaceAll(noticias.Limpiar(b.Lugar), "\n", " ")
		switch {
		case b.Titulo == "":
			return nil, no("SIN-TITULO", "lo de las %s no dice qué es: falta «titulo»", Hora(b.Inicio))
		case len(b.Titulo) > MaxTitulo:
			return nil, no("DEMASIADO-LARGO", "«%s» ocupa %d bytes y el tope del título son %d", b.Titulo, len(b.Titulo), MaxTitulo)
		case len(b.Lugar) > MaxLugar:
			return nil, no("DEMASIADO-LARGO", "«%s» ocupa %d bytes y el tope del lugar son %d", b.Lugar, len(b.Lugar), MaxLugar)
		case b.Inicio < 0 || b.Fin > Medianoche:
			return nil, no("HORA", "«%s» se sale del día", b.Titulo)
		case b.Fin <= b.Inicio:
			return nil, no("HORA", "«%s» acaba (%s) antes de empezar (%s); lo que cruza la medianoche se parte en dos días",
				b.Titulo, Hora(b.Fin), Hora(b.Inicio))
		case b.Fin-b.Inicio < 5:
			return nil, no("HORA", "«%s» dura menos de cinco minutos", b.Titulo)
		}
		out = append(out, b)
	}
	sort.SliceStable(out, func(i, j int) bool { return out[i].Inicio < out[j].Inicio })
	for i := 1; i < len(out); i++ {
		if a, b := out[i-1], out[i]; b.Inicio < a.Fin {
			return nil, no("SE-PISAN", "«%s» (%s) y «%s» (%s) se pisan", a.Titulo, a.Horas(), b.Titulo, b.Horas())
		}
	}
	return out, nil
}

// --- Publicar -----------------------------------------------------------------------

// Bucle vuelve a publicar cada hora, si ha cambiado lo que ve el aparato: al pasar de semana
// entran días nuevos. No crea nada si no hay horario.
func (s *Servicio) Bucle(ctx context.Context) {
	t := time.NewTicker(time.Hour)
	defer t.Stop()
	for {
		if err := s.repasar(); err != nil {
			log.Printf("horario: %v", err)
		}
		select {
		case <-ctx.Done():
			return
		case <-t.C:
		}
	}
}

func (s *Servicio) repasar() error {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	if err := s.db.PodarHorario((s.Hoy() - 60).String()); err != nil {
		return err
	}
	h, err := s.Leer()
	if err != nil {
		return err
	}
	return s.publicar(Autor{s.serverID, opfmt.AuthorConsole}, h)
}

func (h *Horario) vacio() bool {
	for _, d := range h.Semana {
		if len(d) > 0 {
			return false
		}
	}
	return len(h.Dias) == 0
}

func (s *Servicio) publicar(a Autor, h *Horario) error {
	ops, err := s.db.Ops()
	if err != nil {
		return err
	}
	set := merge.New(s.esquema)
	set.ApplyAll(ops)
	var e *merge.Entity
	for _, x := range set.Entities() {
		if x.Type == Tipo && !x.Deleted() {
			e = x
			break
		}
	}
	id := opfmt.EntityID{CreatorID: s.serverID}
	if e == nil {
		if h.vacio() {
			return nil
		}
		if id.CreatorSeq, err = s.db.NextCreatorSeq(s.serverID); err != nil {
			return err
		}
		if err := s.emitir(a, id, opfmt.OpCreate, 0, nil); err != nil {
			return err
		}
	} else {
		id = e.ID
	}
	for _, c := range []struct {
		campo uint16
		valor []byte
	}{{CampoSemana, h.componerSemana()}, {CampoDias, h.componerDias(s.Hoy())}} {
		if e != nil {
			if v, ok := e.Field(c.campo); ok && bytes.Equal(v, c.valor) {
				continue
			}
		}
		if err := s.emitir(a, id, opfmt.OpSetField, c.campo, c.valor); err != nil {
			return err
		}
	}
	return nil
}

func (s *Servicio) emitir(a Autor, e opfmt.EntityID, kind opfmt.OpKind, campo uint16, valor []byte) error {
	lam, err := s.db.NextLamport(s.serverID)
	if err != nil {
		return err
	}
	op := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: kind, AuthorID: a.ID, AuthorKind: a.Tipo,
		Lamport: lam, WallClock: s.ahora().Unix(), EntityType: Tipo, Entity: e, FieldID: campo, Value: valor,
	}
	if kind == opfmt.OpSetField {
		if op.FieldVersion, err = s.db.NextFieldVersion(e, campo); err != nil {
			return err
		}
	}
	_, err = s.db.PutOps([]opfmt.Op{op})
	return err
}

// Los dos campos llevan el mismo formato, que lee firmware/nucleo/horario.c:
//
//	1 · hasta (2) · días (1), y por cada día: clave (2) · bloques (1), y por cada bloque:
//	inicio (2) · fin (2) · largo del título (1) · largo del lugar (1) · título · lugar
//
// En la semana la clave es 0 (lunes) a 6 y «hasta» no se usa; en los días es la fecha, y
// «hasta» el último día del que se sabe todo.
func cabecera(hasta Fecha, n int) []byte {
	return append(binary.BigEndian.AppendUint16([]byte{1}, uint16(hasta)), byte(n))
}

func componerDia(b []byte, clave uint16, vs []Visto) []byte {
	if len(vs) > MaxDia {
		vs = vs[:MaxDia]
	}
	b = append(binary.BigEndian.AppendUint16(b, clave), byte(len(vs)))
	for _, v := range vs {
		b = binary.BigEndian.AppendUint16(b, uint16(v.Inicio))
		b = binary.BigEndian.AppendUint16(b, uint16(v.Fin))
		b = append(b, byte(len(v.Titulo)), byte(len(v.Lugar)))
		b = append(append(b, v.Titulo...), v.Lugar...)
	}
	return b
}

func (h *Horario) componerSemana() []byte {
	b := cabecera(0, 7)
	for d, bs := range h.Semana {
		vs := make([]Visto, len(bs))
		for i, x := range bs {
			vs[i] = Visto{x, true}
		}
		b = componerDia(b, uint16(d), vs)
	}
	return b
}

// componerDias lleva los que tienen algo suyo de aquí a cuatro semanas, los más cercanos
// primero. Si no caben todos, «hasta» se queda en el último del que se sabe todo, y el
// aparato no deja pasar de ahí. Los de esta semana que ya han pasado van al final, si caben.
func (h *Horario) componerDias(hoy Fecha) []byte {
	lunes := hoy.Lunes()
	hasta, n := lunes+semanas*7-1, 0
	var cuerpo []byte
	mete := func(f Fecha) bool {
		if _, hay := h.Dias[f]; !hay {
			return true
		}
		c := componerDia(cuerpo, uint16(f), h.Dia(f))
		if len(c)+len(cabecera(0, 0)) > opfmt.MaxValueLen {
			return false
		}
		cuerpo = c
		n++
		return true
	}
	for f := hoy; f <= hasta; f++ {
		if !mete(f) {
			hasta = f - 1
			break
		}
	}
	for f := hoy - 1; f >= lunes; f-- {
		mete(f)
	}
	return append(cabecera(hasta, n), cuerpo...)
}
