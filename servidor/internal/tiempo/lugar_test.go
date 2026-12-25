package tiempo

import (
	"context"
	"errors"
	"math"
	"testing"
	"unicode/utf8"
)

type libreta map[string]string

func (l libreta) Apunte(k string) (string, error) { return l[k], nil }
func (l libreta) Apuntar(k, v string) error       { l[k] = v; return nil }

func TestCambiarDeLugar(t *testing.T) {
	m := libreta{}
	s, a, _ := contraAEMET(t, m)
	if d := actual(t, s); d.Ciudad != "Granada" || d.Lugar != DeFabrica {
		t.Errorf("de fábrica es %+v", d)
	}
	l, err := s.Poner("23050", false)
	if err != nil || l != (Lugar{"23050", "Jaén", "Andalucía", 37.77, -3.789, false}) {
		t.Fatalf("%+v %v", l, err)
	}
	select {
	case <-s.Cambio():
	default:
		t.Error("no avisa de que ha cambiado")
	}
	if d := actual(t, s); d.Ciudad != "Jaén" || len(a.pedidas) != 2 || a.pedidas[1] != "23050" {
		t.Errorf("sigue con lo de antes: %+v %v", d, a.pedidas)
	}
	// El mismo otra vez no tira nada, aunque ahora lo ponga la ubicación.
	if l, err = s.Poner("23050", true); err != nil || !l.Sigue {
		t.Errorf("%+v %v", l, err)
	}
	if d := actual(t, s); len(a.pedidas) != 2 || len(s.Cambio()) != 0 || !d.Lugar.Sigue {
		t.Error("ponerlo igual vuelve a pedirlo")
	}
	if x := Nuevo(m).Lugar(); x != l {
		t.Errorf("al reiniciar es %+v", x)
	}
	if _, err := s.Poner("99999", false); !errors.Is(err, ErrLugar) || s.Lugar() != l {
		t.Errorf("un código que no existe da %v y queda %+v", err, s.Lugar())
	}
}

// Los sitios que guardó una versión con Open-Meteo.
func TestLosLugaresDeAntes(t *testing.T) {
	for v, codigo := range map[string]string{
		`{"nombre":"Granada","region":"Andalucía, España","latitud":37.19,"longitud":-3.61}`:     "18087",
		`{"nombre":"Jaén","region":"Andalucía, España","latitud":37.77,"longitud":-3.79}`:        "23050",
		`{"nombre":"Alacant","region":"Comunidad Valenciana","latitud":38.35,"longitud":-0.48}`:  "03014",
		`{"nombre":"El Zaidín","region":"Andalucía, España","latitud":37.156,"longitud":-3.595}`: "18087",
		`{"nombre":"Mi casa","latitud":37.12,"longitud":-3.59}`:                                  "18193", // La Zubia
		`{"nombre":"Granada","region":"Nicaragua","latitud":11.93,"longitud":-85.96}`:            DeFabrica.Codigo,
		`{"codigo":"08019","nombre":"Barcelona","latitud":41.383,"longitud":2.177,"sigue":true}`: "08019",
		`{`: DeFabrica.Codigo,
	} {
		l := Nuevo(libreta{claveLugar: v}).Lugar()
		if l.Codigo != codigo || l.Sigue != (codigo == "08019") {
			t.Errorf("%s queda en %+v", v, l)
		}
	}
}

func TestLoDeOtroLugarNoSeEnsena(t *testing.T) {
	s, a, _ := contraAEMET(t, nil)
	actual(t, s)
	a.caida = true
	s.Poner("23050", false)
	if d, err := s.Actual(context.Background()); err == nil {
		t.Errorf("enseña %+v", d)
	}
}

