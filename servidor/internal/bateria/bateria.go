// Package bateria saca del registro lo que gasta el aparato. Las muestras las apunta él
// solo (firmware/nucleo/autonomia.h) y suben con las respuestas de los tests.
//
// Lo que gasta apagado se cuenta aparte, y lo que dura una carga sale solo de lo encendido.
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

	// Tanto rato sin una muestra es que estaba apagado, o como si lo estuviera. Es lo único que
	// lo dice antes de la 0.9.37. Lo mismo que N0_SIN_TOCAR_S.
	sinTocar = 12 * time.Hour
)

// Muestra es una lectura. Los contadores son desde que el aparato tuvo corriente.
type Muestra struct {
	Aparato uint64
	Cuando  time.Time
	Pct, MV int
	Parte   int // las 256.as partes de un 1 % que van detrás del Pct
	Cable   bool
	Apagado bool // de aquí a la siguiente
	Contadores
}

func (m Muestra) nivel() float64 { return float64(m.Pct) + float64(m.Parte)/256 }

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
		Pct: int(v[1]), Parte: int(v[33]), MV: int(le.Uint16(v[2:])), Cable: v[4]&3 != 0, Apagado: v[4]&8 != 0,
		Contadores: Contadores{ms(13), ms(17), int(le.Uint32(v[21:])), int(le.Uint32(v[25:])), int(le.Uint32(v[29:]))},
	}, true
}

// Tramo es lo que se ha ido, en tantos por ciento, y en cuánto tiempo.
type Tramo struct {
	Tiempo time.Duration
	Gasto  float64
}

func (t Tramo) Dias() float64   { return t.Tiempo.Hours() / 24 }
func (t Tramo) PorDia() float64 { return t.Gasto / t.Dias() }

// Uso es un tramo seguido sin cable, de un enchufe al siguiente.
type Uso struct {
	Desde, Hasta       time.Time
	Empieza, Acaba     int
	Encendido, Apagado Tramo
	Contadores         // los de encendido
}

// Medible: con menos de un 5 % o de seis horas encendido, el ritmo que sale no dice nada.
func (u Uso) Medible() bool { return u.Encendido.Gasto >= 5 && u.Encendido.Tiempo >= 6*time.Hour }

// ApagadoMedible: lo mismo, con un 1 % y un día, que apagado se va muy despacio.
func (u Uso) ApagadoMedible() bool { return u.Apagado.Gasto >= 1 && u.Apagado.Tiempo >= 24*time.Hour }

// Duracion son los días de uso del 100 al 10 %: es como lo pide el brief.
func (u Uso) Duracion() float64 { return 90 / u.Encendido.PorDia() }

func (u Uso) DespiertoDia() float64 { return u.Despierto.Minutes() / u.Encendido.Dias() }
func (u Uso) RadioDia() float64     { return u.Radio.Minutes() / u.Encendido.Dias() }
func (u Uso) PintadosDia() float64  { return float64(u.Pintados) / u.Encendido.Dias() }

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
	var lleno float64 // el nivel del que parte este uso
	for _, k := range cargas {
		m, ok := Leer(k)
		if !ok || m.Aparato != aparato {
			continue
		}
		// Un hueco así no lo deja estando encendido.
		hueco := !antes.Cuando.IsZero() && !antes.Cable && m.Cuando.Sub(antes.Cuando) > sinTocar
		if n := len(r.Muestras); hueco && n > 0 {
			r.Muestras[n-1].Apagado = true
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
			u, lleno = &r.Usos[len(r.Usos)-1], m.nivel()
		// Mientras no baja sigue lleno y enchufado, con el cargador ya parado: no es uso.
		case m.nivel() >= lleno:
			*u, lleno = Uso{Desde: m.Cuando, Hasta: m.Cuando, Empieza: m.Pct, Acaba: m.Pct}, m.nivel()
		default:
			t := &u.Encendido
			if antes.Apagado || hueco {
				t = &u.Apagado
			} else {
				u.suma(m.Contadores, antes.Contadores)
			}
			t.Tiempo += m.Cuando.Sub(antes.Cuando)
			t.Gasto += antes.nivel() - m.nivel()
			u.Hasta, u.Acaba = m.Cuando, m.Pct
		}
		antes = m
	}
	for i, j := 0, len(r.Usos)-1; i < j; i, j = i+1, j-1 {
		r.Usos[i], r.Usos[j] = r.Usos[j], r.Usos[i]
	}
	return r, nil
}

// suma lo que va de una muestra a la siguiente. Un contador que baja es que el aparato se
// quedó sin corriente y empezó de cero. El del tiempo despierto, no: hasta la 0.9.36 bajaba un
// poco cada vez que se apagaba, y se volvía a sumar todo.
func (c *Contadores) suma(m, antes Contadores) {
	if m.Pintados < antes.Pintados || m.Despertares < antes.Despertares {
		antes = Contadores{}
	}
	c.Despierto += max(0, m.Despierto-antes.Despierto)
	c.Radio += m.Radio - antes.Radio
	c.Pintados += m.Pintados - antes.Pintados
	c.Despertares += m.Despertares - antes.Despertares
	c.Forzados += m.Forzados - antes.Forzados
}
