package consola_test

import (
	"net/url"
	"regexp"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
)

func TestElCalendarioDesdeElPanel(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	hoy := horario.FechaDe(time.Unix(1764300000, 0))
	ve := func(d horario.Fecha) string { _, h := f.get("/calendario?dia=" + d.String()); return h }
	f.post("/calendario/crear", url.Values{"titulo": {"<Viaje>"}, "dia": {hoy.String()}, "hasta": {(hoy + 2).String()}, "inicio": {"18:00"}, "fin": {"12:00"}, "lugar": {"Atocha"}})
	for d, espera := range map[horario.Fecha]string{hoy: "Desde las 18:00", hoy + 1: "Todo el día", hoy + 2: "Hasta las 12:00"} {
		if h := ve(d); !strings.Contains(h, "&lt;Viaje&gt;") || !strings.Contains(h, espera) {
			t.Errorf("el %s no dice %q", d, espera)
		}
	}
	if strings.Contains(ve(hoy+3), "&lt;Viaje&gt;") {
		t.Error("sale también al día siguiente de acabar")
	}
	id := regexp.MustCompile(`name="id" value="(\d+)"`).FindStringSubmatch(ve(hoy))[1]
	if _, h := f.post("/calendario/cambiar", url.Values{"id": {id}, "vista": {hoy.String()}, "titulo": {"Viaje"}, "dia": {hoy.String()}, "hasta": {(hoy - 1).String()}}); !strings.Contains(h, "No se ha guardado") {
		t.Error("ha dejado que acabe antes de empezar")
	}
	// Si se mueve, la página va detrás.
	if _, h := f.post("/calendario/cambiar", url.Values{"id": {id}, "vista": {hoy.String()}, "titulo": {"Viaje"}, "dia": {(hoy + 9).String()}}); !strings.Contains(h, "Guardado") || !strings.Contains(h, `value="Viaje"`) {
		t.Error("al moverlo no se le ha seguido")
	}
	for _, v := range []url.Values{{}, {"id": {id}}, {"id": {"x"}, "quitar": {"1"}}, {"id": {"999"}, "titulo": {"a"}, "dia": {"hoy"}}} {
		if r, _ := f.post("/calendario/cambiar", v); r.StatusCode >= 500 {
			t.Errorf("%v da %d", v, r.StatusCode)
		}
	}
	f.post("/calendario/cambiar", url.Values{"id": {id}, "vista": {(hoy + 9).String()}, "quitar": {"1"}})
	if strings.Contains(ve(hoy+9), `value="Viaje"`) {
		t.Error("no se ha borrado")
	}
	for _, d := range []string{"nada", "0001-01-01", "9999-12-31", "2027-01-31"} {
		if r, _ := f.get("/calendario?dia=" + d); r.StatusCode != 200 {
			t.Errorf("%s da %d", d, r.StatusCode)
		}
	}
}

func TestLosRecordatoriosEnElCalendario(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	ve := func(d string) string { _, h := f.get("/calendario?dia=" + d); return h }
	for _, x := range [][3]string{{"<Dentista>", "2027-01-12T09:30", ""}, {"Reciclaje", "2027-01-05T20:00", "semanal"},
		{"Alquiler", "2026-10-31T10:00", "mensual"}, {"Pastilla", "2026-01-01T09:00", "diario"}} {
		f.post("/recordatorios/crear", url.Values{"texto": {x[0]}, "cuando": {x[1]}, "repetir": {x[2]}})
	}
	h := ve("2027-01-12")
	for _, q := range []string{"&lt;Dentista&gt;", "09:30", "Reciclaje", "cada semana", "sin eventos, 2 recordatorios"} {
		if !strings.Contains(h, q) {
			t.Errorf("el 12 no dice %q", q)
		}
	}
	if strings.Contains(h, "Pastilla") {
		t.Error("los diarios no tenían que salir")
	}
	// Del 28 de diciembre al 31 de enero: cuatro martes desde el 5, el 12 dos juntos, y el 31 dos veces.
	if n := strings.Count(h, "<em></em>"); n != 6 {
		t.Errorf("hay %d días con aro", n)
	}
	if h = ve("2027-02-28"); !strings.Contains(h, "Alquiler") || strings.Contains(ve("2027-02-27"), `href="/recordatorios"><span class="redondo de-campana`) {
		t.Error("el 31 en febrero es el 28")
	}
	if _, h = f.get("/calendario?dia=2027-01-04"); !strings.Contains(h, "recordatorio") {
		t.Error("lo que viene después no los trae")
	}
}

func TestUnRecordatorioQueSeRepite(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	ve := func() string { _, h := f.get("/recordatorios"); return h }
	if _, h := f.post("/recordatorios/crear", url.Values{"texto": {"Pagar"}, "repetir": {"mensual"}}); !strings.Contains(h, "No se ha guardado") {
		t.Fatal("sin hora no se puede repetir")
	}
	f.post("/recordatorios/crear", url.Values{"texto": {"Pagar"}, "cuando": {"2027-01-31T09:00"}, "repetir": {"mensual"}})
	h := ve()
	if !strings.Contains(h, "cada mes") {
		t.Fatal("no dice que se repite")
	}
	id := regexp.MustCompile(`name="id" value="(\d+-\d+)"`).FindStringSubmatch(h)[1]
	hora := func() string {
		return regexp.MustCompile(`type="datetime-local" name="cuando" value="([^"]*)"`).FindStringSubmatch(ve())[1]
	}
	_, h = f.post("/recordatorios/hecho", url.Values{"id": {id}, "hecho": {"1"}})
	era := regexp.MustCompile(`name="cuando" value="(\d+)"`).FindStringSubmatch(h)
	if era == nil || hora() != "2027-02-28T09:00" {
		t.Fatalf("tras completarlo toca el %s", hora())
	}
	// Corregir el texto no lo cambia de día del mes.
	f.post("/recordatorios/editar", url.Values{"id": {id}, "texto": {"Pagar el piso"}, "cuando": {"2027-02-28T09:00"}, "repetir": {"mensual"}})
	f.post("/recordatorios/hecho", url.Values{"id": {id}, "hecho": {"1"}})
	if hora() != "2027-03-31T09:00" {
		t.Errorf("en marzo tenía que volver al 31, y toca el %s", hora())
	}
	f.post("/recordatorios/hecho", url.Values{"id": {id}, "hecho": {"0"}, "cuando": {era[1]}})
	if hora() != "2027-01-31T09:00" {
		t.Errorf("deshacer lo deja el %s", hora())
	}
	f.post("/recordatorios/editar", url.Values{"id": {id}, "texto": {"Pagar el piso"}, "cuando": {"2027-01-31T09:00"}, "repetir": {""}})
	f.post("/recordatorios/hecho", url.Values{"id": {id}, "hecho": {"1"}})
	if strings.Contains(ve(), "Pagar el piso</span>") {
		t.Error("ya no se repite: al completarlo tenía que irse de la lista")
	}
}
