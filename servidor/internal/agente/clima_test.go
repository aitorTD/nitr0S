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
func (c *climaFalso) Poner(codigo string, sigue bool) (tiempo.Lugar, error) {
	switch codigo {
	case "99999":
		return tiempo.Lugar{}, tiempo.ErrLugar
	case "06015":
		return tiempo.Lugar{}, errors.New("disco lleno")
	}
	c.Lugar = tiempo.Lugar{Codigo: codigo, Sigue: sigue}
	return c.Lugar, nil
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
	if out["fuente"] != "AEMET" {
		t.Errorf("%v", out)
	}
	ls := f.ok("GET", "/v1/agente/clima/lugares?q=torres", "")["lugares"].([]any)
	if len(ls) < 2 || ls[0].(map[string]any)["nombre"] != "Torres" || ls[0].(map[string]any)["codigo"] != "23090" {
		t.Errorf("%v", ls)
	}
	if ls := f.ok("GET", "/v1/agente/clima/lugares?q=xyzzy", "")["lugares"].([]any); len(ls) != 0 {
		t.Errorf("%v", ls)
	}
	out = f.ok("PUT", "/v1/agente/clima/lugar", `{"nombre":"Jaén"}`)
	if c.Lugar.Codigo != "23050" || len(out["otros_con_ese_nombre"].([]any)) == 0 { // Valdepeñas de Jaén
		t.Errorf("%+v %v", c.Lugar, out)
	}
	if out = f.ok("PUT", "/v1/agente/clima/lugar", `{"nombre":"Zaragoza"}`); out["otros_con_ese_nombre"] != nil {
		t.Errorf("hay otra: %v", out)
	}
	f.ok("PUT", "/v1/agente/clima/lugar", `{"codigo":"08019"}`)
	if c.Lugar.Codigo != "08019" || c.Lugar.Sigue {
		t.Errorf("%+v", c.Lugar)
	}
	// Un punto es el municipio que le toca, aunque traiga nombre: hasta la 0.9.34 se lo ponía quien llamaba.
	f.ok("PUT", "/v1/agente/clima/lugar", `{"nombre":"Casa","region":"","latitud":37.18,"longitud":-3.6}`)
	if c.Lugar.Codigo != "18087" {
		t.Errorf("%+v", c.Lugar)
	}
	for cuerpo, quiero := range map[string]int{
		`{"nombre":"xyzzy"}`: 404, `{"codigo":"99999"}`: 400, `{"codigo":"06015"}`: 500, `{"nombre":"x","latitud":1}`: 400,
		`{"latitud":95,"longitud":1}`: 400, `{"latitud":48.85,"longitud":2.35}`: 400, `{"ciudad":"x"}`: 400, `{}`: 404, ``: 400,
	} {
		if cod, _ := f.pide("PUT", "/v1/agente/clima/lugar", cuerpo, f.token); cod != quiero {
			t.Errorf("%s da %d, quería %d", cuerpo, cod, quiero)
		}
	}
	if c.Lugar.Codigo != "18087" {
		t.Error("un fallo ha cambiado el lugar")
	}
	solo := conAmbito(t, store.AmbitoLeer)
	if cod, _ := solo.pide("PUT", "/v1/agente/clima/lugar", `{"nombre":"Jaén"}`, solo.token); cod != http.StatusForbidden {
		t.Errorf("con ámbito de leer da %d", cod)
	}
}
