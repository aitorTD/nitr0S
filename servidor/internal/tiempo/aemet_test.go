package tiempo

import (
	"context"
	"fmt"
	"net/http"
	"net/http/httptest"
	"strings"
	"testing"
	"time"
)

// Dos hojas con la forma de las de AEMET y el tiempo inventado, elaboradas el martes 22-12-2026 a
// las 9:03 de aquí: a la de hoy le faltan las que ya han pasado y la de las horas acaba el jueves a las seis.
func hojaDias() string {
	var b strings.Builder
	b.WriteString("<?xml version='1.0' encoding='ISO-8859-15'?>\n<root id=\"18087\" version=\"1.0\">" +
		"<origen><enlace>https://www.aemet.es/es/eltiempo/prediccion/municipios/granada-id18087</enlace>" +
		"<copyright>\xa9 AEMET. Autorizado el uso de la informaci\xf3n</copyright></origen>" +
		"<elaborado>2026-12-22T08:03:07</elaborado><nombre>Granada</nombre><prediccion>")
	seis := []string{"00-24", "00-12", "12-24", "00-06", "06-12", "12-18", "18-24"}
	for i, d := range []struct {
		periodos    []string
		cielo, prob string // en el orden de los periodos
		max, min    int
	}{
		{seis, " , ,12, ,14,12,44n", " , ,70, ,5,70,60", 13, 3},
		{seis, "25,16,25,16n,16,24,26n", "85,20,85,0,20,80,85", 0, -4},
		{seis[:3], "11,81,11", "0,5,0", 9, -2},
		{seis[:3], "33,13,33", "70,5,70", 8, 1},
		{[]string{""}, "17", "5", 11, 2},
		{[]string{""}, "54", "95", 12, 6},
		{[]string{""}, "15", "", 12, 5},
	} {
		fmt.Fprintf(&b, "\n<dia fecha=\"2026-12-%d\">", 22+i)
		cielos, probs := strings.Split(d.cielo, ","), strings.Split(d.prob, ",")
		for k, p := range d.periodos {
			if p != "" {
				p = ` periodo="` + p + `"`
			}
			velocidad := ""
			if strings.TrimSpace(cielos[k]) != "" {
				velocidad = fmt.Sprint(5 * (i + k))
			}
			fmt.Fprintf(&b, "<prob_precipitacion%s>%s</prob_precipitacion><estado_cielo%s descripcion=\"\">%s</estado_cielo>"+
				"<viento%s>\n<direccion>NO</direccion>\n<velocidad>%s</velocidad></viento>",
				p, strings.TrimSpace(probs[k]), p, strings.TrimSpace(cielos[k]), p, velocidad)
		}
		fmt.Fprintf(&b, "<temperatura>\n<maxima>%d</maxima><minima>%d</minima><dato hora=\"06\">4</dato></temperatura>"+
			"<humedad_relativa><maxima>85</maxima><minima>%d</minima></humedad_relativa></dia>", d.max, d.min, 40+i)
	}
	return b.String() + "</prediccion></root>"
}

// La temperatura es la hora menos diez, y mañana la hora: así se ve de cuál es cada una.
func hojaHoras() string {
	var b strings.Builder
	b.WriteString("<?xml version='1.0' encoding='ISO-8859-15'?>\n<root><elaborado>2026-12-22T08:03:07</elaborado><prediccion>")
	for i, d := range []struct{ de, a int }{{7, 24}, {0, 24}, {0, 7}} {
		fmt.Fprintf(&b, "\n<dia fecha=\"2026-12-%d\" orto=\"08:20\" ocaso=\"17:58\">", 22+i)
		for h := d.de; h < d.a; h++ {
			cielo, dicho, agua := "12", "Poco nuboso", "0"
			switch {
			case i == 0 && h == 9:
				cielo, dicho = "81", "Niebla "
			case i == 0 && h >= 20:
				cielo, dicho, agua = "44n", "Nuboso con lluvia escasa", "Ip"
			case i == 1 && h == 16:
				cielo, dicho, agua = "53", "Muy nuboso con tormenta", "4.2"
			case i == 1 && h > 16:
				cielo, dicho, agua = "25n", "Muy nuboso con lluvia", "0.15"
			}
			fmt.Fprintf(&b, "<estado_cielo periodo=\"%02d\" descripcion=\"%s\">%s</estado_cielo><precipitacion periodo=\"%02d\">%s</precipitacion>",
				h, dicho, cielo, h, agua)
			if i > 0 || h > 7 {
				fmt.Fprintf(&b, "<temperatura periodo=\"%02d\">%d</temperatura><humedad_relativa periodo=\"%02d\">%d</humedad_relativa>",
					h, h-10*(1-min(i, 1)), h, 50+h)
			}
		}
		for k, p := range []string{"0107", "0713", "1319", "1901"} {
			if a := (k*6 + 7); a > d.de && a-6 < d.a {
				fmt.Fprintf(&b, "<prob_precipitacion periodo=\"%s\">%d</prob_precipitacion>", p, 10*(4*i+k))
			}
		}
		b.WriteString("</dia>")
	}
	return b.String() + "</prediccion></root>"
}

