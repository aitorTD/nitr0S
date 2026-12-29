package consola

import (
	"errors"
	"fmt"
	"net/http"
	"strconv"

	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- Noticias ------------------------------------------------------------------
//
// Lo normal es que las escriba un agente por la API. Esta página es para ver qué
// hay y qué se ha leído, y para corregir o quitar a mano lo que haga falta.

func rutaNoticia(id uint64) string { return fmt.Sprintf("/noticias#n%d", id) }

type filaNoticia struct {
	noticias.Noticia
	Dia      string
	DeAgente bool
}

func (c *Consola) verNoticias(w http.ResponseWriter, r *http.Request) {
	ns, err := c.noticias.Lista()
	if err != nil {
		c.fallo(w, err)
		return
	}
	filas, sinLeer := make([]filaNoticia, 0, len(ns)), 0
	for _, n := range ns {
		if !n.Leida {
			sinLeer++
		}
		filas = append(filas, filaNoticia{n, n.Fecha.Local().Format("02-01-2006"), n.Autor >= store.BaseAgentes})
	}
	c.render(w, r, "noticias.html", map[string]any{
		"Filas": filas, "Total": len(filas), "SinLeer": sinLeer, "HayLeidas": sinLeer < len(filas),
		"Caben": noticias.MaxNoticias, "MaxTitular": noticias.MaxTitular, "MaxFuente": noticias.MaxFuente,
		"MaxContenido": noticias.MaxContenido,
	})
}

func (c *Consola) autorNoticias() noticias.Autor {
	return noticias.Autor{ID: c.cfg.ServerID, Tipo: opfmt.AuthorConsole}
}

// aNoticias vuelve a la página, con el motivo si no se pudo.
func (c *Consola) aNoticias(w http.ResponseWriter, r *http.Request, bien string, err error) {
	var no *noticias.Error
	switch {
	case errors.As(err, &no):
		c.ir(w, r, "/noticias", "No se ha guardado. "+frase(no.Mensaje))
		return
	case err != nil:
		c.fallo(w, err)
		return
	}
	c.avisar(r, aviso{Texto: bien})
	c.ir(w, r, "/noticias", "")
}

func (c *Consola) crearNoticia(w http.ResponseWriter, r *http.Request) {
	_, err := c.noticias.Anadir(c.autorNoticias(), []noticias.Entrada{{
		Titular: r.FormValue("titular"), Contenido: r.FormValue("contenido"), Fuente: r.FormValue("fuente"),
	}}, false)
	c.aNoticias(w, r, "Noticia añadida.", err)
}

func (c *Consola) editarNoticia(w http.ResponseWriter, r *http.Request) {
	id, _ := strconv.ParseUint(r.FormValue("id"), 10, 64)
	t, k, f := r.FormValue("titular"), r.FormValue("contenido"), r.FormValue("fuente")
	c.aNoticias(w, r, "Noticia guardada.", c.noticias.Editar(c.autorNoticias(), id,
		noticias.Cambio{Titular: &t, Contenido: &k, Fuente: &f}))
}

func (c *Consola) borrarNoticias(w http.ResponseWriter, r *http.Request) {
	id, _ := strconv.ParseUint(r.FormValue("id"), 10, 64)
	cuales := r.FormValue("cuales")
	n, err := c.noticias.Borrar(c.autorNoticias(), func(n noticias.Noticia) bool {
		return cuales == "todas" || (cuales == "leidas" && n.Leida) || (cuales == "" && n.ID == id)
	})
	bien := "No se ha borrado ninguna."
	if n > 0 {
		bien = fmt.Sprintf("Noticias borradas: %d.", n)
	}
	c.aNoticias(w, r, bien, err)
}
