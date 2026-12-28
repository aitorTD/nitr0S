package consola

import (
	"fmt"
	"net/http"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/bateria"
)

// La gráfica, en unidades del viewBox. A la izquierda y abajo caben los rótulos.
const (
	grafAncho, grafAlto   = 900, 240
	grafIzq, grafDer      = 62, 890
	grafArriba, grafAbajo = 12, 204
	diasGrafica           = 14
)

type puntoGraf struct {
	X, Y float64
	Dice string
}

type bandaGraf struct{ X, Ancho float64 }

type marcaGraf struct {
	Pos   float64
	Texto string
}

// Un trozo de la línea: usándolo, o apagado.
type trazoGraf struct {
	Puntos  string
	Apagado bool
}

type grafica struct {
	Linea         []trazoGraf
	HayApagado    bool
	Puntos        []puntoGraf
	Cable         []bandaGraf
	Dias, Alturas []marcaGraf
}

func dibujar(ms []bateria.Muestra, desde, hasta time.Time) grafica {
	var g grafica
	x := func(t time.Time) float64 {
		return grafIzq + (grafDer-grafIzq)*float64(t.Sub(desde))/float64(hasta.Sub(desde))
	}
	y := func(pct int) float64 { return grafAbajo - (grafAbajo-grafArriba)*float64(pct)/100 }
	for i, m := range ms {
		p := puntoGraf{x(m.Cuando), y(m.Pct), fmt.Sprintf("%s · %d%% · %d mV",
			m.Cuando.Local().Format("02-01 15:04"), m.Pct, m.MV)}
		if m.Cable {
			p.Dice += " · con cable"
			// La banda va hasta la muestra siguiente, que es cuando se supo otra cosa.
			fin := p.X
			if i+1 < len(ms) {
				fin = x(ms[i+1].Cuando)
			}
			if n := len(g.Cable); n > 0 && g.Cable[n-1].X+g.Cable[n-1].Ancho >= p.X {
				g.Cable[n-1].Ancho = fin - g.Cable[n-1].X
			} else {
				g.Cable = append(g.Cable, bandaGraf{p.X, fin - p.X})
			}
		}
		if m.Apagado && !m.Cable {
			p.Dice += " · apagado"
			g.HayApagado = true
		}
		g.Puntos = append(g.Puntos, p)
		aqui := fmt.Sprintf("%.1f,%.1f ", p.X, p.Y)
		if n := len(g.Linea); n > 0 {
			g.Linea[n-1].Puntos += aqui
		}
		if n := len(g.Linea); n == 0 || g.Linea[n-1].Apagado != m.Apagado {
			g.Linea = append(g.Linea, trazoGraf{aqui, m.Apagado})
		}
	}
	for _, p := range []int{0, 50, 100} {
		g.Alturas = append(g.Alturas, marcaGraf{y(p), fmt.Sprintf("%d%%", p)})
	}
	// Una raya por medianoche; el rótulo, en días alternos si son muchos.
	l := desde.Local()
	dia := time.Date(l.Year(), l.Month(), l.Day()+1, 0, 0, 0, 0, time.Local)
	for i := 0; dia.Before(hasta); i++ {
		m := marcaGraf{Pos: x(dia)}
		if m.Pos < grafDer-20 && (i%2 == 0 || hasta.Sub(desde) < 8*24*time.Hour) {
			m.Texto = dia.Format("02-01")
		}
		g.Dias = append(g.Dias, m)
		dia = dia.AddDate(0, 0, 1)
	}
	return g
}

// quedan son los días de uso hasta el 10 % al ritmo de ahora; cero si no hay con qué saberlo. El
// ritmo es el de lo que va de carga o, recién cargado, el de la anterior. Lo de apagado no cuenta.
func quedan(r bateria.Resumen) float64 {
	if len(r.Muestras) == 0 || r.Ultima().Cable {
		return 0
	}
	for _, u := range r.Usos {
		if u.Medible() {
			return max(0, float64(r.Ultima().Pct-10)/u.Encendido.PorDia())
		}
	}
	return 0
}

func (c *Consola) verBateria(w http.ResponseWriter, r *http.Request) {
	hasta := c.cfg.Now()
	desde := hasta.AddDate(0, 0, -diasGrafica)
	res, err := bateria.Resumir(c.db, c.aparato().ID, desde)
	if err != nil {
		c.fallo(w, err)
		return
	}
	// Los tramos de unos minutos entre dos enchufes solo estorban.
	var usos []bateria.Uso
	for _, u := range res.Usos {
		if (u.Medible() || u.ApagadoMedible()) && len(usos) < 12 {
			usos = append(usos, u)
		}
	}
	datos := map[string]any{"Usos": usos, "Dias": diasGrafica}
	var dura, medidas float64
	var apagado bateria.Tramo
	for _, u := range usos {
		if u.Medible() {
			dura, medidas = dura+u.Duracion(), medidas+1
		}
		apagado.Tiempo += u.Apagado.Tiempo
		apagado.Gasto += u.Apagado.Gasto
	}
	if medidas > 0 {
		datos["Dura"] = dura / medidas
	}
	if (bateria.Uso{Apagado: apagado}).ApagadoMedible() {
		datos["Apagado"] = apagado.PorDia()
	}
	if n := len(res.Muestras); n > 0 {
		if p := res.Muestras[0].Cuando; hasta.Sub(p) < 13*24*time.Hour {
			desde = p // con pocos días, que llenen la gráfica
		}
		if !hasta.After(desde) {
			hasta = desde.Add(time.Hour)
		}
		datos["G"] = dibujar(res.Muestras, desde, hasta)
		datos["Ultima"], datos["Quedan"] = res.Ultima(), quedan(res)
	}
	c.render(w, r, "bateria.html", datos)
}
