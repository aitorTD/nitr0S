// Package agente es la puerta de los escritores de fuera.
//
// Hoy la usa Instinct, el asistente que el autor ya lleva en el reloj. El
// brief lo dice en una línea que marca el límite: «puede escribir por la misma
// API, como cliente más y nunca como dependencia». Cliente más quiere decir
// que entra por donde entra todo el mundo —el registro de operaciones— y que
// no tiene ningún privilegio; nunca dependencia quiere decir que si esto no
// existe, o se cae, el aparato y la consola siguen funcionando enteros.
//
// POR QUÉ UN TOKEN Y NO EL HMAC DEL APARATO. El Xteink firma cada sobre con un
// secreto que guarda en NVS, y lo hace porque el diseño NO se fía del TLS: lo
// termina Funnel, no la Pi. Para un asistente de fuera eso sería pedirle que
// implemente el formato de operación y el sobre entero; y lo que de verdad
// hace falta aquí es más sencillo: saber quién escribe y poder quitarle el
// permiso. Un token sobre el TLS de Funnel da eso. Es un modelo más débil
// —quien lo tenga, escribe— y es una decisión tomada a sabiendas, no un
// descuido.
//
// NO HAY UN SEGUNDO CAMINO DE ESCRITURA. Esto no inyecta operaciones ya
// hechas: recibe intenciones («añade esto», «marca aquello») y las convierte
// en operaciones aquí dentro, igual que lleva haciendo la consola desde el
// principio. El autor y el reloj lógico los pone el servidor; un agente no
// puede firmar en nombre de otro ni inventarse una versión de campo.
package agente

