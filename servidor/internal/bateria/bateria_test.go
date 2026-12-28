package bateria

import (
	"encoding/binary"
	"math"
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
	quiero := Muestra{Aparato: 0xD0, Cuando: t0.Add(36 * time.Hour), Pct: 71, Parte: 192, MV: 3940, Cable: true,
		Contadores: Contadores{2800 * time.Second, 90 * time.Second, 157, 27, 1}}
	if len(r.Muestras) != 3 || r.Ultima() != quiero {
		t.Errorf("muestras %+v", r.Muestras)
	}
	if len(r.Usos) != 1 {
		t.Fatalf("usos %+v", r.Usos)
	}
	u := r.Usos[0] // del 80 al 70 y medio en un día
	if !u.Medible() || u.Encendido.PorDia() != 9.5 || u.DespiertoDia() != 20 || u.Apagado.Tiempo != 0 ||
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

// Encendido se va un 8 % al día y apagado un 0,5 %. Tienen que salir aparte, lo digan las muestras o
// solo el hueco que dejan, que es lo que hay de antes de la 0.9.37.
func TestApagadoSeCuentaAparte(t *testing.T) {
	for _, loDice := range []bool{true, false} {
		db, err := store.Open(filepath.Join(t.TempDir(), "b.db"))
		if err != nil {
			t.Fatal(err)
		}
		defer db.Close()
		t0, nivel, n := time.Unix(1766000000, 0), 100.0, uint64(0)
		apunta := func(h int, despierto time.Duration, cable, apagado bool) {
			n++
			v := make([]byte, 58)
			v[1], v[33] = byte(nivel), byte((nivel-float64(int(nivel)))*256)
			if cable {
				v[4] |= 2
			}
			if apagado {
				v[4] |= 8
			}
			binary.LittleEndian.PutUint64(v[5:], uint64(t0.Add(time.Duration(h)*time.Hour).Unix()))
			for i, x := range []uint32{uint32(despierto.Milliseconds()), uint32(h) * 1000, uint32(h) * 10, uint32(n), 0} {
				binary.LittleEndian.PutUint32(v[13+4*i:], x)
			}
			b, _ := opfmt.Encode(nil, opfmt.Op{Schema: 1, Kind: 1, AuthorID: 0xD0, AuthorKind: 1, Lamport: n,
				EntityType: Tipo, Entity: opfmt.EntityID{CreatorID: 0xD0, CreatorSeq: n}, FieldID: 1, FieldVersion: 1, Value: v})
			if _, err := db.AppendEvent(0xD0, n, 2001, 1, b); err != nil {
				t.Fatal(err)
			}
		}
		apunta(-1, 0, true, false)
		// Lleno y con el cargador ya parado, sin que lo diga nadie: no es uso.
		for h := 0; h < 30; h++ {
			apunta(h, 0, false, false)
		}
		const apaga, enciende = 66, 66 + 96
		for h := 30; h < 200; h++ {
			apagado := h >= apaga && h < enciende
			despierto := time.Duration(h) * time.Minute
			if h > enciende {
				despierto -= 5 * time.Minute // bajaba un poco al apagar
			}
			if !apagado || loDice && (h == apaga || h%24 == 7) {
				apunta(h, despierto, false, apagado)
			}
			if apagado {
				nivel -= 0.5 / 24
			} else {
				nivel -= 8.0 / 24
			}
		}
		r, err := Resumir(db, 0xD0, t0)
		if err != nil {
			t.Fatal(err)
		}
		if len(r.Usos) != 1 {
			t.Fatalf("usos %+v", r.Usos)
		}
		u := r.Usos[0]
		if e, a := u.Encendido.PorDia(), u.Apagado.PorDia(); math.Abs(e-8) > .1 || math.Abs(a-.5) > .15 ||
			math.Abs(u.Duracion()-11.25) > .2 || !u.ApagadoMedible() || math.Abs(u.Apagado.Dias()-4) > .1 {
			t.Errorf("con marca %v: %.2f encendido y %.2f apagado en %v; dura %.1f", loDice, e, a, u.Apagado.Tiempo, u.Duracion())
		}
		// Los contadores son los de encendido, y no se vuelven a sumar enteros al apagar.
		if d := u.DespiertoDia(); d < 20 || d > 25 || u.PintadosDia() > 250 {
			t.Errorf("con marca %v: %.0f min y %.0f refrescos al día", loDice, d, u.PintadosDia())
		}
		apagadas := 0
		for _, m := range r.Muestras {
			if m.Apagado {
				apagadas++
			}
		}
		if apagadas == 0 || !loDice && apagadas != 1 {
			t.Errorf("con marca %v: %d muestras apagadas", loDice, apagadas)
		}
	}
}
