// Package tiempo baja el clima del lugar elegido (lugar.go) y lo guarda para que
// el aparato y el panel lo enseñen.
//
// Por qué vive en la Pi y no en el aparato: el Xteink solo habla con la Pi.
// No tiene DNS propio, ni certificados, ni sitio donde guardar una clave de
// una API de terceros, y meterle un segundo interlocutor sería darle una
// segunda forma de fallar sin red. Así que el clima lo baja el servidor y
// baja al aparato como contenido, igual que todo lo demás.
//
// Tres decisiones que el diseño de la pantalla de inicio ya exigía:
//
//  1. **Se guarda la hora de la MEDICIÓN, no la de la descarga.** La pantalla
//     tiene que poder decir «hace 6 h», y sin la hora de medida esa regla no
//     se puede cumplir: solo se sabría cuándo se preguntó, no de cuándo es el
//     dato.
//  2. **La condición es un conjunto CERRADO.** El aparato tiene unos dibujos
//     y no puede inventarse otro en caliente. Los 29 códigos WMO del origen se
//     reducen aquí, en un sitio, y no en cada renderizador: a tres para el
//     parte de siempre, y a nueve en prevision.go.
//  3. **Un fallo de red no borra lo que había.** Un clima viejo con su edad a
//     la vista es más útil que un hueco, y la pantalla ya sabe decir la edad.
package tiempo

import (
	"context"
	"encoding/json"
	"errors"
	"fmt"
	"log"
	"net/http"
	"sync"
	"time"
)

// Cada cuánto se vuelve a preguntar. El clima de verdad no cambia más rápido,
// y el aparato sincroniza como mucho cada dos minutos: pedirlo más a menudo
// solo gastaría la cuota del origen.
const Frescura = 30 * time.Minute

// Cuánto se espera al origen. Corto a propósito: si la Pi tarda, el panel se
// queda esperando a pintar la página, y una página lenta es peor que un clima viejo.
const Espera = 6 * time.Second

// Las tres condiciones que el aparato sabe dibujar. El nombre es el que se
// enseña; el icono es el que pinta cada renderizador.
const (
	Sol    = "sol"
	Nube   = "nube"
	Lluvia = "lluvia"
)

// Dato es lo que ven el aparato y el panel.
type Dato struct {
	Grados    int    `json:"grados"`
	Condicion string `json:"condicion"` // «Despejado», «Nublado», «Lluvia»
	Humedad   int    `json:"humedad"`   // %, el segundo dato que enseña la portada
	Icono     string `json:"icono"`     // sol | nube | lluvia
	Ciudad    string `json:"ciudad"`
	MedidoEn  int64  `json:"medido_en"` // unix, UTC, de la MEDIDA
	Cielo     byte   `json:"-"`         // el de ahora, en la tabla fina de prevision.go
	// La semana, o nil si el origen no la trajo entera. Un fallo aquí no se lleva por
	// delante la medida, que es la que enseña la portada.
	Prevision *Prevision `json:"-"`
	Lugar     Lugar      `json:"-"` // de dónde es
}

// Edad del dato en el momento `ahora`.
func (d Dato) Edad(ahora time.Time) time.Duration {
	return ahora.Sub(time.Unix(d.MedidoEn, 0))
}

// ErrSinDato es lo que sale cuando nunca se ha podido bajar nada. No es lo
// mismo que un dato viejo, y por eso tiene su propio error: la pantalla de
// inicio enseña un clima viejo con su edad, pero con esto no enseña clima.
var ErrSinDato = errors.New("tiempo: todavía no hay ninguna medida")

// Servicio guarda la última medida buena y sabe cuándo toca pedir otra.
type Servicio struct {
	cliente  *http.Client
	origen   string
	buscador string
	ahora    func() time.Time
	memoria  Memoria
	cambio   chan struct{}

	mu       sync.Mutex
	lugar    Lugar
	ultimo   Dato
	hayDato  bool
	pedidoEn time.Time
}

// Nuevo servicio contra Open-Meteo.
//
// Open-Meteo y no otro por dos motivos que importan en esta máquina: no pide
// clave —no hay un secreto más que guardar, rotar y perder—, y su licencia
// permite el uso no comercial sin registro. Si algún día hace falta cambiar
// de origen, lo único que hay que reescribir es `leer`.
//
// Sin memoria, el lugar es el de fábrica y no se recuerda si se cambia.
func Nuevo(m Memoria) *Servicio {
	s := &Servicio{
		cliente:  &http.Client{Timeout: Espera},
		origen:   "https://api.open-meteo.com/v1/forecast",
		buscador: "https://geocoding-api.open-meteo.com/v1/search",
		ahora:    time.Now, memoria: m, cambio: make(chan struct{}, 1), lugar: DeFabrica,
	}
	if m == nil {
		return s
	}
	v, err := m.Apunte(claveLugar)
	if err != nil {
		log.Printf("tiempo: no se ha podido leer el lugar, sigue %s: %v", DeFabrica.Nombre, err)
	} else if v != "" {
		var l Lugar
		if err := json.Unmarshal([]byte(v), &l); err == nil {
			if l, err = l.arreglar(); err == nil {
				s.lugar = l
			}
		}
	}
	return s
}

