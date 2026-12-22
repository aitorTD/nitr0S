package consola_test

import (
	"os"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

func TestBateria(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	if _, html := f.get("/bateria"); !strings.Contains(html, "Aún no hay medidas") || !strings.Contains(html, "</html>") {
		t.Fatal("sin medidas no lo dice")
	}
	crudo, err := os.ReadFile("../../../firmware/pruebas/datos/muestras.bin")
	if err != nil {
		t.Fatal(err)
	}
	ops, _, _ := opfmt.Recover(crudo)
	for _, op := range ops {
		b, _ := opfmt.Encode(nil, op)
		if _, err := f.db.AppendEvent(op.AuthorID, op.Lamport, 2001, op.Schema, b); err != nil {
			t.Fatal(err)
		}
	}
	_, html := f.get("/bateria")
	for _, q := range []string{"9.0 días", "10.0%", "80 → 70%", "<polyline points=\"62.0,", "con cable", "</html>"} {
		if !strings.Contains(html, q) {
			t.Errorf("falta %q", q)
		}
	}
}