import (
	"encoding/json"
	"errors"
	"fmt"
	"net/http"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Tipos y campos del ítem de lista. Son los mismos números que usa la consola;
// viven en las dos partes porque la tabla de propiedad del estado es del
// diseño, no de un paquete.
const (
	TipoItem   uint16 = 10
	CampoTexto uint16 = 1
	CampoHecho uint16 = 2
	CampoLista uint16 = 3
)

// MaxTexto acota lo que cabe en un ítem. No es una manía: el valor viaja en
// una operación y el aparato la recibe en un buffer de tamaño fijo.
const MaxTexto = 512

type Config struct {
	Schema merge.Schema
	Now    func() time.Time
}

type Servidor struct {
	db  *store.DB
	cfg Config
}

func New(db *store.DB, cfg Config) *Servidor {
	if cfg.Now == nil {
		cfg.Now = time.Now
	}
	return &Servidor{db: db, cfg: cfg}
}

func (s *Servidor) Rutas(mux *http.ServeMux) {
	// Cada ruta dice QUÉ ámbito pide. Escrito aquí, en la tabla de rutas, y
	// no escondido dentro de cada función: así se lee de un vistazo qué puede
	// hacer un token, que es lo único que hace útil un ámbito.
	mux.HandleFunc("GET /v1/agente/salud", s.con(store.AmbitoLeer, s.salud))
	mux.HandleFunc("GET /v1/agente/items", s.con(store.AmbitoLeer, s.listar))
	mux.HandleFunc("POST /v1/agente/items", s.con(store.AmbitoEscribir, s.crear))
	mux.HandleFunc("PATCH /v1/agente/items/{clave}", s.con(store.AmbitoEscribir, s.editar))
	mux.HandleFunc("DELETE /v1/agente/items/{clave}", s.con(store.AmbitoBorrar, s.borrar))
}

// --- Entrada ------------------------------------------------------------------

type ctxAgente struct {
	store.Agente
}

func (s *Servidor) con(pide store.Ambito,
	h func(http.ResponseWriter, *http.Request, ctxAgente)) http.HandlerFunc {
	return func(w http.ResponseWriter, r *http.Request) {
		cab := r.Header.Get("Authorization")
		token, ok := strings.CutPrefix(cab, "Bearer ")
		if !ok {
			// Se dice QUÉ falta y CÓMO se manda, porque al otro lado hay un
			// asistente que no puede preguntar.
			s.fallo(w, http.StatusUnauthorized, "SIN-TOKEN",
				"hace falta la cabecera «Authorization: Bearer <token>»")
			return
		}
		a, vale := s.db.AgentePorToken(strings.TrimSpace(token))
		if !vale {
			s.fallo(w, http.StatusUnauthorized, "TOKEN-NO-VALE",
				"ese token no existe o está revocado; pide uno nuevo en Ajustes de la consola")
			return
		}
		if !a.Puede(pide) {
			// 403 y no 401: el token vale, lo que no alcanza es el permiso.
			// Dicho así, al otro lado se sabe que reintentar no sirve y que
			// lo que hace falta es otro token.
			s.fallo(w, http.StatusForbidden, "SIN-AMBITO",
				fmt.Sprintf("este token es de ámbito «%s» y esto pide «%s»", a.Ambito, pide),
				"se cambia dando de alta otro agente en Ajustes de la consola")
			return
		}
		h(w, r, ctxAgente{a})
	}
}

type errorJSON struct {
	Codigo  string `json:"codigo"`
	Mensaje string `json:"mensaje"`
	Ayuda   string `json:"ayuda,omitempty"`
}

func (s *Servidor) fallo(w http.ResponseWriter, estado int, codigo, mensaje string, ayuda ...string) {
	e := errorJSON{Codigo: codigo, Mensaje: mensaje}
	if len(ayuda) > 0 {
		e.Ayuda = ayuda[0]
	}
	w.Header().Set("Content-Type", "application/json; charset=utf-8")
	w.WriteHeader(estado)
	_ = json.NewEncoder(w).Encode(map[string]any{"error": e})
}

func escribirJSON(w http.ResponseWriter, estado int, v any) {
	w.Header().Set("Content-Type", "application/json; charset=utf-8")
	w.WriteHeader(estado)
	_ = json.NewEncoder(w).Encode(v)
}

// leer decodifica el cuerpo con el rigor que el resto del proyecto aplica a lo
// que entra: campo desconocido es un error, no algo que se traga en silencio.
// Un asistente que se equivoca de nombre de campo tiene que enterarse.
func leer(r *http.Request, dst any) error {
	d := json.NewDecoder(http.MaxBytesReader(nil, r.Body, 1<<20))
	d.DisallowUnknownFields()
	if err := d.Decode(dst); err != nil {
		return err
	}
	return nil
}

// --- Qué puedo hacer ----------------------------------------------------------

// salud es el punto de entrada para un asistente: dice quién es, qué sabe
// hacer y, sobre todo, QUÉ NO. Sin esto, lo único que puede hacer al otro lado
// es probar rutas a ver cuál contesta.
func (s *Servidor) salud(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	escribirJSON(w, http.StatusOK, map[string]any{
		"agente":    a.Nombre,
		"author_id": a.AuthorID,
		"ambito":    a.Ambito,
		// «puedo» es lo que ESTE token puede, no la lista de rutas que
		// existen. Un asistente que lee una ruta que luego le dan con un 403
		// la intentará igual; enseñarle solo lo suyo evita ese viaje.
		"puedo":               s.rutasDe(a),
		"no_puedo_por_ambito": s.rutasVedadas(a),
		"no_puedo": map[string]string{
			"bancos de preguntas": "nadie puede publicarlos todavía: el canal de contenido no existe",
			"ajustes del aparato": "son del aparato; lo que escribiera aquí lo pisaría él en la siguiente sincronización",
		},
		"ojo": "lo que escribas vive en la Pi hasta que el aparato sincronice. " +
			"En la lista de la compra manda el aparato: si los dos tocáis el mismo " +
			"campo, gana él y lo tuyo queda en el registro de conflictos.",
	})
}

// rutasDe y rutasVedadas parten la tabla de rutas por el ámbito del token.
func (s *Servidor) rutasDe(a ctxAgente) []string {
	var ok []string
	for _, r := range tablaRutas {
		if a.Puede(r.ambito) {
			ok = append(ok, r.ruta)
		}
	}
	return ok
}

func (s *Servidor) rutasVedadas(a ctxAgente) []string {
	var no []string
	for _, r := range tablaRutas {
		if !a.Puede(r.ambito) {
			no = append(no, r.ruta+"  (pide «"+string(r.ambito)+"»)")
		}
	}
	return no
}

var tablaRutas = []struct {
	ruta   string
	ambito store.Ambito
}{
	{"GET    /v1/agente/items", store.AmbitoLeer},
	{"POST   /v1/agente/items", store.AmbitoEscribir},
	{"PATCH  /v1/agente/items/{clave}", store.AmbitoEscribir},
	{"DELETE /v1/agente/items/{clave}", store.AmbitoBorrar},
}

// --- Leer ---------------------------------------------------------------------

type itemJSON struct {
	Clave   string `json:"clave"`
	Texto   string `json:"texto"`
	Hecho   bool   `json:"hecho"`
	Lista   string `json:"lista,omitempty"`
	Mio     bool   `json:"mio"`
	Borrado bool   `json:"borrado,omitempty"`
}

func (s *Servidor) estado() (*merge.Set, error) {
	ops, err := s.db.Ops()
	if err != nil {
		return nil, err
	}
	set := merge.New(s.cfg.Schema)
	set.ApplyAll(ops)
	return set, nil
}

func (s *Servidor) listar(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	set, err := s.estado()
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	verBorrados := r.URL.Query().Get("borrados") == "1"
	soloPendientes := r.URL.Query().Get("pendientes") == "1"

	items := []itemJSON{}
	for _, e := range set.Entities() {
		if e.Type != TipoItem {
			continue
		}
		it := itemJSON{Clave: clave(e.ID), Borrado: e.Deleted(),
			Mio: e.ID.CreatorID == a.AuthorID}
		if v, ok := e.Field(CampoTexto); ok {
			it.Texto = string(v)
		}
		if v, ok := e.Field(CampoHecho); ok && len(v) > 0 && v[0] == 1 {
			it.Hecho = true
		}
		if v, ok := e.Field(CampoLista); ok {
			it.Lista = string(v)
		}
		if it.Borrado && !verBorrados {
			continue
		}
		if soloPendientes && (it.Hecho || it.Borrado) {
			continue
		}
		items = append(items, it)
	}
	escribirJSON(w, http.StatusOK, map[string]any{"items": items, "total": len(items)})
}

// --- Escribir -----------------------------------------------------------------

type crearJSON struct {
	Texto string `json:"texto"`
	Lista string `json:"lista,omitempty"`
}

func (s *Servidor) crear(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	var in crearJSON
	if err := leer(r, &in); err != nil {
		s.fallo(w, http.StatusBadRequest, "JSON", "no se entiende el cuerpo: "+err.Error(),
			`se espera {"texto": "...", "lista": "..." (opcional)}`)
		return
	}
	texto := strings.TrimSpace(in.Texto)
	if texto == "" {
		s.fallo(w, http.StatusBadRequest, "SIN-TEXTO", "un artículo sin texto no es un artículo")
		return
	}
	if len(texto) > MaxTexto {
		s.fallo(w, http.StatusBadRequest, "TEXTO-LARGO",
			fmt.Sprintf("el texto son %d bytes y el tope es %d", len(texto), MaxTexto))
		return
	}

	// La entidad la crea el AGENTE, así que lleva su creator_id. Eso es lo que
	// hace que «lo escribió Instinct» siga siendo cierto dentro de un año.
	seq, err := s.db.NextCreatorSeq(a.AuthorID)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	e := opfmt.EntityID{CreatorID: a.AuthorID, CreatorSeq: seq}
	if err := s.emitir(a, opfmt.OpCreate, e, 0, nil); err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	if err := s.emitir(a, opfmt.OpSetField, e, CampoTexto, []byte(texto)); err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	if l := strings.TrimSpace(in.Lista); l != "" {
		if err := s.emitir(a, opfmt.OpSetField, e, CampoLista, []byte(l)); err != nil {
			s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
			return
		}
	}
	escribirJSON(w, http.StatusCreated, map[string]any{
		"clave": clave(e), "texto": texto, "lista": in.Lista,
		"nota": "guardado en la Pi; el aparato lo tendrá en su próxima sincronización",
	})
}

type editarJSON struct {
	Texto *string `json:"texto,omitempty"`
	Hecho *bool   `json:"hecho,omitempty"`
	Lista *string `json:"lista,omitempty"`
}

func (s *Servidor) editar(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	e, err := parseClave(r.PathValue("clave"))
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CLAVE", "la clave de un artículo es «creador-número», como «1-7»")
		return
	}
	var in editarJSON
	if err := leer(r, &in); err != nil {
		s.fallo(w, http.StatusBadRequest, "JSON", "no se entiende el cuerpo: "+err.Error(),
			`se espera {"texto": "..."} y/o {"hecho": true} y/o {"lista": "..."}`)
		return
	}
	if in.Texto == nil && in.Hecho == nil && in.Lista == nil {
		s.fallo(w, http.StatusBadRequest, "SIN-CAMBIOS", "no has pedido cambiar nada")
		return
	}
	existe, borrado, err := s.existe(e)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	if !existe {
		s.fallo(w, http.StatusNotFound, "NO-ESTA", "no hay ningún artículo con esa clave")
		return
	}
	if borrado {
		s.fallo(w, http.StatusConflict, "BORRADO",
			"ese artículo está borrado; crea otro en vez de resucitarlo")
		return
	}

	if in.Texto != nil {
		t := strings.TrimSpace(*in.Texto)
		if t == "" {
			s.fallo(w, http.StatusBadRequest, "SIN-TEXTO", "un artículo sin texto no es un artículo")
			return
		}
		if len(t) > MaxTexto {
			s.fallo(w, http.StatusBadRequest, "TEXTO-LARGO",
				fmt.Sprintf("el texto son %d bytes y el tope es %d", len(t), MaxTexto))
			return
		}
		if err := s.emitir(a, opfmt.OpSetField, e, CampoTexto, []byte(t)); err != nil {
			s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
			return
		}
	}
	if in.Hecho != nil {
		v := byte(0)
		if *in.Hecho {
			v = 1
		}
		if err := s.emitir(a, opfmt.OpSetField, e, CampoHecho, []byte{v}); err != nil {
			s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
			return
		}
	}
	if in.Lista != nil {
		if err := s.emitir(a, opfmt.OpSetField, e, CampoLista, []byte(strings.TrimSpace(*in.Lista))); err != nil {
			s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
			return
		}
	}
	escribirJSON(w, http.StatusOK, map[string]any{
		"clave": clave(e),
		"nota": "en la lista de la compra manda el aparato: si él tocó lo mismo, " +
			"gana lo suyo y esto queda en el registro de conflictos",
	})
}

