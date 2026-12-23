// Package calendario lleva los eventos con fecha: un cumpleaños, un examen de 10:00 a 12:00,
// una semana de vacaciones. No es el horario, que es lo que se hace cada día a cada hora, ni
// los recordatorios, que se marcan al hacerlos.
//
// CÓMO LLEGA AL APARATO. Como el horario: en el registro, en unos campos de una entidad que
// se reutiliza, y no como contenido por su hash, que se baja sin firmar.
package calendario

import (
	"context"
	"encoding/binary"
	"fmt"
	"log"
	"sort"
	"strings"
	"sync"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/unica"
)

// Los mismos números que firmware/nucleo/almacen.c y calendario.h.
const (
	Tipo      uint16 = 80
	Campos           = 3 // del 1 al 3
	MaxTitulo        = 60
	MaxLugar         = 40
	MaxDias          = 250 // lo que puede durar uno
	SinHora          = -1
	// Cuánto se puede escribir a cada lado de hoy.
	maxLejos = 3660
	sinHora  = 0xFFFF // en el cable
)

type (
	Fecha = horario.Fecha
	Error = horario.Error
	Autor = horario.Autor
)

func no(codigo, f string, a ...any) error {
	return &Error{Codigo: codigo, Mensaje: fmt.Sprintf(f, a...)}
}

// Evento va de Dia a Hasta, los dos dentro. Con Inicio en SinHora dura el día entero; con
// hora, Inicio es la del primer día y Fin la del último, que puede no saberse.
type Evento struct {
	ID          int64
	Titulo      string
	Lugar       string
	Dia, Hasta  Fecha
	Inicio, Fin int // minutos desde medianoche, o SinHora
	Autor       uint64
}

func (e Evento) TodoElDia() bool     { return e.Inicio == SinHora }
func (e Evento) Cae(f Fecha) bool    { return e.Dia <= f && f <= e.Hasta }
func (e Evento) mismo(x Evento) bool { x.ID, x.Autor = e.ID, e.Autor; return e == x }

// EnDia dice cuándo es, visto desde uno de sus días. Es lo mismo que pinta el aparato.
func (e Evento) EnDia(f Fecha) string {
	switch {
	case e.TodoElDia() || f > e.Dia && f < e.Hasta || f == e.Hasta && f > e.Dia && e.Fin == SinHora:
		return "Todo el día"
	case e.Dia == e.Hasta && e.Fin == SinHora:
		return horario.Hora(e.Inicio)
	case e.Dia == e.Hasta:
		return horario.Hora(e.Inicio) + "-" + horario.Hora(e.Fin)
	case f == e.Dia:
		return "Desde las " + horario.Hora(e.Inicio)
	}
	return "Hasta las " + horario.Hora(e.Fin)
}

// DelDia son los de ese día: los de todo el día y los que vienen de antes, delante.
func DelDia(es []Evento, f Fecha) []Evento {
	var out []Evento
	for _, e := range es {
		if e.Cae(f) {
			out = append(out, e)
		}
	}
	orden := func(e Evento) int {
		if e.TodoElDia() {
			return -1
		}
		if e.Dia < f {
			return 0
		}
		return e.Inicio
	}
	sort.SliceStable(out, func(i, j int) bool { return orden(out[i]) < orden(out[j]) })
	return out
}

type Servicio struct {
	db    *store.DB
	pub   unica.Publicador
	ahora func() time.Time
}

func Nuevo(db *store.DB, esquema merge.Schema, serverID uint64, ahora func() time.Time) *Servicio {
	if ahora == nil {
		ahora = time.Now
	}
	if serverID == 0 {
		serverID = 1
	}
	return &Servicio{db: db, ahora: ahora,
		pub: unica.Publicador{DB: db, Esquema: esquema, ServerID: serverID, Ahora: ahora, Tipo: Tipo}}
}

// Uno para todos, como en `horario`.
var cerrojo sync.Mutex

func (s *Servicio) Hoy() Fecha { return horario.FechaDe(s.ahora().Local()) }

// Leer los da todos, por orden de comienzo.
func (s *Servicio) Leer() ([]Evento, error) {
	fs, err := s.db.EventosCalendario()
	if err != nil {
		return nil, err
	}
	out := make([]Evento, len(fs))
	for i, f := range fs {
		out[i] = Evento{ID: f.ID, Titulo: f.Titulo, Lugar: f.Lugar, Dia: Fecha(f.Dia), Hasta: Fecha(f.Hasta),
			Inicio: f.Inicio, Fin: f.Fin, Autor: f.Autor}
	}
	return out, nil
}

