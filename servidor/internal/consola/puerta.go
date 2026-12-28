package consola

import (
	"net"
	"net/http"
	"net/netip"
	"net/url"
	"sync"
	"time"
)

// LA PUERTA. La consola se puede abrir a internet con Funnel, y entonces lo único que hay
// delante es una contraseña y, si se activa, un código. Aquí está lo que los sostiene:
// cuántas veces se puede probar, y que otra página no pueda mandar formularios en nombre de
// quien ha entrado.

const (
	fallosPorSitio = 5  // desde una misma dirección, cada ventanaSitio
	fallosDeFuera  = 40 // entre todos los que llegan de internet, cada ventanaFuera
	ventanaSitio   = 15 * time.Minute
	ventanaFuera   = time.Hour
	// Códigos mal con la contraseña bien, desde internet. Muchos menos: en cada intento valen
	// tres códigos de un millón, y quien llega hasta aquí ya sabe la contraseña.
	fallosDeCodigo = 10
	ventanaCodigo  = 24 * time.Hour
	esperaTurno    = 15 * time.Second
)

// visita es de dónde viene una petición.
type visita struct {
	Sitio string
	Fuera bool // de internet: ni de la red de casa ni de la tailnet
}

// deDonde lo saca de lo que pone Tailscale, que borra esas cabeceras si las trae el
// visitante. Solo se le cree a loopback, que es desde donde habla: en el 9443 cualquiera
// de la red puede escribir la cabecera que quiera.
func deDonde(r *http.Request) visita {
	host, _, err := net.SplitHostPort(r.RemoteAddr)
	if err != nil {
		host = r.RemoteAddr
	}
	ip, err := netip.ParseAddr(host)
	if err != nil {
		return visita{Sitio: host, Fuera: true}
	}
	xff := r.Header.Get("X-Forwarded-For")
	if !ip.IsLoopback() || xff == "" {
		return visita{Sitio: sitio(ip)}
	}
	v := visita{Sitio: xff, Fuera: r.Header.Get("Tailscale-User-Login") == ""}
	if ip, err := netip.ParseAddr(xff); err == nil {
		v.Sitio = sitio(ip)
	}
	return v
}

// porTailscale dice si la petición la trae Tailscale, que habla desde loopback.
func porTailscale(r *http.Request) bool {
	a, err := netip.ParseAddrPort(r.RemoteAddr)
	return err == nil && a.Addr().Unmap().IsLoopback()
}

// sitio junta las direcciones que da un mismo contrato: en IPv6 son un /64 entero.
func sitio(ip netip.Addr) string {
	ip = ip.Unmap().WithZone("")
	if ip.Is6() {
		if p, err := ip.Prefix(64); err == nil {
			return p.String()
		}
	}
	return ip.String()
}

type cuenta struct {
	n     int
	hasta time.Time // cuándo se olvida
}

// freno cuenta los fallos al entrar. En memoria: reiniciar el servidor lo perdona, y para
// reiniciarlo hay que estar dentro.
type freno struct {
	mu     sync.Mutex
	sitios map[string]cuenta
	fuera  cuenta
	codigo cuenta
	// Comprobar una contraseña le cuesta a la Pi más de un segundo, a propósito. De una en
	// una, y los de internet en su propia cola para que no hagan esperar a los de casa. Quien
	// cuelga sale de la cola.
	turnoCasa, turnoFuera chan struct{}
}

func nuevoFreno() *freno {
	return &freno{sitios: map[string]cuenta{},
		turnoCasa: make(chan struct{}, 1), turnoFuera: make(chan struct{}, 1)}
}

// turno espera a que toque. Falso si no ha llegado a tiempo.
func (f *freno) turno(r *http.Request, v visita) (soltar func(), ok bool) {
	c := f.turnoCasa
	if v.Fuera {
		c = f.turnoFuera
	}
	t := time.NewTimer(esperaTurno)
	defer t.Stop()
	select {
	case c <- struct{}{}:
		return func() { <-c }, true
	case <-t.C:
	case <-r.Context().Done():
	}
	return nil, false
}

