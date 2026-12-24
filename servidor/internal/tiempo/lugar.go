package tiempo

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"math"
	"net/http"
	"net/url"
	"strings"
	"unicode/utf8"
)

// --- De qué sitio -----------------------------------------------------------------
//
// Se cambia en el panel o por la API de los agentes, y vale desde ese momento: lo que hubiera
// guardado era de otro sitio, y se tira.

// Lugar es de dónde se pide el tiempo.
type Lugar struct {
	Nombre string  `json:"nombre"`
	Region string  `json:"region,omitempty"` // «Andalucía, España», para no confundir dos con el mismo nombre
	Lat    float64 `json:"latitud"`
	Lon    float64 `json:"longitud"`
}

// DeFabrica es el que vale mientras nadie elija otro.
var DeFabrica = Lugar{Nombre: "Granada", Region: "Andalucía, España", Lat: 37.18, Lon: -3.6}

// ErrLugar es que lo pedido no es un sitio. Su texto se puede enseñar.
var ErrLugar = errors.New("ese lugar no vale")

// EnElAparato es lo que ocupa el nombre en el aparato, en octetos: ciudad[24] en
// firmware/nucleo/clima.h.
const EnElAparato = 23

const maxNombre = 60

// arreglar lo deja como se guarda. Dos decimales son un kilómetro, menos de lo que distingue
// la previsión, y así a Open-Meteo no se le dice en qué calle.
func (l Lugar) arreglar() (Lugar, error) {
	l.Nombre, l.Region = strings.Join(strings.Fields(l.Nombre), " "), strings.Join(strings.Fields(l.Region), " ")
	switch {
	case l.Nombre == "":
		return l, fmt.Errorf("%w: le falta el nombre", ErrLugar)
	case !utf8.ValidString(l.Nombre+l.Region) || utf8.RuneCountInString(l.Nombre) > maxNombre || utf8.RuneCountInString(l.Region) > 2*maxNombre:
		return l, fmt.Errorf("%w: el nombre es demasiado largo", ErrLugar)
	case !(math.Abs(l.Lat) <= 90) || !(math.Abs(l.Lon) <= 180): // así tampoco pasa un NaN
		return l, fmt.Errorf("%w: la latitud va de -90 a 90 y la longitud de -180 a 180", ErrLugar)
	}
	l.Lat, l.Lon = math.Round(l.Lat*100)/100, math.Round(l.Lon*100)/100
	return l, nil
}

// corto es el nombre como cabe en el aparato.
func corto(s string) string {
	if len(s) <= EnElAparato {
		return s
	}
	s = s[:EnElAparato-len("…")]
	for !utf8.ValidString(s) {
		s = s[:len(s)-1]
	}
	return strings.TrimRight(s, " ,-") + "…"
}

// Memoria es dónde se apunta el lugar: *store.DB.
type Memoria interface {
	Apunte(clave string) (string, error)
	Apuntar(clave, valor string) error
}

const claveLugar = "lugar_del_tiempo"

// Lugar es el que hay puesto.
func (s *Servicio) Lugar() Lugar {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.lugar
}

// Poner cambia de lugar y lo recuerda.
func (s *Servicio) Poner(l Lugar) (Lugar, error) {
	l, err := l.arreglar()
	if err != nil {
		return l, err
	}
	b, err := json.Marshal(l)
	if err != nil {
		return l, err
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.memoria != nil {
		if err := s.memoria.Apuntar(claveLugar, string(b)); err != nil {
			return l, err
		}
	}
	if l != s.lugar {
		s.lugar, s.hayDato = l, false
		select {
		case s.cambio <- struct{}{}:
		default: // ya hay un aviso esperando
		}
	}
	return l, nil
}

// Cambio avisa de que se ha cambiado de lugar, para publicarlo sin esperar.
func (s *Servicio) Cambio() <-chan struct{} { return s.cambio }

// Buscar da los sitios que se llaman así, los más conocidos primero. Sin ninguno no es un error.
func (s *Servicio) Buscar(ctx context.Context, nombre string) ([]Lugar, error) {
	nombre = strings.TrimSpace(nombre)
	if utf8.RuneCountInString(nombre) < 2 || utf8.RuneCountInString(nombre) > maxNombre {
		return nil, nil
	}
	var r struct {
		Results []struct {
			Name    string  `json:"name"`
			Lat     float64 `json:"latitude"`
			Lon     float64 `json:"longitude"`
			Country string  `json:"country"`
			Admin1  string  `json:"admin1"`
			Admin2  string  `json:"admin2"`
		} `json:"results"`
	}
	q := url.Values{"name": {nombre}, "count": {"8"}, "language": {"es"}, "format": {"json"}}
	if err := s.pedir(ctx, s.buscador+"?"+q.Encode(), &r); err != nil {
		return nil, err
	}
	var out []Lugar
	for _, x := range r.Results {
		var region []string
		for _, p := range []string{x.Admin2, x.Admin1, x.Country} {
			if p != "" && p != x.Name && (len(region) == 0 || region[len(region)-1] != p) {
				region = append(region, p)
			}
		}
		if l, err := (Lugar{Nombre: x.Name, Region: strings.Join(region, ", "), Lat: x.Lat, Lon: x.Lon}).arreglar(); err == nil {
			out = append(out, l)
		}
	}
	return out, nil
}

// pedir baja un JSON de Open-Meteo.
func (s *Servicio) pedir(ctx context.Context, dir string, en any) error {
	req, err := http.NewRequestWithContext(ctx, http.MethodGet, dir, nil)
	if err != nil {
		return err
	}
	// Un agente genérico: no hay motivo para que un tercero sepa de quién es la Pi.
	req.Header.Set("User-Agent", "nitr0S/1.0")
	resp, err := s.cliente.Do(req)
	if err != nil {
		return err
	}
	defer resp.Body.Close()
	if resp.StatusCode != http.StatusOK {
		return fmt.Errorf("tiempo: el origen respondió %d", resp.StatusCode)
	}
	// Tope de lectura: un origen que se vuelva loco no se lleva por delante la memoria de
	// una Raspberry Pi.
	b, err := io.ReadAll(io.LimitReader(resp.Body, 64<<10))
	if err != nil {
		return err
	}
	if err := json.Unmarshal(b, en); err != nil {
		return fmt.Errorf("tiempo: respuesta ilegible: %w", err)
	}
	return nil
}
