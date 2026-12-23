package agente

import (
	"bytes"
	"encoding/json"
	"errors"
	"io"
	"net/http"
	"strconv"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- Horario -------------------------------------------------------------------
//
// La ruta del día a día es PUT /horario/{fecha}: «esto es lo de mañana». Se pone sobre la
// semana que se repite, así que basta con mandar lo de ese día. Repetir la petición deja lo
// mismo. Como sustituye lo que hubiera, pide el ámbito de borrar, igual que en noticias.

func (s *Servidor) rutasHorario(mux Enrutador) {
	mux.HandleFunc("GET /v1/agente/horario", s.con(store.AmbitoLeer, s.verHorario))
	mux.HandleFunc("GET /v1/agente/horario/{fecha}", s.con(store.AmbitoLeer, s.verDia))
	mux.HandleFunc("PUT /v1/agente/horario/{fecha}", s.con(store.AmbitoBorrar, s.ponerDia(true)))
	mux.HandleFunc("POST /v1/agente/horario/{fecha}", s.con(store.AmbitoEscribir, s.ponerDia(false)))
	mux.HandleFunc("DELETE /v1/agente/horario/{fecha}", s.con(store.AmbitoBorrar, s.quitarDia))
	mux.HandleFunc("GET /v1/agente/horario/semana", s.con(store.AmbitoLeer, s.verSemana))
	mux.HandleFunc("PUT /v1/agente/horario/semana", s.con(store.AmbitoBorrar, s.ponerSemana))
}

var tablaHorario = []entradaRuta{
	{"GET    /v1/agente/horario", store.AmbitoLeer},
	{"GET    /v1/agente/horario/{fecha}", store.AmbitoLeer},
	{"PUT    /v1/agente/horario/{fecha}", store.AmbitoBorrar},
	{"POST   /v1/agente/horario/{fecha}", store.AmbitoEscribir},
	{"DELETE /v1/agente/horario/{fecha}", store.AmbitoBorrar},
	{"GET    /v1/agente/horario/semana", store.AmbitoLeer},
	{"PUT    /v1/agente/horario/semana", store.AmbitoBorrar},
}

const (
	formaDia = "un día es una lista de {\"inicio\": \"09:00\", \"fin\": \"10:30\", \"titulo\", \"lugar\"?}, " +
		"o {\"bloques\": [...], \"sin_semana\": true} para que ese día no cuente lo que se repite cada semana"
	formaSemana = "{\"lunes\": [...], \"martes\": [...]}: solo cambian los días que vengan, y uno con la lista vacía se queda libre"
)

type bloqueJSON struct {
	Inicio string `json:"inicio"`
	Fin    string `json:"fin"`
	Titulo string `json:"titulo"`
	Lugar  string `json:"lugar,omitempty"`
	// Solo al leer: «semana» o «dia». Se admite al escribir, sin hacerle caso, para que
	// se pueda devolver un día tal como se leyó.
	De string `json:"de,omitempty"`
}

func aBloques(in []bloqueJSON) ([]horario.Bloque, error) {
	out := make([]horario.Bloque, 0, len(in))
	for _, b := range in {
		i, err := horario.Minuto(b.Inicio, false)
		if err != nil {
			return nil, err
		}
		f, err := horario.Minuto(b.Fin, true)
		if err != nil {
			return nil, err
		}
		out = append(out, horario.Bloque{Inicio: i, Fin: f, Titulo: b.Titulo, Lugar: b.Lugar})
	}
	return out, nil
}

func deBloques(in []horario.Bloque) []bloqueJSON {
	out := make([]bloqueJSON, 0, len(in))
	for _, b := range in {
		out = append(out, bloqueJSON{Inicio: horario.Hora(b.Inicio), Fin: horario.Hora(b.Fin), Titulo: b.Titulo, Lugar: b.Lugar})
	}
	return out
}

type diaJSON struct {
	Fecha     string       `json:"fecha"`
	Dia       string       `json:"dia"`
	SinSemana bool         `json:"sin_semana"`
	Bloques   []bloqueJSON `json:"bloques"`
}

func comoSale(h *horario.Horario, f horario.Fecha) diaJSON {
	d := diaJSON{Fecha: f.String(), Dia: horario.NombresDias[f.Semana()], SinSemana: h.Dias[f].SinSemana, Bloques: []bloqueJSON{}}
	for _, v := range h.Dia(f) {
		b := deBloques([]horario.Bloque{v.Bloque})[0]
		b.De = "dia"
		if v.DeSemana {
			b.De = "semana"
		}
		d.Bloques = append(d.Bloques, b)
	}
	return d
}

func (s *Servidor) falloHorario(w http.ResponseWriter, err error, forma string) {
	var e *horario.Error
	var c errorCampo
	switch {
	case errors.As(err, &c):
		s.fallo(w, http.StatusBadRequest, "CUERPO", c.Error(), forma)
	case !errors.As(err, &e):
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
	case e.Codigo == "NO-ESTA":
		s.fallo(w, http.StatusNotFound, e.Codigo, e.Mensaje, forma)
	case e.Codigo == "SE-PISAN" || e.Codigo == "NO-CABE":
		s.fallo(w, http.StatusConflict, e.Codigo, e.Mensaje, forma)
	default:
		s.fallo(w, http.StatusBadRequest, e.Codigo, e.Mensaje, forma)
	}
}

func (s *Servidor) fechaDe(w http.ResponseWriter, txt string) (horario.Fecha, bool) {
	f, err := horario.LeerFecha(txt, s.horario.Hoy())
	if err != nil {
		s.falloHorario(w, err, "o /v1/agente/horario/semana para lo que se repite")
	}
	return f, err == nil
}

func (s *Servidor) verHorario(w http.ResponseWriter, r *http.Request, _ ctxAgente) {
	hoy := s.horario.Hoy()
	desde, dias := hoy, 7
	if q := r.URL.Query().Get("desde"); q != "" {
		var ok bool
		if desde, ok = s.fechaDe(w, q); !ok {
			return
		}
	}
	if q := r.URL.Query().Get("dias"); q != "" {
		n, err := strconv.Atoi(q)
		if err != nil || n < 1 || n > 31 {
			s.fallo(w, http.StatusBadRequest, "DIAS", "«dias» es un número del 1 al 31")
			return
		}
		dias = n
	}
	h, err := s.horario.Leer()
	if err != nil {
		s.falloHorario(w, err, "")
		return
	}
	out := make([]diaJSON, dias)
	for i := range out {
		out[i] = comoSale(h, desde+horario.Fecha(i))
	}
	escribirJSON(w, http.StatusOK, map[string]any{
		"hoy": hoy.String(), "ahora": horario.Hora(s.horario.Minuto()), "dias": out})
}

func (s *Servidor) responderDia(w http.ResponseWriter, f horario.Fecha, nota string) {
	h, err := s.horario.Leer()
	if err != nil {
		s.falloHorario(w, err, "")
		return
	}
	out := map[string]any{"dia": comoSale(h, f)}
	if nota != "" {
		out["nota"] = nota
	}
	escribirJSON(w, http.StatusOK, out)
}

func (s *Servidor) verDia(w http.ResponseWriter, r *http.Request, _ ctxAgente) {
	if f, ok := s.fechaDe(w, r.PathValue("fecha")); ok {
		s.responderDia(w, f, "")
	}
}

func cuerpo(r *http.Request) ([]byte, error) {
	b, err := io.ReadAll(http.MaxBytesReader(nil, r.Body, 1<<18))
	if err != nil {
		return nil, errCampo("no se puede leer el cuerpo: " + err.Error())
	}
	return bytes.TrimSpace(b), nil
}

func estricto(b []byte, destino any) error {
	d := json.NewDecoder(bytes.NewReader(b))
	d.DisallowUnknownFields()
	if err := d.Decode(destino); err != nil {
		return errCampo("no se entiende el cuerpo: " + err.Error())
	}
	return nil
}

// leerDia admite una lista, un solo bloque o el objeto entero.
func leerDia(r *http.Request) (bs []horario.Bloque, sin *bool, err error) {
	b, err := cuerpo(r)
	if err != nil {
		return nil, nil, err
	}
	var in []bloqueJSON
	var campos map[string]json.RawMessage
	switch {
	case len(b) > 0 && b[0] == '[':
		err = estricto(b, &in)
	case json.Unmarshal(b, &campos) == nil && campos["titulo"] != nil:
		in = make([]bloqueJSON, 1)
		err = estricto(b, &in[0])
	default:
		var d struct {
			Bloques   []bloqueJSON `json:"bloques"`
			SinSemana *bool        `json:"sin_semana"`
			Fecha     string       `json:"fecha"` // como en lo que se lee
			Dia       string       `json:"dia"`
		}
		err = estricto(b, &d)
		in, sin = d.Bloques, d.SinSemana
	}
	if err != nil {
		return nil, nil, err
	}
	bs, err = aBloques(in)
	return bs, sin, err
}

func autorHorario(a ctxAgente) horario.Autor {
	return horario.Autor{ID: a.AuthorID, Tipo: opfmt.AuthorAgent}
}

func (s *Servidor) ponerDia(reemplazar bool) func(http.ResponseWriter, *http.Request, ctxAgente) {
	return func(w http.ResponseWriter, r *http.Request, a ctxAgente) {
		f, ok := s.fechaDe(w, r.PathValue("fecha"))
		if !ok {
			return
		}
		bs, sin, err := leerDia(r)
		if err != nil {
			s.falloHorario(w, err, formaDia)
			return
		}
		if len(bs) == 0 && (sin == nil || !*sin) {
			// Una lista vacía es lo que manda un asistente al que hoy le ha fallado
			// su fuente. Dejar el día libre se dice.
			s.fallo(w, http.StatusBadRequest, "LISTA-VACIA", "no viene nada, así que no se cambia nada",
				"para dejar el día libre, {\"bloques\": [], \"sin_semana\": true}; para que vuelva a ser el de la semana, DELETE")
			return
		}
		if f < s.horario.Hoy() {
			s.fallo(w, http.StatusBadRequest, "PASADA", "el "+f.String()+" ya ha pasado")
			return
		}
		err = s.horario.Cambiar(autorHorario(a), func(h *horario.Horario) error {
			d := h.Dias[f]
			if reemplazar {
				d = horario.Dia{}
			}
			if sin != nil {
				d.SinSemana = *sin
			}
			d.Bloques = append(d.Bloques, bs...)
			h.Dias[f] = d
			return nil
		})
		if err != nil {
			s.falloHorario(w, err, formaDia)
			return
		}
		s.responderDia(w, f, notaNoticias)
	}
}

// quitarDia deja la fecha como la semana. Quitar dos veces no es un error.
func (s *Servidor) quitarDia(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	f, ok := s.fechaDe(w, r.PathValue("fecha"))
	if !ok {
		return
	}
	if err := s.horario.Cambiar(autorHorario(a), func(h *horario.Horario) error {
		delete(h.Dias, f)
		return nil
	}); err != nil {
		s.falloHorario(w, err, "")
		return
	}
	s.responderDia(w, f, "ese día vuelve a ser el de la semana")
}

func (s *Servidor) responderSemana(w http.ResponseWriter, nota string) {
	h, err := s.horario.Leer()
	if err != nil {
		s.falloHorario(w, err, "")
		return
	}
	sem := map[string]any{}
	for d, bs := range h.Semana {
		sem[horario.NombresDias[d]] = deBloques(bs)
	}
	out := map[string]any{"semana": sem}
	if nota != "" {
		out["nota"] = nota
	}
	escribirJSON(w, http.StatusOK, out)
}

func (s *Servidor) verSemana(w http.ResponseWriter, r *http.Request, _ ctxAgente) {
	s.responderSemana(w, "")
}

func (s *Servidor) ponerSemana(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	b, err := cuerpo(r)
	in := map[string]json.RawMessage{}
	if err == nil {
		err = estricto(b, &in)
	}
	// También con la forma en que se lee: {"semana": {...}}.
	if dentro, ok := in["semana"]; err == nil && ok && len(in) == 1 {
		in = map[string]json.RawMessage{}
		err = estricto(dentro, &in)
	}
	dias := map[int][]horario.Bloque{}
	for nombre, crudo := range in {
		if err != nil {
			break
		}
		d, ok := horario.DiaDeSemana(nombre)
		if !ok {
			err = errCampo("«" + nombre + "» no es un día de la semana")
			break
		}
		var bs []bloqueJSON
		if err = estricto(crudo, &bs); err == nil {
			dias[d], err = aBloques(bs)
		}
	}
	if err != nil {
		s.falloHorario(w, err, formaSemana)
		return
	}
	if len(dias) == 0 {
		s.fallo(w, http.StatusBadRequest, "SIN-CAMBIOS", "no viene ningún día", formaSemana)
		return
	}
	if err := s.horario.Cambiar(autorHorario(a), func(h *horario.Horario) error {
		for d, bs := range dias {
			h.Semana[d] = bs
		}
		return nil
	}); err != nil {
		s.falloHorario(w, err, formaSemana)
		return
	}
	s.responderSemana(w, notaNoticias)
}