// espera es cuánto le queda a esa visita para poder probar otra vez. Cero, que puede ya.
func (f *freno) espera(v visita, ahora time.Time) time.Duration {
	f.mu.Lock()
	defer f.mu.Unlock()
	var e time.Duration
	if c := f.sitios[v.Sitio]; c.n >= fallosPorSitio {
		e = c.hasta.Sub(ahora)
	}
	if v.Fuera && f.fuera.n >= fallosDeFuera {
		e = max(e, f.fuera.hasta.Sub(ahora))
	}
	return max(e, 0)
}

// esperaCodigo es lo mismo para quien ya ha acertado la contraseña.
func (f *freno) esperaCodigo(v visita, ahora time.Time) time.Duration {
	e := f.espera(v, ahora)
	f.mu.Lock()
	defer f.mu.Unlock()
	if v.Fuera && f.codigo.n >= fallosDeCodigo {
		e = max(e, f.codigo.hasta.Sub(ahora))
	}
	return e
}

func (f *freno) falloCodigo(v visita, ahora time.Time) {
	f.fallo(v, ahora)
	if !v.Fuera {
		return
	}
	f.mu.Lock()
	defer f.mu.Unlock()
	if !ahora.Before(f.codigo.hasta) {
		f.codigo = cuenta{hasta: ahora.Add(ventanaCodigo)}
	}
	f.codigo.n++
}

func (f *freno) fallo(v visita, ahora time.Time) {
	f.mu.Lock()
	defer f.mu.Unlock()
	for s, c := range f.sitios {
		if !ahora.Before(c.hasta) {
			delete(f.sitios, s)
		}
	}
	f.sitios[v.Sitio] = cuenta{f.sitios[v.Sitio].n + 1, ahora.Add(ventanaSitio)}
	if !v.Fuera {
		return
	}
	if !ahora.Before(f.fuera.hasta) {
		f.fuera = cuenta{hasta: ahora.Add(ventanaFuera)}
	}
	f.fuera.n++
}

func (f *freno) acierto(v visita) {
	f.mu.Lock()
	delete(f.sitios, v.Sitio)
	f.mu.Unlock()
}

// segura dice si el navegador ha llegado por HTTPS: directo, o a través de Tailscale.
func segura(r *http.Request) bool {
	return r.TLS != nil || r.Header.Get("X-Forwarded-Proto") == "https"
}

// deOtraPagina dice si un formulario lo ha mandado otro sitio web.
func deOtraPagina(r *http.Request) bool {
	if r.Method == http.MethodGet || r.Method == http.MethodHead {
		return false
	}
	switch r.Header.Get("Sec-Fetch-Site") {
	case "same-origin", "none":
		return false
	case "":
	default:
		return true
	}
	// Un navegador viejo no manda lo anterior; curl no manda ninguna de las dos.
	o := r.Header.Get("Origin")
	if o == "" {
		return false
	}
	u, err := url.Parse(o)
	return err != nil || u.Host == "" || (u.Host != r.Host && u.Host != r.Header.Get("X-Forwarded-Host"))
}

// puerta va delante de todas las páginas de la consola, la de entrar incluida.
func puerta(h http.HandlerFunc) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		k := w.Header()
		k.Set("X-Frame-Options", "DENY")
		k.Set("X-Content-Type-Options", "nosniff")
		k.Set("Referrer-Policy", "same-origin")
		k.Set("X-Robots-Tag", "noindex, nofollow")
		k.Set("Cross-Origin-Opener-Policy", "same-origin")
		k.Set("Cross-Origin-Resource-Policy", "same-origin")
		k.Set("Permissions-Policy", "geolocation=(self), camera=(), microphone=(), payment=(), usb=()")
		// Las páginas ponen la suya; lo demás —un error, un JSON— no carga nada.
		k.Set("Content-Security-Policy", "default-src 'none'; frame-ancestors 'none'")
		// Solo por Tailscale, que tiene un certificado de los de todos. En la red de casa va el
		// nuestro, y con esto un navegador que no lo conozca no dejaría ni entrar.
		if r.Header.Get("X-Forwarded-Proto") == "https" && porTailscale(r) {
			k.Set("Strict-Transport-Security", "max-age=31536000")
		}
		if deOtraPagina(r) {
			http.Error(w, "Ese formulario viene de otra página.", http.StatusForbidden)
			return
		}
		h(w, r)
	}
}
