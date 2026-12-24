package agente_test

import (
	"context"
	"errors"
	"net/http"
	"net/http/httptest"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/agente"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

type climaFalso struct{ tiempo.Lugar }

func (c *climaFalso) Actual(context.Context) (tiempo.Dato, error) {
	return tiempo.Dato{Grados: 7, Ciudad: c.Nombre}, nil
}
func (c *climaFalso) Poner(l tiempo.Lugar) (tiempo.Lugar, error) {
	if l.Lat > 90 {
		return l, tiempo.ErrLugar
	}
	c.Lugar = l
	return l, nil
}
func (c *climaFalso) Buscar(_ context.Context, q string) ([]tiempo.Lugar, error) {
	switch q {
	case "Nada":
		return nil, nil
	case "Caído":
		return nil, errors.New("no contesta")
	}
	return []tiempo.Lugar{{Nombre: q, Region: "España", Lat: 37.77, Lon: -3.79}, {Nombre: q, Region: "Perú", Lat: -5, Lon: -78}}, nil
}

// climaCon hace falta porque Lugar es a la vez el campo y el método.
type climaCon struct{ *climaFalso }

func (c climaCon) Lugar() tiempo.Lugar { return c.climaFalso.Lugar }

func TestElClimaDelAgente(t *testing.T) {
	f := conAmbito(t, store.AmbitoEscribir)
	if cod, _ := f.pide("GET", "/v1/agente/clima", "", f.token); cod != http.StatusServiceUnavailable {
		t.Errorf("sin clima da %d", cod)
	}
	c := &climaFalso{tiempo.DeFabrica}
	mux := http.NewServeMux()
	agente.New(f.db, agente.Config{Schema: esquema, Clima: climaCon{c}}).Rutas(mux)
	f.srv.Close()
	f.srv = httptest.NewServer(mux)
	t.Cleanup(f.srv.Close)

	out := f.ok("GET", "/v1/agente/clima", "")
	if out["lugar"].(map[string]any)["nombre"] != "Granada" || out["ahora"].(map[string]any)["grados"] != 7.0 {
		t.Errorf("%v", out)
	}
	if ls := f.ok("GET", "/v1/agente/clima/lugares?q=Ja%C3%A9n", "")["lugares"].([]any); len(ls) != 2 {
		t.Errorf("%v", ls)
	}
	out = f.ok("PUT", "/v1/agente/clima/lugar", `{"nombre":"Jaén"}`)
	if c.Lugar.Nombre != "Jaén" || c.Lugar.Lat != 37.77 || len(out["otros_con_ese_nombre"].([]any)) != 1 {
		t.Errorf("%+v %v", c.Lugar, out)
	}
	f.ok("PUT", "/v1/agente/clima/lugar", `{"nombre":"Casa","latitud":40,"longitud":-3}`)
	if c.Lugar.Nombre != "Casa" || c.Lugar.Lat != 40 {
		t.Errorf("%+v", c.Lugar)
	}
	for cuerpo, quiero := range map[string]int{
		`{"nombre":"Nada"}`: 404, `{"nombre":"Caído"}`: 502, `{"nombre":"x","latitud":1}`: 400,
		`{"nombre":"x","latitud":95,"longitud":1}`: 400, `{"ciudad":"x"}`: 400, ``: 400,
	} {
		if cod, _ := f.pide("PUT", "/v1/agente/clima/lugar", cuerpo, f.token); cod != quiero {
			t.Errorf("%s da %d, quería %d", cuerpo, cod, quiero)
		}
	}
	if c.Lugar.Nombre != "Casa" {
		t.Error("un fallo ha cambiado el lugar")
	}
	solo := conAmbito(t, store.AmbitoLeer)
	if cod, _ := solo.pide("PUT", "/v1/agente/clima/lugar", `{"nombre":"Jaén"}`, solo.token); cod != http.StatusForbidden {
		t.Errorf("con ámbito de leer da %d", cod)
	}
}
