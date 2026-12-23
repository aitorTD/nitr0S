// Package cambios avisa de que algo ha cambiado en la Pi: el aparato ha sincronizado, un
// agente ha escrito o se ha guardado algo desde otra pestaña. No dice qué. Quien lo oye
// vuelve a pedir lo que tenga delante.
package cambios

import (
	"crypto/rand"
	"encoding/hex"
	"net/http"
	"strconv"
	"strings"
	"sync"
)

type Aviso struct {
	mu      sync.Mutex
	boot    string // para que no se compare con la cuenta de antes de reiniciar
	n       uint64
	otro    chan struct{} // se cierra con el cambio siguiente
	cerrado bool
}

func Nuevo() *Aviso {
	b := make([]byte, 4)
	_, _ = rand.Read(b)
	return &Aviso{boot: hex.EncodeToString(b), otro: make(chan struct{})}
}

// Va es por dónde va la cuenta, y un canal que se cierra cuando cambia. `sigue` es falso si
// el servidor está parando.
func (a *Aviso) Va() (marca string, otro <-chan struct{}, sigue bool) {
	a.mu.Lock()
	defer a.mu.Unlock()
	return a.boot + "." + strconv.FormatUint(a.n, 10), a.otro, !a.cerrado
}

func (a *Aviso) Toca() {
	a.mu.Lock()
	defer a.mu.Unlock()
	if a.cerrado {
		return
	}
	a.n++
	close(a.otro)
	a.otro = make(chan struct{})
}

// Cerrar suelta a los que esperan, para que el servidor pueda parar.
func (a *Aviso) Cerrar() {
	a.mu.Lock()
	defer a.mu.Unlock()
	if !a.cerrado {
		a.cerrado = true
		close(a.otro)
	}
}

// Vigila avisa de lo que entra por /v1: el aparato y los agentes. Solo si ha salido bien,
// que es también lo que deja fuera a quien no tiene permiso.
func (a *Aviso) Vigila(h http.Handler) http.Handler {
	return http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.Method == http.MethodGet || r.Method == http.MethodHead || !strings.HasPrefix(r.URL.Path, "/v1/") {
			h.ServeHTTP(w, r)
			return
		}
		m := &mirado{ResponseWriter: w, codigo: http.StatusOK}
		h.ServeHTTP(m, r)
		if m.codigo < 300 {
			a.Toca()
		}
	})
}

type mirado struct {
	http.ResponseWriter
	codigo int
}

func (m *mirado) WriteHeader(c int) {
	m.codigo = c
	m.ResponseWriter.WriteHeader(c)
}

func (m *mirado) Unwrap() http.ResponseWriter { return m.ResponseWriter }