type aemetFalsa struct {
	pedidas []string // los códigos, uno por cada hoja de los días
	caida   bool
	alPedir func()
}

func (a *aemetFalsa) ServeHTTP(w http.ResponseWriter, r *http.Request) {
	switch {
	case a.caida:
		w.WriteHeader(http.StatusBadGateway)
	case strings.HasPrefix(r.URL.Path, "/municipios_h/localidad_h_"):
		w.Write([]byte(hojaHoras()))
	case strings.HasPrefix(r.URL.Path, "/municipios/localidad_"):
		a.pedidas = append(a.pedidas, strings.TrimSuffix(strings.TrimPrefix(r.URL.Path, "/municipios/localidad_"), ".xml"))
		if a.alPedir != nil {
			a.alPedir()
		}
		w.Write([]byte(hojaDias()))
	default:
		http.NotFound(w, r)
	}
}

type reloj struct{ t time.Time }

func (r *reloj) poner(dia, hora, minuto int) {
	r.t = time.Date(2026, 12, dia, hora, minuto, 0, 0, madrid)
}

// contraAEMET es un servicio con el reloj a las 9:40 de ese martes.
func contraAEMET(t *testing.T, m Memoria) (*Servicio, *aemetFalsa, *reloj) {
	t.Helper()
	a, r := &aemetFalsa{}, &reloj{}
	srv := httptest.NewServer(a)
	t.Cleanup(srv.Close)
	s := Nuevo(m)
	s.origen, s.ahora = srv.URL+"/", func() time.Time { return r.t }
	r.poner(22, 9, 40)
	return s, a, r
}

func actual(t *testing.T, s *Servicio) Dato {
	t.Helper()
	d, err := s.Actual(context.Background())
	if err != nil {
		t.Fatal(err)
	}
	return d
}

func TestLeeLasHojas(t *testing.T) {
	s, _, _ := contraAEMET(t, nil)
	d := actual(t, s)
	p := d.Prevision
	d.Prevision = nil
	if q := (Dato{Grados: -1, Condicion: "Niebla", Humedad: 59, Icono: Nube, Ciudad: "Granada", Cielo: CieloNiebla, Lugar: DeFabrica,
		MedidoEn:  time.Date(2026, 12, 22, 8, 0, 0, 0, time.UTC).Unix(),
		Elaborado: time.Date(2026, 12, 22, 8, 3, 7, 0, time.UTC).Unix(),
		Enlace:    "https://www.aemet.es/es/eltiempo/prediccion/municipios/granada-id18087"}); d != q {
		t.Errorf("ahora %+v\nquería %+v", d, q)
	}
	if p == nil || len(p.Dias) != 7 || p.Desfase != 3600 || !p.Primer.Equal(time.Date(2026, 12, 22, 0, 0, 0, 0, time.UTC)) {
		t.Fatalf("previsión %+v", p)
	}
	for i := range p.Dias {
		if x := &p.Dias[i]; x.Amanece < 500 || x.Amanece > 510 || x.Anochece < 1078 || x.Anochece > 1090 {
			t.Errorf("día %d: el sol, de %d a %d", i, x.Amanece, x.Anochece)
		} else {
			x.Amanece, x.Anochece = 0, 0
		}
	}
	for i, q := range []Dia{
		// Hoy: lo que queda es sobre todo poco nuboso, pero por la noche llueve algo.
		{CieloLlovizna, 13, 3, 70, 0, 30, 63, 0, 0, [2]Mitad{sinMitad, {CieloIntervalos, 70}}},
		{CieloLluvia, 0, -4, 85, 53, 35, 63, 0, 0, [2]Mitad{{CieloNublado, 20}, {CieloLluvia, 85}}},
		{CieloDespejado, 9, -2, 0, SinLitros, 20, 64, 0, 0, [2]Mitad{{CieloNiebla, 5}, {CieloDespejado, 0}}},
		{CieloNieve, 8, 1, 70, SinLitros, 25, 64, 0, 0, [2]Mitad{{CieloIntervalos, 5}, {CieloNieve, 70}}},
		{CieloIntervalos, 11, 2, 5, SinLitros, 20, 65, 0, 0, [2]Mitad{sinMitad, sinMitad}},
		{CieloTormenta, 12, 6, 95, SinLitros, 25, 65, 0, 0, [2]Mitad{sinMitad, sinMitad}},
		{CieloNublado, 12, 5, SinDato, SinLitros, 30, 66, 0, 0, [2]Mitad{sinMitad, sinMitad}},
	} {
		if p.Dias[i] != q {
			t.Errorf("día %d %+v\nquería %+v", i, p.Dias[i], q)
		}
	}
	// Hoy, mañana y tres tramos del jueves. De hoy no hay nada antes de las siete.
	if len(p.Tramos) != 19 || p.Tramos[0] != p.Tramos[2] {
		t.Fatalf("%d tramos: %+v", len(p.Tramos), p.Tramos)
	}
	for k, q := range map[int]Tramo{
		2:  {CieloIntervalos, -2, 10}, // las 7 no tienen temperatura: la de las 8
		3:  {CieloNiebla, 0, 10},
		6:  {CieloLlovizna, 9, 30},
		8:  {CieloIntervalos, 1, 40},
		13: {CieloTormenta, 16, 60}, // de tres horas, el peor cielo
		15: {CieloLluvia, 22, 70},
		18: {CieloIntervalos, 6, 80},
	} {
		if p.Tramos[k] != q {
			t.Errorf("tramo %d %+v, quería %+v", k, p.Tramos[k], q)
		}
	}
}

