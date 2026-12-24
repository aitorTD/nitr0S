package tiempo

import (
	"context"
	"errors"
	"math"
	"net/http"
	"strings"
	"testing"
	"unicode/utf8"
)

type libreta map[string]string

func (l libreta) Apunte(k string) (string, error) { return l[k], nil }
func (l libreta) Apuntar(k, v string) error       { l[k] = v; return nil }

func TestCambiarDeLugar(t *testing.T) {
	var pedidas []string
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		pedidas = append(pedidas, r.URL.RawQuery)
		w.Write([]byte(cuerpoOK))
	})
	m := libreta{}
	s.memoria = m
	if d, _ := s.Actual(context.Background()); d.Ciudad != "Granada" || d.Lugar != DeFabrica {
		t.Errorf("de fábrica es %+v", d)
	}
	l, err := s.Poner(Lugar{Nombre: "  Jaén ", Region: "Andalucía, España", Lat: 37.76922, Lon: -3.79028})
	if err != nil || l != (Lugar{"Jaén", "Andalucía, España", 37.77, -3.79}) {
		t.Fatalf("%+v %v", l, err)
	}
	select {
	case <-s.Cambio():
	default:
		t.Error("no avisa de que ha cambiado")
	}
	d, err := s.Actual(context.Background())
	if err != nil || d.Ciudad != "Jaén" || len(pedidas) != 2 || !strings.Contains(pedidas[1], "latitude=37.77&longitude=-3.79&") {
		t.Errorf("sigue con lo de antes: %+v %v %v", d, err, pedidas)
	}
	// El mismo otra vez no tira nada.
	if _, err := s.Poner(l); err != nil {
		t.Error(err)
	}
	if s.Actual(context.Background()); len(pedidas) != 2 || len(s.Cambio()) != 0 {
		t.Error("ponerlo igual vuelve a pedirlo")
	}
	if x := Nuevo(m).Lugar(); x != l {
		t.Errorf("al reiniciar es %+v", x)
	}
	if x := Nuevo(libreta{claveLugar: "{"}).Lugar(); x != DeFabrica {
		t.Errorf("con el apunte roto es %+v", x)
	}
}

func TestLoDeOtroLugarNoSeEnsena(t *testing.T) {
	falla := false
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		if falla {
			w.WriteHeader(500)
			return
		}
		w.Write([]byte(cuerpoOK))
	})
	s.Actual(context.Background())
	falla = true
	s.Poner(Lugar{Nombre: "Jaén", Lat: 37.77, Lon: -3.79})
	if d, err := s.Actual(context.Background()); err == nil {
		t.Errorf("enseña %+v", d)
	}
}

// Cambian de lugar justo mientras llega lo del anterior.
func TestCambiarAMediaPeticion(t *testing.T) {
	var s *Servicio
	n := 0
	s, _ = servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		if n++; n == 1 {
			s.Poner(Lugar{Nombre: "Jaén", Lat: 37.77, Lon: -3.79})
		}
		w.Write([]byte(cuerpoOK))
	})
	if d, err := s.Actual(context.Background()); err != nil || d.Ciudad != "Jaén" || n != 2 {
		t.Errorf("%+v %v tras %d peticiones", d, err, n)
	}
}

func TestLugaresQueNoValen(t *testing.T) {
	s := Nuevo(nil)
	for _, l := range []Lugar{{}, {Nombre: " "}, {Nombre: "x", Lat: 91}, {Nombre: "x", Lon: -181}, {Nombre: "x", Lat: math.NaN()},
		{Nombre: strings.Repeat("a", 61)}, {Nombre: "\xff"}} {
		if _, err := s.Poner(l); !errors.Is(err, ErrLugar) {
			t.Errorf("%+v: %v", l, err)
		}
	}
	if s.Lugar() != DeFabrica {
		t.Error("se ha cambiado igual")
	}
}

func TestElNombreCabeEnElAparato(t *testing.T) {
	for q, a := range map[string]string{"Jaén": "Jaén", "Las Palmas de Gran Canaria": "Las Palmas de Gran C…",
		"Ññññññññññññññññ": "Ññññññññññ…"} {
		if c := corto(q); c != a || len(c) > EnElAparato || !utf8.ValidString(c) {
			t.Errorf("%q queda en %q", q, c)
		}
	}
}

func TestBuscarLugar(t *testing.T) {
	var q string
	s, srv := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		q = r.URL.RawQuery
		if r.URL.Query().Get("name") == "Nada" {
			w.Write([]byte(`{"generationtime_ms":0.2}`))
			return
		}
		w.Write([]byte(`{"results":[
		 {"name":"Granada","latitude":37.18817,"longitude":-3.60667,"country":"España","admin1":"Andalucía","admin2":"Granada"},
		 {"name":"Granada","latitude":11.92988,"longitude":-85.95602,"country":"Nicaragua"},
		 {"name":"","latitude":1,"longitude":1}]}`))
	})
	s.buscador = srv.URL
	ls, err := s.Buscar(context.Background(), " Granada & ")
	if err != nil || len(ls) != 2 || ls[0] != (Lugar{"Granada", "Andalucía, España", 37.19, -3.61}) || ls[1].Region != "Nicaragua" {
		t.Errorf("%+v %v", ls, err)
	}
	if !strings.Contains(q, "name=Granada+%26") || !strings.Contains(q, "language=es") {
		t.Errorf("se pide %q", q)
	}
	if ls, err := s.Buscar(context.Background(), "Nada"); err != nil || len(ls) != 0 {
		t.Errorf("%v %v", ls, err)
	}
	q = ""
	if ls, _ := s.Buscar(context.Background(), "a"); len(ls) != 0 || q != "" {
		t.Error("una letra se busca")
	}
}
