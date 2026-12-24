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
	"bytes"
	"encoding/binary"
	"encoding/json"
	"errors"
	"fmt"
	"net/http"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/calendario"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/repetir"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Tipos y campos del ítem de lista. Son los mismos números que usa la consola;
// viven en las dos partes porque la tabla de propiedad del estado es del
// diseño, no de un paquete.
const (
	TipoItem         uint16 = 10
	TipoRecordatorio uint16 = 12
	CampoTexto       uint16 = 1
	CampoHecho       uint16 = 2
	CampoLista       uint16 = 3
	CampoCuando      uint16 = 4
)

// MaxTexto acota lo que cabe en un ítem. No es una manía: el valor viaja en
// una operación y el aparato la recibe en un buffer de tamaño fijo.
const MaxTexto = 512

type Config struct {
	Schema   merge.Schema
	ServerID uint64 // de quién son las entidades del servidor, como los bancos
	Now      func() time.Time
	Clima    Clima // sin él, sus rutas dicen que no hay
}

type Servidor struct {
	db         *store.DB
	cfg        Config
	noticias   *noticias.Servicio
	bancos     *bancos.Servicio
	horario    *horario.Servicio
	calendario *calendario.Servicio
}

func New(db *store.DB, cfg Config) *Servidor {
	if cfg.Now == nil {
		cfg.Now = time.Now
	}
	if cfg.ServerID == 0 {
		cfg.ServerID = 1
	}
	return &Servidor{db: db, cfg: cfg,
		noticias:   noticias.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		bancos:     bancos.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		horario:    horario.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		calendario: calendario.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now)}
}

// Enrutador es lo único que hace falta para montar las rutas: un sitio donde
// registrarlas. *http.ServeMux lo cumple, y en las pruebas se le pasa uno que
// además las apunta, para poder comprobar que lo registrado y lo que «salud»
// cuenta son la MISMA lista.
//
// Esa comprobación no es teórica: los bancos se registraron a mano, aparte del
// bucle que monta el CRUD, y se quedaron fuera de lo que «salud» contaba. Dos
// listas en dos sitios se separan; lo que no pueden es separarse en silencio.
type Enrutador interface {
	HandleFunc(patron string, h func(http.ResponseWriter, *http.Request))
}

