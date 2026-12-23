package consola

import (
	"fmt"
	"net/http"
	"time"
)

const (
	latido    = 25 * time.Second // que Funnel no la dé por muerta
	vidaCanal = 5 * time.Minute  // y a volver a pasar por la puerta: la sesión puede haber acabado
)

// escuchar deja la conexión abierta y dice por dónde va la cuenta de cambios cada vez que
// se mueve. Nunca lleva datos: la página pide lo suyo por donde siempre.
func (c *Consola) escuchar(w http.ResponseWriter, r *http.Request) {
	rc := http.NewResponseController(w)
	w.Header().Set("Content-Type", "text/event-stream")
	w.Header().Set("Cache-Control", "no-store")
	w.Header().Set("X-Accel-Buffering", "no")
	// Los plazos del servidor son para una página: el de leer, además, corta la petición.
	_ = rc.SetReadDeadline(time.Time{})
	manda := func(s string) bool {
		_ = rc.SetWriteDeadline(time.Now().Add(2 * latido))
		_, err := w.Write([]byte(s))
		return err == nil && rc.Flush() == nil
	}
	fin, tic := time.NewTimer(vidaCanal), time.NewTicker(latido)
	defer fin.Stop()
	defer tic.Stop()
	if !manda("retry: 2000\n") {
		return
	}
	for {
		marca, otro, sigue := c.cfg.Cambios.Va()
		if !sigue || !manda(fmt.Sprintf("data: %s\n\n", marca)) {
			return
		}
		for espera := true; espera; {
			select {
			case <-otro:
				espera = false
			case <-tic.C:
				if !manda(":\n\n") {
					return
				}
			case <-fin.C:
				return
			case <-r.Context().Done():
				return
			}
		}
	}
}
