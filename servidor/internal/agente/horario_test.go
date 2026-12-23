package agente_test

import (
	"fmt"
	"net/http"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func dia(out map[string]any) string {
	d, _ := out["dia"].(map[string]any)
	return bloques(d)
}

func bloques(d map[string]any) string {
	var s []string
	l, _ := d["bloques"].([]any)
	for _, x := range l {
		m := x.(map[string]any)
		s = append(s, fmt.Sprintf("%v-%v %v (%v)", m["inicio"], m["fin"], m["titulo"], m["de"]))
	}
	return strings.Join(s, ", ")
}

// Lo que hace el agente cada noche, y repetirlo no duplica nada.
func TestElAgenteRellenaElDia(t *testing.T) {
	f := nuevo(t)
	// Todos los días igual, que «mañana» cae en el que caiga.
	sem := []string{}
	for _, d := range []string{"lunes", "Martes", "miercoles", "jueves", "viernes", "sábado", "domingo"} {
		sem = append(sem, fmt.Sprintf(`%q:[{"inicio":"9:00","fin":"11:00","titulo":"Clase","lugar":"Aula 3"}]`, d))
	}
	f.ok("PUT", "/v1/agente/horario/semana", "{"+strings.Join(sem, ",")+"}")
	const man = "/v1/agente/horario/mañana"
	for i := 0; i < 2; i++ {
		out := f.ok("PUT", man, `[{"inicio":"10:00","fin":"10:30","titulo":"Médico"}]`)
		if s := dia(out); s != "09:00-10:00 Clase (semana), 10:00-10:30 Médico (dia), 10:30-11:00 Clase (semana)" {
			t.Fatalf("mañana es: %s", s)
		}
	}
	if s := dia(f.ok("POST", man, `{"inicio":"20:00","fin":"00:00","titulo":"Cena"}`)); !strings.Contains(s, "Médico") || !strings.HasSuffix(s, "20:00-24:00 Cena (dia)") {
		t.Fatalf("añadir ha dejado: %s", s)
	}
	if s := dia(f.ok("PUT", man, `{"bloques":[],"sin_semana":true}`)); s != "" {
		t.Fatalf("un día libre tiene: %s", s)
	}
	if s := dia(f.ok("DELETE", man, "")); s != "09:00-11:00 Clase (semana)" {
		t.Fatalf("al quitarlo queda: %s", s)
	}
	f.ok("DELETE", man, "")
	if l := f.ok("GET", "/v1/agente/horario?dias=10", "")["dias"].([]any); len(l) != 10 {
		t.Fatalf("salen %d días", len(l))
	}
	// La semana se puede devolver tal como se lee, y solo cambian los días que vengan.
	f.ok("PUT", "/v1/agente/horario/semana", `{"semana":{"lunes":[]}}`)
	s := f.ok("GET", "/v1/agente/horario/semana", "")["semana"].(map[string]any)
	if len(s["lunes"].([]any)) != 0 || len(s["martes"].([]any)) != 1 {
		t.Fatalf("la semana es %v", s)
	}
}

func TestElHorarioDiceQueNoVale(t *testing.T) {
	f := nuevo(t)
	for _, c := range []struct {
		metodo, ruta, cuerpo string
		cod                  int
		codigo               string
	}{
		{"PUT", "mañana", `[]`, 400, "LISTA-VACIA"},
		{"PUT", "mañana", `{}`, 400, "LISTA-VACIA"},
		{"PUT", "mañana", ``, 400, "CUERPO"},
		{"PUT", "mañana", `[{"hora":"9:00"}]`, 400, "CUERPO"},
		{"PUT", "mañana", `[{"inicio":"9","fin":"10:00","titulo":"a"}]`, 400, "HORA"},
		{"PUT", "mañana", `[{"inicio":"9:00","fin":"10:00","titulo":"a"},{"inicio":"9:30","fin":"10:00","titulo":"b"}]`, 409, "SE-PISAN"},
		{"PUT", "ayer", `[{"inicio":"9:00","fin":"10:00","titulo":"a"}]`, 400, "FECHA"},
		{"PUT", "2020-01-01", `[{"inicio":"9:00","fin":"10:00","titulo":"a"}]`, 400, "PASADA"},
		{"PUT", "semana", `{"juernes":[]}`, 400, "CUERPO"},
		{"PUT", "semana", `{}`, 400, "SIN-CAMBIOS"},
	} {
		cod, out := f.pide(c.metodo, "/v1/agente/horario/"+c.ruta, c.cuerpo, f.token)
		if s := fmt.Sprint(out); cod != c.cod || !strings.Contains(s, c.codigo) {
			t.Errorf("%s %s: %d %v; tenía que ser %d %s", c.ruta, c.cuerpo, cod, out, c.cod, c.codigo)
		}
	}
	// Quien solo escribe puede añadir, y no sustituir.
	f = conAmbito(t, store.AmbitoEscribir)
	const uno = `[{"inicio":"9:00","fin":"10:00","titulo":"a"}]`
	if cod, _ := f.pide("PUT", "/v1/agente/horario/hoy", uno, f.token); cod != http.StatusForbidden {
		t.Errorf("sustituir sin permiso da %d", cod)
	}
	f.ok("POST", "/v1/agente/horario/hoy", uno)
}