func (s *Servidor) Rutas(mux Enrutador) {
	// Cada ruta dice QUÉ ámbito pide. Escrito aquí, en la tabla de rutas, y
	// no escondido dentro de cada función: así se lee de un vistazo qué puede
	// hacer un token, que es lo único que hace útil un ámbito.
	mux.HandleFunc("GET /v1/agente/salud", s.con(store.AmbitoLeer, s.salud))
	for _, r := range recursos {
		base := "/v1/agente/" + r.ruta
		mux.HandleFunc("GET "+base, s.con(store.AmbitoLeer, s.listar))
		mux.HandleFunc("POST "+base, s.con(store.AmbitoEscribir, s.crear))
		mux.HandleFunc("PATCH "+base+"/{clave}", s.con(store.AmbitoEscribir, s.editar))
		mux.HandleFunc("DELETE "+base+"/{clave}", s.con(store.AmbitoBorrar, s.borrar))
	}
	// Los bancos van aparte: son clase C1 y no se fusionan, así que no
	// encajan en el CRUD de los demás.
	s.rutasBancos(mux)
	s.rutasNoticias(mux)
	s.rutasHorario(mux)
	s.rutasCalendario(mux)
	s.rutasClima(mux)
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
			"ajustes del aparato": "el tema, las apps puestas, cuándo se sincroniza y lo demás los elige una persona, en el aparato o en el panel",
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

type entradaRuta struct {
	ruta   string
	ambito store.Ambito
}

var tablaRutas = func() []entradaRuta {
	var t []entradaRuta
	for _, r := range recursos {
		b := "/v1/agente/" + r.ruta
		t = append(t,
			entradaRuta{"GET    " + b, store.AmbitoLeer},
			entradaRuta{"POST   " + b, store.AmbitoEscribir},
			entradaRuta{"PATCH  " + b + "/{clave}", store.AmbitoEscribir},
			entradaRuta{"DELETE " + b + "/{clave}", store.AmbitoBorrar},
		)
	}
	// Los bancos NO son un «recurso»: son clase C1 —se reemplazan enteros y no
	// se fusionan—, así que no tienen PATCH ni DELETE y no caben en el bucle de
	// arriba. Pero SÍ son rutas que un token puede usar, y «salud» dice lo que
	// este token puede: dejarlas fuera era prometer menos de lo que hay, y un
	// asistente que lee «puedo» y no las ve no las intenta nunca.
	t = append(t,
		entradaRuta{"GET    /v1/agente/bancos", store.AmbitoLeer},
		entradaRuta{"POST   /v1/agente/bancos", store.AmbitoEscribir},
	)
	return append(append(append(append(t, tablaNoticias...), tablaHorario...), tablaCalendario...), tablaClima...)
}()

// deRuta saca el recurso de la URL. Las rutas se montan desde la misma tabla,
// así que esto no puede fallar salvo que alguien añada una a mano.
func (s *Servidor) deRuta(r *http.Request) (recurso, bool) {
	p := strings.TrimPrefix(r.URL.Path, "/v1/agente/")
	if i := strings.IndexByte(p, '/'); i >= 0 {
		p = p[:i]
	}
	return recursoDe(p)
}

// --- Leer ---------------------------------------------------------------------

// Un elemento ya legible. Los campos propios van en «campos» y no sueltos en
// la raíz: así añadir una app no cambia la forma de la respuesta de las otras.
type elementoJSON struct {
	Clave   string         `json:"clave"`
	Campos  map[string]any `json:"campos"`
	Mio     bool           `json:"mio"`
	Borrado bool           `json:"borrado,omitempty"`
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
	rec, ok := s.deRuta(r)
	if !ok {
		s.fallo(w, http.StatusNotFound, "NO-HAY", "esa aplicación no existe")
		return
	}
	set, err := s.estado()
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	verBorrados := r.URL.Query().Get("borrados") == "1"
	soloPendientes := r.URL.Query().Get("pendientes") == "1"

	elems := []elementoJSON{}
	for _, e := range set.Entities() {
		if e.Type != rec.tipo {
			continue
		}
		el := elementoJSON{Clave: clave(e.ID), Borrado: e.Deleted(),
			Mio: e.ID.CreatorID == a.AuthorID, Campos: map[string]any{}}
		for _, c := range rec.campos {
			if v, ok := e.Field(c.id); ok {
				if leido := c.leer(v); leido != nil {
					el.Campos[c.nombre] = leido
				}
			}
		}
		if el.Borrado && !verBorrados {
			continue
		}
		if soloPendientes && (el.Borrado || el.Campos["hecho"] == true) {
			continue
		}
		elems = append(elems, el)
	}
	escribirJSON(w, http.StatusOK, map[string]any{
		"aplicacion": rec.ruta, "elementos": elems, "total": len(elems)})
}

func (s *Servidor) crear(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	rec, ok := s.deRuta(r)
	if !ok {
		s.fallo(w, http.StatusNotFound, "NO-HAY", "esa aplicación no existe")
		return
	}
	in, err := s.leerCampos(r, rec)
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CUERPO", err.Error(), s.formaDe(rec))
		return
	}
	texto, _ := in["texto"].(string)
	if strings.TrimSpace(texto) == "" {
		s.fallo(w, http.StatusBadRequest, "SIN-TEXTO",
			rec.un()+" sin texto no es "+rec.un())
		return
	}

	// La entidad la crea el AGENTE, así que lleva su creator_id. Eso es lo que
	// hace que «lo escribió Instinct» siga siendo cierto dentro de un año.
	valores, err := s.preparar(rec, nil, in)
	if err == nil && rec.tipo == notas.Tipo {
		err = s.cabeNota(opfmt.EntityID{}, valores)
	}
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CUERPO", err.Error(), s.formaDe(rec))
		return
	}
	seq, err := s.db.NextCreatorSeq(a.AuthorID)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	e := opfmt.EntityID{CreatorID: a.AuthorID, CreatorSeq: seq}
	if err := s.emitir(a, rec, opfmt.OpCreate, e, 0, nil); err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	if err := s.aplicar(a, rec, e, valores); err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	escribirJSON(w, http.StatusCreated, map[string]any{
		"aplicacion": rec.ruta, "clave": clave(e), "campos": in,
		"nota": "guardado en la Pi; el aparato lo tendrá en su próxima sincronización",
	})
}

