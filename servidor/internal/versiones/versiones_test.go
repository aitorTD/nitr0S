package versiones

import (
	"os"
	"strings"
	"testing"
	"time"
)

func TestVersiones(t *testing.T) {
	b, err := os.ReadFile("../../../VERSION")
	if err != nil {
		t.Skip("sin el repositorio entero")
	}
	if n := strings.TrimSpace(string(b)); Todas[0].Numero != n {
		t.Errorf("la primera es la %s y VERSION dice %s: faltan sus notas", Todas[0].Numero, n)
	}
	vistas := map[string]bool{}
	antes := "9999"
	for _, v := range Todas {
		if _, err := time.Parse(time.DateOnly, v.Fecha); err != nil || v.Fecha > antes {
			t.Errorf("la %s lleva la fecha %q, detrás de %q", v.Numero, v.Fecha, antes)
		}
		antes = v.Fecha
		if vistas[v.Numero] || len(v.Aparato)+len(v.Panel) == 0 {
			t.Errorf("la %s está repetida o vacía", v.Numero)
		}
		vistas[v.Numero] = true
		if n := len(Notas(v.Numero)); n > MaxNotas {
			t.Errorf("las notas de la %s miden %d y en el aparato caben %d", v.Numero, n, MaxNotas)
		}
	}
	if Notas("0.9.27+abc") != "· Tema nuevo: Menhir." || Notas("9.9.9") != "" {
		t.Errorf("las notas salen mal: %q, %q", Notas("0.9.27+abc"), Notas("9.9.9"))
	}
}
