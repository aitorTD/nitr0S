package consola

import (
	"fmt"
	"html/template"
	"math"
	"net/http"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// parada es un rato en el mismo lugar: las posiciones seguidas que caen juntas.
type parada struct {
	Desde, Hasta time.Time
	Veces        int
	Mejor        store.Posicion // la más precisa
}

// Mapa abre el punto en Mapas. Es un enlace, y no un mapa dibujado aquí, para que nadie
// sepa dónde está el aparato si no se pulsa.
func (s parada) Mapa() template.URL {
	return template.URL(fmt.Sprintf("https://maps.apple.com/?ll=%.5f,%.5f&q=nitr0S", s.Mejor.Lat, s.Mejor.Lon))
}

func (s parada) Punto() string { return fmt.Sprintf("%.4f, %.4f", s.Mejor.Lat, s.Mejor.Lon) }

// Cuando lo dice con el día una sola vez si empieza y acaba en el mismo.
func (s parada) Cuando() string {
	d, h := s.Desde.Local(), s.Hasta.Local()
	switch {
	case d.Format("02-01 15:04") == h.Format("02-01 15:04"):
		return h.Format("02-01 15:04")
	case d.Format("02-01") == h.Format("02-01"):
		return d.Format("02-01 15:04") + " a " + h.Format("15:04")
	}
	return d.Format("02-01 15:04") + " a " + h.Format("02-01 15:04")
}

func metrosEntre(a, b store.Posicion) float64 {
	const r = 6371000
	rad := func(g float64) float64 { return g * math.Pi / 180 }
	sLat, sLon := math.Sin(rad(b.Lat-a.Lat)/2), math.Sin(rad(b.Lon-a.Lon)/2)
	h := sLat*sLat + math.Cos(rad(a.Lat))*math.Cos(rad(b.Lat))*sLon*sLon
	return 2 * r * math.Asin(math.Min(1, math.Sqrt(h)))
}

// paradas agrupa ps, que viene de la más nueva a la más vieja.
func paradas(ps []store.Posicion) []parada {
	var out []parada
	for _, p := range ps {
		t := time.Unix(p.T, 0)
		if n := len(out); n > 0 {
			s := &out[n-1]
			if metrosEntre(s.Mejor, p) <= math.Max(200, float64(s.Mejor.Metros+p.Metros)) {
				s.Desde = t
				s.Veces++
				if p.Metros < s.Mejor.Metros {
					s.Mejor = p
				}
				continue
			}
		}
		out = append(out, parada{t, t, 1, p})
	}
	return out
}

func (c *Consola) verLocalizador(w http.ResponseWriter, r *http.Request) {
	ps, m, err := c.db.Posiciones(c.cfg.Now())
	if err != nil {
		c.fallo(w, err)
		return
	}
	datos := map[string]any{"Mirada": m, "Sitios": paradas(ps),
		// Mira cada hora: tres seguidas sin hacerlo es que está parado.
		"Parado": m.Mirado > 0 && c.cfg.Now().Unix()-m.Mirado > 3*3600+600}
	if len(ps) > 0 {
		datos["Ultima"] = ps[0].T
	}
	c.render(w, r, "localizador.html", datos)
}