// Cambian de lugar justo mientras llega lo del anterior.
func TestCambiarAMediaPeticion(t *testing.T) {
	s, a, _ := contraAEMET(t, nil)
	a.alPedir = func() { s.Poner("23050", false) }
	if d := actual(t, s); d.Ciudad != "Jaén" || len(a.pedidas) != 2 {
		t.Errorf("%+v tras pedir %v", d, a.pedidas)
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

func TestLosMunicipios(t *testing.T) {
	ms := municipios()
	if len(ms) != 8124 { // los mismos que AEMET
		t.Errorf("hay %d", len(ms))
	}
	for i, m := range ms {
		if i > 0 && ms[i-1].codigo >= m.codigo {
			t.Errorf("%s no va detrás de %s", m.codigo, ms[i-1].codigo)
		}
		l := m.lugar()
		if len(m.codigo) != 5 || m.nombre == "" || l.Region == "" && m.codigo[:2] < "51" || m.extiende < 0.1 {
			t.Errorf("%+v", m)
		}
		if m.lat < 27.5 || m.lat > 43.9 || m.lon < -18.3 || m.lon > 4.4 {
			t.Errorf("%s no está en España: %v, %v", m.nombre, m.lat, m.lon)
		}
	}
	if l, ok := porCodigo("18087"); !ok || l != DeFabrica {
		t.Errorf("el de fábrica es %+v", l)
	}
	for _, c := range []string{"", "18", "99999", "00000", "180870"} {
		if l, ok := porCodigo(c); ok {
			t.Errorf("%q es %+v", c, l)
		}
	}
}

func TestBuscarLugar(t *testing.T) {
	for q, a := range map[string]string{
		"jaén": "Jaén, Andalucía", "JAEN": "Jaén, Andalucía", "  granada ": "Granada, Andalucía", "alacant": "Alicante, Comunitat Valenciana",
		"alicante": "Alicante, Comunitat Valenciana", "san sebastian": "San Sebastián, Gipuzkoa", "donostia": "San Sebastián, Gipuzkoa",
		"coruña": "A Coruña, Galicia", "la coruña": "A Coruña, Galicia", "gerona": "Girona, Cataluña", "lérida": "Lleida, Cataluña",
		"ibiza": "Eivissa, Illes Balears", "mahon": "Maó, Illes Balears", "palma de m": "Palma, Illes Balears", "zubia": "La Zubia, Granada",
		"hospitalet": "L'Hospitalet de Llobregat, Barcelona", "l'hospitalet de l": "L'Hospitalet de Llobregat, Barcelona", "madr": "Madrid, Comunidad de Madrid",
		"noain": "Noáin, Navarra", "torres jaen": "Torres, Jaén", "san fernando": "San Fernando, Cádiz", "ceuta": "Ceuta", "vila real": "Vila-real, Castellón",
		"valencia": "València, Comunitat Valenciana", "elche": "Elche, Alicante", "palmas": "Las Palmas de Gran Canaria, Las Palmas",
		"arona tenerife": "Arona, Santa Cruz de Tenerife", "vitoria": "Vitoria-Gasteiz, Álava", "llanos aridane": "Los Llanos de Aridane, Santa Cruz de Tenerife",
	} {
		ls := Buscar(q)
		if len(ls) == 0 || len(ls) > topeLugares {
			t.Errorf("de %q salen %d", q, len(ls))
			continue
		}
		dice := ls[0].Nombre
		if ls[0].Region != "" {
			dice += ", " + ls[0].Region
		}
		if dice != a {
			t.Errorf("de %q sale %q, quería %q", q, dice, a)
		}
	}
	// Lo que no se llama como se ha escrito dice por qué ha salido.
	for q, a := range map[string]string{
		"granada": "Granada", "zubia": "La Zubia", "alacant": "Alicante (Alacant)", "donostia": "San Sebastián (Donostia)",
		"palmar de troya": "Utrera (El Palmar de Troya)", "torrenueva costa": "Motril (Torrenueva Costa)", "torrenueva granada": "Motril (Torrenueva Costa)", "torres jaen": "Torres",
		"villanueva de castellón": "Castelló (Villanueva de Castellón)", "sant carles de la ràpita": "La Ràpita (Sant Carles de la Ràpita)",
	} {
		ls := Buscar(q)
		if len(ls) == 0 {
			t.Errorf("de %q no sale nada", q)
			continue
		}
		dice := ls[0].Nombre
		if ls[0].Por != "" {
			dice += " (" + ls[0].Por + ")"
		}
		if dice != a {
			t.Errorf("de %q sale %q, quería %q", q, dice, a)
		}
	}
	for _, q := range []string{"", "a", " ñ ", "xyzzy", "granada nicaragua", "\xff\xff"} {
		if ls := Buscar(q); len(ls) != 0 {
			t.Errorf("de %q sale %+v", q, ls)
		}
	}
}

func TestElMasCercano(t *testing.T) {
	for _, c := range []struct {
		lat, lon float64
		es       string
	}{
		{37.18, -3.60, "Granada"}, {37.77, -3.79, "Jaén"},
		{40.49, -3.69, "Madrid"}, {40.53, -3.65, "Alcobendas"}, // el primero, más cerca del pueblo de Alcobendas que de Sol
		{41.40, 2.20, "Barcelona"}, {28.12, -15.43, "Las Palmas de Gran Canaria"}, {39.57, 2.65, "Palma"}, {35.29, -2.94, "Melilla"},
	} {
		if l, err := Cercano(c.lat, c.lon); err != nil || l.Nombre != c.es {
			t.Errorf("%v, %v es %+v %v, quería %s", c.lat, c.lon, l, err, c.es)
		}
	}
	for _, c := range [][2]float64{{38.72, -9.14}, {48.85, 2.35}, {0, 0}, {91, 0}, {0, -181}, {math.NaN(), 0}, {0, math.Inf(1)}} {
		if l, err := Cercano(c[0], c[1]); !errors.Is(err, ErrLugar) {
			t.Errorf("%v es %+v %v", c, l, err)
		}
	}
}