func (s *Servidor) editar(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	rec, e, listo := s.recursoYClave(w, r)
	if !listo {
		return
	}
	in, err := s.leerCampos(r, rec)
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CUERPO", err.Error(), s.formaDe(rec))
		return
	}
	if len(in) == 0 {
		s.fallo(w, http.StatusBadRequest, "SIN-CAMBIOS", "no has pedido cambiar nada")
		return
	}
	if t, hay := in["texto"]; hay {
		if ts, _ := t.(string); strings.TrimSpace(ts) == "" {
			s.fallo(w, http.StatusBadRequest, "SIN-TEXTO",
				rec.un()+" sin texto no es "+rec.un())
			return
		}
	}
	if !s.vive(w, rec, e) {
		return
	}
	actual, _, err := s.entidad(e)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	valores, err := s.preparar(rec, &actual, in)
	if err == nil && rec.tipo == notas.Tipo {
		err = s.cabeNota(e, valores)
	}
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CUERPO", err.Error(), s.formaDe(rec))
		return
	}
	if err := s.aplicar(a, rec, e, valores); err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	escribirJSON(w, http.StatusOK, map[string]any{
		"aplicacion": rec.ruta, "clave": clave(e), "campos": in,
		"nota": "manda el aparato: si él tocó lo mismo, gana lo suyo y esto " +
			"queda en el registro de conflictos",
	})
}

func (s *Servidor) borrar(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	rec, e, listo := s.recursoYClave(w, r)
	if !listo {
		return
	}
	existe, borrado, err := s.existe(rec, e)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	if !existe {
		s.fallo(w, http.StatusNotFound, "NO-ESTA", "no hay "+rec.ningun()+" con esa clave")
		return
	}
	if borrado {
		// Borrar dos veces no es un error: el resultado es el que se pedía.
		escribirJSON(w, http.StatusOK, map[string]any{"clave": clave(e), "ya_estaba": true})
		return
	}
	// Un borrado es un VALOR, no una ausencia: por eso es una operación más y
	// se queda en el registro para siempre.
	if err := s.emitir(a, rec, opfmt.OpDelete, e, opfmt.FieldDeleted, []byte{1}); err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	escribirJSON(w, http.StatusOK, map[string]any{"clave": clave(e), "borrado": true})
}

// entidad busca una entidad por su clave, sea del tipo que sea.
func (s *Servidor) entidad(e opfmt.EntityID) (merge.Entity, bool, error) {
	set, err := s.estado()
	if err != nil {
		return merge.Entity{}, false, err
	}
	en, ok := set.Entity(e)
	if !ok {
		return merge.Entity{}, false, nil
	}
	return *en, true, nil
}

// --- Lo común entre recursos --------------------------------------------------

func (s *Servidor) recursoYClave(w http.ResponseWriter, r *http.Request) (recurso, opfmt.EntityID, bool) {
	rec, ok := s.deRuta(r)
	if !ok {
		s.fallo(w, http.StatusNotFound, "NO-HAY", "esa aplicación no existe")
		return rec, opfmt.EntityID{}, false
	}
	e, err := parseClave(r.PathValue("clave"))
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CLAVE",
			"la clave es «creador-número», como «1-7»")
		return rec, e, false
	}
	return rec, e, true
}