// Con la Pi sin internet las hojas se quedan como están y la previsión sigue al reloj.
func TestLaMismaHojaSegunPasanLosDias(t *testing.T) {
	s, a, r := contraAEMET(t, nil)
	actual(t, s)
	a.caida = true
	for _, c := range []struct {
		dia, hora, primero, dias, tramos, grados int
		medido                                   time.Time
	}{
		{22, 17, 22, 7, 19, 7, time.Date(2026, 12, 22, 17, 0, 0, 0, madrid)},
		{23, 0, 23, 6, 11, 0, time.Date(2026, 12, 23, 0, 0, 0, 0, madrid)},
		{24, 5, 24, 5, 3, 5, time.Date(2026, 12, 24, 5, 0, 0, 0, madrid)},
		{26, 12, 26, 3, 0, 6, time.Date(2026, 12, 24, 6, 0, 0, 0, madrid)}, // la última que se supo
		{29, 0, 0, 0, 0, 6, time.Date(2026, 12, 24, 6, 0, 0, 0, madrid)},
	} {
		r.poner(c.dia, c.hora, 30)
		d := actual(t, s)
		if d.Grados != c.grados || d.MedidoEn != c.medido.Unix() {
			t.Errorf("el %d a las %d: %d° de %v", c.dia, c.hora, d.Grados, time.Unix(d.MedidoEn, 0).In(madrid))
		}
		p := d.Prevision
		if c.dias == 0 {
			if p != nil {
				t.Errorf("el %d sigue habiendo semana: %+v", c.dia, p)
			}
		} else if p == nil || p.Primer.Day() != c.primero || len(p.Dias) != c.dias || len(p.Tramos) != c.tramos {
			t.Errorf("el %d a las %d: %+v", c.dia, c.hora, p)
		}
	}
	// De hoy solo cuenta la lluvia que queda, y los ratos de la semana van en hora UTC: el de 12 a 18
	// se acaba a las siete.
	for _, c := range []struct{ hora, minuto, prob int }{{18, 59, 70}, {19, 0, 60}, {23, 59, 60}} {
		r.poner(22, c.hora, c.minuto)
		if x := actual(t, s).Prevision.Dias[0]; x.Cielo != CieloLlovizna || int(x.Prob) != c.prob {
			t.Errorf("a las %d:%02d hoy es %+v", c.hora, c.minuto, x)
		}
	}
}

func TestLaHoraDeCanarias(t *testing.T) {
	s, _, r := contraAEMET(t, nil)
	if _, err := s.Poner("35016", false); err != nil {
		t.Fatal(err)
	}
	r.poner(22, 9, 40) // las 8:40 de allí
	if d := actual(t, s); d.Grados != -2 || d.MedidoEn != time.Date(2026, 12, 22, 8, 0, 0, 0, time.UTC).Unix() || d.Prevision.Desfase != 0 {
		t.Errorf("%+v %+v", d, d.Prevision)
	}
}

