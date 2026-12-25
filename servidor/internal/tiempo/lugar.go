package tiempo

import (
	"encoding/json"
	"errors"
	"fmt"
	"strings"
	"unicode/utf8"
)

// --- De qué sitio -----------------------------------------------------------------
//
// Se cambia en el panel o por la API de los agentes, y vale desde ese momento: lo que hubiera
// guardado era de otro sitio, y se tira.

// Lugar es el municipio del que es el tiempo.
type Lugar struct {
	Codigo string  `json:"codigo"` // el del INE, que es por el que lo conoce AEMET
	Nombre string  `json:"nombre"`
	Region string  `json:"region,omitempty"` // la provincia o, de una capital, la comunidad
	Lat    float64 `json:"latitud"`
	Lon    float64 `json:"longitud"`
	// Sigue es que lo ha puesto la ubicación de un teléfono o un ordenador, que lo cambiará cuando
	// se mueva. Elegir uno a mano lo quita.
	Sigue bool `json:"sigue,omitempty"`
}

// DeFabrica es el que vale mientras nadie elija otro.
var DeFabrica = Lugar{Codigo: "18087", Nombre: "Granada", Region: "Andalucía", Lat: 37.175, Lon: -3.6}

// ErrLugar es que lo pedido no es un sitio. Su texto se puede enseñar.
var ErrLugar = errors.New("ese lugar no vale")

// EnElAparato es lo que ocupa el nombre en el aparato, en octetos: ciudad[24] en
// firmware/nucleo/clima.h.
const EnElAparato = 23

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

// apuntado es el lugar que se guardó. Hasta la 0.9.34 era un punto del mapa con el nombre que le
// daba Open-Meteo: vale el municipio que se llame así allí mismo o, si no, el más cercano.
func apuntado(v string) (Lugar, error) {
	var l Lugar
	if err := json.Unmarshal([]byte(v), &l); err != nil {
		return l, err
	}
	if m, ok := porCodigo(l.Codigo); ok {
		m.Sigue = l.Sigue
		return m, nil
	}
	for _, m := range Buscar(l.Nombre) {
		if distancia(l.Lat, l.Lon, m.Lat, m.Lon) < 15 {
			return m.Lugar, nil
		}
	}
	return Cercano(l.Lat, l.Lon)
}

// Lugar es el que hay puesto.
func (s *Servicio) Lugar() Lugar {
	s.mu.Lock()
	defer s.mu.Unlock()
	return s.lugar
}

// Poner cambia de lugar, por su código, y lo recuerda.
func (s *Servicio) Poner(codigo string, sigue bool) (Lugar, error) {
	l, ok := porCodigo(codigo)
	if !ok {
		return l, fmt.Errorf("%w: no hay ningún municipio con el código «%s»", ErrLugar, codigo)
	}
	l.Sigue = sigue
	b, err := json.Marshal(l)
	if err != nil {
		return l, err
	}
	s.mu.Lock()
	defer s.mu.Unlock()
	if s.memoria != nil && l != s.lugar {
		if err := s.memoria.Apuntar(claveLugar, string(b)); err != nil {
			return l, err
		}
	}
	otro := l.Codigo != s.lugar.Codigo
	s.lugar = l
	if otro {
		s.boletin, s.fallo, s.toca = nil, nil, time0
		select {
		case s.cambio <- struct{}{}:
		default: // ya hay un aviso esperando
		}
	}
	return l, nil
}

// Cambio avisa de que se ha cambiado de lugar, para publicarlo sin esperar.
func (s *Servicio) Cambio() <-chan struct{} { return s.cambio }
