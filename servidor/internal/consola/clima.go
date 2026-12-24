package consola

import (
	"errors"
	"fmt"
	"net/http"
	"strconv"
	"strings"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

// --- El tiempo --------------------------------------------------------------------
//
// La misma previsión que se lleva el aparato, con los mismos nombres.

// Los nueve cielos, en el orden de tiempo.Cielo*. Los nombres son los de n0_cielo_nombre.
var nombresCielo = [...]string{"Despejado", "Nubes y claros", "Nublado", "Niebla", "Llovizna", "Lluvia",
	"Chubascos", "Nieve", "Tormenta"}

const nubeAlta = "M17.5 15H9a7 7 0 1 1 6.71-9h1.79a4.5 4.5 0 1 1 0 9Z"

var dibujosCielo = []string{
	"M12 7.5a4.5 4.5 0 1 0 0 9 4.5 4.5 0 0 0 0-9M12 1.5V4M12 20v2.5M1.5 12H4M20 12h2.5M4.6 4.6 6.4 6.4M17.6 17.6l1.8 1.8M4.6 19.4 6.4 17.6M17.6 6.4l1.8-1.8",
	"M12 2v2M4.93 4.93l1.41 1.41M20 12h2M19.07 4.93l-1.41 1.41M15.95 12.65a4 4 0 0 0-5.93-4.13M13 22H7a5 5 0 1 1 4.9-6H13a3 3 0 0 1 0 6Z",
	"M17.5 19H9a7 7 0 1 1 6.71-9h1.79a4.5 4.5 0 1 1 0 9Z",
	nubeAlta + "M5 19h14M8 22.5h8",
	nubeAlta + "M8 19v1M12 20.5v1M16 19v1",
	nubeAlta + "M8.5 18.5l-1.2 3.5M12.7 18.5l-1.2 3.5M16.9 18.5l-1.2 3.5",
	nubeAlta + "M8 18.5l-.7 2M13 18.5l-1.4 4M17 18.5l-.7 2",
	nubeAlta + "M8 19v.1M8 22v.1M12 20.5v.1M16 19v.1M16 22v.1",
	nubeAlta + "M12.8 11.5l-3 5.5h4.4l-3 5.5",
}

func nombreCielo(c byte) string {
	if int(c) >= len(nombresCielo) {
		c = tiempo.CieloNublado
	}
	return nombresCielo[c]
}

type tramoVisto struct {
	De, Nombre string
	Cielo      byte
	Grados     int
	Prob       string
	Pasado     bool
}

type diaVisto struct {
	Rotulo, Nombre  string
	Cielo           byte
	Max, Min        int
	Izq, Ancho      float64 // dónde cae entre el mínimo y el máximo de la semana, en %
	Prob, Detalles  string
	Amanece, Oculta string
	Tramos          []tramoVisto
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
			lugares, err := c.cfg.Tiempo.Buscar(r.Context(), q)
			datos["Q"], datos["Lugares"], datos["SinBuscar"] = q, lugares, err != nil
		}
		if d, err := c.cfg.Tiempo.Actual(r.Context()); err == nil {
			datos["Ahora"], datos["Nombre"], datos["Cielo"] = d, nombreCielo(d.Cielo), d.Cielo
			if d.Prevision != nil {
				datos["Dias"] = prevision(d.Prevision, c.horario.Hoy(), c.horario.Minuto())
			}
		}
	}
	c.render(w, r, "clima.html", datos)
}

func (c *Consola) ponerLugar(w http.ResponseWriter, r *http.Request) {
	if c.cfg.Tiempo == nil {
		http.NotFound(w, r)
		return
	}
	lat, err := grados(r.FormValue("lat"))
	lon, err2 := grados(r.FormValue("lon"))
	if err != nil || err2 != nil {
		c.ir(w, r, "/clima", "La latitud y la longitud son números, como 37,18 y -3,60.")
		return
	}
	_, err = c.cfg.Tiempo.Poner(tiempo.Lugar{Nombre: limpio(r.FormValue("nombre")), Region: limpio(r.FormValue("region")), Lat: lat, Lon: lon})
	if errors.Is(err, tiempo.ErrLugar) {
		c.ir(w, r, "/clima", strings.ToUpper(err.Error()[:1])+err.Error()[1:]+".")
		return
	}
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.ir(w, r, "/clima", "")
}

// grados admite la coma, que es como se escribe aquí.
func grados(s string) (float64, error) {
	return strconv.ParseFloat(strings.Replace(strings.TrimSpace(s), ",", ".", 1), 64)
}

func prevision(p *tiempo.Prevision, hoy horario.Fecha, minuto int) []diaVisto {
	var out []diaVisto
	lo, hi := 127, -128
	primero := horario.FechaDe(p.Primer)
	for i, d := range p.Dias {
		f := primero + horario.Fecha(i)
		if f < hoy {
			continue
		}
		lo, hi = min(lo, int(d.Min)), max(hi, int(d.Max))
		x := diaVisto{Rotulo: horario.NombresDias[f.Semana()], Nombre: nombreCielo(d.Cielo), Cielo: d.Cielo,
			Max: int(d.Max), Min: int(d.Min), Prob: por(d.Prob)}
		if f == hoy {
			x.Rotulo = "hoy"
		} else if f == hoy+1 {
			x.Rotulo = "mañana"
		}
		if d.Litros > 0 {
			x.Detalles = fmt.Sprintf("%d,%d mm · ", d.Litros/10, d.Litros%10)
		}
		x.Detalles += fmt.Sprintf("viento %d km/h", d.Viento)
		if d.Amanece < d.Anochece && d.Anochece < 1440 {
			x.Amanece, x.Oculta = horario.Hora(int(d.Amanece)), horario.Hora(int(d.Anochece))
		}
		const alDia = 24 / tiempo.HorasTramo
		for k := i * alDia; k < min((i+1)*alDia, len(p.Tramos)); k++ {
			t, h := p.Tramos[k], (k-i*alDia)*tiempo.HorasTramo
			x.Tramos = append(x.Tramos, tramoVisto{De: horario.Hora(h * 60), Nombre: nombreCielo(t.Cielo), Cielo: t.Cielo,
				Grados: int(t.Grados), Prob: por(t.Prob), Pasado: f == hoy && (h+tiempo.HorasTramo)*60 <= minuto})
		}
		out = append(out, x)
	}
	for i := range out {
		if hi > lo {
			out[i].Izq = 100 * float64(out[i].Min-lo) / float64(hi-lo)
			out[i].Ancho = 100 * float64(out[i].Max-out[i].Min) / float64(hi-lo)
		}
	}
	return out
}
