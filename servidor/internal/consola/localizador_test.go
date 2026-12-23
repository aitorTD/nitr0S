package consola_test

import (
	"net/http"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func TestLocalizador(t *testing.T) {
	f := nuevo(t)
	sinSeguir := &http.Client{CheckRedirect: func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }}
	if resp, err := sinSeguir.Get(f.srv.URL + "/localizador"); err != nil || resp.StatusCode != http.StatusSeeOther {
		t.Fatalf("se ve sin entrar: %v %v", resp, err)
	}
	f.entrar()
	_, h := f.get("/localizador")
	debe(t, h, "Falta la cuenta de Apple", "</html>")

	ahora := time.Unix(1764300000, 0) // el reloj de nuevo()
	s := ahora.Unix()
	apunta := func(m store.Mirada, ps ...store.Posicion) {
		t.Helper()
		if err := f.db.ApuntarPosiciones(m, ps, ahora); err != nil {
			t.Fatal(err)
		}
	}
	apunta(store.Mirada{Mirado: s})
	_, h = f.get("/localizador")
	debe(t, h, "Ningún iPhone ha oído todavía")

	// Dos ratos en un sitio con otro lejos en medio: son tres, y del último vale la precisa.
	apunta(store.Mirada{Mirado: s},
		store.Posicion{T: s - 9000, Lat: 40.0001, Lon: -3, Metros: 30},
		store.Posicion{T: s - 6000, Lat: 40.5, Lon: -3, Metros: 30},
		store.Posicion{T: s - 3000, Lat: 40.0009, Lon: -3, Metros: 90},
		store.Posicion{T: s - 2000, Lat: 40.0002, Lon: -3, Metros: 12})
	_, h = f.get("/localizador")
	debe(t, h, "3 sitios", "Unos 12 m", "https://maps.apple.com/?ll=40.00020,-3.00000&amp;q=nitr0S", "hace 33 min", "noreferrer")
	noDebe(t, h, `role="alert"`, "ZgotmplZ")

	apunta(store.Mirada{Mirado: s, Error: "cuenta"})
	_, h = f.get("/localizador")
	debe(t, h, "Apple ya no acepta la cuenta", "3 sitios")
	apunta(store.Mirada{Mirado: s - 5*3600})
	_, h = f.get("/localizador")
	debe(t, h, "lleva más sin hacerlo")
}
