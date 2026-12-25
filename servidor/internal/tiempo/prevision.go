package tiempo

import (
	"encoding/binary"
	"math"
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
	CieloCalima
)

// dePeor es el puesto de cada cielo, de mejor a peor.
var dePeor = [...]int{CieloDespejado: 0, CieloIntervalos: 1, CieloNublado: 2, CieloNiebla: 3, CieloCalima: 4,
	CieloLlovizna: 5, CieloChubascos: 6, CieloLluvia: 7, CieloNieve: 8, CieloTormenta: 9}

func peor(a, b byte) byte {
	if dePeor[b] > dePeor[a] {
		return b
	}
	return a
}

// cae dice si de ese cielo cae algo.
func cae(c byte) bool { return c >= CieloLlovizna && c != CieloCalima }

// SinDato es lo que viaja donde AEMET no da un número; SinLitros, lo mismo en los litros.
const (
	SinDato   = 255
	SinLitros = 0xFFFF
)

// Dia, Mitad y Tramo llevan ya los tamaños con los que viajan.
type Dia struct {
	Cielo             byte
	Max, Min          int8
	Prob              byte   // % de que llueva
	Litros            uint16 // décimas de mm: solo se saben donde hay horas
	Viento            byte   // km/h
	Humedad           byte   // %
	Amanece, Anochece uint16 // minutos desde medianoche, hora local
	// La mañana y la tarde, cortadas a mediodía: es lo más fino que hay de los días sin horas.
	Mitades [2]Mitad
}

type Mitad struct{ Cielo, Prob byte }

var sinMitad = Mitad{SinDato, SinDato}

type Tramo struct {
	Cielo  byte
	Grados int8
	Prob   byte
}

// HorasTramo son las que junta cada tramo: ocho al día, los que caben a lo ancho. AEMET da las horas
// de hoy y de mañana, así que los demás días no tienen.
const HorasTramo = 3

type Prevision struct {
	Desfase   int       // segundos de la hora local respecto a UTC
	Elaborada time.Time // cuándo la hizo AEMET
	Primer    time.Time // el primer día, a medianoche (solo cuenta la fecha)
	Dias      []Dia
	Tramos    []Tramo // seguidos desde la medianoche del primer día
	Ciudad    string
}

