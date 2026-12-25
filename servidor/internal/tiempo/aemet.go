package tiempo

import (
	"context"
	"encoding/xml"
	"errors"
	"fmt"
	"io"
	"math"
	"net/http"
	"strconv"
	"strings"
	"time"
	_ "time/tzdata" // por si la Pi no tiene instaladas las zonas horarias
)

// --- AEMET ------------------------------------------------------------------------
//
// De cada municipio publica dos hojas, las que se descargan al pie de su página: la de los siete
// días y la de las horas, que llega a hoy y a mañana. Son XML, abiertas y sin clave. Su API,
// AEMET OpenData, da lo mismo con una clave para cada uno: un secreto más que guardar y que
// renovar. A cambio pide que se la cite, y se la cita donde se enseña.
const origenAEMET = "https://www.aemet.es/xml/"

const (
	topeHoja = 256 << 10 // ocupan 12 y 25 KB
	topeDias = 10        // da siete; más no los querría el aparato
)

type hoja struct {
	Enlace    string `xml:"origen>enlace"`
	Elaborado string `xml:"elaborado"`
	Dias      []struct {
		Fecha   string  `xml:"fecha,attr"`
		Cielo   []valor `xml:"estado_cielo"`
		Prob    []valor `xml:"prob_precipitacion"`
		Agua    []valor `xml:"precipitacion"`
		Grados  []valor `xml:"temperatura"`
		Humedad []valor `xml:"humedad_relativa"`
		Viento  []valor `xml:"viento"`
	} `xml:"prediccion>dia"`
}

// valor es un dato y el rato del que es. En la hoja de los días la temperatura y la humedad son
// una máxima y una mínima.
type valor struct {
	Periodo string `xml:"periodo,attr"`
	Texto   string `xml:",chardata"`
	Dicho   string `xml:"descripcion,attr"`
	Max     string `xml:"maxima"`
	Min     string `xml:"minima"`
	Viento  string `xml:"velocidad"`
}

// horas es de cuál a cuál va: «00-12», «0713», «1901» (que acaba al día siguiente) o «09», que es una
// sola. Sin nada es el día entero.
func (v valor) horas() (de, a int, ok bool) {
	p := strings.ReplaceAll(v.Periodo, "-", "")
	if p == "" {
		return 0, 24, true
	}
	n, err := strconv.Atoi(p)
	switch {
	case err != nil || n < 0:
	case len(p) == 2 && n < 24:
		return n, n + 1, true
	case len(p) == 4 && n/100 < 24 && n%100 <= 24:
		de, a = n/100, n%100
		if a <= de {
			a += 24
		}
		return de, a, true
	}
	return 0, 0, false
}

// numero lee uno. «Ip» es una precipitación inapreciable.
func numero(s string) (float64, bool) {
	s = strings.TrimSpace(s)
	if s == "Ip" {
		return 0, true
	}
	n, err := strconv.ParseFloat(s, 64)
	return n, err == nil && math.Abs(n) < 1e6 // que tampoco es un NaN
}

// estado es el cielo de un rato: el nuestro, y cómo lo dice AEMET.
type estado struct {
	fino  byte
	dicho string
}

// cielo reduce el código de AEMET a uno de los nuestros. Los que acaban en «n» son los mismos, de noche.
func (v valor) cielo() (e estado, ok bool) {
	n, err := strconv.Atoi(strings.TrimSuffix(strings.TrimSpace(v.Texto), "n"))
	if err != nil {
		return e, false
	}
	e = estado{CieloNublado, strings.TrimSpace(v.Dicho)} // del 14 al 16, y los que no conozca
	switch {
	case n == 11:
		e.fino = CieloDespejado
	case n == 12, n == 13, n == 17: // poco nuboso, intervalos y nubes altas
		e.fino = CieloIntervalos
	case n == 23, n == 43: // con intervalos nubosos: se ve el sol
		e.fino = CieloChubascos
	case n/10 == 2:
		e.fino = CieloLluvia
	case n/10 == 3, n/10 == 7: // la 7 es escasa
		e.fino = CieloNieve
	case n/10 == 4: // lluvia escasa
		e.fino = CieloLlovizna
	case n/10 == 5, n/10 == 6: // la 6, con lluvia escasa
		e.fino = CieloTormenta
	case n == 83:
		e.fino = CieloCalima
	case n/10 == 8: // niebla y bruma
		e.fino = CieloNiebla
	}
	return e, true
}

// rato es algo que vale de una hora a otra del día.
type rato[T any] struct {
	de, a int
	v     T
}

func ratos[T any](vs []valor, leer func(valor) (T, bool)) (rs []rato[T]) {
	for _, v := range vs {
		de, a, ok := v.horas()
		if x, hay := leer(v); ok && hay {
			rs = append(rs, rato[T]{de, a, x})
		}
	}
	return rs
}

type diaAEMET struct {
	dia          int // desde 1970
	max, min     float64
	humedad      float64        // la media de su máxima y su mínima; -1 si no la da
	cielo        []rato[estado] // en hora UTC, y los otros dos
	prob, viento []rato[float64]
}

