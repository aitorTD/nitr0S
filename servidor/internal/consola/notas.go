package consola

import (
	"fmt"
	"net/http"
	"net/url"
	"slices"
	"sort"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

// --- Notas ------------------------------------------------------------------------
//
// Lo largo se escribe aquí; en el aparato se leen y se les añade algo corto. Por eso, al
// guardar se mira que la nota siga siendo la que se abrió: si entre medias ha llegado algo
// del aparato, no se pisa.

type filaNota struct {
	Clave, Titulo, Resto, Texto string
	Version                     string // la del texto que se está viendo
	Cuando                      string
	Entregada, DeAgente         bool
	Abierta                     bool // con lo que se había escrito y no se guardó
	tocada                      time.Time
}

var deNotas = lista{Ruta: "/notas", Titulo: "Notas", tipo: notas.Tipo}

func versionNota(e *merge.Entity) string {
	op := e.Fields[notas.CampoTexto]
	return fmt.Sprintf("%d-%d-%d", op.FieldVersion, op.AuthorID, op.Lamport)
}

// notasDe son las que hay, la última que se ha tocado delante.
func notasDe(set *merge.Set, acked uint64) []filaNota {
	var out []filaNota
	for _, e := range set.Entities() {
		t := notas.Texto(e)
		if e.Type != notas.Tipo || e.Deleted() || t == "" {
			continue
		}
		f := filaNota{Clave: clave(e.ID), Texto: t, Version: versionNota(e), Entregada: !pendiente(e, acked),
			DeAgente: e.Fields[notas.CampoTexto].AuthorKind == opfmt.AuthorAgent, tocada: notas.Tocada(e)}
		f.Titulo, f.Resto = notas.Partir(t)
		if r := []rune(limpio(f.Resto)); len(r) > 90 {
			f.Resto = strings.TrimSpace(string(r[:90])) + "…"
		} else {
			f.Resto = string(r)
		}
		out = append(out, f)
	}
	slices.Reverse(out) // a la misma hora, la última que se creó
	sort.SliceStable(out, func(i, j int) bool { return out[i].tocada.After(out[j].tocada) })
	return out
}

func (c *Consola) verNotas(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	fs, sin := notasDe(set, c.aparato().Acked), 0
	// El aviso lo recoge render; aquí solo hace falta saber de quién es el borrador.
	c.mu.Lock()
	a := c.avisos[sesion(r)]
	c.mu.Unlock()
	nueva := ""
	if a.De == "" {
		nueva = a.Borrador
	}
	for i := range fs {
		if !fs[i].tocada.IsZero() {
			fs[i].Cuando = cuando(c.cfg.Now(), fs[i].tocada)
		}
		if !fs[i].Entregada {
			sin++
		}
		if a.Borrador != "" && a.De == fs[i].Clave {
			fs[i].Texto, fs[i].Abierta = a.Borrador, true
		}
	}
	c.render(w, r, "notas.html", map[string]any{"Filas": fs, "Mira": r.URL.Query().Get("mira"), "Nueva": nueva,
		"SinEntregar": sin, "MarcarEntrega": sin < len(fs), "Caben": notas.Cuantas, "Max": notas.Max})
}

// guardarNota crea una, o cambia la que diga el formulario. Lo que no se puede guardar vuelve
// a su caja: no se pierde nada de lo escrito.
func (c *Consola) guardarNota(w http.ResponseWriter, r *http.Request) {
	t := notas.Limpiar(r.FormValue("texto"))
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	no := func(de, porque string) {
		c.avisar(r, aviso{Texto: "No se ha guardado. " + frase(porque), Malo: true, Borrador: t, De: de})
		destino := deNotas.Ruta
		if de != "" {
			destino += "?mira=" + url.QueryEscape(de)
		}
		http.Redirect(w, r, destino, http.StatusSeeOther)
	}
	if r.FormValue("id") == "" {
		if err := notas.Revisar(set, opfmt.EntityID{}, t); err != nil {
			no("", err.Error())
			return
		}
		e, err := c.nueva(deNotas, []cambio{{notas.CampoTexto, []byte(t)}, {notas.CampoTocada, notas.Ahora(c.cfg.Now())}})
		if err != nil {
			c.fallo(w, err)
			return
		}
		c.avisar(r, aviso{Texto: "Nota guardada."})
		c.ir(w, r, deNotas.Ruta+"?mira="+clave(e), "")
		return
	}
	e, err := c.buscar(r, deNotas)
	switch {
	case err != nil || e.Deleted():
		no("", "la nota ya no existe. El texto se ha conservado en «Nueva nota»")
		return
	case r.FormValue("version") != versionNota(e):
		no("", "la nota se ha modificado mientras la editabas. Tu texto está en «Nueva nota» para que puedas combinarlos")
		return
	}
	k := clave(e.ID)
	if t != notas.Texto(e) {
		if err := notas.Revisar(set, e.ID, t); err != nil {
			no(k, err.Error())
			return
		}
		if err = c.emitir(opfmt.OpSetField, e.ID, notas.Tipo, notas.CampoTexto, []byte(t)); err == nil {
			err = c.emitir(opfmt.OpSetField, e.ID, notas.Tipo, notas.CampoTocada, notas.Ahora(c.cfg.Now()))
		}
		if err != nil {
			c.fallo(w, err)
			return
		}
	}
	c.avisar(r, aviso{Texto: "Nota guardada."})
	c.ir(w, r, deNotas.Ruta+"?mira="+k, "")
}

func (c *Consola) borrarNota(w http.ResponseWriter, r *http.Request) {
	e, err := c.buscar(r, deNotas)
	if err != nil || e.Deleted() {
		c.ir(w, r, deNotas.Ruta, "Esa nota ya no existe.")
		return
	}
	if err := c.emitir(opfmt.OpDelete, e.ID, notas.Tipo, campoBorrado, []byte{1}); err != nil {
		c.fallo(w, err)
		return
	}
	c.avisar(r, aviso{Texto: "«" + nombreDe(e) + "» borrada.", Volver: &deshacer{Ruta: "/notas/recuperar", ID: clave(e.ID)}})
	c.ir(w, r, deNotas.Ruta, "")
}

// recuperarNota la vuelve a crear, como en las listas: el aparato puede haberla olvidado ya.
func (c *Consola) recuperarNota(w http.ResponseWriter, r *http.Request) {
	e, err := c.buscar(r, deNotas)
	if err != nil || !e.Deleted() {
		c.ir(w, r, deNotas.Ruta, "Esa nota no estaba borrada.")
		return
	}
	campos := []cambio{{notas.CampoTexto, []byte(notas.Texto(e))}}
	if v, ok := e.Field(notas.CampoTocada); ok {
		campos = append(campos, cambio{notas.CampoTocada, v})
	}
	n, err := c.nueva(deNotas, campos)
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.avisar(r, aviso{Texto: "«" + nombreDe(e) + "» recuperada."})
	c.ir(w, r, deNotas.Ruta+"?mira="+clave(n), "")
}