var errNoEsta = &Error{Codigo: "NO-ESTA", Mensaje: "ese evento ya no está en el calendario"}

func (s *Servicio) Uno(id int64) (Evento, error) {
	es, err := s.Leer()
	if err != nil {
		return Evento{}, err
	}
	for _, e := range es {
		if e.ID == id {
			return e, nil
		}
	}
	return Evento{}, errNoEsta
}

// Crear los añade todos o ninguno. Uno igual a otro que ya está no se repite: se devuelve
// el que había, así que mandar dos veces lo mismo deja lo mismo.
func (s *Servicio) Crear(a Autor, nuevos ...Evento) ([]Evento, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	es, err := s.Leer()
	if err != nil {
		return nil, err
	}
	for i := range nuevos {
		if err := s.preparar(&nuevos[i]); err != nil {
			return nil, err
		}
	}
otro:
	for i := range nuevos {
		n := &nuevos[i]
		for _, e := range es {
			if e.mismo(*n) {
				*n = e
				continue otro
			}
		}
		n.ID, n.Autor = 0, a.ID
		if n.ID, err = s.guardar(*n); err != nil {
			return nil, err
		}
		es = append(es, *n)
	}
	return nuevos, s.publicar(a)
}

// Cambiar deja que `f` toque el evento y lo guarda si vale.
func (s *Servicio) Cambiar(a Autor, id int64, f func(*Evento) error) (Evento, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	antes, err := s.Uno(id)
	if err != nil {
		return antes, err
	}
	e := antes
	if err := f(&e); err != nil {
		return antes, err
	}
	if err := s.preparar(&e); err != nil {
		return antes, err
	}
	if e.mismo(antes) {
		return antes, nil
	}
	e.ID, e.Autor = id, a.ID
	if _, err := s.guardar(e); err != nil {
		return antes, err
	}
	return e, s.publicar(a)
}

func (s *Servicio) Quitar(a Autor, id int64) (Evento, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	e, err := s.Uno(id)
	if err != nil {
		return e, err
	}
	if err := s.db.QuitarEvento(id); err != nil {
		return e, err
	}
	return e, s.publicar(a)
}

func (s *Servicio) guardar(e Evento) (int64, error) {
	return s.db.PonerEvento(store.FilaEvento{ID: e.ID, Titulo: e.Titulo, Lugar: e.Lugar, Dia: int32(e.Dia),
		Hasta: int32(e.Hasta), Inicio: e.Inicio, Fin: e.Fin, Autor: e.Autor}, s.ahora())
}

func (s *Servicio) preparar(e *Evento) error {
	limpio := func(t string) string { return strings.ReplaceAll(noticias.Limpiar(t), "\n", " ") }
	e.Titulo, e.Lugar = limpio(e.Titulo), limpio(e.Lugar)
	if e.Hasta == 0 {
		e.Hasta = e.Dia
	}
	hoy := s.Hoy()
	switch {
	case e.Titulo == "":
		return no("SIN-TITULO", "el evento no dice qué es: falta «titulo»")
	case len(e.Titulo) > MaxTitulo:
		return no("DEMASIADO-LARGO", "«%s» ocupa %d bytes y el tope del título son %d", e.Titulo, len(e.Titulo), MaxTitulo)
	case len(e.Lugar) > MaxLugar:
		return no("DEMASIADO-LARGO", "«%s» ocupa %d bytes y el tope del lugar son %d", e.Lugar, len(e.Lugar), MaxLugar)
	case e.Dia < hoy-maxLejos || e.Dia > hoy+maxLejos:
		return no("LEJOS", "el %s queda a más de diez años", e.Dia)
	case e.Hasta < e.Dia:
		return no("FECHA", "«%s» acaba (%s) antes de empezar (%s)", e.Titulo, e.Hasta, e.Dia)
	case e.Hasta-e.Dia > MaxDias:
		return no("LEJOS", "«%s» dura más de %d días", e.Titulo, MaxDias)
	case e.Inicio == SinHora && e.Fin != SinHora:
		return no("HORA", "«%s» dice a qué hora acaba y no a cuál empieza", e.Titulo)
	case e.Inicio != SinHora && (e.Inicio < 0 || e.Inicio >= horario.Medianoche),
		e.Fin != SinHora && (e.Fin < 0 || e.Fin > horario.Medianoche):
		return no("HORA", "«%s» se sale del día", e.Titulo)
	case e.Fin != SinHora && e.Dia == e.Hasta && e.Fin <= e.Inicio:
		return no("HORA", "«%s» acaba (%s) antes de empezar (%s); si acaba al día siguiente, dilo con la fecha del final",
			e.Titulo, horario.Hora(e.Fin), horario.Hora(e.Inicio))
	}
	return nil
}

