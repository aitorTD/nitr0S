package agente_test

import (
	"fmt"
	"net/http"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func TestElAgenteLlevaElCalendario(t *testing.T) {
	f := nuevo(t)
	const base = "/v1/agente/calendario"
	lista := func() string {
		var s []string
		for _, x := range f.ok("GET", base, "")["eventos"].([]any) {
			m := x.(map[string]any)
			s = append(s, fmt.Sprintf("%v %v-%v", m["titulo"], m["inicio"], m["fin"]))
		}
		return strings.Join(s, ", ")
	}
	uno := `{"titulo":"Examen","dia":"mañana","inicio":"10:00","fin":"12:00","lugar":"Aula 3"}`
	var id string
	for i := 0; i < 2; i++ {
		cod, out := f.pide("POST", base, uno, f.token)
		if cod != http.StatusCreated {
			t.Fatalf("%d: %v", cod, out)
		}
		id = fmt.Sprint(out["eventos"].([]any)[0].(map[string]any)["id"])
	}
	if s := lista(); s != "Examen 10:00-12:00" {
		t.Fatalf("mandarlo dos veces deja: %s", s)
	}
	pasado := time.Now().AddDate(0, 0, 2).Format("2006-01-02")
	f.pide("POST", base, `{"eventos":[{"titulo":"Vacaciones","dia":"`+pasado+`","hasta":"`+time.Now().AddDate(0, 0, 9).Format("2006-01-02")+`"}]}`, f.token)
	f.ok("PATCH", base+"/"+id, `{"fin":"13:30"}`)
	if s := lista(); s != "Examen 10:00-13:30, Vacaciones <nil>-<nil>" {
		t.Fatalf("queda: %s", s)
	}
	// Quitarle la hora lo deja en todo el día, y se puede devolver tal como se lee.
	e := f.ok("PATCH", base+"/"+id, `{"inicio":""}`)["evento"].(map[string]any)
	if e["todo_el_dia"] != true || e["lugar"] != "Aula 3" {
		t.Fatalf("queda %v", e)
	}
	f.ok("DELETE", base+"/"+id, "")
	if s := lista(); s != "Vacaciones <nil>-<nil>" {
		t.Fatalf("al borrar queda: %s", s)
	}
	for _, c := range []struct {
		met, ruta, cuerpo string
		cod               int
	}{
		{"POST", base, `{"titulo":"x"}`, 400}, {"POST", base, `[]`, 400}, {"POST", base, `{"titulo":"x","dia":"el martes"}`, 400},
		{"POST", base, `{"titulo":"x","dia":"hoy","inicio":"10:00","fin":"9:00"}`, 400}, {"POST", base, `{"titulo":"x","dia":"hoy","color":"rojo"}`, 400},
		{"PATCH", base + "/" + id, `{"titulo":"x"}`, 404}, {"DELETE", base + "/" + id, ``, 404}, {"GET", base + "/nada", ``, 400}, {"PATCH", base + "/" + id, `{}`, 400},
	} {
		if cod, out := f.pide(c.met, c.ruta, c.cuerpo, f.token); cod != c.cod {
			t.Errorf("%s %s %s da %d y no %d: %v", c.met, c.ruta, c.cuerpo, cod, c.cod, out)
		}
	}
	if s := lista(); s != "Vacaciones <nil>-<nil>" {
		t.Fatalf("lo que no vale ha dejado algo: %s", s)
	}
}

func TestBorrarEventosPideSuAmbito(t *testing.T) {
	f := conAmbito(t, store.AmbitoEscribir)
	if cod, _ := f.pide("DELETE", "/v1/agente/calendario/1", "", f.token); cod != http.StatusForbidden {
		t.Errorf("da %d", cod)
	}
}

func TestRecordatoriosQueSeRepiten(t *testing.T) {
	f := nuevo(t)
	const base = "/v1/agente/recordatorios"
	if cod, _ := f.pide("POST", base, `{"texto":"Pastilla","repetir":"diario"}`, f.token); cod != 400 {
		t.Fatalf("sin hora no se puede repetir, y da %d", cod)
	}
	if cod, _ := f.pide("POST", base, `{"texto":"Pastilla","cuando":"2030-01-31T09:00:00Z","repetir":"anual"}`, f.token); cod != 400 {
		t.Fatalf("«anual» no existe, y da %d", cod)
	}
	clave := f.ok("POST", base, `{"texto":"Pagar","cuando":"2030-01-31T09:00:00Z","repetir":"mensual"}`)["clave"].(string)
	ve := func() string {
		c := campos(t, f.ok("GET", base, ""))
		return fmt.Sprint(c["cuando"], " ", c["repetir"], " ", c["hecho"] == true)
	}
	hecho := func() { f.ok("PATCH", base+"/"+clave, `{"hecho":true}`) }
	hecho()
	if s := ve(); s != "2030-02-28T09:00:00Z mensual false" {
		t.Fatalf("queda %s", s)
	}
	// Tocar otra cosa no le hace olvidar que es del 31.
	f.ok("PATCH", base+"/"+clave, `{"texto":"Pagar el piso","repetir":"mensual"}`)
	hecho()
	if s := ve(); !strings.HasPrefix(s, "2030-03-31T0") {
		t.Fatalf("en marzo tenía que volver al 31, y queda %s", s)
	}
	if cod, _ := f.pide("PATCH", base+"/"+clave, `{"cuando":""}`, f.token); cod != 400 {
		t.Errorf("quitarle la hora a uno que se repite da %d", cod)
	}
	f.ok("PATCH", base+"/"+clave, `{"repetir":""}`)
	hecho()
	if s := ve(); !strings.HasSuffix(s, " true") {
		t.Errorf("ya no se repite y al completarlo queda %s", s)
	}
}