func (s *Servidor) vive(w http.ResponseWriter, rec recurso, e opfmt.EntityID) bool {
	existe, borrado, err := s.existe(rec, e)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return false
	}
	if !existe {
		s.fallo(w, http.StatusNotFound, "NO-ESTA", "no hay "+rec.ningun()+" con esa clave")
		return false
	}
	if borrado {
		s.fallo(w, http.StatusConflict, "BORRADO",
			rec.borrado())
		return false
	}
	return true
}

// leerCampos decodifica el cuerpo y acepta SOLO los campos del recurso. Un
// nombre que no existe es un error y no algo que se traga en silencio: al otro
// lado hay un asistente que no puede preguntar por qué no pasó nada.
func (s *Servidor) leerCampos(r *http.Request, rec recurso) (map[string]any, error) {
	var crudo map[string]any
	d := json.NewDecoder(http.MaxBytesReader(nil, r.Body, 1<<20))
	if err := d.Decode(&crudo); err != nil {
		return nil, errCampo("no se entiende el cuerpo: " + err.Error())
	}
	out := map[string]any{}
	for k, v := range crudo {
		c, ok := rec.campo(k)
		if !ok {
			return nil, errCampo("«" + k + "» no es un campo de " + rec.un())
		}
		if _, err := c.meter(v); err != nil {
			return nil, errCampo("«" + k + "»: " + err.Error())
		}
		out[k] = v
	}
	return out, nil
}

func (s *Servidor) formaDe(rec recurso) string {
	nombres := make([]string, 0, len(rec.campos))
	for _, c := range rec.campos {
		nombres = append(nombres, "«"+c.nombre+"»")
	}
	return rec.un() + " tiene " + strings.Join(nombres, ", ")
}

// preparar pasa lo pedido a los bytes de cada campo. `actual` es lo que hay, o nil si es
// nuevo. En `in`, que es lo que se le contesta al agente, deja lo que de verdad se escribe.
func (s *Servidor) preparar(rec recurso, actual *merge.Entity, in map[string]any) (map[uint16][]byte, error) {
	out := map[uint16][]byte{}
	for _, c := range rec.campos {
		if v, hay := in[c.nombre]; hay {
			b, err := c.meter(v)
			if err != nil {
				return nil, err
			}
			out[c.id] = b
		}
	}
	if rec.tipo == notas.Tipo {
		if t := out[notas.CampoTexto]; t != nil {
			limpia := notas.Limpiar(string(t))
			in["texto"] = limpia
			out[notas.CampoTexto], out[notas.CampoTocada] = []byte(limpia), notas.Ahora(s.cfg.Now())
		}
		return out, nil
	}
	if rec.tipo != TipoRecordatorio {
		return out, nil
	}
	tenia := func(id uint16) []byte {
		if actual == nil {
			return nil
		}
		v, _ := actual.Field(id)
		return v
	}
	ahora := func(id uint16) []byte {
		if v, hay := out[id]; hay {
			return v
		}
		return tenia(id)
	}
	modo, _ := repetir.De(ahora(repetir.Campo))
	if modo == repetir.No {
		return out, nil
	}
	cuando, era := ahora(CampoCuando), int64(0)
	if len(cuando) != 8 {
		return nil, errCampo("para repetirse necesita «cuando»: la hora de la primera vez")
	}
	if v := tenia(CampoCuando); len(v) == 8 {
		era = int64(binary.BigEndian.Uint64(v))
	}
	t := int64(binary.BigEndian.Uint64(cuando))
	rep := repetir.Anclar(modo, t, tenia(repetir.Campo), era, time.Local)
	if !bytes.Equal(rep, tenia(repetir.Campo)) {
		out[repetir.Campo] = rep
	} else {
		delete(out, repetir.Campo)
	}
	// Completar lo que se repite es pasar a la vez siguiente, como en el aparato.
	h, estaba := out[CampoHecho], tenia(CampoHecho)
	if len(h) > 0 && h[0] == 1 && !(len(estaba) > 0 && estaba[0] == 1) {
		_, dia := repetir.De(rep)
		t = repetir.Siguiente(modo, dia, t, s.cfg.Now().Unix(), time.Local)
		delete(out, CampoHecho)
		out[CampoCuando] = binary.BigEndian.AppendUint64(nil, uint64(t))
		in["hecho"], in["cuando"] = false, time.Unix(t, 0).UTC().Format(time.RFC3339)
	}
	return out, nil
}

