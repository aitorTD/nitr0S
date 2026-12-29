package consola_test

import (
	"net/url"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
)

func TestElHorarioDesdeElPanel(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	man := horario.FechaDe(time.Unix(1764300000, 0)) + 1 // el reloj de la prueba
	d := man.String()
	pagina := func(cuando horario.Fecha) string {
		_, html := f.get("/horario?dia=" + cuando.String())
		return html
	}
	f.post("/horario/crear", url.Values{"dia": {d}, "titulo": {"<Clase>"}, "inicio": {"09:00"}, "fin": {"11:00"},
		"cada": {string(rune('0' + man.Semana()))}})
	f.post("/horario/crear", url.Values{"dia": {d}, "titulo": {"Médico"}, "inicio": {"12:00"}, "fin": {"12:30"}})
	if h := pagina(man); !strings.Contains(h, "&lt;Clase&gt;") || !strings.Contains(h, "Médico") {
		t.Fatal("mañana no sale lo que se ha añadido, o sale sin escapar")
	}
	if h := pagina(man + 7); !strings.Contains(h, "&lt;Clase&gt;") || strings.Contains(h, "Médico") {
		t.Fatal("la semana que viene solo tiene que estar la clase")
	}
	if _, h := f.post("/horario/crear", url.Values{"dia": {d}, "titulo": {"Choca"}, "inicio": {"12:15"}, "fin": {"13:00"}}); !strings.Contains(h, "coinciden en el horario") {
		t.Error("dos cosas a la vez se han aceptado sin decir nada")
	}
	// Quitar la clase solo mañana deja lo demás, y no toca las otras semanas.
	f.post("/horario/cambiar", url.Values{"dia": {d}, "era": {"540"}, "ambito": {"semana"}, "quitar": {"salvo"}})
	if h := pagina(man); strings.Contains(h, "&lt;Clase&gt;") || !strings.Contains(h, "Médico") {
		t.Error("quitar solo ese día no ha dejado el resto como estaba")
	}
	if h := pagina(man + 7); !strings.Contains(h, "&lt;Clase&gt;") {
		t.Error("quitar solo ese día se la ha llevado de todas las semanas")
	}
	f.post("/horario/dia", url.Values{"dia": {d}, "seguir": {"1"}})
	if h := pagina(man); !strings.Contains(h, "&lt;Clase&gt;") || strings.Contains(h, "Médico") {
		t.Error("al dejarlo como la semana tenía que quedar solo la clase")
	}
	// Un formulario a medias no rompe ni borra nada.
	for _, v := range []url.Values{{}, {"dia": {d}}, {"dia": {d}, "era": {"540"}, "ambito": {"semana"}}, {"dia": {d}, "era": {"1"}, "quitar": {"1"}}} {
		if r, _ := f.post("/horario/cambiar", v); r.StatusCode >= 500 {
			t.Errorf("%v da %d", v, r.StatusCode)
		}
	}
	if h := pagina(man + 7); !strings.Contains(h, "&lt;Clase&gt;") {
		t.Error("un formulario a medias ha borrado la clase")
	}
}
