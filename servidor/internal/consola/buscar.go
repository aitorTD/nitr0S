package consola

import (
	"net/http"
	"net/url"
	"strings"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
)

// --- Buscar -----------------------------------------------------------------------

type hallazgo struct{ Texto, Meta, Ruta string }

type hallazgos struct {
	Titulo string
	Cosas  []hallazgo
	Mas    int
}

const topeHallazgos = 12 // de cada clase

var sinTildes = strings.NewReplacer("á", "a", "é", "e", "í", "i", "ó", "o", "ú", "u", "ü", "u")

func llano(s string) string { return sinTildes.Replace(strings.ToLower(s)) }

// buscarTodo mira en todo lo que hay. Vale con que estén todas las palabras, en el orden que sea.
func (c *Consola) buscarTodo(w http.ResponseWriter, r *http.Request) {
	q := limpio(r.URL.Query().Get("q"))
	if len(q) > 200 {
		q = strings.ToValidUTF8(q[:200], "")
	}
	datos := map[string]any{"Q": q}
	if q == "" {
		c.render(w, r, "buscar.html", datos)
		return
	}
	palabras := strings.Fields(llano(q))
	esta := func(textos ...string) bool {
		t := llano(strings.Join(textos, " "))
		for _, p := range palabras {
			if !strings.Contains(t, p) {
				return false
			}
		}
		return true
	}
	var grupos []hallazgos
	total := 0
	pon := func(titulo string, cosas []hallazgo) {
		total += len(cosas)
		if n := len(cosas); n > 0 {
			grupos = append(grupos, hallazgos{titulo, cosas[:min(n, topeHallazgos)], max(0, n-topeHallazgos)})
		}
	}

	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	for _, l := range []lista{compra, tareas} {
		var hs []hallazgo
		todas := c.filas(set, l, 0)
		for _, ver := range []string{verPendientes, verHechos} {
			for _, f := range vista(todas, ver) {
				if !esta(f.Texto) {
					continue
				}
				h := hallazgo{Texto: f.Texto, Meta: f.Hora, Ruta: l.Ruta + "?" + url.Values{"ver": {ver}, "mira": {f.Clave}}.Encode()}
				if f.Hecho {
					h.Meta = "Completado"
				}
				hs = append(hs, h)
			}
		}
		pon(l.Titulo, hs)
	}

	if es, err := c.calendario.Leer(); err == nil {
		var hs []hallazgo
		for i := len(es) - 1; i >= 0; i-- { // lo último, delante
			if e := es[i]; esta(e.Titulo, e.Lugar) {
				hs = append(hs, hallazgo{e.Titulo, enLetra(e.Dia) + " de " + e.Dia.String()[:4] + conPunto(e.Lugar), "/calendario?dia=" + e.Dia.String()})
			}
		}
		pon("Calendario", hs)
	}
	if h, err := c.horario.Leer(); err == nil {
		var hs []hallazgo
		hoy := c.horario.Hoy()
		for d, bs := range h.Semana {
			for _, b := range bs {
				if esta(b.Titulo, b.Lugar) {
					// La próxima vez que cae.
					f := hoy + horario.Fecha((d-hoy.Semana()+7)%7)
					hs = append(hs, hallazgo{b.Titulo, "Cada " + horario.NombresDias[d] + " · " + b.Horas() + conPunto(b.Lugar), "/horario?dia=" + f.String()})
				}
			}
		}
		for f := hoy - 31; f < hoy+366; f++ {
			for _, b := range h.Dias[f].Bloques {
				if esta(b.Titulo, b.Lugar) {
					hs = append(hs, hallazgo{b.Titulo, enLetra(f) + " · " + b.Horas() + conPunto(b.Lugar), "/horario?dia=" + f.String()})
				}
			}
		}
		pon("Horario", hs)
	}
	if ns, err := c.noticias.Lista(); err == nil {
		var hs []hallazgo
		for _, n := range ns {
			if esta(n.Titular, n.Cuerpo, n.Fuente) {
				hs = append(hs, hallazgo{n.Titular, n.Fecha.Local().Format("02-01-2006") + conPunto(n.Fuente), rutaNoticia(n.ID)})
			}
		}
		pon("Noticias", hs)
	}
	if ls, ajenos, err := c.libros.Lista(); err == nil {
		var hs []hallazgo
		for _, l := range ls {
			if esta(l.Titulo, l.Autor) {
				hs = append(hs, hallazgo{l.Titulo, l.Autor, "/libros"})
			}
		}
		for _, l := range ajenos {
			if esta(l.Titulo, l.Autor) {
				hs = append(hs, hallazgo{l.Titulo, l.Autor, "/libros"})
			}
		}
		pon("Libros", hs)
	}
	var ns []hallazgo
	for _, n := range notasDe(set, 0) {
		if esta(n.Texto) {
			ns = append(ns, hallazgo{n.Titulo, n.Resto, "/notas?mira=" + n.Clave})
		}
	}
	pon("Notas", ns)
	var hs, ts []hallazgo
	for _, p := range c.publicados() {
		b, _ := c.leerBanco(p.Hash)
		for _, x := range b.Preguntas {
			if esta(append([]string{x.Enunciado, p.Nombre}, x.Opciones...)...) {
				h := hallazgo{x.Enunciado, p.Nombre, rutaPregunta(p.Hash, x.QuestionID)}
				if p.Mazo {
					ts = append(ts, h)
				} else {
					hs = append(hs, h)
				}
			}
		}
	}
	pon("Preguntas", hs)
	pon("Tarjetas", ts)

	datos["Grupos"], datos["Total"] = grupos, total
	c.render(w, r, "buscar.html", datos)
}

func conPunto(s string) string {
	if s == "" {
		return ""
	}
	return " · " + s
}
