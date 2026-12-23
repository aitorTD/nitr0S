// Package repetir dice cuándo vuelve a tocar un recordatorio que se repite.
//
// Al completarlo no se queda hecho: su hora pasa a la siguiente vez. La cuenta es la misma,
// paso a paso, que hace el aparato en firmware/nucleo/repetir.c: si lo completan los dos sin
// verse, tienen que dejar la misma hora.
package repetir

import (
	"strings"
	"time"
)

type Modo byte

const (
	No Modo = iota
	Dia
	Semana
	Mes
)

// Campo es el del recordatorio que lleva el modo y, si es mensual, qué día del mes.
const Campo uint16 = 5

var claves = [...]string{"", "diario", "semanal", "mensual"}
var nombres = [...]string{"", "cada día", "cada semana", "cada mes"}

func (m Modo) Clave() string  { return claves[m] }
func (m Modo) Nombre() string { return nombres[m] }

// Leer entiende «diario», «semanal» y «mensual»; vacío o «no» es que no se repite.
func Leer(s string) (Modo, bool) {
	s = strings.ToLower(strings.TrimSpace(s))
	if s == "no" {
		return No, true
	}
	for i, c := range claves {
		if c == s {
			return Modo(i), true
		}
	}
	return No, false
}

// Valor es lo que se guarda en Campo para un recordatorio que toca en `cuando`. El día del
// mes se guarda aparte porque un 31 cae en 28 en febrero y en marzo tiene que volver al 31.
func Valor(m Modo, cuando time.Time) []byte {
	switch m {
	case No:
		return nil
	case Mes:
		return []byte{byte(m), byte(cuando.Day())}
	}
	return []byte{byte(m)}
}

// De lee lo guardado.
func De(b []byte) (m Modo, diaMes int) {
	if len(b) == 0 || int(b[0]) >= len(claves) {
		return No, 0
	}
	if len(b) > 1 && b[1] >= 1 && b[1] <= 31 {
		diaMes = int(b[1])
	}
	return Modo(b[0]), diaMes
}

const dia = 86400

func entre(a, b int64) int64 {
	if a >= 0 {
		return a / b
	}
	return -((-a + b - 1) / b)
}

func diaDelMes(mes int64, d int) int64 {
	return time.Date(int(entre(mes, 12)), time.Month(mes-entre(mes, 12)*12+1), d, 0, 0, 0, 0, time.UTC).Unix() / dia
}

// Siguiente es la primera vez después de `cuando` que además esté por venir.
func Siguiente(m Modo, diaMes int, cuando, ahora int64, loc *time.Location) int64 {
	if m == No || int(m) >= len(claves) {
		return cuando
	}
	desfase := func(s int64) int64 { _, d := time.Unix(s, 0).In(loc).Zone(); return int64(d) }
	aqui := desfase(cuando)
	local := cuando + aqui
	hoy := entre(local, dia)
	hora := local - hoy*dia
	f := time.Unix(hoy*dia, 0).UTC()
	mes := int64(f.Year())*12 + int64(f.Month()) - 1
	if diaMes < 1 || diaMes > 31 {
		diaMes = f.Day()
	}
	paso := int64(1)
	if m == Semana {
		paso = 7
	}
	k := int64(1)
	if ahora > cuando {
		// De golpe hasta cerca de ahora, que puede llevar meses olvidado.
		cada := paso
		if m == Mes {
			cada = 31
		}
		k = max(1, (ahora-cuando)/dia/cada)
	}
	for ; ; k++ {
		d := hoy + k*paso
		if m == Mes {
			uno := diaDelMes(mes+k, 1)
			d = uno + min(int64(diaMes), diaDelMes(mes+k+1, 1)-uno) - 1
		}
		pared := d*dia + hora
		if t := pared - desfase(pared-aqui); t > cuando && t > ahora {
			return t
		}
	}
}

// Anclar es lo que hay que guardar en Campo para que se repita así desde `cuando`. Si ni el
// modo ni la hora cambian se queda lo que había: un mensual del 31 que en febrero toca el 28
// no puede pasar a ser del 28 porque alguien le corrija el texto.
func Anclar(m Modo, cuando int64, habia []byte, era int64, loc *time.Location) []byte {
	if v, _ := De(habia); v == m && cuando == era {
		return habia
	}
	return Valor(m, time.Unix(cuando, 0).In(loc))
}