// --- Publicar -----------------------------------------------------------------------

// Bucle vuelve a publicar cada hora si ha cambiado lo que ve el aparato: al pasar de mes
// entra otro por detrás.
func (s *Servicio) Bucle(ctx context.Context) {
	t := time.NewTicker(time.Hour)
	defer t.Stop()
	for {
		cerrojo.Lock()
		err := s.publicar(Autor{ID: s.pub.ServerID, Tipo: opfmt.AuthorConsole})
		cerrojo.Unlock()
		if err != nil {
			log.Printf("calendario: %v", err)
		}
		select {
		case <-ctx.Done():
			return
		case <-t.C:
		}
	}
}

func (s *Servicio) publicar(a Autor) error {
	es, err := s.Leer()
	if err != nil {
		return err
	}
	campos, _, _ := componer(es, s.Hoy())
	var cs []unica.Campo
	for i, v := range campos {
		cs = append(cs, unica.Campo{ID: uint16(i + 1), Valor: v})
	}
	return s.pub.Publicar(a.ID, a.Tipo, len(es) == 0, cs...)
}

// Ventana es de qué día a qué día tiene el aparato el calendario.
func (s *Servicio) Ventana() (desde, hasta Fecha, err error) {
	es, err := s.Leer()
	if err != nil {
		return 0, 0, err
	}
	_, desde, hasta = componer(es, s.Hoy())
	return desde, hasta, nil
}

func mes(f Fecha, mas int) Fecha {
	a, m, _ := f.Time().Date()
	return horario.FechaDe(time.Date(a, m+time.Month(mas), 1, 0, 0, 0, 0, time.UTC))
}

// componer reparte los eventos en los campos, desde el mes pasado hasta dentro de un año. Si
// no caben, se deja primero lo que ya ha pasado; y si aun así no, la cuenta acaba antes, en
// el último día del que se sabe todo, y el aparato no deja pasar de ahí.
//
// Cada campo, que lee firmware/nucleo/calendario.c:
//
//	1 · desde (2) · hasta (2), y por cada evento: día (2) · cuántos días más (1) ·
//	inicio (2) · fin (2) · largo del título (1) · largo del lugar (1) · título · lugar
func componer(es []Evento, hoy Fecha) (campos [][]byte, desde, hasta Fecha) {
	for _, desde = range []Fecha{mes(hoy, -1), mes(hoy, 0), hoy} {
		var entera bool
		if campos, hasta, entera = repartir(es, desde, mes(hoy, 13)-1); entera {
			break
		}
	}
	for _, c := range campos {
		binary.BigEndian.PutUint16(c[1:], uint16(desde))
		binary.BigEndian.PutUint16(c[3:], uint16(hasta))
	}
	return campos, desde, hasta
}

func repartir(es []Evento, desde, hasta Fecha) ([][]byte, Fecha, bool) {
	campos := make([][]byte, Campos)
	for i := range campos {
		campos[i] = []byte{1, 0, 0, 0, 0}
	}
	k := 0
	for _, e := range es { // por orden de comienzo
		if e.Hasta < desde || e.Dia > hasta {
			continue
		}
		b := bytesDe(e)
		for k < Campos && len(campos[k])+len(b) > opfmt.MaxValueLen {
			k++
		}
		if k == Campos {
			return campos, max(e.Dia-1, desde), false
		}
		campos[k] = append(campos[k], b...)
	}
	return campos, hasta, true
}

func bytesDe(e Evento) []byte {
	hora := func(m int) uint16 {
		if m == SinHora {
			return sinHora
		}
		return uint16(m)
	}
	b := binary.BigEndian.AppendUint16(nil, uint16(e.Dia))
	b = append(b, byte(e.Hasta-e.Dia))
	b = binary.BigEndian.AppendUint16(b, hora(e.Inicio))
	b = binary.BigEndian.AppendUint16(b, hora(e.Fin))
	b = append(b, byte(len(e.Titulo)), byte(len(e.Lugar)))
	return append(append(b, e.Titulo...), e.Lugar...)
}
