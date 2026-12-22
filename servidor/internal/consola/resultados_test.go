package consola_test

import (
	"os"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

func TestResultadosDeLosTests(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	if _, html := f.get("/resultados"); !strings.Contains(html, "Aún no ha llegado ninguna respuesta") {
		t.Fatal("sin respuestas no lo dice")
	}
	crudo, err := os.ReadFile("../../../firmware/pruebas/datos/repasos.bin")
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
	_, html := f.get("/resultados")
	for _, q := range []string{"3 respuestas · 33% bien", "Banco retirado", "1 de 2", "sin hora", "</html>"} {
		if !strings.Contains(html, q) {
			t.Errorf("falta %q", q)
		}
	}
}
