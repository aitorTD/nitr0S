package consola

import (
	"fmt"
	"net/http"
	"strings"

	"github.com/aitorTD/nitr0S/servidor/internal/diario"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
)

// --- Estadísticas -----------------------------------------------------------------------
//
// Lo mismo que la app del aparato, por semanas, meses y años, y con todo a la vez. Lo cuenta
// él y llega al sincronizar: ver internal/diario.

// tiempoLargo dice unos segundos como los dice el aparato.
func tiempoLargo(s int) string {
	m := (s + 30) / 60
	switch {
	case m < 60:
		return fmt.Sprintf("%d min", m)
	case m < 6000:
		return fmt.Sprintf("%d h %02d", m/60, m%60)
	}
	return fmt.Sprintf("%d h", m/60)
}

// tiempoCorto es para los números del eje, que tienen poco sitio.
func tiempoCorto(s int) string {
	if m := s / 60; m < 60 {
		return fmt.Sprintf("%d m", m)
	} else if m%60 == 0 {
		return fmt.Sprintf("%d h", m/60)
	} else {
		return strings.Replace(fmt.Sprintf("%.1f h", float64(m)/60), ".", ",", 1)
	}
}

type cosaVista struct {
	Nombre, Total, Dato string
	G                   *grafBarras
}

// Lo que se enseña, y con qué va. La lectura va aparte y más grande.
var cosasDiario = []struct {
	Nombre string
	Que    diario.Que
	Tiempo bool
}{
	{"Lectura", diario.Lectura, true},
	{"Enfoque", diario.Enfoque, true},
	{"Preguntas de test", diario.Preguntas, false},
	{"Tarjetas", diario.Tarjetas, false},
	{"Recordatorios completados", diario.Recordatorios, false},
	{"Noticias leídas", diario.Noticias, false},
	{"Artículos comprados", diario.Compra, false},
}

// tramoDiario es lo que cuenta una barra: un día, o un mes si se mira el año.
type tramoDiario struct {
	Rotulo, Dice string
	C            diario.Cuentas
}

// tope es hasta dónde llega el eje, y siempre se parte bien por la mitad.
func tope(n int, tiempo bool) int {
	if !tiempo {
		return max(redondo(n), 2)
	}
	for _, m := range []int{10, 20, 30, 40, 60, 90, 120, 180, 240, 360, 480, 720} {
		if n <= m*60 {
			return m * 60
		}
	}
	return redondo((n+3599)/3600) * 3600
}

// Algo dice si hay algo que poner en la tabla.
func (t tramoDiario) Algo() bool { return t.C != diario.Cuentas{} }

func dibujarTramos(ts []tramoDiario, q diario.Que, tiempo, chica bool) *grafBarras {
	mayor := 0
	for _, t := range ts {
		mayor = max(mayor, t.C[q])
	}
	if mayor == 0 {
		return nil
	}
	g := &grafBarras{Ancho: grafAncho, Alto: grafAlto, Izq: grafIzq, Der: grafDer, Abajo: grafAbajo, Dos: q == diario.Preguntas}
	if chica {
		g.Ancho, g.Alto, g.Izq, g.Der, g.Abajo = 420, 168, 56, 416, 138
	}
	alto, paso := tope(mayor, tiempo), float64(g.Der-g.Izq)/float64(len(ts))
	y := func(n int) float64 { return float64(g.Abajo) - float64(g.Abajo-grafArriba)*float64(n)/float64(alto) }
	dice := func(n int) string {
		if tiempo {
			return tiempoLargo(n)
		}
		return fmt.Sprint(n)
	}
	for i, t := range ts {
		centro := float64(g.Izq) + paso*(float64(i)+.5)
		if t.Rotulo != "" {
			g.Dias = append(g.Dias, marcaGraf{centro, t.Rotulo})
		}
		n := t.C[q]
		if n == 0 {
			continue
		}
		ancho := min(paso*.72, 56)
		b := barraDia{X: centro - ancho/2, Ancho: ancho, YBien: y(n), YMal: y(n), Dice: t.Dice + " · " + dice(n)}
		if g.Dos {
			bien := min(t.C[diario.Aciertos], n)
			b.YBien = y(bien)
			b.AltoMal = b.YBien - b.YMal
			if bien > 0 && b.AltoMal > 3 {
				b.AltoMal -= 2
			}
			b.Dice = fmt.Sprintf("%s · %d de %d bien", t.Dice, bien, n)
		}
		b.AltoBien = float64(g.Abajo) - b.YBien
		g.Barras = append(g.Barras, b)
	}
	for _, n := range []int{0, alto / 2, alto} {
		if n == 0 || !tiempo {
			g.Alturas = append(g.Alturas, marcaGraf{y(n), fmt.Sprint(n)})
		} else {
			g.Alturas = append(g.Alturas, marcaGraf{y(n), tiempoCorto(n)})
		}
	}
	return g
}

