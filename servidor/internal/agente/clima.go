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
	Poner(tiempo.Lugar) (tiempo.Lugar, error)
	Buscar(context.Context, string) ([]tiempo.Lugar, error)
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

const formaLugar = "{\"nombre\": \"Jaén\"} busca y coge el primero; {\"nombre\", \"latitud\", \"longitud\"} pone ese sin buscar. " +
	"Los que hay con un nombre los da GET /v1/agente/clima/lugares?q=Jaén"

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
	out := map[string]any{"lugar": s.cfg.Clima.Lugar(), "fuente": "Open-Meteo"}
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
	ls, err := s.cfg.Clima.Buscar(r.Context(), q)
	if err != nil {
		s.falloLugar(w, err)
		return
	}
	if ls == nil {
		ls = []tiempo.Lugar{}
	}
	escribirJSON(w, http.StatusOK, map[string]any{"lugares": ls})
}

func (s *Servidor) ponerLugar(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	if !s.hayClima(w) {
		return
	}
	b, err := cuerpo(r)
	var in struct {
		Nombre string   `json:"nombre"`
		Region string   `json:"region"`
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
	l := tiempo.Lugar{Nombre: in.Nombre, Region: in.Region}
	var otros []tiempo.Lugar
	if in.Lat != nil {
		l.Lat, l.Lon = *in.Lat, *in.Lon
	} else {
		ls, err := s.cfg.Clima.Buscar(r.Context(), in.Nombre)
		if err != nil {
			s.falloLugar(w, err)
			return
		}
		if len(ls) == 0 {
			s.fallo(w, http.StatusNotFound, "NO-ESTA", "no hay ningún sitio que se llame «"+in.Nombre+"»", formaLugar)
			return
		}
		l, otros = ls[0], ls[1:]
	}
	if l, err = s.cfg.Clima.Poner(l); err != nil {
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
	log.Printf("lugar del tiempo: %v", err)
	s.fallo(w, http.StatusBadGateway, "ORIGEN", "no se ha podido: Open-Meteo no contesta o no se ha podido guardar", "prueba en un momento, o manda la latitud y la longitud")
}
