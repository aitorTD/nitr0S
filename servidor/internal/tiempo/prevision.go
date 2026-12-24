package tiempo

import (
	"encoding/binary"
	"fmt"
	"time"
)

// --- La previsión de la semana ---------------------------------------------------
//
// La portada enseña una medida y le bastan tres dibujos. La app Clima enseña una
// semana en grande, y ahí «lluvia» y «nieve» no pueden ser el mismo icono. Por eso
// tiene su propia tabla de cielos, más fina, y la de la portada se queda como está.

// Los cielos de la previsión. Son los mismos números que n0_cielo_fino_t en
// firmware/nucleo/clima.h: se añaden al final y no se cambian.
const (
	CieloDespejado byte = iota
	CieloIntervalos
	CieloNublado
	CieloNiebla
	CieloLlovizna
	CieloLluvia
	CieloChubascos
	CieloNieve
	CieloTormenta
)

// Fino reduce un código WMO a uno de los nueve.
func Fino(codigo int) byte {
	switch {
	case codigo == 0:
		return CieloDespejado
	case codigo == 1 || codigo == 2:
		return CieloIntervalos
	case codigo == 45 || codigo == 48:
		return CieloNiebla
	case codigo >= 51 && codigo <= 57:
		return CieloLlovizna
	case codigo >= 61 && codigo <= 67:
		return CieloLluvia
	case codigo >= 71 && codigo <= 77, codigo == 85, codigo == 86:
		return CieloNieve
	case codigo >= 80 && codigo <= 82:
		return CieloChubascos
	case codigo >= 95:
		return CieloTormenta
	}
	return CieloNublado // el 3, y lo desconocido: es el que menos afirma
}

// SinDato es lo que viaja donde el origen no dio un número.
const SinDato = 255

// Dia y Tramo llevan ya los tamaños con los que viajan.
type Dia struct {
	Cielo             byte
	Max, Min          int8
	Prob              byte   // % de que llueva
	Litros            uint16 // décimas de mm
	Viento            byte   // km/h
	Humedad           byte   // %
	Amanece, Anochece uint16 // minutos desde medianoche, hora local
}

type Tramo struct {
	Cielo  byte
	Grados int8
	Prob   byte
}

// HorasTramo son las que junta cada tramo: ocho al día, los que caben a lo ancho.
const HorasTramo = 3

type Prevision struct {
	Desfase int       // segundos de la hora local respecto a UTC
	Primer  time.Time // el primer día, a medianoche (solo cuenta la fecha)
	Dias    []Dia
	Tramos  []Tramo // seguidos desde la medianoche del primer día
	Ciudad  string
}

// Bytes es como viaja, en un solo campo del parte. Lo lee firmware/nucleo/clima.c.
//
// Un campo y no uno por dato porque la previsión se cambia entera: mezclar el lunes de
// una con el martes de otra daría una semana que nadie ha previsto.
func (p *Prevision) Bytes() []byte {
	b := []byte{1, byte(int8(p.Desfase / 900))}
	b = binary.BigEndian.AppendUint16(b, uint16(p.Primer.Unix()/86400))
	b = append(b, byte(len(p.Dias)), byte(len(p.Tramos)), byte(len(p.Ciudad)))
	b = append(b, p.Ciudad...)
	for _, d := range p.Dias {
		b = append(b, d.Cielo, byte(d.Max), byte(d.Min), d.Prob)
		b = binary.BigEndian.AppendUint16(b, d.Litros)
		b = append(b, d.Viento, d.Humedad)
		b = binary.BigEndian.AppendUint16(b, d.Amanece)
		b = binary.BigEndian.AppendUint16(b, d.Anochece)
	}
	for _, t := range p.Tramos {
		b = append(b, t.Cielo, byte(t.Grados), t.Prob)
	}
	return b
}

// Los números van con puntero porque el origen manda null donde no llega el modelo, y
// un null leído como 0 sería anunciar 0 grados.
type respDiaria struct {
	Time     []string   `json:"time"`
	Codigo   []*int     `json:"weather_code"`
	Max      []*float64 `json:"temperature_2m_max"`
	Min      []*float64 `json:"temperature_2m_min"`
	Prob     []*float64 `json:"precipitation_probability_max"`
	Litros   []*float64 `json:"precipitation_sum"`
	Viento   []*float64 `json:"wind_speed_10m_max"`
	Amanece  []string   `json:"sunrise"`
	Anochece []string   `json:"sunset"`
}

