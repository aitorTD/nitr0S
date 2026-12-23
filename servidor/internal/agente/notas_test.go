package agente_test

import (
	"net/http"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/notas"
)

func TestElAgenteLlevaLasNotas(t *testing.T) {
	f := nuevo(t)
	pide := func(metodo, ruta, cuerpo string, quiero int) map[string]any {
		t.Helper()
		c, out := f.pide(metodo, "/v1/agente/notas"+ruta, cuerpo, f.token)
		if c != quiero {
			t.Fatalf("%s %s: %d %v", metodo, ruta, c, out)
		}
		return out
	}
	dice := func(out map[string]any, que string) {
		t.Helper()
		if m := out["error"].(map[string]any)["mensaje"].(string); !strings.Contains(m, que) {
			t.Errorf("dice %q y no %q", m, que)
		}
	}
	r := pide("POST", "", `{"texto":" Viaje\r\nBillete a las 9 "}`, http.StatusCreated)
	k := r["clave"].(string)
	if v := r["campos"].(map[string]any)["texto"]; v != "Viaje\nBillete a las 9" {
		t.Errorf("guarda %q", v)
	}
	pide("PATCH", "/"+k, `{"texto":"Viaje\nBillete a las 10"}`, http.StatusOK)
	es := pide("GET", "", "", http.StatusOK)["elementos"].([]any)
	campos := es[0].(map[string]any)["campos"].(map[string]any)
	if len(es) != 1 || campos["texto"] != "Viaje\nBillete a las 10" || campos["tocada"] == nil {
		t.Errorf("sale %v", es)
	}
	dice(pide("PATCH", "/"+k, `{"tocada":"2026-01-01T00:00:00Z"}`, http.StatusBadRequest), "la pone el servidor")
	dice(pide("POST", "", `{"texto":""}`, http.StatusBadRequest), "una nota sin texto no es una nota")
	dice(pide("POST", "", `{"texto":"`+strings.Repeat("x", notas.Max+1)+`"}`, http.StatusBadRequest), "el tope son 1999")
	dice(pide("PATCH", "/9-9", `{"texto":"x"}`, http.StatusNotFound), "ninguna nota")
	pide("DELETE", "/"+k, "", http.StatusOK)
	dice(pide("PATCH", "/"+k, `{"texto":"x"}`, http.StatusConflict), "esa nota está borrada")
	for i := 0; i < notas.Cuantas; i++ {
		pide("POST", "", `{"texto":"x"}`, http.StatusCreated)
	}
	dice(pide("POST", "", `{"texto":"x"}`, http.StatusBadRequest), "ya hay 60 notas")

	as, err := f.db.Auditoria(0, 500)
	if err != nil {
		t.Fatal(err)
	}
	vio := map[string]string{}
	for _, a := range as {
		if a.Clave == k {
			vio[a.Accion] += a.Valor + "·"
		}
	}
	if vio["creó la nota"] == "" || vio["borró la nota"] == "" || vio["cambió la nota"] != "·Viaje··Viaje·" {
		t.Errorf("la auditoría dice %q", vio)
	}
}

func TestElAgentePublicaUnMazo(t *testing.T) {
	f := nuevo(t)
	const mazo = `{"bank_id":3,"nombre":"Capitales","preguntas":[{"question_id":3001,"bank_id":3,"enunciado":"Francia","opciones":["París"]}]}`
	const bancos = "/v1/agente/bancos"
	if c, r := f.pide("POST", bancos, mazo, f.token); c != http.StatusUnprocessableEntity ||
		!strings.Contains(r["errores"].([]any)[2].(string), "categoria=tarjetas") {
		t.Fatalf("sin categoría: %d %v", c, r)
	}
	if c, r := f.pide("POST", bancos+"?categoria=tai", mazo, f.token); c != http.StatusUnprocessableEntity {
		t.Fatalf("como test: %d %v", c, r)
	}
	if c, r := f.pide("POST", bancos+"?categoria=tarjetas", mazo, f.token); c != http.StatusCreated || r["categoria"] != "Tarjetas" {
		t.Fatalf("%d %v", c, r)
	}
	// La versión siguiente ya sabe que es un mazo.
	if c, r := f.pide("POST", bancos, strings.Replace(mazo, "París", "París, creo", 1), f.token); c != http.StatusCreated || r["categoria"] != "Tarjetas" {
		t.Fatalf("%d %v", c, r)
	}
}
