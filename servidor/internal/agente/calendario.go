package agente

import (
	"encoding/json"
	"net/http"
	"strconv"

	"github.com/aitorTD/nitr0S/servidor/internal/calendario"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- Calendario ----------------------------------------------------------------
//
// Añadir el mismo evento dos veces no lo duplica: un asistente que no sabe si su petición
// llegó tiene que poder repetirla.

func (s *Servidor) rutasCalendario(mux Enrutador) {
	mux.HandleFunc("GET /v1/agente/calendario", s.con(store.AmbitoLeer, s.verCalendario))
	mux.HandleFunc("POST /v1/agente/calendario", s.con(store.AmbitoEscribir, s.crearEventos))
	mux.HandleFunc("GET /v1/agente/calendario/{id}", s.con(store.AmbitoLeer, s.verEvento))
	mux.HandleFunc("PATCH /v1/agente/calendario/{id}", s.con(store.AmbitoEscribir, s.editarEvento))
	mux.HandleFunc("DELETE /v1/agente/calendario/{id}", s.con(store.AmbitoBorrar, s.borrarEvento))
}

var tablaCalendario = []entradaRuta{
	{"GET    /v1/agente/calendario", store.AmbitoLeer},
	{"POST   /v1/agente/calendario", store.AmbitoEscribir},
	{"GET    /v1/agente/calendario/{id}", store.AmbitoLeer},
	{"PATCH  /v1/agente/calendario/{id}", store.AmbitoEscribir},
	{"DELETE /v1/agente/calendario/{id}", store.AmbitoBorrar},
}

const (
	formaEvento = "un evento es {\"titulo\", \"dia\": \"2026-12-24\", \"hasta\"?: \"2026-12-26\", " +
		"\"inicio\"?: \"10:00\", \"fin\"?: \"11:30\", \"lugar\"?}; sin «inicio» dura todo el día"
	maxEventos = 200 // en una petición
)

// eventoJSON es como se escribe y como se lee. Los punteros dicen qué viene: al cambiar uno,
// lo que no venga se queda, y una hora vacía se quita.
type eventoJSON struct {
	ID     int64   `json:"id,omitempty"`
	Titulo *string `json:"titulo,omitempty"`
	Dia    *string `json:"dia,omitempty"`
	Hasta  *string `json:"hasta,omitempty"`
	Inicio *string `json:"inicio,omitempty"`
	Fin    *string `json:"fin,omitempty"`
	Lugar  *string `json:"lugar,omitempty"`
	// Solo al leer; al escribir se admite sin hacerle caso.
	TodoElDia *bool `json:"todo_el_dia,omitempty"`
}

func deEvento(e calendario.Evento) eventoJSON {
	dia, todo := e.Dia.String(), e.TodoElDia()
	j := eventoJSON{ID: e.ID, Titulo: &e.Titulo, Dia: &dia, TodoElDia: &todo}
	if e.Hasta != e.Dia {
		h := e.Hasta.String()
		j.Hasta = &h
	}
	if !todo {
		h := horario.Hora(e.Inicio)
		j.Inicio = &h
	}
	if e.Fin != calendario.SinHora {
		h := horario.Hora(e.Fin)
		j.Fin = &h
	}
	if e.Lugar != "" {
		j.Lugar = &e.Lugar
	}
	return j
}

func deEventos(es []calendario.Evento) []eventoJSON {
	out := make([]eventoJSON, 0, len(es))
	for _, e := range es {
		out = append(out, deEvento(e))
	}
	return out
}

// poner pasa al evento lo que venga.
func (j eventoJSON) poner(e *calendario.Evento, hoy calendario.Fecha) (err error) {
	if j.Titulo != nil {
		e.Titulo = *j.Titulo
	}
	if j.Lugar != nil {
		e.Lugar = *j.Lugar
	}
	if j.Dia != nil {
		dura := e.Hasta - e.Dia
		if e.Dia, err = horario.LeerFecha(*j.Dia, hoy); err != nil {
			return err
		}
		e.Hasta = e.Dia + dura // moverlo no lo acorta
	}
	if j.Hasta != nil {
		if e.Hasta = e.Dia; *j.Hasta != "" {
			if e.Hasta, err = horario.LeerFecha(*j.Hasta, hoy); err != nil {
				return err
			}
		}
	}
	hora := func(v *string, m *int, fin bool) error {
		if v == nil {
			return nil
		}
		if *v == "" {
			*m = calendario.SinHora
			return nil
		}
		n, err := horario.Minuto(*v, fin)
		if err == nil {
			*m = n
		}
		return err
	}
	if err = hora(j.Inicio, &e.Inicio, false); err != nil {
		return err
	}
	if j.Inicio != nil && *j.Inicio == "" && j.Fin == nil {
		e.Fin = calendario.SinHora
	}
	return hora(j.Fin, &e.Fin, true)
}

func (s *Servidor) verCalendario(w http.ResponseWriter, r *http.Request, _ ctxAgente) {
	hoy := s.calendario.Hoy()
	desde, dias := hoy, 31
	if q := r.URL.Query().Get("desde"); q != "" {
		f, err := horario.LeerFecha(q, hoy)
		if err != nil {
			s.falloHorario(w, err, "")
			return
		}
		desde = f
	}
	if q := r.URL.Query().Get("dias"); q != "" {
		n, err := strconv.Atoi(q)
		if err != nil || n < 1 || n > 366 {
			s.fallo(w, http.StatusBadRequest, "DIAS", "«dias» es un número del 1 al 366")
			return
		}
		dias = n
	}
	es, err := s.calendario.Leer()
	if err != nil {
		s.falloHorario(w, err, "")
		return
	}
	hasta := desde + calendario.Fecha(dias) - 1
	caen := []calendario.Evento{}
	for _, e := range es {
		if e.Hasta >= desde && e.Dia <= hasta {
			caen = append(caen, e)
		}
	}
	escribirJSON(w, http.StatusOK, map[string]any{"hoy": hoy.String(), "desde": desde.String(),
		"hasta": hasta.String(), "eventos": deEventos(caen), "total": len(caen)})
}

// crearEventos admite uno, una lista o {"eventos": [...]}. Entran todos o ninguno.
func (s *Servidor) crearEventos(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	b, err := cuerpo(r)
	var in []eventoJSON
	var campos map[string]json.RawMessage
	switch {
	case err != nil:
	case len(b) > 0 && b[0] == '[':
		err = estricto(b, &in)
	case json.Unmarshal(b, &campos) == nil && campos["eventos"] != nil:
		var d struct {
			Eventos []eventoJSON `json:"eventos"`
		}
		err = estricto(b, &d)
		in = d.Eventos
	default:
		in = make([]eventoJSON, 1)
		err = estricto(b, &in[0])
	}
	if err == nil && (len(in) == 0 || len(in) > maxEventos) {
		err = errCampo("en una petición van de 1 a " + strconv.Itoa(maxEventos) + " eventos")
	}
	nuevos := make([]calendario.Evento, len(in))
	for i, j := range in {
		if err != nil {
			break
		}
		if j.Dia == nil {
			err = errCampo("a un evento le falta «dia»")
			break
		}
		nuevos[i] = calendario.Evento{Inicio: calendario.SinHora, Fin: calendario.SinHora}
		err = j.poner(&nuevos[i], s.calendario.Hoy())
	}
	if err == nil {
		nuevos, err = s.calendario.Crear(autorHorario(a), nuevos...)
	}
	if err != nil {
		s.falloHorario(w, err, formaEvento)
		return
	}
	escribirJSON(w, http.StatusCreated, map[string]any{"eventos": deEventos(nuevos), "nota": notaNoticias})
}

func (s *Servidor) idEvento(w http.ResponseWriter, r *http.Request) (int64, bool) {
	id, err := strconv.ParseInt(r.PathValue("id"), 10, 64)
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CLAVE", "el «id» de un evento es un número, el que sale en GET /v1/agente/calendario")
	}
	return id, err == nil
}

