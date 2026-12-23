package consola

import (
	"fmt"
	"net/http/httptest"
	"testing"
	"time"
)

func TestDeDondeViene(t *testing.T) {
	for _, c := range []struct {
		remoto, xff, login string
		quiere             visita
	}{
		{"127.0.0.1:5", "203.0.113.7", "", visita{"203.0.113.7", true}},
		{"127.0.0.1:5", "100.101.1.2", "alguien", visita{"100.101.1.2", false}},
		{"127.0.0.1:5", "2001:db8:1:2:3::9", "", visita{"2001:db8:1:2::/64", true}},
		{"127.0.0.1:5", "", "", visita{"127.0.0.1", false}},
		// En la red de casa no se cree lo que diga la cabecera.
		{"192.168.0.9:5", "203.0.113.7", "alguien", visita{"192.168.0.9", false}},
	} {
		r := httptest.NewRequest("POST", "/login", nil)
		r.RemoteAddr = c.remoto
		if c.xff != "" {
			r.Header.Set("X-Forwarded-For", c.xff)
		}
		if c.login != "" {
			r.Header.Set("Tailscale-User-Login", c.login)
		}
		if v := deDonde(r); v != c.quiere {
			t.Errorf("%+v da %+v", c, v)
		}
	}
}

// Muchas direcciones a la vez tampoco: hay un tope para todo internet. Quien está en casa
// o en la tailnet no lo nota.
func TestElTopeDeInternetNoCierraLaCasa(t *testing.T) {
	f, ya := nuevoFreno(), time.Unix(1_000_000, 0)
	for i := 0; i < fallosDeFuera; i++ {
		f.fallo(visita{fmt.Sprintf("198.51.100.%d", i), true}, ya)
	}
	nueva, casa := visita{"203.0.113.1", true}, visita{"192.168.0.9", false}
	if f.espera(nueva, ya) <= 0 {
		t.Error("internet tenía que estar cerrado")
	}
	if f.espera(casa, ya) != 0 {
		t.Error("la casa no")
	}
	if e := f.espera(nueva, ya.Add(ventanaFuera)); e != 0 {
		t.Errorf("pasada la hora se abre: faltan %v", e)
	}
	for i := 0; i < fallosPorSitio; i++ {
		f.fallo(casa, ya)
	}
	if f.espera(casa, ya) <= 0 {
		t.Error("desde casa también hay tope por dirección")
	}
	f.acierto(casa)
	if f.espera(casa, ya) != 0 {
		t.Error("acertar lo pone a cero")
	}
}
