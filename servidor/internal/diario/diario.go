// Package diario lee lo que se hace cada día con el aparato: cuánto se lee, qué libros se
// terminan, el Pomodoro, los test y lo demás. De aquí salen las estadísticas.
//
// Lo escribe el aparato y nadie más, una entidad por mes; aquí solo se mira. La forma y las
// razones están en firmware/nucleo/diario.h.
package diario

import (
	"encoding/binary"
	"slices"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Los mismos números que firmware/nucleo/almacen.h.
const (
	Tipo        uint16 = 92
	Base        uint64 = 10000 // de store.CreadorAjustes, más el mes: año·12 + mes, de 0 a 11
	CampoDias   uint16 = 1
	CampoLibros uint16 = 2
)

// Que es una de las cuentas, en el orden de n0_diario_que_t.
type Que int

const (
	Lectura Que = iota // en segundos
	Paginas
	Enfoque // en segundos
	Sesiones
	Preguntas
	Aciertos
	Tarjetas
	Recordatorios
	Noticias
	Compra
	NCuentas
)

type Cuentas [NCuentas]int

type Terminado struct {
	Dia    horario.Fecha
	Titulo string
}

type Diario struct {
	Dias   map[horario.Fecha]Cuentas
	Libros []Terminado // el último, el primero
}

// Leer lo saca del estado fusionado.
func Leer(set *merge.Set) Diario {
	d := Diario{Dias: map[horario.Fecha]Cuentas{}}
	for _, e := range set.Entities() {
		if e.Type != Tipo || e.Deleted() || e.ID.CreatorID != store.CreadorAjustes || e.ID.CreatorSeq < Base+1970*12 || e.ID.CreatorSeq > Base+2200*12 {
			continue
		}
		mes := int(e.ID.CreatorSeq - Base)
		uno := Primero(mes)
		if v, ok := e.Field(CampoDias); ok {
			d.dias(uno, v)
		}
		if v, ok := e.Field(CampoLibros); ok {
			d.libros(uno, v)
		}
	}
	slices.SortStableFunc(d.Libros, func(a, b Terminado) int { return int(b.Dia - a.Dia) })
	return d
}

// Primero es el día 1 de un mes contado como los cuenta el aparato, y Mes, al revés.
func Primero(mes int) horario.Fecha { return horario.FechaDe(fecha(mes/12, mes%12+1, 1)) }
func Mes(f horario.Fecha) int       { a, m, _ := f.Time().Date(); return a*12 + int(m) - 1 }

func (d *Diario) dias(uno horario.Fecha, v []byte) {
	if len(v) == 0 {
		return
	}
	// Un aparato más nuevo puede llevar más cuentas que las de aquí: se saltan.
	n := int(v[0])
	for v = v[1:]; len(v) >= 1+2*n; v = v[1+2*n:] {
		if v[0] < 1 || v[0] > 31 {
			return
		}
		var c Cuentas
		for i := range min(n, int(NCuentas)) {
			c[i] = int(binary.BigEndian.Uint16(v[1+2*i:]))
		}
		d.Dias[uno+horario.Fecha(v[0]-1)] = c
	}
}

func (d *Diario) libros(uno horario.Fecha, v []byte) {
	var del []Terminado
	for len(v) >= 2 && len(v) >= 2+int(v[1]) && v[0] >= 1 && v[0] <= 31 {
		del = append(del, Terminado{uno + horario.Fecha(v[0]-1), strings.ToValidUTF8(string(v[2:2+int(v[1])]), "")})
		v = v[2+int(v[1]):]
	}
	slices.Reverse(del) // dentro del día, el último que se terminó delante
	d.Libros = append(d.Libros, del...)
}

// Entre suma de `desde` a `hasta`, los dos incluidos.
func (d Diario) Entre(desde, hasta horario.Fecha) (c Cuentas) {
	for f, x := range d.Dias {
		if f >= desde && f <= hasta {
			for i := range c {
				c[i] += x[i]
			}
		}
	}
	return c
}

// Terminados son los libros de esos días.
func (d Diario) Terminados(desde, hasta horario.Fecha) (out []Terminado) {
	for _, l := range d.Libros {
		if l.Dia >= desde && l.Dia <= hasta {
			out = append(out, l)
		}
	}
	return out
}

// Racha son los días seguidos con algo de `q` hasta hoy; si hoy aún no hay nada, hasta ayer.
func (d Diario) Racha(q Que, hoy horario.Fecha) (n int) {
	if d.Dias[hoy][q] == 0 {
		hoy--
	}
	for ; d.Dias[hoy][q] > 0; hoy-- {
		n++
	}
	return n
}

func fecha(a, m, d int) time.Time { return time.Date(a, time.Month(m), d, 0, 0, 0, 0, time.UTC) }
