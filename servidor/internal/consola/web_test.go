package consola_test

import (
	"context"
	"encoding/json"
	"fmt"
	"net/http"
	"net/url"
	"regexp"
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
	debe(t, h, "No hay artículos pendientes", "Deshacer", `name="a" value="inicio"`)
	resp, h = f.post("/listas/crear", url.Values{"texto": {" "}, "a": {"inicio"}})
	esInicio(resp)
	debe(t, h, "Escribe un texto")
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
	debe(t, h, "No hay actividades previstas para hoy ni para mañana")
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
	debe(t, h, "Próximas actividades de hoy", "<b>Ahora</b>", "Todos los recordatorios pendientes son de hoy")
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
	debe(t, h, "Sin resultados para «&lt;script&gt;x»")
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
	debe(t, h, "Marca cuál es la correcta")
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
	debe(t, h, "se ha modificado")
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
	debe(t, h, "Es la única pregunta del banco")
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
func (c *cieloFijo) Poner(codigo string, sigue bool) (tiempo.Lugar, error) {
	if codigo == "99999" {
		return tiempo.Lugar{}, tiempo.ErrLugar
	}
	l := tiempo.Lugar{Codigo: codigo, Nombre: "El " + codigo, Sigue: sigue}
	c.Dato.Lugar, c.Ciudad = l, l.Nombre
	return l, nil
}

func TestCambiarElLugar(t *testing.T) {
	c := &cieloFijo{tiempo.Dato{Ciudad: "Granada", MedidoEn: 1764300000, Elaborado: 1764295000, Lugar: tiempo.DeFabrica}}
	f := conTiempo(t, c)
	f.entrar()
	_, h := f.get("/clima")
	debe(t, h, "Granada, Andalucía", "Previsión de AEMET", `href="https://www.aemet.es/"`)
	noDebe(t, h, `name="codigo"`, "dejará de hacerlo")
	_, h = f.get("/clima?q=ja%C3%A9n")
	debe(t, h, `id="lugar" style="margin-bottom:22px" open`, `name="codigo" value="23050" aria-label="Jaén, Andalucía"`)
	// Según se escribe sale solo la lista, y es la misma.
	_, trozo := f.get("/clima/lugares?q=ja%C3%A9n")
	if !strings.HasPrefix(trozo, `<ul class="filas" id="lugares">`) || !strings.Contains(h, trozo) {
		t.Errorf("no es la misma lista:\n%s", trozo)
	}
	_, h = f.get("/clima/lugares?q=%3Cb%3Exyzzy")
	debe(t, h, "ningún municipio con ese nombre")
	if _, h = f.get("/clima/lugares?q="); strings.Contains(h, "<li") {
		t.Errorf("sin buscar nada: %s", h)
	}
	_, h = f.post("/clima/lugar", url.Values{"codigo": {"23050"}})
	debe(t, h, "<h1>El 23050</h1>")
	_, h = f.post("/clima/lugar", url.Values{"codigo": {"99999"}})
	debe(t, h, "Ese lugar no vale.", "<h1>El 23050</h1>")
}

func TestSeguirLaUbicacion(t *testing.T) {
	c := &cieloFijo{tiempo.Dato{Ciudad: "Granada", MedidoEn: 1764300000, Lugar: tiempo.DeFabrica}}
	f := conTiempo(t, c)
	if _, h := f.post("/clima/aqui", url.Values{"activa": {"1"}, "lat": {"37.77"}, "lon": {"-3.79"}}); c.Dato.Lugar != tiempo.DeFabrica {
		t.Fatalf("se puede sin entrar: %s", h)
	}
	f.entrar()
	_, h := f.get("/ajustes")
	debe(t, h, `id="ubicacion"`, "Granada, Andalucía", `role="switch" id="aqui">`)
	manda := func(activa, lat, lon string, codigo int, dice string) {
		t.Helper()
		r, h := f.post("/clima/aqui", url.Values{"activa": {activa}, "lat": {lat}, "lon": {lon}})
		if r.StatusCode != codigo || !strings.Contains(h, dice) {
			t.Errorf("%q %s,%s: %d %s", activa, lat, lon, r.StatusCode, h)
		}
	}
	manda("", "37.77", "-3.79", 409, "a mano")
	manda("1", "", "", 400, "Falta la posición.")
	manda("1", "NaN", "0", 400, "Ese lugar no vale")
	manda("1", "48.85", "2.35", 400, "los municipios de España.")
	if c.Dato.Lugar != tiempo.DeFabrica {
		t.Fatalf("un fallo ha cambiado el lugar: %+v", c.Dato.Lugar)
	}
	manda("1", "37.77", "-3.79", 200, `"codigo":"23050"`)
	if !c.Dato.Lugar.Sigue {
		t.Error("no se apunta que lo pone un dispositivo")
	}
	_, h = f.get("/ajustes")
	debe(t, h, `id="aqui" data-sigue>`)
	_, h = f.get("/clima")
	debe(t, h, "dejará de hacerlo")
	manda("", "37.18", "-3.6", 200, `"codigo":"18087"`)
	manda("0", "", "", 200, `"codigo":"18087"`) // se queda donde estaba
	manda("", "37.77", "-3.79", 409, "a mano")
	// Elegir uno a mano manda sobre el dispositivo.
	manda("1", "37.77", "-3.79", 200, `"codigo":"23050"`)
	f.post("/clima/lugar", url.Values{"codigo": {"18087"}})
	manda("", "37.77", "-3.79", 409, "a mano")
}

func TestCuandoSeSincroniza(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, h := f.get("/ajustes")
	debe(t, h, `<option value="1" selected>Cada 30 min`, `<option value="1" selected>A una hora fija`, `name="hora" value="07:00"`)
	noDebe(t, h, "Se aplicará al sincronizar")
	_, h = f.post("/ajustes/sincronizar", url.Values{"sola": {"1"}, "casa": {"0"}, "fuera": {"5"}, "cada": {"1"}, "hora": {"22:35"}})
	debe(t, h, `<option value="0" selected>Cada 15 min`, `<option value="5" selected>Una vez al día`, `name="hora" value="22:35"`, "Se aplicará al sincronizar")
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
	debe(t, h, "No se ha podido descargar la previsión")

	// Son las 03:20 UTC del viernes 28, y allí las 15:20: la hora que vale es la de allí.
	p := &tiempo.Prevision{Desfase: 12 * 3600, Primer: time.Date(2025, 11, 27, 0, 0, 0, 0, time.UTC)}
	nada := tiempo.Mitad{Cielo: tiempo.SinDato, Prob: tiempo.SinDato}
	for i := 0; i < 5; i++ {
		p.Dias = append(p.Dias, tiempo.Dia{Cielo: byte(4 + i), Max: int8(30 + i), Min: int8(-i), Prob: tiempo.SinDato,
			Litros: tiempo.SinLitros, Viento: tiempo.SinDato, Mitades: [2]tiempo.Mitad{nada, nada}})
	}
	p.Dias[1].Litros, p.Dias[1].Viento, p.Dias[1].Amanece, p.Dias[1].Anochece = 25, 19, 500, 1075
	p.Dias[3].Mitades = [2]tiempo.Mitad{{Cielo: tiempo.CieloNiebla, Prob: 5}, {Cielo: tiempo.CieloTormenta, Prob: 60}}
	for k := 0; k < 26; k++ { // hasta las seis del cuarto día
		p.Tramos = append(p.Tramos, tiempo.Tramo{Cielo: tiempo.CieloDespejado, Grados: int8(k), Prob: byte(k)})
	}
	f = conTiempo(t, &cieloFijo{tiempo.Dato{Grados: 7, Ciudad: "Granada", MedidoEn: 1764300000, Cielo: tiempo.CieloNieve, Prevision: p}})
	f.entrar()
	_, h = f.get("/clima")
	debe(t, h, "Granada", "Nieve", ">hoy<", ">mañana<", " · 2,5 mm · viento 19 km/h · sol de 08:20 a 17:55")
	noDebe(t, h, "255", "6553", "Llovizna</b>", ">12°<") // el de ayer, y las doce de hoy
	horas, resto, _ := strings.Cut(h, "Próximos días")
	_, horas, _ = strings.Cut(horas, "Próximas horas")
	debe(t, horas, "--n:8", ">Ahora<", "<b>7°</b><span>13%</span>", ">18:00<", ">00:00<", ">20°<")                                                                                                                  // y un día por delante
	debe(t, horas, `<span>18:00</span><svg class="ico" role="img" aria-label="Despejado"><use href="#i-cielo0n"/>`, `<span>00:00</span><svg class="ico" role="img" aria-label="Despejado"><use href="#i-cielo0"/>`) // de ese día no se sabe el sol
	noDebe(t, horas, ">15:00<", ">13°<", ">21°<")
	debe(t, resto, "--n:3", "--n:2", ">Tarde<", "<b>Tormenta</b><span>60%</span>")
	if n := strings.Count(resto, `class="horas-cielo"`); n != 3 { // hoy, mañana y el de las mitades
		t.Errorf("%d días con ratos", n)
	}
	_, js := f.get("/tiempo")
	debe(t, js, `"cielo":7`, `"dibujo":"7"`, `"nombre":"Nieve"`, `"grados":7`)
	for _, s := range regexp.MustCompile(`#i-cielo\w+`).FindAllString(h, -1) {
		debe(t, h, `<symbol id="`+s[1:]+`"`)
	}
	// Cada cielo tiene su dibujo, y los que llevan sol, otro para la noche.
	dibujos := map[string]string{}
	for _, m := range regexp.MustCompile(`<symbol id="i-cielo(\w+)" viewBox="0 0 24 24"><path d="([^"]+)"`).FindAllStringSubmatch(h, -1) {
		if otro := dibujos[m[2]]; otro != "" {
			t.Errorf("%s y %s son iguales", otro, m[1])
		}
		dibujos[m[2]] = m[1]
	}
	for _, c := range strings.Fields("0 0n 1 1n 2 3 4 5 6 6n 7 8 9 9n") {
		debe(t, h, `<symbol id="i-cielo`+c+`"`)
	}
	if len(dibujos) != 14 {
		t.Errorf("hay %d dibujos: %v", len(dibujos), dibujos)
	}
}