func (s *Servicio) direccion(l Lugar) string {
	return fmt.Sprintf(
		"%s?latitude=%.2f&longitude=%.2f"+
			"&current=temperature_2m,relative_humidity_2m,weather_code"+
			"&hourly=temperature_2m,relative_humidity_2m,precipitation_probability,weather_code"+
			"&daily=weather_code,temperature_2m_max,temperature_2m_min,precipitation_probability_max,"+
			"precipitation_sum,wind_speed_10m_max,sunrise,sunset"+
			// Un día más de los que se enseñan: así un aparato que sincronizó ayer
			// sigue teniendo una semana entera. Y la hora, la de ese sitio.
			"&forecast_days=8&timezone=auto", s.origen, l.Lat, l.Lon)
}

// Actual devuelve la última medida, pidiendo otra si la que hay ya no es
// fresca. Si el origen falla y hay una medida vieja, devuelve la vieja: un
// clima de hace seis horas con su edad escrita es más útil que un hueco.
func (s *Servicio) Actual(ctx context.Context) (Dato, error) {
	for {
		s.mu.Lock()
		dato, hay, pedido, lugar := s.ultimo, s.hayDato, s.pedidoEn, s.lugar
		s.mu.Unlock()

		if hay && s.ahora().Sub(pedido) < Frescura {
			return dato, nil
		}

		nuevo, err := s.leer(ctx, lugar)

		s.mu.Lock()
		if s.lugar != lugar {
			s.mu.Unlock()
			continue // han cambiado de lugar mientras llegaba
		}
		if err == nil {
			s.ultimo, s.hayDato, s.pedidoEn = nuevo, true, s.ahora()
		}
		s.mu.Unlock()
		if err != nil && hay {
			return dato, nil
		}
		return nuevo, err
	}
}

type respuesta struct {
	// Las horas llegan en la del lugar: los días de la previsión van de medianoche a
	// medianoche de allí, no de Greenwich.
	Desfase int         `json:"utc_offset_seconds"`
	Daily   respDiaria  `json:"daily"`
	Hourly  respHoraria `json:"hourly"`
	Current struct {
		Time        string  `json:"time"`
		Temperature float64 `json:"temperature_2m"`
		Humidity    float64 `json:"relative_humidity_2m"`
		Code        int     `json:"weather_code"`
	} `json:"current"`
}

func (s *Servicio) leer(ctx context.Context, lugar Lugar) (Dato, error) {
	var r respuesta
	if err := s.pedir(ctx, s.direccion(lugar), &r); err != nil {
		return Dato{}, err
	}

	medido, err := time.Parse("2006-01-02T15:04", r.Current.Time)
	if err != nil {
		return Dato{}, fmt.Errorf("tiempo: hora de medida ilegible %q: %w", r.Current.Time, err)
	}

	prev, err := componer(r.Daily, r.Hourly, r.Desfase, lugar.Nombre)
	if err != nil {
		log.Print(err)
	}
	icono, nombre := Clasificar(r.Current.Code)
	return Dato{
		Grados:    redondear(r.Current.Temperature),
		Condicion: nombre,
		Humedad:   redondear(r.Current.Humidity),
		Icono:     icono,
		Ciudad:    lugar.Nombre,
		Lugar:     lugar,
		MedidoEn:  medido.Unix() - int64(r.Desfase),
		Cielo:     Fino(r.Current.Code),
		Prevision: prev,
	}, nil
}

// redondear al entero más cercano, también en negativo: -3,5 °C es -4, no -3.
func redondear(v float64) int {
	if v < 0 {
		return -int(-v + 0.5)
	}
	return int(v + 0.5)
}

// Clasificar reduce un código WMO a uno de los tres dibujos que el aparato
// tiene. La tabla está aquí y en ningún otro sitio: si el día de mañana se
// dibuja un cuarto icono, este es el único fichero que cambia.
//
// El criterio del reparto es qué le cambia el día a quien lo lee: si cae agua
// —llovizna, lluvia, nieve, chubascos, tormenta— es lluvia; si el cielo está
// tapado o hay niebla, es nube; y despejado o poco nuboso, sol.
func Clasificar(codigo int) (icono, nombre string) {
	switch {
	case codigo == 0:
		return Sol, "Despejado"
	case codigo == 1:
		return Sol, "Poco nuboso"
	case codigo == 2:
		return Nube, "Intervalos"
	case codigo == 3:
		return Nube, "Nublado"
	case codigo == 45 || codigo == 48:
		return Nube, "Niebla"
	case codigo >= 51 && codigo <= 57:
		return Lluvia, "Llovizna"
	case codigo >= 61 && codigo <= 67:
		return Lluvia, "Lluvia"
	case codigo >= 71 && codigo <= 77:
		return Lluvia, "Nieve"
	case codigo >= 80 && codigo <= 82:
		return Lluvia, "Chubascos"
	case codigo == 85 || codigo == 86:
		return Lluvia, "Nieve"
	case codigo >= 95:
		return Lluvia, "Tormenta"
	}
	// Un código que no está en la tabla NO se inventa como sol: se trata como
	// cielo tapado, que es el dibujo que menos afirma de los tres.
	return Nube, "Nublado"
}
