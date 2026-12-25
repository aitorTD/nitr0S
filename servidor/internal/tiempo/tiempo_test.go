package tiempo

import (
	"context"
	"testing"
	"time"
)

func TestSeVuelveAPedirCadaHora(t *testing.T) {
	s, a, r := contraAEMET(t, nil)
	for range 5 {
		actual(t, s)
	}
	if len(a.pedidas) != 1 || a.pedidas[0] != "18087" {
		t.Errorf("se pide %v", a.pedidas)
	}
	r.t = r.t.Add(Frescura + time.Second)
	if actual(t, s); len(a.pedidas) != 2 {
		t.Errorf("a la hora se ha pedido %d veces", len(a.pedidas))
	}
}

// Lo que de verdad importa de este paquete: que un corte no borre el clima que ya había. Y que,
// mientras dura, no haya que esperar por él cada vez que se abre el panel.
func TestUnFalloNoBorraLoQueHabia(t *testing.T) {
	s, a, r := contraAEMET(t, nil)
	bueno := actual(t, s)
	a.caida = true
	r.t = r.t.Add(Frescura + time.Second)
	viejo := actual(t, s)
	if viejo.Elaborado != bueno.Elaborado || viejo.Prevision == nil {
		t.Errorf("con AEMET caída da %+v", viejo)
	}
	a.caida = false
	if actual(t, s); len(a.pedidas) != 1 {
		t.Error("insiste nada más fallar")
	}
	r.t = r.t.Add(Reintento + time.Second)
	if actual(t, s); len(a.pedidas) != 2 {
		t.Error("no vuelve a probar")
	}
}

func TestSinDatoNuncaEsUnCero(t *testing.T) {
	s, a, r := contraAEMET(t, nil)
	a.caida = true
	for range 2 {
		if d, err := s.Actual(context.Background()); err == nil {
			t.Fatalf("sin ninguna previsión tenía que fallar, no dar %+v", d)
		}
	}
	// Sin nada que enseñar se insiste antes.
	a.caida = false
	r.t = r.t.Add(time.Minute + time.Second)
	actual(t, s)
}

// Quien pregunta se va antes de que conteste: no es que AEMET falle.
func TestQuienSeVaNoCuentaComoFallo(t *testing.T) {
	s, _, _ := contraAEMET(t, nil)
	ctx, irse := context.WithCancel(context.Background())
	irse()
	if _, err := s.Actual(ctx); err == nil {
		t.Error("contesta a quien no está")
	}
	actual(t, s)
}
