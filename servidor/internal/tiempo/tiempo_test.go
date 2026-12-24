package tiempo

import (
	"context"
	"net/http"
	"net/http/httptest"
	"sync/atomic"
	"testing"
	"time"
)

const cuerpoOK = `{"current":{"time":"2026-12-12T10:00","temperature_2m":13.4,"relative_humidity_2m":84,"weather_code":3}}`

func servicioContra(t *testing.T, h http.HandlerFunc) (*Servicio, *httptest.Server) {
	t.Helper()
	srv := httptest.NewServer(h)
	t.Cleanup(srv.Close)
	s := Nuevo(nil)
	s.origen = srv.URL
	return s, srv
}

func TestLeeYClasifica(t *testing.T) {
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		w.Write([]byte(cuerpoOK))
	})
	d, err := s.Actual(context.Background())
	if err != nil {
		t.Fatalf("Actual: %v", err)
	}
	if d.Grados != 13 {
		t.Errorf("grados = %d, quería 13", d.Grados)
	}
	if d.Humedad != 84 {
		t.Errorf("humedad = %d, quería 84", d.Humedad)
	}
	if d.Icono != Nube || d.Condicion != "Nublado" {
		t.Errorf("condición = %s/%s, quería nube/Nublado", d.Icono, d.Condicion)
	}
	// La hora que se guarda es la de la MEDIDA, no la de la descarga: sin eso
	// la pantalla no puede decir «hace 6 h».
	quiero := time.Date(2026, 12, 12, 10, 0, 0, 0, time.UTC).Unix()
	if d.MedidoEn != quiero {
		t.Errorf("medido_en = %d, quería %d", d.MedidoEn, quiero)
	}
}

func TestNoRepiteMientrasEsFresco(t *testing.T) {
	var llamadas int32
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		atomic.AddInt32(&llamadas, 1)
		w.Write([]byte(cuerpoOK))
	})
	for i := 0; i < 5; i++ {
		if _, err := s.Actual(context.Background()); err != nil {
			t.Fatalf("Actual: %v", err)
		}
	}
	if got := atomic.LoadInt32(&llamadas); got != 1 {
		t.Errorf("%d llamadas al origen, quería 1", got)
	}
}

func TestVuelveAPedirCuandoCaduca(t *testing.T) {
	var llamadas int32
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		atomic.AddInt32(&llamadas, 1)
		w.Write([]byte(cuerpoOK))
	})
	reloj := time.Now()
	s.ahora = func() time.Time { return reloj }
	if _, err := s.Actual(context.Background()); err != nil {
		t.Fatalf("Actual: %v", err)
	}
	reloj = reloj.Add(Frescura + time.Second)
	if _, err := s.Actual(context.Background()); err != nil {
		t.Fatalf("Actual: %v", err)
	}
	if got := atomic.LoadInt32(&llamadas); got != 2 {
		t.Errorf("%d llamadas al origen, quería 2", got)
	}
}

// Lo que de verdad importa de este paquete: que un corte de red no borre el
// clima que ya había. Un dato viejo con su edad a la vista es más útil que un
// hueco, y la pantalla ya sabe decir la edad.
func TestUnFalloNoBorraLoQueHabia(t *testing.T) {
	var fallar atomic.Bool
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		if fallar.Load() {
			w.WriteHeader(http.StatusBadGateway)
			return
		}
		w.Write([]byte(cuerpoOK))
	})
	reloj := time.Now()
	s.ahora = func() time.Time { return reloj }

	bueno, err := s.Actual(context.Background())
	if err != nil {
		t.Fatalf("Actual: %v", err)
	}
	fallar.Store(true)
	reloj = reloj.Add(Frescura + time.Second)

	viejo, err := s.Actual(context.Background())
	if err != nil {
		t.Fatalf("con el origen caído tenía que devolver el dato viejo, no %v", err)
	}
	if viejo != bueno {
		t.Errorf("devolvió %+v, quería el de antes %+v", viejo, bueno)
	}
}

func TestSinDatoNuncaEsUnCero(t *testing.T) {
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		w.WriteHeader(http.StatusBadGateway)
	})
	if _, err := s.Actual(context.Background()); err == nil {
		t.Fatal("sin ninguna medida tenía que fallar, no devolver 0 °C")
	}
}

func TestClasificarCubreElConjuntoCerrado(t *testing.T) {
	// Todo código posible tiene que caer en uno de los tres dibujos que el
	// aparato sabe pintar. Un cuarto valor aquí sería un icono que no existe.
	for c := 0; c <= 99; c++ {
		icono, nombre := Clasificar(c)
		if icono != Sol && icono != Nube && icono != Lluvia {
			t.Fatalf("código %d dio el icono %q, que no existe", c, icono)
		}
		if nombre == "" {
			t.Fatalf("código %d se quedó sin nombre", c)
		}
	}
	// Un código desconocido se trata como cielo tapado, que es el dibujo que
	// menos afirma: nunca como sol.
	if icono, _ := Clasificar(7); icono != Nube {
		t.Errorf("un código desconocido dio %q, quería nube", icono)
	}
}

func TestRedondeaTambienEnNegativo(t *testing.T) {
	for _, c := range []struct {
		v    float64
		quie int
	}{{13.4, 13}, {13.5, 14}, {-3.4, -3}, {-3.5, -4}, {0, 0}} {
		if got := redondear(c.v); got != c.quie {
			t.Errorf("redondear(%v) = %d, quería %d", c.v, got, c.quie)
		}
	}
}
