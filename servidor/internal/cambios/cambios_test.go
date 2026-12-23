package cambios

import (
	"net/http"
	"net/http/httptest"
	"testing"
)

func TestLaCuentaSeMueveYSuelta(t *testing.T) {
	a := Nuevo()
	uno, otro, sigue := a.Va()
	if !sigue {
		t.Fatal("nace cerrado")
	}
	select {
	case <-otro:
		t.Fatal("avisa sin que cambie nada")
	default:
	}
	a.Toca()
	<-otro
	dos, otro, _ := a.Va()
	if uno == dos {
		t.Error("la marca no cambia")
	}
	a.Cerrar()
	a.Cerrar()
	a.Toca()
	<-otro
	if _, _, sigue := a.Va(); sigue {
		t.Error("cerrado y sigue")
	}
	if b, _, _ := Nuevo().Va(); b == uno {
		t.Error("dos arranques con la misma marca")
	}
}

// Avisa lo que escribe el aparato o un agente, y solo si ha entrado.
func TestVigila(t *testing.T) {
	a := Nuevo()
	h := a.Vigila(http.HandlerFunc(func(w http.ResponseWriter, r *http.Request) {
		if r.URL.Query().Has("mal") {
			w.WriteHeader(http.StatusUnauthorized)
		}
		_, _ = w.Write([]byte("x"))
	}))
	for _, c := range []struct {
		metodo, ruta string
		avisa        bool
	}{
		{"POST", "/v1/sync/ops", true}, {"POST", "/v1/sync/events", true}, {"DELETE", "/v1/agente/x", true},
		{"POST", "/v1/sync/ops?mal", false}, {"GET", "/v1/content", false}, {"POST", "/login", false},
	} {
		antes, _, _ := a.Va()
		h.ServeHTTP(httptest.NewRecorder(), httptest.NewRequest(c.metodo, c.ruta, nil))
		if ahora, _, _ := a.Va(); (ahora != antes) != c.avisa {
			t.Errorf("%s %s: avisa %t", c.metodo, c.ruta, ahora != antes)
		}
	}
}
