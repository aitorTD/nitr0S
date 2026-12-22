package agente

import (
	"encoding/json"
	"errors"
	"net/http"
	"strconv"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- Noticias ------------------------------------------------------------------
//
// Fuera del CRUD de los demás porque no son entidades del registro: se guardan
// aparte y al aparato le llega el documento entero. Ver el paquete noticias.
//
// PUT es la ruta pensada para el día a día: «estas son las noticias de hoy», en una
// petición, y lo que no venga se borra. Por eso pide el ámbito de borrar.

func (s *Servidor) rutasNoticias(mux Enrutador) {
	mux.HandleFunc("GET /v1/agente/noticias", s.con(store.AmbitoLeer, s.listarNoticias))
	mux.HandleFunc("POST /v1/agente/noticias", s.con(store.AmbitoEscribir, s.ponerNoticias(false)))
	mux.HandleFunc("PUT /v1/agente/noticias", s.con(store.AmbitoBorrar, s.ponerNoticias(true)))
	mux.HandleFunc("PATCH /v1/agente/noticias/{clave}", s.con(store.AmbitoEscribir, s.editarNoticia))
	mux.HandleFunc("DELETE /v1/agente/noticias/{clave}", s.con(store.AmbitoBorrar, s.borrarNoticia))
	mux.HandleFunc("DELETE /v1/agente/noticias", s.con(store.AmbitoBorrar, s.borrarNoticias))
}

var tablaNoticias = []entradaRuta{
	{"GET    /v1/agente/noticias", store.AmbitoLeer},
	{"POST   /v1/agente/noticias", store.AmbitoEscribir},
	{"PUT    /v1/agente/noticias", store.AmbitoBorrar},
	{"PATCH  /v1/agente/noticias/{clave}", store.AmbitoEscribir},
	{"DELETE /v1/agente/noticias/{clave}", store.AmbitoBorrar},
	{"DELETE /v1/agente/noticias", store.AmbitoBorrar},
}

const (
	formaNoticia  = "una noticia es {\"titular\", \"contenido\", \"fuente\"?, \"fecha\"?}; se manda una, o una lista"
	notaNoticias  = "guardado en la Pi; el aparato lo tendrá en su próxima sincronización"
	ayudaBorrarlo = "DELETE /v1/agente/noticias?cuales=leidas o ?cuales=todas; para una sola, /v1/agente/noticias/{clave}"
)

type noticiaJSON struct {
	Titular   *string `json:"titular"`
	Contenido *string `json:"contenido"`
	Fuente    *string `json:"fuente"`
	Fecha     *string `json:"fecha"`
}

func (n noticiaJSON) cambio() (noticias.Cambio, error) {
	c := noticias.Cambio{Titular: n.Titular, Contenido: n.Contenido, Fuente: n.Fuente}
	if n.Fecha != nil && *n.Fecha != "" {
		t, err := time.Parse(time.RFC3339, *n.Fecha)
		if err != nil {
			t, err = time.ParseInLocation("2006-01-02", *n.Fecha, time.Local)
		}
		if err != nil {
			return c, errCampo("«fecha» es un día (2026-12-24) o una hora en RFC 3339 (2026-12-24T09:00:00Z)")
		}
		c.Fecha = &t
	}
	return c, nil
}

func (n noticiaJSON) entrada() (noticias.Entrada, error) {
	c, err := n.cambio()
	if err != nil {
		return noticias.Entrada{}, err
	}
	var e noticias.Entrada
	if c.Titular != nil {
		e.Titular = *c.Titular
	}
	if c.Contenido != nil {
		e.Contenido = *c.Contenido
	}
	if c.Fuente != nil {
		e.Fuente = *c.Fuente
	}
	if c.Fecha != nil {
		e.Fecha = *c.Fecha
	}
	return e, nil
}

func leerNoticias(r *http.Request, destino any) error {
	d := json.NewDecoder(http.MaxBytesReader(nil, r.Body, 1<<20))
	d.DisallowUnknownFields()
	if err := d.Decode(destino); err != nil {
		return errCampo("no se entiende el cuerpo: " + err.Error())
	}
	return nil
}

func autorDe(a ctxAgente) noticias.Autor {
	return noticias.Autor{ID: a.AuthorID, Tipo: opfmt.AuthorAgent}
}

func (s *Servidor) falloNoticias(w http.ResponseWriter, err error) {
	var e *noticias.Error
	if !errors.As(err, &e) {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	estado := http.StatusBadRequest
	switch e.Codigo {
	case "NO-ESTA":
		estado = http.StatusNotFound
	case "NO-CABE", "REPETIDA":
		estado = http.StatusConflict
	}
	s.fallo(w, estado, e.Codigo, e.Mensaje, formaNoticia)
}

func (s *Servidor) listarNoticias(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	ns, err := s.noticias.Lista()
	if err != nil {
		s.falloNoticias(w, err)
		return
	}
	out, sinLeer := []map[string]any{}, 0
	for _, n := range ns {
		if !n.Leida {
			sinLeer++
		} else if r.URL.Query().Get("pendientes") == "1" {
			continue
		}
		out = append(out, map[string]any{
			"clave": strconv.FormatUint(n.ID, 10), "titular": n.Titular, "contenido": n.Cuerpo,
			"fuente": n.Fuente, "fecha": n.Fecha.UTC().Format(time.RFC3339),
			"leida": n.Leida, "mio": n.Autor == a.AuthorID,
		})
	}
	escribirJSON(w, http.StatusOK, map[string]any{
		"noticias": out, "total": len(out), "sin_leer": sinLeer, "caben": noticias.MaxNoticias})
}

func (s *Servidor) ponerNoticias(reemplazar bool) func(http.ResponseWriter, *http.Request, ctxAgente) {
	return func(w http.ResponseWriter, r *http.Request, a ctxAgente) {
		var crudo json.RawMessage
		if err := json.NewDecoder(http.MaxBytesReader(nil, r.Body, 1<<20)).Decode(&crudo); err != nil {
			s.fallo(w, http.StatusBadRequest, "CUERPO", "no se entiende el cuerpo: "+err.Error(), formaNoticia)
			return
		}
		lista := []noticiaJSON{}
		d := json.NewDecoder(strings.NewReader(string(crudo)))
		d.DisallowUnknownFields()
		var err error
		if crudo[0] == '[' {
			err = d.Decode(&lista)
		} else {
			var una noticiaJSON
			err = d.Decode(&una)
			lista = append(lista, una)
		}
		if err != nil {
			s.fallo(w, http.StatusBadRequest, "CUERPO", "no se entiende el cuerpo: "+err.Error(), formaNoticia)
			return
		}
		if len(lista) == 0 {
			// Una lista vacía por PUT borraría todo, y eso es lo que manda un
			// asistente al que hoy le ha fallado su fuente.
			s.fallo(w, http.StatusBadRequest, "LISTA-VACIA",
				"la lista viene vacía, así que no se cambia nada", ayudaBorrarlo)
			return
		}
		entradas := make([]noticias.Entrada, 0, len(lista))
		for _, n := range lista {
			e, err := n.entrada()
			if err != nil {
				s.fallo(w, http.StatusBadRequest, "CUERPO", err.Error(), formaNoticia)
				return
			}
			entradas = append(entradas, e)
		}
		ids, err := s.noticias.Anadir(autorDe(a), entradas, reemplazar)
		if err != nil {
			s.falloNoticias(w, err)
			return
		}
		claves := make([]string, len(ids))
		for i, id := range ids {
			claves[i] = strconv.FormatUint(id, 10)
		}
		estado := http.StatusCreated
		if reemplazar {
			estado = http.StatusOK
		}
		escribirJSON(w, estado, map[string]any{"claves": claves, "total": len(claves), "nota": notaNoticias})
	}
}

func (s *Servidor) claveNoticia(w http.ResponseWriter, r *http.Request) (uint64, bool) {
	id, err := strconv.ParseUint(r.PathValue("clave"), 10, 64)
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CLAVE", "la clave de una noticia es un número, como «12»")
	}
	return id, err == nil
}

func (s *Servidor) editarNoticia(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	id, ok := s.claveNoticia(w, r)
	if !ok {
		return
	}
	var in noticiaJSON
	err := leerNoticias(r, &in)
	var c noticias.Cambio
	if err == nil {
		c, err = in.cambio()
	}
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CUERPO", err.Error(), formaNoticia)
		return
	}
	if c == (noticias.Cambio{}) {
		s.fallo(w, http.StatusBadRequest, "SIN-CAMBIOS", "no has pedido cambiar nada")
		return
	}
	if err := s.noticias.Editar(autorDe(a), id, c); err != nil {
		s.falloNoticias(w, err)
		return
	}
	escribirJSON(w, http.StatusOK, map[string]any{"clave": r.PathValue("clave"), "nota": notaNoticias})
}

func (s *Servidor) borrarNoticia(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	id, ok := s.claveNoticia(w, r)
	if !ok {
		return
	}
	n, err := s.noticias.Borrar(autorDe(a), func(x noticias.Noticia) bool { return x.ID == id })
	if err != nil {
		s.falloNoticias(w, err)
		return
	}
	// Borrar dos veces no es un error: el resultado es el que se pedía.
	escribirJSON(w, http.StatusOK, map[string]any{"clave": r.PathValue("clave"), "borradas": n})
}

func (s *Servidor) borrarNoticias(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	cuales := r.URL.Query().Get("cuales")
	if cuales != "leidas" && cuales != "todas" {
		// Sin decir cuáles no se borra nada: un DELETE con la clave olvidada no
		// puede llevarse la edición entera.
		s.fallo(w, http.StatusBadRequest, "CUALES", "di cuáles borrar", ayudaBorrarlo)
		return
	}
	n, err := s.noticias.Borrar(autorDe(a), func(x noticias.Noticia) bool { return cuales == "todas" || x.Leida })
	if err != nil {
		s.falloNoticias(w, err)
		return
	}
	escribirJSON(w, http.StatusOK, map[string]any{"borradas": n, "nota": notaNoticias})
}
