package consola_test

import (
	"context"
	"encoding/json"
	"fmt"
	"net/http"
	"net/url"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/banco"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

func debe(t *testing.T, h string, trozos ...string) {
	t.Helper()
	for _, q := range trozos {
		if !strings.Contains(h, q) {
			t.Errorf("falta %q", q)
		}
	}
}

func noDebe(t *testing.T, h string, trozos ...string) {
	t.Helper()
	for _, q := range trozos {
		if strings.Contains(h, q) {
			t.Errorf("sobra %q", q)
		}
	}
}

// Lo que se hace en el inicio se queda en el inicio, deshacer incluido.
func TestElInicioSeUsa(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	esInicio := func(resp *http.Response) {
		t.Helper()
		if resp.Request.URL.Path != "/" {
			t.Errorf("acaba en %s", resp.Request.URL)
		}
	}
	resp, h := f.post("/listas/crear", url.Values{"texto": {"Pan"}, "a": {"inicio"}})
	esInicio(resp)
	debe(t, h, "Pan</span>", "1 pendiente<")
	resp, h = f.post("/listas/hecho", url.Values{"id": {"1-1"}, "hecho": {"1"}, "a": {"inicio"}})
	esInicio(resp)
	debe(t, h, "No queda nada por comprar", "Deshacer", `name="a" value="inicio"`)
	resp, h = f.post("/listas/crear", url.Values{"texto": {" "}, "a": {"inicio"}})
	esInicio(resp)
	debe(t, h, "sin texto")
	// Otra dirección no cuela.
	if resp, _ = f.post("/listas/crear", url.Values{"texto": {"x"}, "a": {"//otro.sitio"}}); resp.Request.URL.Path != "/listas" {
		t.Errorf("acaba en %s", resp.Request.URL)
	}
}

// La tira junta lo de hoy por horas; si no queda nada, enseña mañana.
func TestLaTiraDelDia(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	hoy := time.Unix(1764300000, 0).Local()
	d := func(n int) string { return hoy.AddDate(0, 0, n).Format("2006-01-02") }
	hora := func(n int) string { return hoy.Add(time.Duration(n) * time.Hour).Format("15:04") }
	_, h := f.get("/")
	debe(t, h, "No hay nada para hoy ni para mañana")
	f.post("/calendario/crear", url.Values{"titulo": {"Dentista"}, "dia": {d(1)}, "inicio": {"10:00"}, "fin": {"11:00"}})
	_, h = f.get("/")
	debe(t, h, "<h2>Mañana</h2>", "Dentista")
	if hoy.Add(3*time.Hour).Day() != hoy.Day() || hoy.Add(-2*time.Hour).Day() != hoy.Day() {
		t.Skip("en este huso, esa hora está pegada a la medianoche")
	}
	f.post("/calendario/crear", url.Values{"titulo": {"Pasado"}, "dia": {d(0)}, "inicio": {hora(-2)}, "fin": {hora(-1)}})
	f.post("/calendario/crear", url.Values{"titulo": {"Viaje"}, "dia": {d(-1)}, "hasta": {d(1)}})
	f.post("/horario/crear", url.Values{"titulo": {"Clase"}, "dia": {d(0)}, "inicio": {hora(-1)}, "fin": {hora(1)}})
	f.post("/recordatorios/crear", url.Values{"texto": {"Pastilla"}, "cuando": {d(0) + "T" + hora(2)}})
	_, h = f.get("/")
	debe(t, h, "Lo que queda de hoy", "<b>Ahora</b>", "Todos son de hoy")
	tira := h[strings.Index(h, `<ul class="dia">`):]
	tira = tira[:strings.Index(tira, "</ul>")]
	noDebe(t, tira, "Pasado", "Dentista")
	a, b, c := strings.Index(tira, "Viaje"), strings.Index(tira, "Clase"), strings.Index(tira, ">Pastilla<")
	if a < 0 || b < a || c < b {
		t.Errorf("mal orden: %d %d %d", a, b, c)
	}
}

func TestBuscarEnTodo(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/listas/crear", url.Values{"texto": {"Café molido"}})
	f.post("/recordatorios/crear", url.Values{"texto": {"Limpiar la cafetera"}})
	f.post("/noticias/crear", url.Values{"titular": {"Sube el precio"}, "contenido": {"El del CAFÉ, otra vez."}})
	f.post("/calendario/crear", url.Values{"titulo": {"Café con Marta"}, "dia": {"2025-12-01"}})
	f.post("/bancos", url.Values{"json": {bancoJSON}, "categoria": {"tai"}})
	_, h := f.get("/buscar?q=" + url.QueryEscape("cafe"))
	debe(t, h, "4 resultados", "Café molido", "cafetera", "Sube el precio", "Café con Marta", `/calendario?dia=2025-12-01`)
	_, h = f.get("/buscar?q=diputados")
	debe(t, h, "Preguntas", "/bancos/ver?hash=")
	_, h = f.get("/buscar?q=" + url.QueryEscape("<script>x"))
	debe(t, h, "Nada para «&lt;script&gt;x»")
	if resp, _ := f.get("/buscar"); resp.StatusCode != http.StatusOK {
		t.Error("sin nada que buscar no abre")
	}
}

func TestCorregirUnBancoPregunta(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	vigente := func() (string, banco.Banco) {
		t.Helper()
		_, h := f.get("/bancos")
		i := strings.Index(h, "/bancos/ver?hash=")
		if i < 0 {
			t.Fatal("no hay ningún banco")
		}
		hash := h[i+17 : i+17+64]
		crudo, _, _ := f.db.Bajar(hash)
		var b banco.Banco
		if err := json.Unmarshal(crudo, &b); err != nil {
			t.Fatal(err)
		}
		if _, errs := banco.Validar(crudo, nil); errs != nil {
			t.Fatal(errs)
		}
		return hash, b
	}
	_, h := f.post("/bancos/nuevo", url.Values{"nombre": {"Redes"}, "categoria": {"tai"}, "enunciado": {"¿Uno?"}, "opcion": {"a", "b"}})
	debe(t, h, "marca cuál es la correcta")
	_, h = f.post("/bancos/nuevo", url.Values{"nombre": {"Redes"}, "categoria": {"tai"}, "enunciado": {"¿Uno?"}, "opcion": {"a", "", "b < c & d"}, "correcta": {"2"}})
	debe(t, h, "Banco creado", "B. b &lt; c &amp; d")
	hash, b := vigente()
	uno := b.Preguntas[0].QuestionID
	if crudo, _, _ := f.db.Bajar(hash); !strings.Contains(string(crudo), "b < c & d") {
		t.Errorf("escapa de más: %s", crudo)
	}

	mas := func(extra url.Values) url.Values {
		v := url.Values{"hash": {hash}, "enunciado": {"¿Dos?"}, "opcion": {"x", "y"}, "correcta": {"0"}}
		for k, x := range extra {
			v[k] = x
		}
		return v
	}
	_, h = f.post("/bancos/pregunta", mas(nil))
	debe(t, h, "Pregunta añadida")
	viejo := hash
	hash, b = vigente()
	dos := b.Preguntas[1].QuestionID
	if dos == uno || b.Preguntas[0].QuestionID != uno {
		t.Fatalf("identificadores: %d y %d", b.Preguntas[0].QuestionID, dos)
	}
	// Con la página de antes abierta no se pisa lo nuevo.
	_, h = f.post("/bancos/pregunta", mas(url.Values{"hash": {viejo}}))
	debe(t, h, "ha cambiado")
	// Corregir conserva el número, que es a lo que va atado el progreso.
	f.post("/bancos/pregunta", mas(url.Values{"id": {fmt.Sprint(uno)}, "enunciado": {"¿Uno, bien?"}}))
	hash, b = vigente()
	if b.Preguntas[0].QuestionID != uno || b.Preguntas[0].Enunciado != "¿Uno, bien?" || len(b.Preguntas) != 2 {
		t.Fatalf("%+v", b.Preguntas)
	}
	// Y el de una borrada no vuelve a salir.
	f.post("/bancos/pregunta", mas(url.Values{"id": {fmt.Sprint(dos)}, "quitar": {"1"}}))
	hash, _ = vigente()
	f.post("/bancos/pregunta", mas(nil))
	hash, b = vigente()
	if b.Preguntas[1].QuestionID == dos {
		t.Error("ha reutilizado el identificador de una borrada")
	}
	f.post("/bancos/pregunta", mas(url.Values{"id": {fmt.Sprint(b.Preguntas[1].QuestionID)}, "quitar": {"1"}}))
	hash, _ = vigente()
	_, h = f.post("/bancos/pregunta", mas(url.Values{"id": {fmt.Sprint(uno)}, "quitar": {"1"}}))
	debe(t, h, "Es la única que queda")
	_, h = f.post("/bancos/nombre", url.Values{"hash": {hash}, "nombre": {"Redes 2"}, "categoria": {"psicologia"}})
	debe(t, h, "<h1>Redes 2</h1>", "Test Psicología")
	f.post("/bancos/nuevo", url.Values{"nombre": {"Otro"}, "categoria": {"tai"}, "enunciado": {"¿?"}, "opcion": {"a", "b"}, "correcta": {"0"}})
	if _, h = f.get("/bancos"); strings.Count(h, "/bancos/ver?hash=") != 2 {
		t.Error("el nuevo ha pisado al que había")
	}
}

type cieloFijo struct{ tiempo.Dato }

func (c *cieloFijo) Actual(context.Context) (tiempo.Dato, error) { return c.Dato, nil }
func (c *cieloFijo) Lugar() tiempo.Lugar                         { return c.Dato.Lugar }
func (c *cieloFijo) Poner(l tiempo.Lugar) (tiempo.Lugar, error) {
	if l.Lat > 90 {
		return l, tiempo.ErrLugar
	}
	c.Dato.Lugar, c.Ciudad = l, l.Nombre
	return l, nil
}
func (c *cieloFijo) Buscar(_ context.Context, q string) ([]tiempo.Lugar, error) {
	if q == "Nada" {
		return nil, nil
	}
	return []tiempo.Lugar{{Nombre: q, Region: "Región <b>", Lat: 1.5, Lon: -2}}, nil
}

func TestCambiarElLugar(t *testing.T) {
	c := &cieloFijo{tiempo.Dato{Ciudad: "Granada", MedidoEn: 1764300000, Lugar: tiempo.DeFabrica}}
	f := conTiempo(t, c)
	f.entrar()
	_, h := f.get("/clima")
	debe(t, h, "Granada, Andalucía, España", "Open-Meteo")
	noDebe(t, h, `aria-label="Usar`)
	_, h = f.get("/clima?q=Ja%C3%A9n")
	debe(t, h, `name="nombre" value="Jaén"`, `name="lat" value="1.5"`, `name="lon" value="-2"`, "Región &lt;b&gt;")
	if _, h = f.get("/clima?q=Nada"); !strings.Contains(h, "ningún sitio que se llame «Nada»") {
		t.Error("no dice que no lo encuentra")
	}
	_, h = f.post("/clima/lugar", url.Values{"nombre": {"Jaén"}, "region": {"España"}, "lat": {"37,77"}, "lon": {"-3.79"}})
	debe(t, h, "<h1>Jaén</h1>", "Jaén, España")
	if c.Dato.Lugar != (tiempo.Lugar{Nombre: "Jaén", Region: "España", Lat: 37.77, Lon: -3.79}) {
		t.Errorf("queda %+v", c.Dato.Lugar)
	}
	_, h = f.post("/clima/lugar", url.Values{"nombre": {"x"}, "lat": {"norte"}, "lon": {"1"}})
	debe(t, h, "son números", "<h1>Jaén</h1>")
	_, h = f.post("/clima/lugar", url.Values{"nombre": {"x"}, "lat": {"95"}, "lon": {"1"}})
	debe(t, h, "Ese lugar no vale.", "<h1>Jaén</h1>")
}

func TestCuandoSeSincroniza(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, h := f.get("/ajustes")
	debe(t, h, `<option value="1" selected>Cada 30 min`, `<option value="1" selected>A una hora`, `name="hora" value="07:00"`)
	noDebe(t, h, "Llega al sincronizar")
	_, h = f.post("/ajustes/sincronizar", url.Values{"sola": {"1"}, "casa": {"0"}, "fuera": {"5"}, "cada": {"1"}, "hora": {"22:35"}})
	debe(t, h, `<option value="0" selected>Cada 15 min`, `<option value="5" selected>Una vez al día`, `name="hora" value="22:35"`, "Llega al sincronizar")
	_, h = f.post("/ajustes/sincronizar", url.Values{"cada": {"1"}, "hora": {"25:00"}})
	debe(t, h, "no es una hora", `name="hora" value="22:35"`)
	_, h = f.post("/ajustes/sincronizar", url.Values{"casa": {"9"}})
	debe(t, h, "no se ha podido guardar")
	_, h = f.post("/ajustes/sincronizar", url.Values{"cada": {"0"}, "hora": {"22:35"}})
	debe(t, h, `<option value="0" selected>No`)
}

func TestElTiempo(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, h := f.get("/clima")
	debe(t, h, "Todavía no se ha podido bajar")

	hoy := time.Unix(1764300000, 0).Local()
	p := &tiempo.Prevision{Primer: time.Date(hoy.Year(), hoy.Month(), hoy.Day()-1, 0, 0, 0, 0, time.UTC)}
	for i := 0; i < 3; i++ {
		p.Dias = append(p.Dias, tiempo.Dia{Cielo: byte(6 + i), Max: int8(10 + i), Min: int8(-i), Prob: tiempo.SinDato, Litros: 25})
	}
	f = conTiempo(t, &cieloFijo{tiempo.Dato{Grados: 7, Ciudad: "Granada", MedidoEn: 1764300000, Cielo: tiempo.CieloNieve, Prevision: p}})
	f.entrar()
	_, h = f.get("/clima")
	debe(t, h, "Granada", "Nieve", ">hoy<", ">mañana<", "2,5 mm")
	noDebe(t, h, "255%", "Chubascos") // ese era el de ayer
	_, js := f.get("/tiempo")
	debe(t, js, `"cielo":7`, `"nombre":"Nieve"`, `"grados":7`)
}
