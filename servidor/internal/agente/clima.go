package agente

import (
	"context"
	"errors"
	"log"
	"net/http"

	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

// --- El clima ---------------------------------------------------------------------
//
// Leer el que hay y cambiar de qué sitio es. El sitio es uno solo para todo: el aparato, el
// panel y esto.

// Clima es *tiempo.Servicio, menos en las pruebas.
type Clima interface {
	Actual(context.Context) (tiempo.Dato, error)
	Lugar() tiempo.Lugar
	Poner(codigo string, sigue bool) (tiempo.Lugar, error)
}

func (s *Servidor) rutasClima(mux Enrutador) {
	mux.HandleFunc("GET /v1/agente/clima", s.con(store.AmbitoLeer, s.verClima))
	mux.HandleFunc("GET /v1/agente/clima/lugares", s.con(store.AmbitoLeer, s.buscarLugares))
	mux.HandleFunc("PUT /v1/agente/clima/lugar", s.con(store.AmbitoEscribir, s.ponerLugar))
}

var tablaClima = []entradaRuta{
	{"GET    /v1/agente/clima", store.AmbitoLeer},
	{"GET    /v1/agente/clima/lugares", store.AmbitoLeer},
	{"PUT    /v1/agente/clima/lugar", store.AmbitoEscribir},
}

const formaLugar = "{\"nombre\": \"Jaén\"} busca y coge el primero; {\"codigo\": \"23050\"} pone ese, y {\"latitud\", \"longitud\"} " +
	"el más cercano. Los que hay con un nombre los da GET /v1/agente/clima/lugares?q=Jaén"

func (s *Servidor) hayClima(w http.ResponseWriter) bool {
	if s.cfg.Clima == nil {
		s.fallo(w, http.StatusServiceUnavailable, "SIN-CLIMA", "este servidor no baja el tiempo")
		return false
	}
	return true
}

func (s *Servidor) verClima(w http.ResponseWriter, r *http.Request, _ ctxAgente) {
	if !s.hayClima(w) {
		return
	}
	out := map[string]any{"lugar": s.cfg.Clima.Lugar(), "fuente": "AEMET"}
	if d, err := s.cfg.Clima.Actual(r.Context()); err == nil {
		out["ahora"] = d
	} else {
		out["ojo"] = "todavía no se ha podido bajar el tiempo de este lugar"
	}
	escribirJSON(w, http.StatusOK, out)
}

func (s *Servidor) buscarLugares(w http.ResponseWriter, r *http.Request, _ ctxAgente) {
	if !s.hayClima(w) {
		return
	}
	q := r.URL.Query().Get("q")
	if q == "" {
		s.fallo(w, http.StatusBadRequest, "FALTA", "falta «q», el nombre que se busca")
		return
	}
	ls := tiempo.Buscar(q)
	if ls == nil {
		ls = []tiempo.Hallado{}
	}
	escribirJSON(w, http.StatusOK, map[string]any{"lugares": ls})
}

func (s *Servidor) ponerLugar(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	if !s.hayClima(w) {
		return
	}
	b, err := cuerpo(r)
	var in struct {
		Codigo string   `json:"codigo"`
		Nombre string   `json:"nombre"`
		Region string   `json:"region"` // se admite, y no hace falta
		Lat    *float64 `json:"latitud"`
		Lon    *float64 `json:"longitud"`
	}
	if err == nil {
		err = estricto(b, &in)
	}
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CUERPO", err.Error(), formaLugar)
		return
	}
	if (in.Lat == nil) != (in.Lon == nil) {
		s.fallo(w, http.StatusBadRequest, "CUERPO", "«latitud» y «longitud» van juntas", formaLugar)
		return
	}
	var otros []tiempo.Hallado
	switch {
	case in.Codigo != "":
	case in.Lat != nil:
		l, err := tiempo.Cercano(*in.Lat, *in.Lon)
		if err != nil {
			s.falloLugar(w, err)
			return
		}
		in.Codigo = l.Codigo
	default:
		ls := tiempo.Buscar(in.Nombre)
		if len(ls) == 0 {
			s.fallo(w, http.StatusNotFound, "NO-ESTA", "no hay ningún municipio de España que se llame «"+in.Nombre+"»", formaLugar)
			return
		}
		in.Codigo, otros = ls[0].Codigo, ls[1:]
	}
	l, err := s.cfg.Clima.Poner(in.Codigo, false)
	if err != nil {
		s.falloLugar(w, err)
		return
	}
	log.Printf("agente %q: el tiempo, de %s (%s)", a.Nombre, l.Nombre, l.Region)
	out := map[string]any{"lugar": l}
	if len(otros) > 0 {
		out["otros_con_ese_nombre"] = otros
	}
	escribirJSON(w, http.StatusOK, out)
}

func (s *Servidor) falloLugar(w http.ResponseWriter, err error) {
	if errors.Is(err, tiempo.ErrLugar) {
		s.fallo(w, http.StatusBadRequest, "LUGAR", err.Error(), formaLugar)
		return
	}
	s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
}