func TestTodosLosCielosTienenDibujo(t *testing.T) {
	for n := 0; n < 100; n++ {
		for _, noche := range []string{"", "n"} {
			e, ok := valor{Texto: fmt.Sprintf("%d%s", n, noche)}.cielo()
			if !ok || e.fino > CieloCalima {
				t.Errorf("el %d%s da %+v %v", n, noche, e, ok)
			}
			if i := icono(e.fino); i != Sol && i != Nube && i != Lluvia {
				t.Errorf("el %d%s da el icono %q", n, noche, i)
			}
		}
	}
	for _, x := range []string{"", " ", "n", "x"} {
		if e, ok := (valor{Texto: x}).cielo(); ok {
			t.Errorf("%q es %+v", x, e)
		}
	}
	// Los 34 que da, de https://www.aemet.es/es/eltiempo/prediccion/municipios/ayuda, de mejor a peor.
	todos := []struct {
		cielo   byte
		icono   string
		codigos []int
	}{
		{CieloDespejado, Sol, []int{11}},
		{CieloIntervalos, Sol, []int{12, 13, 17}},
		{CieloNublado, Nube, []int{14, 15, 16}},
		{CieloNiebla, Nube, []int{81, 82}},
		{CieloCalima, Nube, []int{83}},
		{CieloLlovizna, Lluvia, []int{44, 45, 46}},
		{CieloChubascos, Lluvia, []int{23, 43}},
		{CieloLluvia, Lluvia, []int{24, 25, 26}},
		{CieloNieve, Lluvia, []int{33, 34, 35, 36, 71, 72, 73, 74}},
		{CieloTormenta, Lluvia, []int{51, 52, 53, 54, 61, 62, 63, 64}},
	}
	for i, c := range todos {
		for _, n := range c.codigos {
			for _, noche := range []string{"", "n"} {
				if e, _ := (valor{Texto: fmt.Sprint(n, noche)}).cielo(); e.fino != c.cielo || icono(e.fino) != c.icono {
					t.Errorf("el %d%s es %+v", n, noche, e)
				}
			}
		}
		for _, d := range todos[:i+1] {
			if peor(c.cielo, d.cielo) != c.cielo || peor(d.cielo, c.cielo) != c.cielo {
				t.Errorf("entre %d y %d, el peor no es %d", c.cielo, d.cielo, c.cielo)
			}
		}
	}
}

func TestCuandoEsDeNoche(t *testing.T) {
	s, _, _ := contraAEMET(t, nil)
	p := actual(t, s).Prevision
	for _, c := range []struct {
		dia, hora int
		noche     bool
	}{{22, 0, true}, {22, 8, true}, {22, 9, false}, {22, 17, false}, {22, 19, true}, {28, 12, false}, {28, 23, true}, {21, 23, false}, {29, 0, false}} {
		if n := p.Noche(time.Date(2026, 12, c.dia, c.hora, 0, 0, 0, madrid)); n != c.noche {
			t.Errorf("el %d a las %d: %v", c.dia, c.hora, n)
		}
	}
	if p = nil; p.Noche(time.Now()) {
		t.Error("sin previsión es de noche")
	}
}

func TestHojasQueNoValen(t *testing.T) {
	for _, x := range []string{"", "<html>No encontrada</html>", "<root><elaborado>2026-12-22T08:03:07</elaborado></root>",
		strings.Replace(hojaDias(), "2026-12-22T08:03:07", "ayer", 1), strings.Replace(hojaDias(), "2026-12-24", "mañana", 1)} {
		srv := httptest.NewServer(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
			if strings.Contains(r.URL.Path, "_h/") {
				x = hojaHoras()
			}
			w.Write([]byte(x))
		}))
		s := Nuevo(nil)
		s.origen = srv.URL + "/"
		if d, err := s.Actual(context.Background()); err == nil {
			t.Errorf("de %.40q sale %+v", x, d)
		}
		srv.Close()
	}
}

// Lo que decía AEMET de Cuenca los días 12 a 14 de diciembre de 2026.
func TestElSol(t *testing.T) {
	cuenca, _ := porCodigo("16078")
	for i, sale := range []uint16{8*60 + 20, 8*60 + 21, 8*60 + 22} {
		if a, b := sol(20799+i, cuenca); a < sale || a > sale+1 || b != 17*60+43 {
			t.Errorf("el %d sale a las %d:%02d y se pone a las %d:%02d", 12+i, a/60, a%60, b/60, b%60)
		}
	}
	// En verano y en Canarias, con su hora.
	palmas, _ := porCodigo("35016")
	if a, b := sol(20990, palmas); a/60 != 7 || b/60 != 21 {
		t.Errorf("en Las Palmas, el 21 de junio, %d:%02d y %d:%02d", a/60, a%60, b/60, b%60)
	}
}
