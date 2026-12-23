package store_test

import (
	"math"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func TestPosiciones(t *testing.T) {
	db := abrir(t)
	ahora := time.Unix(1_790_000_000, 0)
	if ps, m, err := db.Posiciones(ahora); err != nil || len(ps) != 0 || m.Mirado != 0 {
		t.Fatalf("recién estrenada: %v %v %v", ps, m, err)
	}
	s := ahora.Unix()
	buena := []store.Posicion{{T: s - 100, Lat: 10, Lon: -3, Metros: 20}, {T: s - 50, Lat: 11, Lon: -3}, {T: s - 40*86400, Lat: 1}}
	// Dos veces, que es lo normal: Apple devuelve la semana entera cada hora.
	for range 2 {
		falla(t, db.ApuntarPosiciones(store.Mirada{Mirado: s}, buena, ahora))
	}
	ps, m, err := db.Posiciones(ahora)
	falla(t, err)
	if len(ps) != 2 || ps[0].Lat != 11 || ps[1] != buena[0] || m.Mirado != s {
		t.Fatalf("salen %v, %v", ps, m)
	}
	// Una mala no deja nada de las que venían con ella, ni la mirada.
	for _, mala := range []store.Posicion{{T: s, Lat: 91}, {T: s, Lon: 181}, {T: s, Lat: math.NaN()}, {T: s, Metros: -1}, {T: s + 7200}} {
		if db.ApuntarPosiciones(store.Mirada{Mirado: s + 1}, []store.Posicion{{T: s, Lat: 5}, mala}, ahora) == nil {
			t.Errorf("entra %v", mala)
		}
	}
	if db.ApuntarPosiciones(store.Mirada{Mirado: s + 1, Error: "<b>"}, nil, ahora) == nil {
		t.Error("entra un error inventado")
	}
	if ps, m, _ = db.Posiciones(ahora); len(ps) != 2 || m.Mirado != s {
		t.Errorf("lo malo ha dejado rastro: %v %v", ps, m)
	}
	mes := ahora.Add(31 * 24 * time.Hour)
	falla(t, db.ApuntarPosiciones(store.Mirada{Mirado: mes.Unix(), Error: "apple"}, nil, mes))
	if ps, m, _ = db.Posiciones(ahora); len(ps) != 0 || m.Error != "apple" {
		t.Errorf("no caducan: %v %v", ps, m)
	}
}