type respHoraria struct {
	Grados  []*float64 `json:"temperature_2m"`
	Humedad []*float64 `json:"relative_humidity_2m"`
	Prob    []*float64 `json:"precipitation_probability"`
	Codigo  []*int     `json:"weather_code"`
}

func dame[T any](v []*T, i int) (T, bool) {
	if i < len(v) && v[i] != nil {
		return *v[i], true
	}
	var cero T
	return cero, false
}

func acotar(v, min, max int) int {
	if v < min {
		return min
	}
	if v > max {
		return max
	}
	return v
}

func grados(v float64) int8 { return int8(acotar(redondear(v), -99, 99)) }

func pct(v []*float64, i int) byte {
	if x, ok := dame(v, i); ok {
		return byte(acotar(redondear(x), 0, 100))
	}
	return SinDato
}

func minutos(v []string, i int) uint16 {
	if i < len(v) {
		if t, err := time.Parse("2006-01-02T15:04", v[i]); err == nil {
			return uint16(t.Hour()*60 + t.Minute())
		}
	}
	return 0
}

// delDia elige el cielo de un día entero. El código que da el origen es el PEOR de las
// veinticuatro horas: para el agua es lo que interesa, pero un día de sol con niebla de
// madrugada salía como día de niebla. Si no cae nada, vale lo que más se repite entre
// las nueve y las nueve.
func delDia(codigo int, horas []*int, dia int) byte {
	peor := Fino(codigo)
	if peor >= CieloLlovizna {
		return peor
	}
	var veces [CieloLlovizna]int
	mejor := peor
	for k := dia*24 + 9; k < dia*24+21; k++ {
		if c, ok := dame(horas, k); ok {
			if f := Fino(c); f < CieloLlovizna {
				if veces[f]++; veces[f] > veces[mejor] {
					mejor = f
				}
			}
		}
	}
	return mejor
}

// componer junta la previsión. La semana llega hasta el primer día al que le falte la
// temperatura o el cielo: lo demás se puede no saber, eso no.
func componer(d respDiaria, h respHoraria, desfase int, ciudad string) (*Prevision, error) {
	if len(d.Time) == 0 {
		return nil, fmt.Errorf("tiempo: el origen no trae previsión")
	}
	primer, err := time.Parse("2006-01-02", d.Time[0])
	if err != nil {
		return nil, fmt.Errorf("tiempo: primer día ilegible: %w", err)
	}
	p := &Prevision{Desfase: desfase, Primer: primer, Ciudad: corto(ciudad)}
	for i := range d.Time {
		cod, a := dame(d.Codigo, i)
		max, b := dame(d.Max, i)
		min, c := dame(d.Min, i)
		if !a || !b || !c {
			break
		}
		dia := Dia{Cielo: delDia(cod, h.Codigo, i), Max: grados(max), Min: grados(min), Prob: pct(d.Prob, i),
			Viento: SinDato, Humedad: SinDato,
			Amanece: minutos(d.Amanece, i), Anochece: minutos(d.Anochece, i)}
		if v, ok := dame(d.Litros, i); ok {
			dia.Litros = uint16(acotar(redondear(v*10), 0, 9999))
		}
		if v, ok := dame(d.Viento, i); ok {
			dia.Viento = byte(acotar(redondear(v), 0, 250))
		}
		suma, n := 0.0, 0
		for k := i * 24; k < (i+1)*24; k++ {
			if v, ok := dame(h.Humedad, k); ok {
				suma, n = suma+v, n+1
			}
		}
		if n > 0 {
			dia.Humedad = byte(acotar(redondear(suma/float64(n)), 0, 100))
		}
		p.Dias = append(p.Dias, dia)
	}
	if len(p.Dias) == 0 {
		return nil, fmt.Errorf("tiempo: la previsión viene vacía")
	}
	for k := 0; k < len(p.Dias)*24; k += HorasTramo {
		// De las tres horas: la temperatura de la de en medio, el cielo peor —el código
		// WMO crece con la gravedad— y la probabilidad más alta.
		g, ok := dame(h.Grados, k+1)
		if !ok {
			break
		}
		peor, prob := -1, -1
		for j := k; j < k+HorasTramo; j++ {
			if c, ok := dame(h.Codigo, j); ok && c > peor {
				peor = c
			}
			if x, ok := dame(h.Prob, j); ok && redondear(x) > prob {
				prob = redondear(x)
			}
		}
		t := Tramo{Cielo: Fino(peor), Grados: grados(g), Prob: SinDato}
		if prob >= 0 {
			t.Prob = byte(acotar(prob, 0, 100))
		}
		p.Tramos = append(p.Tramos, t)
	}
	return p, nil
}