// Noche dice si a esa hora se ha puesto el sol. Lo mismo que n0_clima_noche.
func (p *Prevision) Noche(t time.Time) bool {
	if p == nil {
		return false // no se sabe
	}
	alli := t.Unix() + int64(p.Desfase)
	i := int(alli/86400 - p.Primer.Unix()/86400)
	if i < 0 || i >= len(p.Dias) || p.Dias[i].Anochece <= p.Dias[i].Amanece {
		return false
	}
	m := uint16(alli % 86400 / 60)
	return m < p.Dias[i].Amanece || m >= p.Dias[i].Anochece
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
		if d.Litros == SinLitros {
			d.Litros = 0 // hasta la 0.9.34 el aparato los enseña siempre
		}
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

// Detalle es lo que no cabe en Bytes, en otro campo que un aparato sin actualizar se salta: cuándo se
// elaboró, de cuántos días se saben los litros y las mitades. Lleva el primer día para no juntarse
// con otra previsión.
func (p *Prevision) Detalle() []byte {
	litros := 0
	for litros < len(p.Dias) && p.Dias[litros].Litros != SinLitros {
		litros++
	}
	b := binary.BigEndian.AppendUint16([]byte{1}, uint16(p.Primer.Unix()/86400))
	b = binary.BigEndian.AppendUint32(b, uint32(p.Elaborada.Unix()))
	b = append(b, byte(litros), 0)
	for _, d := range p.Dias {
		if d.Mitades == [2]Mitad{sinMitad, sinMitad} {
			break
		}
		b[8]++
		for _, m := range d.Mitades {
			b = append(b, m.Cielo, m.Prob)
		}
	}
	return b
}

// redondear al entero más cercano, también en negativo: -3,5 °C es -4, no -3.
func redondear(v float64) int { return int(math.Round(v)) }

func grados(v float64) int8          { return int8(min(max(redondear(v), -99), 99)) }
func hasta(tope int, v float64) byte { return byte(min(max(redondear(v), 0), tope)) }

// dato es lo que hay que enseñar a una hora: el tiempo de ahora y la semana que queda.
func (b *boletin) dato(l Lugar, ahora time.Time) Dato {
	_, desfase := ahora.In(b.zona).Zone()
	hora := (int(ahora.Unix()) + desfase) / 3600
	// Si no está la de ahora vale la que más se acerque, y MedidoEn dice cuál es.
	h := cercana(b.grados, hora)
	c := b.cielo[cercana(b.cielo, h)]
	return Dato{
		Grados: redondear(b.grados[h]), Humedad: redondear(b.humedad[cercana(b.humedad, h)]),
		Cielo: c.fino, Condicion: c.dicho, Icono: icono(c.fino), Ciudad: l.Nombre, Lugar: l,
		MedidoEn: int64(min(h, hora))*3600 - int64(desfase), Elaborado: b.elaborado.Unix(), Enlace: b.enlace,
		Prevision: b.prevision(l, hora, desfase),
	}
}

func cercana[T any](m map[int]T, h int) int {
	mejor, lejos := 0, math.MaxInt
	for k := range m {
		if d := max(k-h, h-k); d < lejos || d == lejos && k < mejor {
			mejor, lejos = k, d
		}
	}
	return mejor
}

func (b *boletin) prevision(l Lugar, hora, desfase int) *Prevision {
	p := &Prevision{Desfase: desfase, Elaborada: b.elaborado, Ciudad: corto(l.Nombre)}
	primero := 0
	for _, d := range b.dias {
		if d.dia < hora/24 {
			continue
		}
		if len(p.Dias) == 0 {
			primero = d.dia
			p.Primer = time.Unix(int64(primero)*86400, 0).UTC()
		}
		p.Dias = append(p.Dias, b.delDia(d, l, max(hora-d.dia*24, 0), desfase))
	}
	if len(p.Dias) == 0 {
		return nil
	}
	pasados := 0
	for k := primero * 24; k < (primero+len(p.Dias))*24; k += HorasTramo {
		t, ok := b.tramo(k)
		if !ok && len(p.Tramos) > 0 {
			break
		} else if !ok {
			pasados++ // de hoy ya no da las que han pasado, pero su sitio hay que guardarlo
			continue
		}
		for ; pasados > 0; pasados-- {
			p.Tramos = append(p.Tramos, t)
		}
		p.Tramos = append(p.Tramos, t)
	}
	return p
}

// delDia es un día a partir de una hora, que solo es otra que las cero en el de hoy.
func (b *boletin) delDia(d diaAEMET, l Lugar, desde, desfase int) Dia {
	x := Dia{Cielo: CieloNublado, Max: grados(d.max), Min: grados(d.min), Prob: SinDato, Litros: SinLitros,
		Viento: SinDato, Humedad: SinDato, Mitades: [2]Mitad{sinMitad, sinMitad}}
	x.Amanece, x.Anochece = sol(d.dia, l)
	// El cielo de un día entero lo da AEMET hasta que empieza. El de hoy es el del rato más largo de
	// los que quedan, salvo que en alguno caiga agua: entonces, el peor.
	utc := desde - desfase/3600
	largo, malo := 0, CieloDespejado
	for _, r := range quedan(d.cielo, utc) {
		if n := r.a - r.de; n > largo {
			x.Cielo, largo = r.v.fino, n
		}
		malo = peor(malo, r.v.fino)
	}
	if cae(malo) {
		x.Cielo = malo
	}
	for _, r := range quedan(d.prob, utc) {
		if v := hasta(100, r.v); x.Prob == SinDato || v > x.Prob {
			x.Prob = v
		}
	}
	for _, r := range d.viento {
		if v := hasta(250, r.v); x.Viento == SinDato || v > x.Viento {
			x.Viento = v
		}
	}
	if d.humedad >= 0 {
		x.Humedad = hasta(100, d.humedad)
	}
	if _, entero := b.agua[d.dia*24+23]; entero {
		mm := 0.0
		for h := desde; h < 24; h++ {
			mm += b.agua[d.dia*24+h]
		}
		x.Litros = uint16(min(max(redondear(mm*10), 0), 9999))
	}
	for i := range x.Mitades {
		for _, r := range d.cielo {
			if r.de == 12*i && r.a == 12*i+12 {
				x.Mitades[i].Cielo = r.v.fino
			}
		}
		for _, r := range d.prob {
			if r.de == 12*i && r.a == 12*i+12 {
				x.Mitades[i].Prob = hasta(100, r.v)
			}
		}
	}
	return x
}

// quedan da los ratos que no han pasado. Si está el del día entero, solo ese; y el de doce horas, del
// que también se dan las dos mitades, deja de valer con la primera.
func quedan[T any](rs []rato[T], desde int) (q []rato[T]) {
	corto := 24
	for _, r := range rs {
		if r.a-r.de == 24 {
			return []rato[T]{r}
		} else if r.a > desde {
			corto = min(corto, r.a-r.de)
		}
	}
	for _, r := range rs {
		if r.a-r.de == corto && r.a > desde || r.a-r.de > corto && r.de+corto > desde {
			q = append(q, r)
		}
	}
	return q
}

// tramo junta tres horas: la temperatura y la probabilidad de la de en medio, y el peor cielo.
func (b *boletin) tramo(k int) (t Tramo, ok bool) {
	t.Prob = SinDato
	hayGrados, hayCielo := false, false
	for _, h := range [HorasTramo]int{k, k + 2, k + 1} { // la última es la que queda
		if g, hay := b.grados[h]; hay {
			t.Grados, hayGrados = grados(g), true
		}
		if c, hay := b.cielo[h]; hay {
			t.Cielo, hayCielo = peor(t.Cielo, c.fino), true
		}
		if x, hay := b.prob[h]; hay {
			t.Prob = hasta(100, x)
		}
	}
	return t, hayGrados && hayCielo
}
