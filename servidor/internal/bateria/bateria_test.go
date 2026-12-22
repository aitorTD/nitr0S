package bateria

import (
	"os"
	"path/filepath"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// El fichero lo comprueba también firmware/pruebas/test_nucleo.c.
func TestLoQueGastaElAparato(t *testing.T) {
	crudo, err := os.ReadFile("../../../firmware/pruebas/datos/muestras.bin")
	if err != nil {
		t.Fatal(err)
	}
	ops, n, _ := opfmt.Recover(crudo)
	if n != len(crudo) || len(ops) != 4 {
		t.Fatalf("%d operaciones en %d bytes de %d", len(ops), n, len(crudo))
	}
	db, err := store.Open(filepath.Join(t.TempDir(), "b.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	for _, op := range ops {
		b, _ := opfmt.Encode(nil, op)
		if _, err := db.AppendEvent(op.AuthorID, op.Lamport, 2001, op.Schema, b); err != nil {
			t.Fatal(err)
		}
	}
	t0 := time.Unix(1764300000, 0)
	r, err := Resumir(db, 0xD0, t0.Add(time.Hour))
	if err != nil {
		t.Fatal(err)
	}
	quiero := Muestra{0xD0, t0.Add(36 * time.Hour), 71, 3940, true,
		Contadores{2800 * time.Second, 90 * time.Second, 157, 27, 1}}
	if len(r.Muestras) != 3 || r.Ultima() != quiero {
		t.Errorf("muestras %+v", r.Muestras)
	}
	if len(r.Usos) != 1 {
		t.Fatalf("usos %+v", r.Usos)
	}
	u := r.Usos[0] // del 80 al 70 en un día
	if !u.Medible() || u.PorDia() != 10 || u.Duracion() != 9 || u.DespiertoDia() != 20 ||
		u.RadioDia() != 1 || u.PintadosDia() != 100 || u.Despertares != 18 || u.Forzados != 0 {
		t.Errorf("uso %+v", u)
	}
	if r, _ := Resumir(db, 1, t0); len(r.Muestras)+len(r.Usos) != 0 {
		t.Error("da por suyas las de otro aparato")
	}
}

func TestUnContadorQueBajaEmpiezaDeCero(t *testing.T) {
	c := Contadores{Pintados: 5}
	c.suma(Contadores{Pintados: 3}, Contadores{Pintados: 100, Despierto: time.Hour})
	if c.Pintados != 8 || c.Despierto != 0 {
		t.Errorf("%+v", c)
	}
}