// cabeNota dice si la nota cabe en el aparato, que las guarda todas.
func (s *Servidor) cabeNota(id opfmt.EntityID, valores map[uint16][]byte) error {
	set, err := s.estado()
	if err != nil {
		return err
	}
	if err := notas.Revisar(set, id, string(valores[notas.CampoTexto])); err != nil {
		return errCampo(err.Error())
	}
	return nil
}

// aplicar escribe los campos pedidos, en el orden del recurso para que el
// registro salga siempre igual ante la misma petición.
func (s *Servidor) aplicar(a ctxAgente, rec recurso, e opfmt.EntityID, valores map[uint16][]byte) error {
	for _, c := range rec.campos {
		b, hay := valores[c.id]
		if !hay {
			continue
		}
		if err := s.emitir(a, rec, opfmt.OpSetField, e, c.id, b); err != nil {
			return err
		}
	}
	return nil
}

// --- Lo común -----------------------------------------------------------------

func (s *Servidor) existe(rec recurso, e opfmt.EntityID) (existe, borrado bool, err error) {
	set, err := s.estado()
	if err != nil {
		return false, false, err
	}
	en, ok := set.Entity(e)
	if !ok || en.Type != rec.tipo {
		return false, false, nil
	}
	return true, en.Deleted(), nil
}

// emitir escribe UNA operación del agente. Es el único camino: esto no acepta
// operaciones ya hechas, las compone, y el autor y el reloj lógico los pone el
// servidor para que un agente no pueda firmar por otro.
func (s *Servidor) emitir(a ctxAgente, rec recurso, kind opfmt.OpKind, e opfmt.EntityID,
	field uint16, valor []byte) error {
	if a.AuthorID == 0 {
		return errors.New("un agente sin identificador no puede escribir")
	}
	// EL LAMPORT SALE DEL CONTADOR DEL SERVIDOR, NO DEL DEL AGENTE.
	//
	// Esto pedía `NextLamport(a.AuthorID)`, o sea que cada agente llevaba su
	// propia secuencia. Y la marca de agua del sobre de sincronización es UN
	// escalar: solo puede describir UNA secuencia. Así que la consulta que
	// alimenta al aparato —store.OpsDeSalida— no tenía forma de incluirlas, y lo
	// que escribía un agente se guardaba en la Pi, la consola lo enseñaba, y al
	// aparato no llegaba NUNCA. Crear, editar y borrar por la API no hacían nada
	// de la Pi para afuera: ni un error, ni un aviso.
	//
	// Con el contador del servidor, toda la cadena de salida —consola y
	// agentes— comparte una sola secuencia creciente, y entonces «mándame lo que
	// haya por encima de N» vuelve a significar algo.
	//
	// EL `author_id` NO SE TOCA, y esto es lo importante: sigue siendo el del
	// agente. Es el registro de autoría, y de ahí saca store.Auditoria el nombre
	// de quién escribió cada cosa. Cambiarlo dejaba los apuntes sin dueño, que
	// es justo lo contrario de «lo escribió Instinct sigue siendo cierto dentro
	// de un año». Que el agente no tenga secuencia propia no le quita identidad:
	// el brief lo dice en su tabla de principales, un agente es un PRINCIPAL de
	// autenticación, no un PAR de replicación.
	lam, err := s.db.NextLamport(s.cfg.ServerID)
	if err != nil {
		return err
	}
	op := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: kind,
		AuthorID: a.AuthorID, AuthorKind: opfmt.AuthorAgent,
		Lamport: lam, WallClock: s.cfg.Now().Unix(),
		EntityType: rec.tipo, Entity: e, FieldID: field, Value: valor,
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
