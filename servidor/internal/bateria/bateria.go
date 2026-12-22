// Package bateria saca del registro lo que gasta el aparato. Las muestras las apunta él
// solo (firmware/nucleo/autonomia.h) y suben con las respuestas de los tests.
package bateria

import (
	"encoding/binary"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

const (
	Tipo  uint16 = 61
	largo        = 34
)

// Muestra es una lectura. Los contadores son desde que el aparato tuvo corriente.
type Muestra struct {
	Aparato uint64
	Cuando  time.Time
	Pct, MV int
	Cable   bool
	Contadores
}

type Contadores struct {
	Despierto, Radio                time.Duration
	Pintados, Despertares, Forzados int
}

func Leer(carga []byte) (Muestra, bool) {
	op, _, err := opfmt.Decode(carga)
	if err != nil || op.EntityType != Tipo || len(op.Value) < largo || op.Value[0] != 0 {
		return Muestra{}, false
	}
	v, le := op.Value, binary.LittleEndian
	ms := func(i int) time.Duration { return time.Duration(le.Uint32(v[i:])) * time.Millisecond }
	return Muestra{
		Aparato: op.AuthorID, Cuando: time.Unix(int64(le.Uint64(v[5:])), 0),
		Pct: int(v[1]), MV: int(le.Uint16(v[2:])), Cable: v[4]&3 != 0,
		Contadores: Contadores{ms(13), ms(17), int(le.Uint32(v[21:])), int(le.Uint32(v[25:])), int(le.Uint32(v[29:]))},
	}, true
}

// Uso es un tramo seguido sin cable, de un enchufe al siguiente.
type Uso struct {
	Desde, Hasta   time.Time
	Empieza, Acaba int
	Contadores
}

func (u Uso) dias() float64 { return u.Hasta.Sub(u.Desde).Hours() / 24 }

// Medible: con menos de un 5 % o de seis horas, el ritmo que sale no dice nada.
func (u Uso) Medible() bool {
	return u.Empieza-u.Acaba >= 5 && u.Hasta.Sub(u.Desde) >= 6*time.Hour
}

func (u Uso) PorDia() float64 { return float64(u.Empieza-u.Acaba) / u.dias() }

// Duracion son los días del 100 al 10 % a ese ritmo: es como lo pide el brief.
func (u Uso) Duracion() float64 { return 90 / u.PorDia() }

func (u Uso) DespiertoDia() float64 { return u.Despierto.Minutes() / u.dias() }
func (u Uso) RadioDia() float64     { return u.Radio.Minutes() / u.dias() }
func (u Uso) PintadosDia() float64  { return float64(u.Pintados) / u.dias() }

type Resumen struct {
	Muestras []Muestra // desde `desde`, en orden
	Usos     []Uso     // del último al primero
}

func (r Resumen) Ultima() Muestra { return r.Muestras[len(r.Muestras)-1] }

// Resumir lee las muestras de un aparato.
func Resumir(db *store.DB, aparato uint64, desde time.Time) (Resumen, error) {
	var r Resumen
	cargas, err := db.Eventos()
	if err != nil {
		return r, err
	}
	var u *Uso
	var antes Muestra
	for _, k := range cargas {
		m, ok := Leer(k)
		if !ok || m.Aparato != aparato {
			continue
		}
		if m.Cuando.After(desde) {
			r.Muestras = append(r.Muestras, m)
		}
		switch {
		case m.Cable:
			u = nil
		// Que suba de golpe es que se cargó con el aparato sin mirar.
		case u == nil || m.Pct > antes.Pct+3 || m.Cuando.Before(antes.Cuando):
			r.Usos = append(r.Usos, Uso{Desde: m.Cuando, Hasta: m.Cuando, Empieza: m.Pct, Acaba: m.Pct})
			u = &r.Usos[len(r.Usos)-1]
		default:
			u.Hasta, u.Acaba = m.Cuando, m.Pct
			u.suma(m.Contadores, antes.Contadores)
		}
		antes = m
	}
	for i, j := 0, len(r.Usos)-1; i < j; i, j = i+1, j-1 {
		r.Usos[i], r.Usos[j] = r.Usos[j], r.Usos[i]
	}
	return r, nil
}

// suma lo que va de una muestra a la siguiente. Un contador que baja es que el aparato se
// quedó sin corriente y empezó de cero.
func (c *Contadores) suma(m, antes Contadores) {
	if m.Despierto < antes.Despierto || m.Pintados < antes.Pintados || m.Despertares < antes.Despertares {
		antes = Contadores{}
	}
	c.Despierto += m.Despierto - antes.Despierto
	c.Radio += m.Radio - antes.Radio
	c.Pintados += m.Pintados - antes.Pintados
	c.Despertares += m.Despertares - antes.Despertares
	c.Forzados += m.Forzados - antes.Forzados
}