func tantas(n int, una, varias string) string {
	if n == 1 {
		return "1 " + una
	}
	return fmt.Sprintf("%d %s", n, varias)
}

// entreFechas dice de cuándo a cuándo, sin repetir el mes si es el mismo.
func entreFechas(a, b horario.Fecha) string {
	x, y := a.Time(), b.Time()
	if x.Month() == y.Month() {
		return fmt.Sprintf("%d al %d de %s", x.Day(), y.Day(), mesesLargos[y.Month()-1])
	}
	return fmt.Sprintf("%d de %s al %d de %s", x.Day(), mesesLargos[x.Month()-1], y.Day(), mesesLargos[y.Month()-1])
}

var inicialesDia = [7]string{"L", "M", "X", "J", "V", "S", "D"}

var inicialesMes = [12]string{"E", "F", "M", "A", "M", "J", "J", "A", "S", "O", "N", "D"}

func (c *Consola) verEstadisticas(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	d, hoy := diario.Leer(set), c.horario.Hoy()
	de, err := horario.LeerFecha(r.URL.Query().Get("de"), hoy)
	if err != nil || de > hoy || de < hoy-366*50 {
		de = hoy
	}
	ver := r.URL.Query().Get("ver")
	var desde, hasta horario.Fecha
	var titulo string
	mes := diario.Mes(de)
	switch ver {
	case "mes":
		desde, hasta = diario.Primero(mes), diario.Primero(mes+1)-1
		titulo = fmt.Sprintf("%s de %d", mesesLargos[mes%12], mes/12)
	case "anyo":
		desde, hasta = diario.Primero(mes/12*12), diario.Primero(mes/12*12+12)-1
		titulo = fmt.Sprint(mes / 12)
	default:
		ver = "semana"
		desde = de.Lunes()
		hasta = desde + 6
		titulo = entreFechas(desde, hasta)
	}
	var ts []tramoDiario
	if ver == "anyo" {
		for m := range 12 {
			a := diario.Primero(mes/12*12 + m)
			ts = append(ts, tramoDiario{inicialesMes[m], mesesLargos[m], d.Entre(a, diario.Primero(mes/12*12+m+1)-1)})
		}
	} else {
		for f := desde; f <= hasta; f++ {
			t := tramoDiario{Dice: fmt.Sprintf("%s %d", horario.NombresDias[f.Semana()], f.Time().Day()), C: d.Dias[f]}
			if ver == "semana" {
				t.Rotulo = fmt.Sprintf("%s %d", inicialesDia[f.Semana()], f.Time().Day())
			} else if n := int(f - desde); n%7 == 0 {
				t.Rotulo = fmt.Sprint(n + 1)
			}
			ts = append(ts, t)
		}
	}

	suma, con := d.Entre(desde, hasta), diario.Cuentas{}
	for f, x := range d.Dias {
		for i, n := range x {
			if f >= desde && f <= hasta && n > 0 {
				con[i]++
			}
		}
	}
	media := func(q diario.Que, tiempo bool) string {
		if con[q] == 0 {
			return ""
		} else if tiempo {
			return tiempoLargo(suma[q] / con[q])
		}
		return fmt.Sprint((suma[q] + con[q]/2) / con[q])
	}
	var cosas []cosaVista
	for i, x := range cosasDiario {
		v := cosaVista{Nombre: x.Nombre, Total: fmt.Sprint(suma[x.Que]), G: dibujarTramos(ts, x.Que, x.Tiempo, i > 0)}
		if x.Tiempo {
			v.Total = tiempoLargo(suma[x.Que])
		}
		if m := media(x.Que, x.Tiempo); m != "" {
			v.Dato = m + " de media"
		}
		if x.Que == diario.Preguntas && suma[x.Que] > 0 {
			v.Dato = fmt.Sprintf("%d%% de aciertos", suma[diario.Aciertos]*100/suma[x.Que])
		}
		if x.Que == diario.Enfoque && suma[x.Que] > 0 {
			v.Dato = tantas(suma[diario.Sesiones], "sesión", "sesiones")
		}
		cosas = append(cosas, v)
	}
	leidos := d.Terminados(desde, hasta)
	datos := map[string]any{
		"Ver": ver, "Periodo": titulo, "De": de, "Antes": desde - 1, "Cosas": cosas[1:], "Lectura": cosas[0], "Tramos": ts,
		"Media": media(diario.Lectura, true), "Paginas": suma[diario.Paginas], "Racha": d.Racha(diario.Lectura, hoy),
		"Libros": leidos[:min(len(leidos), 6)], "MasLibros": leidos[min(len(leidos), 6):], "NLibros": len(leidos), "TotalLibros": len(d.Libros), "Nada": len(d.Dias) == 0 && len(d.Libros) == 0,
	}
	if hasta < hoy {
		datos["Despues"] = hasta + 1
	}
	c.render(w, r, "estadisticas.html", datos)
}
