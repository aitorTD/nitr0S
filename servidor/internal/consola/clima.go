package consola

import (
	"encoding/json"
	"errors"
	"fmt"
	"math"
	"net/http"
	"strconv"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

// --- El tiempo --------------------------------------------------------------------
//
// La misma previsión que se lleva el aparato, con los mismos nombres.

// Los cielos, en el orden de tiempo.Cielo*. Los nombres son los de n0_cielo_nombre.
var nombresCielo = [...]string{"Despejado", "Nubes y claros", "Nublado", "Niebla", "Llovizna", "Lluvia",
	"Chubascos", "Nieve", "Tormenta", "Calima"}

const (
	nubeAlta = "M17.5 15H9a7 7 0 1 1 6.71-9h1.79a4.5 4.5 0 1 1 0 9Z"
	nubeBaja = "M13 22H7a5 5 0 1 1 4.9-6H13a3 3 0 0 1 0 6Z"
	// La de los claros con lluvia, a la que le asoma por detrás el sol o la luna.
	nubeMoja = "M13 19H7a5 5 0 1 1 4.9-6H13a3 3 0 0 1 0 6ZM5.6 21l-.8 2M9.6 21l-.8 2M13.6 21l-.8 2"
	polvo    = "M2 17h20M5 21h14"
)

// Los dibujos, por el número del cielo; con una «n», los que llevan sol, de noche.
var dibujosCielo = map[string]string{
	"0":  "M12 7.5a4.5 4.5 0 1 0 0 9 4.5 4.5 0 0 0 0-9M12 1.5V4M12 20v2.5M1.5 12H4M20 12h2.5M4.6 4.6 6.4 6.4M17.6 17.6l1.8 1.8M4.6 19.4 6.4 17.6M17.6 6.4l1.8-1.8",
	"0n": "M12 3a6 6 0 0 0 9 9 9 9 0 1 1-9-9Z",
	"1":  "M12 2v2M4.93 4.93l1.41 1.41M20 12h2M19.07 4.93l-1.41 1.41M15.95 12.65a4 4 0 0 0-5.93-4.13" + nubeBaja,
	"1n": "M10.19 8.5A6 6 0 0 1 16 4a1 1 0 0 0 6 6 6 6 0 0 1-3 5.2" + nubeBaja,
	"2":  "M17.5 19H9a7 7 0 1 1 6.71-9h1.79a4.5 4.5 0 1 1 0 9Z",
	"3":  nubeAlta + "M5 19h14M8 22.5h8",
	"4":  nubeAlta + "M9 18.2l-.9 2.4M13 20.2l-.9 2.4M17 18.2l-.9 2.4",
	"5":  nubeAlta + "M8.5 18.5l-1.2 3.5M12.7 18.5l-1.2 3.5M16.9 18.5l-1.2 3.5",
	"6":  "M13 1.6v1.8M7.8 3.8L9 5M18.6 9h1.8M18.2 3.8L17 5M10.4 7.5a3 3 0 1 1 4.9 3.4" + nubeMoja,
	"6n": "M10.19 5.5A6 6 0 0 1 16 1a1 1 0 0 0 6 6 6 6 0 0 1-3 5.2" + nubeMoja,
	"7":  nubeAlta + "M7 18.6h2M7 22.4h2M11 20.5h2M15 18.6h2M15 22.4h2",
	"8":  nubeAlta + "M12.8 11.5l-3 5.5h4.4l-3 5.5",
	"9":  "M5.2 6.2l1.4 1.4M2 13h2M20 13h2M17.4 7.6l1.4-1.4M12 5V2.5M16 13a4 4 0 0 0-8 0" + polvo,
	"9n": "M12 1.7a4 4 0 0 0 6 6 6 6 0 1 1-6-6Z" + polvo,
}

func nombreCielo(c byte) string {
	if int(c) >= len(nombresCielo) {
		c = tiempo.CieloNublado
	}
	return nombresCielo[c]
}

// dibujo es la clave de un cielo en dibujosCielo. De noche no se pinta un sol.
func dibujo(c byte, noche bool) string {
	if int(c) >= len(nombresCielo) {
		c = tiempo.CieloNublado
	}
	d := strconv.Itoa(int(c))
	if _, hay := dibujosCielo[d+"n"]; hay && noche {
		d += "n"
	}
	return d
}

// ratoVisto es una columna: tres horas o, de los días sin horas, la mañana o la tarde.
type ratoVisto struct{ Rotulo, Nombre, Cielo, Dato, Prob string }

type diaVisto struct {
	Rotulo, Nombre  string
	Cielo           string
	Max, Min        int
	Izq, Ancho      float64 // dónde cae entre el mínimo y el máximo de la semana, en %
	Prob            string
	Detalles        []string
	Amanece, Oculta string
	Ratos           []ratoVisto
}

func por(b byte) string {
	if b == tiempo.SinDato {
		return ""
	}
	return fmt.Sprintf("%d%%", b)
}

func (c *Consola) verClima(w http.ResponseWriter, r *http.Request) {
	datos := map[string]any{}
	if c.cfg.Tiempo != nil {
		datos["Lugar"] = c.cfg.Tiempo.Lugar()
		if q := limpio(r.FormValue("q")); q != "" {
			datos["Q"], datos["Lugares"] = q, tiempo.Buscar(q)
		}
		if d, err := c.cfg.Tiempo.Actual(r.Context()); err == nil {
			nombre, cielo := nombreCielo(d.Cielo), dibujo(d.Cielo, d.Prevision.Noche(c.cfg.Now()))
			datos["Ahora"], datos["Nombre"], datos["Cielo"] = d, nombre, cielo
			if d.Prevision != nil {
				horas, dias := prevision(d.Prevision, c.cfg.Now())
				if len(horas) > 0 { // la primera es la de ahora, y dice lo mismo que el título
					horas[0] = ratoVisto{"Ahora", nombre, cielo, fmt.Sprintf("%d°", d.Grados), horas[0].Prob}
				}
				datos["Horas"], datos["Dias"] = horas, dias
			}
		}
	}
	c.render(w, r, "clima.html", datos)
}

// buscarLugar da solo la lista, para que salga según se escribe.
func (c *Consola) buscarLugar(w http.ResponseWriter, r *http.Request) {
	q := limpio(r.FormValue("q"))
	w.Header().Set("Content-Type", "text/html; charset=utf-8")
	w.Header().Set("Cache-Control", "no-store")
	if err := c.tmpl.ExecuteTemplate(w, "lugares", map[string]any{"Q": q, "Lugares": tiempo.Buscar(q)}); err != nil {
		c.fallo(w, err)
	}
}

func (c *Consola) ponerLugar(w http.ResponseWriter, r *http.Request) {
	if c.cfg.Tiempo == nil {
		http.NotFound(w, r)
		return
	}
	switch _, err := c.cfg.Tiempo.Poner(r.FormValue("codigo"), false); {
	case errors.Is(err, tiempo.ErrLugar):
		c.ir(w, r, "/clima", frase(err))
	case err != nil:
		c.fallo(w, err)
	default:
		c.ir(w, r, "/clima", "")
	}
}

// ponerAqui pone el municipio donde está el teléfono o el ordenador que lo pide, si se le ha dado
// permiso en Ajustes. De su posición no queda nada más: ni se guarda ni se apunta.
//
// Con activa=1 se empieza a seguir, y con activa=0 se deja. Sin nada es una comprobación de las que
// hace el panel al abrirse, que solo vale mientras nadie haya elegido otro lugar a mano.
func (c *Consola) ponerAqui(w http.ResponseWriter, r *http.Request) {
	if c.cfg.Tiempo == nil {
		http.NotFound(w, r)
		return
	}
	antes, activa := c.cfg.Tiempo.Lugar(), r.FormValue("activa")
	l, err := antes, error(nil)
	if activa != "0" {
		if activa != "1" && !l.Sigue {
			http.Error(w, "El lugar se ha elegido a mano.", http.StatusConflict)
			return
		}
		lat, err1 := strconv.ParseFloat(r.FormValue("lat"), 64)
		lon, err2 := strconv.ParseFloat(r.FormValue("lon"), 64)
		if err1 != nil || err2 != nil {
			http.Error(w, "Falta la posición.", http.StatusBadRequest)
			return
		}
		l, err = tiempo.Cercano(lat, lon)
	}
	if err == nil {
		l, err = c.cfg.Tiempo.Poner(l.Codigo, activa != "0")
	}
	if errors.Is(err, tiempo.ErrLugar) {
		http.Error(w, frase(err), http.StatusBadRequest)
		return
	}
	if err != nil {
		c.fallo(w, err)
		return
	}
	w.Header().Set("Content-Type", "application/json")
	w.Header().Set("Cache-Control", "no-store")
	_ = json.NewEncoder(w).Encode(struct {
		tiempo.Lugar
		Cambia bool `json:"cambia"`
	}{l, l.Codigo != antes.Codigo})
}

// frase es un error que se puede enseñar, escrito como una frase.
func frase(err error) string {
	s := err.Error()
	return strings.ToUpper(s[:1]) + s[1:] + "."
}

// Los ratos que se enseñan juntos: un día.
const ratosDia = 24 / tiempo.HorasTramo

// prevision da las próximas horas y los días que quedan. La hora es la de allí: en Canarias, una
// menos que en la Pi.
func prevision(p *tiempo.Prevision, ahora time.Time) (horas []ratoVisto, out []diaVisto) {
	alli := ahora.Unix() + int64(p.Desfase)
	hoy, primero := horario.Fecha(alli/86400), horario.FechaDe(p.Primer)
	// El primer rato que no ha pasado, contado desde la primera medianoche.
	va := int((alli - int64(primero)*86400) / 3600 / tiempo.HorasTramo)
	ratos := func(de, a int) (rs []ratoVisto) {
		for k := max(de, va, 0); k < min(a, len(p.Tramos)); k++ {
			t, enMedio := p.Tramos[k], p.Primer.Unix()-int64(p.Desfase)+int64(2*k+1)*tiempo.HorasTramo*1800
			rs = append(rs, ratoVisto{horario.Hora(k % ratosDia * tiempo.HorasTramo * 60), nombreCielo(t.Cielo),
				dibujo(t.Cielo, p.Noche(time.Unix(enMedio, 0))), fmt.Sprintf("%d°", t.Grados), por(t.Prob)})
		}
		return rs
	}
	lo, hi := math.MaxInt, math.MinInt
	for i, d := range p.Dias {
		f := primero + horario.Fecha(i)
		if f < hoy {
			continue
		}
		lo, hi = min(lo, int(d.Min)), max(hi, int(d.Max))
		x := diaVisto{Rotulo: horario.NombresDias[f.Semana()], Nombre: nombreCielo(d.Cielo), Cielo: dibujo(d.Cielo, false),
			Max: int(d.Max), Min: int(d.Min), Prob: por(d.Prob)}
		if f == hoy {
			x.Rotulo = "hoy"
		} else if f == hoy+1 {
			x.Rotulo = "mañana"
		}
		if d.Litros > 0 && d.Litros != tiempo.SinLitros {
			x.Detalles = append(x.Detalles, fmt.Sprintf("%d,%d mm", d.Litros/10, d.Litros%10))
		}
		if d.Viento != tiempo.SinDato {
			x.Detalles = append(x.Detalles, fmt.Sprintf("viento %d km/h", d.Viento))
		}
		if d.Amanece < d.Anochece && d.Anochece < 1440 {
			x.Amanece, x.Oculta = horario.Hora(int(d.Amanece)), horario.Hora(int(d.Anochece))
			x.Detalles = append(x.Detalles, "sol de "+x.Amanece+" a "+x.Oculta)
		}
		// Las horas, si están las que quedan del día; si no, la mañana y la tarde.
		if (i+1)*ratosDia <= len(p.Tramos) {
			x.Ratos = ratos(i*ratosDia, (i+1)*ratosDia)
		} else {
			for k, m := range d.Mitades {
				if m.Cielo != tiempo.SinDato {
					x.Ratos = append(x.Ratos, ratoVisto{[...]string{"Mañana", "Tarde"}[k], "", dibujo(m.Cielo, false), nombreCielo(m.Cielo), por(m.Prob)})
				}
			}
		}
		out = append(out, x)
	}
	for i := range out {
		if hi > lo {
			out[i].Izq = 100 * float64(out[i].Min-lo) / float64(hi-lo)
			out[i].Ancho = 100 * float64(out[i].Max-out[i].Min) / float64(hi-lo)
		}
	}
	return ratos(va, va+ratosDia), out
}
