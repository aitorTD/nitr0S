package consola

import (
	"fmt"
	"net/http"

	"github.com/aitorTD/nitr0S/servidor/internal/repasos"
)

// La gráfica de cada día: una barra con lo contestado, lo acertado abajo y en negro. Mide lo
// mismo que la de la batería, y los rótulos también caben igual.
type barraDia struct {
	X, Ancho          float64
	YBien, YMal       float64
	AltoBien, AltoMal float64
	Dice              string
}

type grafBarras struct {
	Ancho, Alto, Izq, Der, Abajo int
	Barras                       []barraDia
	Dias, Alturas                []marcaGraf
	Dos                          bool // lo contestado y, abajo y macizo, lo acertado
}

// redondo es el primer número de los de contar —1, 2, 5, 10, 20, 50…— que llega a n.
func redondo(n int) int {
	for p := 1; ; p *= 10 {
		for _, k := range []int{1, 2, 5} {
			if k*p >= n {
				return k * p
			}
		}
	}
}

func (c *Consola) dibujarDias(ds []repasos.Cuenta) *grafBarras {
	tope := 0
	for _, d := range ds {
		tope = max(tope, d.Total)
	}
	if tope == 0 {
		return nil
	}
	tope = max(redondo(tope), 2)
	g, hoy := &grafBarras{Ancho: grafAncho, Alto: grafAlto, Izq: grafIzq, Der: grafDer, Abajo: grafAbajo, Dos: true}, c.cfg.Now().Local()
	paso := float64(grafDer-grafIzq) / float64(len(ds))
	y := func(n int) float64 { return grafAbajo - float64(grafAbajo-grafArriba)*float64(n)/float64(tope) }
	for i, d := range ds {
		cuando := hoy.AddDate(0, 0, i-len(ds)+1)
		centro := grafIzq + paso*(float64(i)+.5)
		if n := len(ds) - 1 - i; n%7 == 0 {
			t := cuando.Format("02-01")
			if n == 0 {
				t = "hoy"
			}
			g.Dias = append(g.Dias, marcaGraf{centro, t})
		}
		if d.Total == 0 {
			continue
		}
		b := barraDia{X: centro - paso*.36, Ancho: paso * .72, YBien: y(d.Bien), YMal: y(d.Total),
			Dice: fmt.Sprintf("%s · %d de %d bien (%d%%)", cuando.Format("02-01"), d.Bien, d.Total, d.Nota())}
		b.AltoBien, b.AltoMal = grafAbajo-b.YBien, b.YBien-b.YMal
		if d.Bien > 0 && b.AltoMal > 3 {
			b.AltoMal -= 2 // un hilo de papel entre lo uno y lo otro
		}
		g.Barras = append(g.Barras, b)
	}
	for _, n := range []int{0, tope / 2, tope} {
		g.Alturas = append(g.Alturas, marcaGraf{y(n), fmt.Sprint(n)})
	}
	return g
}

// Lo que se ha contestado en los tests del aparato. Solo se mira: las respuestas son
// hechos y no se corrigen.
func (c *Consola) resultados(w http.ResponseWriter, r *http.Request) {
	res, err := repasos.Resumir(c.db, c.cfg.Now(), 12)
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "resultados.html", map[string]any{"R": res, "G": c.dibujarDias(res.Dias[:]), "NDias": repasos.NDias})
}