func (s *Servidor) borrar(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	e, err := parseClave(r.PathValue("clave"))
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CLAVE", "la clave de un artículo es «creador-número», como «1-7»")
		return
	}
	existe, borrado, err := s.existe(e)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	if !existe {
		s.fallo(w, http.StatusNotFound, "NO-ESTA", "no hay ningún artículo con esa clave")
		return
	}
	if borrado {
		// Borrar dos veces no es un error: el resultado es el que se pedía.
		escribirJSON(w, http.StatusOK, map[string]any{"clave": clave(e), "ya_estaba": true})
		return
	}
	// Un borrado es un VALOR, no una ausencia: por eso es una operación más y
	// se queda en el registro para siempre.
	if err := s.emitir(a, opfmt.OpDelete, e, opfmt.FieldDeleted, []byte{1}); err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	escribirJSON(w, http.StatusOK, map[string]any{"clave": clave(e), "borrado": true})
}

// --- Lo común -----------------------------------------------------------------

func (s *Servidor) existe(e opfmt.EntityID) (existe, borrado bool, err error) {
	set, err := s.estado()
	if err != nil {
		return false, false, err
	}
	en, ok := set.Entity(e)
	if !ok {
		return false, false, nil
	}
	return true, en.Deleted(), nil
}

// emitir escribe UNA operación del agente. Es el único camino: esto no acepta
// operaciones ya hechas, las compone, y el autor y el reloj lógico los pone el
// servidor para que un agente no pueda firmar por otro.
func (s *Servidor) emitir(a ctxAgente, kind opfmt.OpKind, e opfmt.EntityID,
	field uint16, valor []byte) error {
	if a.AuthorID == 0 {
		return errors.New("un agente sin identificador no puede escribir")
	}
	lam, err := s.db.NextLamport(a.AuthorID)
	if err != nil {
		return err
	}
	op := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: kind,
		AuthorID: a.AuthorID, AuthorKind: opfmt.AuthorAgent,
		Lamport: lam, WallClock: s.cfg.Now().Unix(),
		EntityType: TipoItem, Entity: e, FieldID: field, Value: valor,
	}
	if kind != opfmt.OpCreate {
		f := field
		if kind == opfmt.OpDelete {
			f = opfmt.FieldDeleted
		}
		ver, err := s.db.NextFieldVersion(e, f)
		if err != nil {
			return err
		}
		op.FieldVersion = ver
	}
	_, err = s.db.PutOps([]opfmt.Op{op})
	return err
}

func clave(e opfmt.EntityID) string {
	return fmt.Sprintf("%d-%d", e.CreatorID, e.CreatorSeq)
}

func parseClave(s string) (opfmt.EntityID, error) {
	var a, b uint64
	if _, err := fmt.Sscanf(s, "%d-%d", &a, &b); err != nil {
		return opfmt.EntityID{}, err
	}
	return opfmt.EntityID{CreatorID: a, CreatorSeq: b}, nil
}