// boletin es lo que dicen las dos hojas. Se guarda sin componer porque lo que se enseña depende de
// la hora que sea. Las horas van contadas desde 1970 en la de allí, de 24 en 24 cada día, que es
// como las da AEMET.
type boletin struct {
	enlace                      string // su página
	elaborado                   time.Time
	zona                        *time.Location
	dias                        []diaAEMET
	cielo                       map[int]estado
	grados, humedad, agua, prob map[int]float64
}

func diaDe(fecha string) (int, error) {
	t, err := time.Parse(time.DateOnly, fecha)
	return int(t.Unix() / 86400), err
}

func texto(v valor) (float64, bool)     { return numero(v.Texto) }
func velocidad(v valor) (float64, bool) { return numero(v.Viento) }

func leerBoletin(dias, horas *hoja, zona *time.Location) (*boletin, error) {
	b := &boletin{zona: zona, cielo: map[int]estado{}, grados: map[int]float64{}, humedad: map[int]float64{},
		agua: map[int]float64{}, prob: map[int]float64{}}
	var err error
	// No lo dice, pero es la hora UTC: las hojas se publican en ese minuto.
	if b.elaborado, err = time.Parse("2006-01-02T15:04:05", strings.TrimSpace(dias.Elaborado)); err != nil {
		return nil, fmt.Errorf("no se entiende cuándo se elaboró: %w", err)
	}
	if e := strings.TrimSpace(dias.Enlace); strings.HasPrefix(e, "https://www.aemet.es/") {
		b.enlace = e
	}
	for _, d := range dias.Dias {
		n, err := diaDe(d.Fecha)
		if err != nil {
			return nil, err
		}
		x := diaAEMET{dia: n, humedad: -1, cielo: ratos(d.Cielo, valor.cielo), prob: ratos(d.Prob, texto), viento: ratos(d.Viento, velocidad)}
		var a, c bool
		for _, v := range d.Grados {
			x.max, a = numero(v.Max)
			x.min, c = numero(v.Min)
		}
		// La semana llega hasta el primer día al que le falte la temperatura o el cielo: lo demás se
		// puede no saber, eso no.
		if entero := a && c && len(x.cielo) > 0; len(b.dias) == 0 && !entero {
			continue // el de hoy, cuando ya se acaba
		} else if !entero || len(b.dias) == topeDias || len(b.dias) > 0 && n != b.dias[len(b.dias)-1].dia+1 {
			break
		}
		for _, v := range d.Humedad {
			if hi, ok := numero(v.Max); ok {
				if lo, ok := numero(v.Min); ok {
					x.humedad = (hi + lo) / 2
				}
			}
		}
		b.dias = append(b.dias, x)
	}
	for _, d := range horas.Dias {
		n, err := diaDe(d.Fecha)
		if err != nil {
			return nil, err
		}
		apuntar(b.cielo, n, ratos(d.Cielo, valor.cielo))
		apuntar(b.grados, n, ratos(d.Grados, texto))
		apuntar(b.humedad, n, ratos(d.Humedad, texto))
		apuntar(b.agua, n, ratos(d.Agua, texto))
		apuntar(b.prob, n, ratos(d.Prob, texto))
	}
	if len(b.dias) == 0 || len(b.cielo) == 0 || len(b.grados) == 0 || len(b.humedad) == 0 {
		return nil, errors.New("la previsión viene vacía")
	}
	return b, nil
}

func apuntar[T any](m map[int]T, dia int, rs []rato[T]) {
	for _, r := range rs {
		for h := r.de; h < r.a; h++ {
			m[dia*24+h] = r.v
		}
	}
}

func (s *Servicio) bajar(ctx context.Context, l Lugar) (*boletin, error) {
	var dias, horas hoja
	errs := make(chan error, 2)
	pedir := func(ruta string, h *hoja) { errs <- s.pedir(ctx, s.origen+ruta+l.Codigo+".xml", h) }
	go pedir("municipios/localidad_", &dias)
	go pedir("municipios_h/localidad_h_", &horas)
	err, err2 := <-errs, <-errs
	if err == nil {
		err = err2
	}
	var b *boletin
	if err == nil {
		b, err = leerBoletin(&dias, &horas, zonaDe(l.Codigo))
	}
	if err != nil {
		return nil, fmt.Errorf("tiempo: AEMET, %s: %w", l.Nombre, err)
	}
	return b, nil
}

func (s *Servicio) pedir(ctx context.Context, url string, h *hoja) error {
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, url, nil)
	if err != nil {
		return err
	}
	req.Header.Set("User-Agent", "cliente-del-tiempo/1.0")
	resp, err := s.cliente.Do(req)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return errors.New(resp.Status)
	}
	d := xml.NewDecoder(io.LimitReader(resp.Body, topeHoja))
	// Vienen en ISO-8859-15. En los primeros 256 cada octeto es su letra, menos ocho que aquí no
	// importan: el euro y alguna del francés.
	d.CharsetReader = func(_ string, r io.Reader) (io.Reader, error) {
		b, err := io.ReadAll(r)
		letras := make([]rune, len(b))
		for i, c := range b {
			letras[i] = rune(c)
		}
		return strings.NewReader(string(letras)), err
	}
	return d.Decode(h)
}
