package repasos

import (
	"os"
	"path/filepath"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// El fichero lo comprueba también firmware/pruebas/test_nucleo.c: si uno de los dos lados
// cambia el formato, cae su prueba.
func TestSeLeeLoQueEscribeElAparatoYSeCuenta(t *testing.T) {
	crudo, err := os.ReadFile("../../../firmware/pruebas/datos/repasos.bin")
	if err != nil {
		t.Fatal(err)
	}
	ops, n, _ := opfmt.Recover(crudo)
	if n != len(crudo) || len(ops) != 3 {
		t.Fatalf("%d operaciones en %d de %d bytes", len(ops), n, len(crudo))
	}
	db, err := store.Open(filepath.Join(t.TempDir(), "r.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	banco := `{"bank_id":7,"nombre":"Redes","preguntas":[
	 {"question_id":1001,"bank_id":7,"enunciado":"¿Uno?","opciones":["a","b"],"correcta":1},
	 {"question_id":1002,"bank_id":7,"enunciado":"¿Dos?","opciones":["c","d"],"correcta":0}]}`
	if _, err := db.Publicar("banco", "Redes", []byte(banco), 1); err != nil {
		t.Fatal(err)
	}
	for _, op := range ops {
		b, _ := opfmt.Encode(nil, op)
		if _, err := db.AppendEvent(op.AuthorID, op.Lamport, 2001, op.Schema, b); err != nil {
			t.Fatal(err)
		}
	}
	// Uno de otra clase no estorba.
	if _, err := db.AppendEvent(9, 1, 2001, 1, []byte("otra cosa")); err != nil {
		t.Fatal(err)
	}

	b, _ := opfmt.Encode(nil, ops[0])
	r, ok := Leer(b)
	quiero := Repaso{Aparato: 0xD0, Pregunta: 1001, Banco: 7, Sesion: 5, Acierto: true, Elegida: 1,
		Cuando: time.Unix(1764300000, 0), Tardo: 4200 * time.Millisecond}
	if !ok || r != quiero {
		t.Fatalf("leído %+v (%v)", r, ok)
	}

	res, err := Resumir(db, time.Unix(1764300000, 0).Add(time.Hour), 10)
	if err != nil {
		t.Fatal(err)
	}
	if res.Todo != (Cuenta{3, 1}) || res.Semana != (Cuenta{2, 1}) {
		t.Errorf("totales %+v, semana %+v", res.Todo, res.Semana)
	}
	if len(res.Bancos) != 1 || res.Bancos[0].Nombre != "Redes" || res.Bancos[0].Nota() != 33 {
		t.Errorf("bancos %+v", res.Bancos)
	}
	// La última primero, y sin hora si el reloj no era de fiar.
	if len(res.Sesiones) != 2 || !res.Sesiones[0].Examen || !res.Sesiones[0].Cuando.IsZero() ||
		res.Sesiones[1].Cuenta != (Cuenta{2, 1}) {
		t.Errorf("sesiones %+v", res.Sesiones)
	}
	if len(res.Falladas) != 1 || res.Falladas[0] != (Fallada{"¿Dos?", "c", "Redes", Cuenta{2, 0}}) {
		t.Errorf("falladas %+v", res.Falladas)
	}
}

func TestHaceDiasEsPorElCalendario(t *testing.T) {
	ahora := time.Date(2026, 12, 23, 1, 0, 0, 0, time.Local)
	for _, c := range []struct {
		t time.Time
		n int
	}{{ahora, 0}, {ahora.Add(-2 * time.Hour), 1}, {ahora.AddDate(0, 0, -7), 7}, {ahora.AddDate(0, -2, 0), 61}} {
		if n := haceDias(ahora, c.t); n != c.n {
			t.Errorf("%s: %d, y son %d", c.t, n, c.n)
		}
	}
}
