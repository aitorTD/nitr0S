// Package repasos lee las respuestas de los tests que sube el aparato y saca de ellas
// las cuentas. El registro es la verdad y esto se deriva entero cada vez.
//
// Formato en diseno/registro-de-repasos-y-planificador.md §2; lo escribe
// firmware/nucleo/repasos.c.
package repasos

import (
	"encoding/binary"
	"encoding/json"
	"sort"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/banco"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

const (
	Tipo  uint16 = 60
	valor        = 58
)

type Repaso struct {
	Aparato  uint64
	Pregunta uint64
	Banco    uint32
	Sesion   uint64
	Examen   bool
	Acierto  bool
	Elegida  uint8
	Cuando   time.Time // cero si el reloj del aparato no era de fiar
	Tardo    time.Duration
}

// Leer interpreta un evento guardado. Falso si no es un repaso que se entienda.
func Leer(carga []byte) (Repaso, bool) {
	op, _, err := opfmt.Decode(carga)
	if err != nil || op.EntityType != Tipo || len(op.Value) < valor || op.Value[0] != 0 {
		return Repaso{}, false
	}
	v, le := op.Value, binary.LittleEndian
	r := Repaso{
		Aparato: op.AuthorID, Pregunta: le.Uint64(v[1:]), Banco: le.Uint32(v[9:]),
		Sesion: le.Uint64(v[13:]), Examen: v[21] == 0, Acierto: v[25] == 1, Elegida: v[26],
		Tardo: time.Duration(le.Uint16(v[50:])) * time.Millisecond,
	}
	if v[27] == 1 {
		r.Cuando = time.Unix(int64(le.Uint64(v[28:])), 0)
	}
	return r, true
}

// Cuenta es cuántas se han contestado y cuántas bien.
type Cuenta struct{ Total, Bien int }

func (c *Cuenta) suma(bien bool) {
	c.Total++
	if bien {
		c.Bien++
	}
}

func (c Cuenta) Mal() int { return c.Total - c.Bien }

func (c Cuenta) Nota() int {
	if c.Total == 0 {
		return 0
	}
	return 100 * c.Bien / c.Total
}

type PorBanco struct {
	Nombre string
	Cuenta
}

type Sesion struct {
	Banco  string
	Examen bool
	Cuando time.Time
	Cuenta
}

type Fallada struct {
	Enunciado, Correcta, Banco string
	Cuenta
}

type Resumen struct {
	Todo, Semana Cuenta
	Dias         [NDias]Cuenta // el último es hoy
	Bancos       []PorBanco
	Sesiones     []Sesion  // de la última a la primera
	Falladas     []Fallada // de la que más se falla a la que menos
}

// NDias son los días que se cuentan de uno en uno.
const NDias = 30

// haceDias cuenta por el calendario: lo de anoche es de ayer aunque hayan pasado dos horas.
func haceDias(ahora, t time.Time) int {
	d := func(t time.Time) time.Time {
		t = t.Local()
		return time.Date(t.Year(), t.Month(), t.Day(), 0, 0, 0, 0, time.UTC)
	}
	return int(d(ahora).Sub(d(t)).Hours() / 24)
}

type pregunta struct{ enunciado, correcta string }

// Resumir hace todas las cuentas. De sesiones y de falladas, como mucho `tope`.
func Resumir(db *store.DB, ahora time.Time, tope int) (Resumen, error) {
	var res Resumen
	cargas, err := db.Eventos()
	if err != nil {
		return res, err
	}
	nombres, preguntas, err := contenido(db)
	if err != nil {
		return res, err
	}
	nombre := func(id uint32) string {
		if n := nombres[id]; n != "" {
			return n
		}
		return "Banco retirado"
	}
	type clave struct{ aparato, n uint64 }
	bancos, sesiones := map[uint32]*PorBanco{}, map[clave]*Sesion{}
	falladas, deBanco := map[uint64]*Cuenta{}, map[uint64]uint32{}
	var orden []clave
	for _, k := range cargas {
		r, ok := Leer(k)
		if !ok {
			continue
		}
		res.Todo.suma(r.Acierto)
		if !r.Cuando.IsZero() && ahora.Sub(r.Cuando) < 7*24*time.Hour {
			res.Semana.suma(r.Acierto)
		}
		if n := haceDias(ahora, r.Cuando); !r.Cuando.IsZero() && n >= 0 && n < NDias {
			res.Dias[NDias-1-n].suma(r.Acierto)
		}
		b := bancos[r.Banco]
		if b == nil {
			b = &PorBanco{Nombre: nombre(r.Banco)}
			bancos[r.Banco] = b
		}
		b.suma(r.Acierto)
		cs := clave{r.Aparato, r.Sesion}
		s := sesiones[cs]
		if s == nil {
			s = &Sesion{Banco: b.Nombre, Examen: r.Examen, Cuando: r.Cuando}
			sesiones[cs] = s
			orden = append(orden, cs)
		}
		s.suma(r.Acierto)
		if falladas[r.Pregunta] == nil {
			falladas[r.Pregunta] = &Cuenta{}
		}
		falladas[r.Pregunta].suma(r.Acierto)
		deBanco[r.Pregunta] = r.Banco
	}
	for _, b := range bancos {
		res.Bancos = append(res.Bancos, *b)
	}
	sort.Slice(res.Bancos, func(i, j int) bool { return res.Bancos[i].Nombre < res.Bancos[j].Nombre })
	// Llegan en el orden en que se contestaron, así que la última es la más reciente.
	for i := len(orden) - 1; i >= 0 && len(res.Sesiones) < tope; i-- {
		res.Sesiones = append(res.Sesiones, *sesiones[orden[i]])
	}
	for id, c := range falladas {
		p, hay := preguntas[id]
		if c.Mal() == 0 || !hay {
			continue // de una que ya no está en ningún banco no hay nada que enseñar
		}
		res.Falladas = append(res.Falladas, Fallada{p.enunciado, p.correcta, nombre(deBanco[id]), *c})
	}
	sort.Slice(res.Falladas, func(i, j int) bool {
		a, b := res.Falladas[i], res.Falladas[j]
		if a.Mal() != b.Mal() {
			return a.Mal() > b.Mal()
		}
		if a.Total != b.Total {
			return a.Total < b.Total
		}
		return a.Enunciado < b.Enunciado
	})
	if len(res.Falladas) > tope {
		res.Falladas = res.Falladas[:tope]
	}
	return res, nil
}

// Los nombres de los bancos y el texto de las preguntas, de lo publicado. Manda lo último,
// pero lo anterior también cuenta: se contestó.
func contenido(db *store.DB) (map[uint32]string, map[uint64]pregunta, error) {
	publicados, err := db.Publicados("banco")
	if err != nil {
		return nil, nil, err
	}
	sort.SliceStable(publicados, func(i, j int) bool {
		return publicados[i].CreadoEn.Before(publicados[j].CreadoEn)
	})
	nombres, preguntas := map[uint32]string{}, map[uint64]pregunta{}
	for _, p := range publicados {
		crudo, _, ok := db.Bajar(p.Hash)
		var b banco.Banco
		if !ok || json.Unmarshal(crudo, &b) != nil {
			continue
		}
		nombres[b.BankID] = b.Nombre
		for _, q := range b.Preguntas {
			t := pregunta{enunciado: q.Enunciado}
			if q.Correcta != nil && *q.Correcta >= 0 && *q.Correcta < len(q.Opciones) {
				t.correcta = q.Opciones[*q.Correcta]
			} else if len(q.Opciones) == 1 {
				t.correcta = q.Opciones[0] // el reverso de una tarjeta
			}
			preguntas[q.QuestionID] = t
		}
	}
	return nombres, preguntas, nil
}