func (s *Servidor) responderEvento(w http.ResponseWriter, e calendario.Evento, err error, nota string) {
	if err != nil {
		s.falloHorario(w, err, formaEvento)
		return
	}
	out := map[string]any{"evento": deEvento(e)}
	if nota != "" {
		out["nota"] = nota
	}
	escribirJSON(w, http.StatusOK, out)
}

func (s *Servidor) verEvento(w http.ResponseWriter, r *http.Request, _ ctxAgente) {
	if id, ok := s.idEvento(w, r); ok {
		e, err := s.calendario.Uno(id)
		s.responderEvento(w, e, err, "")
	}
}

func (s *Servidor) editarEvento(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	id, ok := s.idEvento(w, r)
	if !ok {
		return
	}
	var j eventoJSON
	b, err := cuerpo(r)
	if err == nil {
		err = estricto(b, &j)
	}
	if err == nil && j == (eventoJSON{}) {
		err = errCampo("no has pedido cambiar nada")
	}
	var e calendario.Evento
	if err == nil {
		e, err = s.calendario.Cambiar(autorHorario(a), id, func(e *calendario.Evento) error {
			return j.poner(e, s.calendario.Hoy())
		})
	}
	s.responderEvento(w, e, err, notaNoticias)
}

func (s *Servidor) borrarEvento(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	if id, ok := s.idEvento(w, r); ok {
		e, err := s.calendario.Quitar(autorHorario(a), id)
		s.responderEvento(w, e, err, "borrado")
	}
}
