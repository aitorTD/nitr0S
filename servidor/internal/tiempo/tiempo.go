// Package tiempo baja de AEMET el clima del municipio elegido (lugar.go) y lo guarda para
// que el aparato y el panel lo enseñen.
//
// Por qué vive en la Pi y no en el aparato: el Xteink solo habla con la Pi.
// No tiene DNS propio ni certificados, y meterle un segundo interlocutor sería darle una
// segunda forma de fallar sin red. Así que el clima lo baja el servidor y
// baja al aparato como contenido, igual que todo lo demás.
//
// Tres decisiones que el diseño de la pantalla de inicio ya exigía:
//
//  1. **Se guarda la hora de la que es el dato, no la de la descarga.** La pantalla
//     tiene que poder decir «hace 6 h», y sin ella solo se sabría cuándo se preguntó.
//  2. **La condición es un conjunto CERRADO.** El aparato tiene unos dibujos
//     y no puede inventarse otro en caliente. Los códigos de AEMET se
//     reducen aquí, en un sitio, y no en cada renderizador: a los de prevision.go y, de
//     esos, a tres para el parte de siempre.
//  3. **Un fallo de red no borra lo que había.** Un clima viejo con su edad a
//     la vista es más útil que un hueco, y la pantalla ya sabe decir la edad.
package tiempo

import (
	"context"
	"log"
	"net/http"
	"sync"
	"time"
)

// Cada cuánto se vuelve a preguntar. AEMET rehace la previsión unas pocas veces al día.
const Frescura = time.Hour

// Y si no ha contestado, cuánto se tarda en insistir. Mientras, vale lo que hubiera; si no hay
// nada, se insiste al minuto.
const Reintento = 5 * time.Minute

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
	Condicion string `json:"condicion"` // como lo dice AEMET: «Nuboso con lluvia escasa»
	Humedad   int    `json:"humedad"`   // %, el segundo dato que enseña la portada
	Icono     string `json:"icono"`     // sol | nube | lluvia
	Ciudad    string `json:"ciudad"`
	MedidoEn  int64  `json:"medido_en"`        // unix, UTC: la hora de la que es
	Elaborado int64  `json:"elaborado_en"`     // unix, UTC: cuándo hizo AEMET la previsión
	Enlace    string `json:"enlace,omitempty"` // su página en aemet.es
	Cielo     byte   `json:"-"`                // el de ahora, en la tabla fina de prevision.go
	// La semana, o nil si la que hay ya ha pasado entera.
	Prevision *Prevision `json:"-"`
	Lugar     Lugar      `json:"-"` // de dónde es
}

// Servicio guarda la última previsión buena y sabe cuándo toca pedir otra.
type Servicio struct {
	cliente *http.Client
	origen  string
	ahora   func() time.Time
	memoria Memoria
	cambio  chan struct{}

	mu      sync.Mutex
	lugar   Lugar
	boletin *boletin  // de ese lugar; nil si no ha llegado ninguno
	fallo   error     // por qué
	toca    time.Time // cuándo se vuelve a pedir
}

var time0 time.Time

// Nuevo servicio. Sin memoria, el lugar es el de fábrica y no se recuerda si se cambia.
func Nuevo(m Memoria) *Servicio {
	s := &Servicio{cliente: &http.Client{Timeout: Espera}, origen: origenAEMET, ahora: time.Now, memoria: m,
		cambio: make(chan struct{}, 1), lugar: DeFabrica}
	if m == nil {
		return s
	}
	v, err := m.Apunte(claveLugar)
	if err == nil && v != "" {
		var l Lugar
		if l, err = apuntado(v); err == nil {
			s.lugar = l
		}
	}
	if err != nil {
		log.Printf("tiempo: el lugar guardado no vale, se queda %s: %v", s.lugar.Nombre, err)
	}
	return s
}

// Actual devuelve el tiempo que hace, pidiendo la previsión otra vez si la que hay ya no es
// fresca. Si AEMET falla vale la que hubiera: un clima de hace seis horas con su edad
// escrita es más útil que un hueco.
func (s *Servicio) Actual(ctx context.Context) (Dato, error) {
	for {
		s.mu.Lock()
		lugar, b, fallo, toca := s.lugar, s.boletin, s.fallo, s.toca
		s.mu.Unlock()
		if s.ahora().Before(toca) {
			if b == nil {
				return Dato{}, fallo
			}
			return b.dato(lugar, s.ahora()), nil
		}

		nuevo, err := s.bajar(ctx, lugar)
		if ctx.Err() != nil {
			return Dato{}, ctx.Err() // se ha ido quien preguntaba: no dice nada de AEMET
		}
		s.mu.Lock()
		if s.lugar.Codigo == lugar.Codigo { // si no, han cambiado mientras llegaba
			if err == nil {
				s.boletin, s.fallo, s.toca = nuevo, nil, s.ahora().Add(Frescura)
			} else if b != nil {
				s.fallo, s.toca = err, s.ahora().Add(Reintento)
				log.Print(err) // que si no, no se entera nadie
			} else {
				s.fallo, s.toca = err, s.ahora().Add(time.Minute)
			}
		}
		s.mu.Unlock()
	}
}

// icono es el cielo fino reducido a los tres dibujos de siempre. El criterio es qué le cambia el día
// a quien lo lee: si cae agua es lluvia; si está tapado o hay niebla, nube.
func icono(fino byte) string {
	switch {
	case fino <= CieloIntervalos:
		return Sol
	case cae(fino):
		return Lluvia
	}
	return Nube
}
