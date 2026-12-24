// Package api sirve los extremos HTTPS de las tres clases de sincronización.
//
// Especificado en diseno/registro-de-operaciones-y-sincronizacion.md §1 y §5.
//
// El espacio de rutas hace visible el invariante en mayúsculas del brief: EL
// APARATO SOLO SE PUEDE ACTUALIZAR A TRAVÉS DEL MISMO SERVIDOR, así que el
// saludo y la actualización son un CONTRATO CONGELADO y NO llevan versión en la
// ruta. Todo lo demás vive bajo /v1/ y puede moverse. Un cambio de protocolo
// que rompiera /hello o /update sería irrecuperable sin USB, y este aparato
// puede no tener USB.
package api

import (
	"bytes"
	"encoding/json"
	"errors"
	"fmt"
	"io"
	"log"
	"net/http"
	"strconv"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/wire"
)

// MaxBody acota el cuerpo de una petición. Un lote de 7 días de desconexión con
// operaciones de 78 bytes no llega ni de lejos.
const MaxBody = 8 << 20

type Config struct {
	ServerID  uint64 // autor de las operaciones del lado del servidor
	DatasetID uint64
	Schema    merge.Schema
	Now       func() time.Time // inyectable para las pruebas
	// Version es la del binario, estampada en el despliegue.
	Version string
	// EnCasa dice las direcciones de esta máquina en su red, «ip:puerto» con comas, o nada.
	EnCasa func() string
}

type Server struct {
	cfg Config
	db  *store.DB
}

func New(db *store.DB, cfg Config) *Server {
	if cfg.Now == nil {
		cfg.Now = time.Now
	}
	if cfg.Schema == nil {
		cfg.Schema = merge.MapSchema{}
	}
	return &Server{cfg: cfg, db: db}
}

func (s *Server) Routes() *http.ServeMux {
	mux := http.NewServeMux()
	// Contrato congelado. Sin versión, nunca.
	mux.HandleFunc("GET /hello", s.hello)
	mux.HandleFunc("GET /update", s.update)
	// Versionado.
	mux.HandleFunc("POST /v1/sync/ops", s.syncOps)
	mux.HandleFunc("POST /v1/sync/events", s.syncEvents)
	mux.HandleFunc("GET /v1/content/{hash}", s.content)
	return mux
}

// --- El 401 que desbloquea un reloj desviado --------------------------------

type unauthorized struct {
	// El aparato ajusta su reloj con esto y reintenta EXACTAMENTE una vez. Sin
	// este campo, un aparato con el reloj desviado se queda bloqueado para
	// siempre con un mensaje inútil y sin teclado donde arreglarlo.
	ServerTime int64  `json:"server_time"`
	Code       string `json:"code"`
	Message    string `json:"message"`
}

func (s *Server) deny(w http.ResponseWriter, code, msg string) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(http.StatusUnauthorized)
	_ = json.NewEncoder(w).Encode(unauthorized{
		ServerTime: s.cfg.Now().Unix(), Code: code, Message: msg,
	})
}

// failSeq es fail más el último envelope_seq visto, para que el aparato pueda
// recuperarse de haber perdido su contador.
func (s *Server) failSeq(w http.ResponseWriter, status int, code, msg string, seq uint64) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(map[string]any{
		"code": code, "message": msg, "server_time": s.cfg.Now().Unix(),
		"last_envelope_seq": seq,
	})
}

func (s *Server) fail(w http.ResponseWriter, status int, code, msg string) {
	w.Header().Set("Content-Type", "application/json")
	w.WriteHeader(status)
	_ = json.NewEncoder(w).Encode(map[string]any{
		"code": code, "message": msg, "server_time": s.cfg.Now().Unix(),
	})
}

// --- Contrato congelado -----------------------------------------------------

type helloBody struct {
	ServerTime  int64    `json:"server_time"`
	ProtoVer    []uint16 `json:"proto_versions"`
	DatasetID   uint64   `json:"dataset_id"`
	UpdatePath  string   `json:"update_path"`
	FirmwareVer string   `json:"firmware_version,omitempty"`
	// WebVer es la versión de este servidor. La lee instalar.sh para saber si lo que
	// corre es lo que se acaba de copiar.
	WebVer string `json:"web_version,omitempty"`
}

// hello va sin autenticar a propósito: es lo primero que un aparato con el
// reloj perdido necesita, y de aquí saca la hora para que el TLS deje de
// fallar por validez. El HMAC es el autenticador; esto no entrega nada secreto.
func (s *Server) hello(w http.ResponseWriter, r *http.Request) {
	w.Header().Set("Content-Type", "application/json")
	_ = json.NewEncoder(w).Encode(helloBody{
		ServerTime: s.cfg.Now().Unix(),
		ProtoVer:   wire.SupportedVersions(),
		DatasetID:  s.cfg.DatasetID,
		UpdatePath: "/update",
		WebVer:     s.cfg.Version,
	})
}

func (s *Server) update(w http.ResponseWriter, r *http.Request) {
	// Todavía no hay firmware. Se contesta con un cuerpo claro en vez de un 404
	// desnudo, porque este extremo no se puede versionar después.
	s.fail(w, http.StatusNotFound, "UPD-01", "todavía no hay ninguna imagen de firmware publicada")
}

// --- C1: contenido ----------------------------------------------------------

// content sirve un objeto de clase C1 por su hash. Es lo que se baja el
// aparato cuando un puntero del registro le dice que hay un banco nuevo.
//
// Va sin firma a propósito: el hash ES la comprobación. Quien se lo baja puede
// verificar que lo que recibió es lo que pidió, y un objeto equivocado no se
// puede colar porque no daría el mismo resumen.
func (s *Server) content(w http.ResponseWriter, r *http.Request) {
	hash := r.PathValue("hash")
	datos, tipo, ok := s.db.Bajar(hash)
	if !ok {
		s.fail(w, http.StatusNotFound, "SYS-02",
			fmt.Sprintf("no hay ningún contenido con el hash %s", hash))
		return
	}
	// Un libro de muchos megas por una wifi floja no baja en el minuto que tienen los demás.
	_ = http.NewResponseController(w).SetWriteDeadline(time.Now().Add(10 * time.Minute))
	w.Header().Set("Content-Type", "application/octet-stream")
	w.Header().Set("X-nitr0S-Tipo", tipo)
	// El contenido es inmutable: su nombre ES su resumen, así que puede
	// guardarse para siempre sin preguntar.
	w.Header().Set("Cache-Control", "public, max-age=31536000, immutable")
	// ServeContent y no Write, por los trozos: el firmware son megas y el aparato, si se
	// corta, sigue por donde iba.
	http.ServeContent(w, r, "", time.Time{}, bytes.NewReader(datos))
}

// --- Autenticación del aparato ----------------------------------------------

// authenticate lee el sobre, busca los secretos vigentes del remitente que el
// propio sobre declara y verifica el HMAC. Un aparato desconocido y una firma
// mala dan el MISMO 401: no se filtra si el aparato existe.
func (s *Server) authenticate(body []byte) (wire.Envelope, []opfmt.Op, error) {
	peek, err := wire.PeekSender(body)
	if err != nil {
		return wire.Envelope{}, nil, err
	}
	secrets, err := s.db.Secrets(peek)
	if err != nil {
		return wire.Envelope{}, nil, err
	}
	if len(secrets) == 0 {
		return wire.Envelope{}, nil, wire.ErrAuth
	}
	return wire.Unmarshal(body, secrets)
}

// accept hace las comprobaciones de sobre con el contador persistido. Si el
// antirreplay viviera en memoria, un reinicio del servidor abriría una ventana
// de replay, que es justo lo que este mecanismo existe para cerrar.
func (s *Server) accept(env wire.Envelope) error {
	if !wire.Supported(env.ProtoVersion) {
		return wire.ErrProtoUnsupported
	}
	if env.DatasetID != s.cfg.DatasetID {
		return wire.ErrDataset
	}
	last, err := s.db.PeerSeq(env.SenderID)
	if err != nil {
		return err
	}
	if env.EnvelopeSeq <= last {
		return wire.ErrReplay
	}
	return s.db.SetPeerSeq(env.SenderID, env.EnvelopeSeq)
}

func (s *Server) readEnvelope(w http.ResponseWriter, r *http.Request) (wire.Envelope, []opfmt.Op, bool) {
	body, err := io.ReadAll(http.MaxBytesReader(w, r.Body, MaxBody))
	if err != nil {
		s.fail(w, http.StatusRequestEntityTooLarge, "SYS-03", "cuerpo demasiado grande")
		return wire.Envelope{}, nil, false
	}
	env, ops, err := s.authenticate(body)
	switch {
	case errors.Is(err, wire.ErrAuth), errors.Is(err, wire.ErrMagic), errors.Is(err, wire.ErrShort):
		s.deny(w, "NET-01", "firma no válida o aparato desconocido")
		return wire.Envelope{}, nil, false
	case err != nil:
		s.fail(w, http.StatusBadRequest, "NET-02", "sobre ilegible")
		return wire.Envelope{}, nil, false
	}
	switch err := s.accept(env); {
	case errors.Is(err, wire.ErrProtoUnsupported):
		// El aparato avisa y sigue funcionando sin red, que es su modo normal.
		s.fail(w, http.StatusConflict, "SYS-04",
			fmt.Sprintf("versión de protocolo %d no soportada; este servidor habla %v",
				env.ProtoVersion, wire.SupportedVersions()))
		return wire.Envelope{}, nil, false
	case errors.Is(err, wire.ErrDataset):
		s.fail(w, http.StatusConflict, "SYS-05",
			"dataset_id distinto: no se fusiona nada")
		return wire.Envelope{}, nil, false
	case errors.Is(err, wire.ErrReplay):
		// El cuerpo lleva el último envelope_seq visto para que el aparato
		// pueda ponerse al día y reintentar UNA vez, igual que el 401 lleva la
		// hora. Sin esto, un aparato que pierde su contador -NVS borrada,
		// reaprovisionamiento, cambio de tarjeta- se queda rechazado para
		// siempre y sin forma de arreglarlo desde el aparato.
		//
		// Decirlo no debilita el antirreplay: este 409 solo se contesta a
		// quien YA ha pasado la verificación del HMAC, porque la firma se
		// comprueba antes que el contador. Quien no tiene el secreto no llega
		// hasta aquí.
		visto, _ := s.db.PeerSeq(env.SenderID)
		s.failSeq(w, http.StatusConflict, "NET-03",
			"envelope_seq no es estrictamente mayor que el último visto", visto)
		return wire.Envelope{}, nil, false
	case err != nil:
		s.fail(w, http.StatusInternalServerError, "SYS-01", "fallo interno")
		return wire.Envelope{}, nil, false
	}
	return env, ops, true
}

// --- C2: fusión del registro de operaciones ---------------------------------

func (s *Server) syncOps(w http.ResponseWriter, r *http.Request) {
	env, ops, ok := s.readEnvelope(w, r)
	if !ok {
		return
	}

	// Un aparato que ha perdido su registro pide lo suyo, y acked_through es aquí por dónde
	// va de eso. Es la misma ruta a propósito: en el Funnel cada ruta se abre a mano.
	if r.URL.Query().Get("mias") == "1" {
		s.devolver(w, r, env)
		return
	}

	nuevas, err := s.db.PutOps(ops)
	if err != nil {
		s.fail(w, http.StatusInternalServerError, "STORE-01", "no se pudo guardar el lote")
		return
	}
	if nuevas < len(ops) {
		if n, err := s.db.Chocan(ops); err == nil && n > 0 {
			log.Printf("el aparato %d repite %d números con otro contenido: ha perdido su registro. "+
				"No se guardan; los volverá a mandar cuando recupere el suyo", env.SenderID, n)
		}
	}

	// Lo que el aparato dice tener del flujo del servidor es lo que distingue
	// "guardado en la Pi" de "entregado al aparato" en la consola.
	if err := s.db.SetPeerAcked(env.SenderID, env.AckedThrough); err != nil {
		s.fail(w, http.StatusInternalServerError, "STORE-05", "no se pudo guardar la marca de agua")
		return
	}

	// Se refusiona desde el registro completo: el estado es derivado y el
	// registro es la verdad, así que no hay estado incremental que corromper.
	todas, err := s.db.Ops()
	if err != nil {
		s.fail(w, http.StatusInternalServerError, "STORE-02", "no se pudo leer el registro")
		return
	}
	set := merge.New(s.cfg.Schema)
	set.ApplyAll(todas)
	if err := s.db.PutConflicts(set.Conflicts); err != nil {
		s.fail(w, http.StatusInternalServerError, "STORE-03", "no se pudieron guardar los conflictos")
		return
	}

	// Y se le devuelve lo que le falta del flujo del servidor. acked_through es
	// la marca de agua del flujo DEL RECEPTOR que el remitente dice tener: lo
	// contrario no serviría de nada, porque nadie necesita que le cuenten su
	// propio registro.
	pendientes, err := s.db.OpsDeSalida(env.AckedThrough)
	if err != nil {
		s.fail(w, http.StatusInternalServerError, "STORE-02", "no se pudo leer el registro")
		return
	}
	secrets, err := s.db.Secrets(env.SenderID)
	if err != nil || len(secrets) == 0 {
		s.fail(w, http.StatusInternalServerError, "SYS-01", "fallo interno")
		return
	}
	var maxLam uint64
	for _, op := range ops {
		if op.Lamport > maxLam {
			maxLam = op.Lamport
		}
	}
	resp := wire.Envelope{
		ProtoVersion: wire.ProtoVersion,
		DatasetID:    s.cfg.DatasetID,
		SenderID:     s.cfg.ServerID,
		SenderKind:   opfmt.AuthorConsole,
		EnvelopeSeq:  env.EnvelopeSeq, // espejo: el aparato correlaciona la respuesta
		AckedThrough: maxLam,          // "de lo tuyo tengo hasta aquí"
	}
	// SE MANDA LO QUE QUEPA, NO TODO. Ver wire.MaxOpsPorRespuesta: el sobre no
	// lleva longitud, así que una respuesta que no quepa en el buffer del
	// aparato no se detecta, se corta, y el HMAC deja de cuadrar. Lo que sobre
	// se lo lleva en el ciclo siguiente, que es para lo que está la marca de
	// agua: el aparato dirá hasta dónde recibió y OpsDeSalida seguirá por ahí.
	out, metidas, err := wire.MarshalUpTo(resp, pendientes, secrets[0],
		wire.TopeDe(r.URL.Query().Get("tope")))
	if err != nil {
		s.fail(w, http.StatusInternalServerError, "SYS-01", "fallo interno")
		return
	}
	if metidas < len(pendientes) {
		log.Printf("al aparato %d le mando %d de %d operaciones; el resto, en el ciclo siguiente",
			env.SenderID, metidas, len(pendientes))
	}
	// Por dónde se llega sin salir de casa. Solo se le dice a quien ha firmado.
	if s.cfg.EnCasa != nil {
		if d := s.cfg.EnCasa(); d != "" {
			w.Header().Set("X-nitr0S-En-Casa", d)
		}
	}
	w.Header().Set("Content-Type", "application/octet-stream")
	w.Header().Set("Content-Length", strconv.Itoa(len(out)))
	_, _ = w.Write(out)
}

func (s *Server) devolver(w http.ResponseWriter, r *http.Request, env wire.Envelope) {
	suyas, err := s.db.OpsDelAparato(env.SenderID, env.AckedThrough)
	if err != nil {
		s.fail(w, http.StatusInternalServerError, "STORE-02", "no se pudo leer el registro")
		return
	}
	secrets, err := s.db.Secrets(env.SenderID)
	if err != nil || len(secrets) == 0 {
		s.fail(w, http.StatusInternalServerError, "SYS-01", "fallo interno")
		return
	}
	out, _, err := wire.MarshalUpTo(wire.Envelope{ProtoVersion: wire.ProtoVersion, DatasetID: s.cfg.DatasetID,
		SenderID: s.cfg.ServerID, SenderKind: opfmt.AuthorConsole, EnvelopeSeq: env.EnvelopeSeq},
		suyas, secrets[0], wire.TopeDe(r.URL.Query().Get("tope")))
	if err != nil {
		s.fail(w, http.StatusInternalServerError, "SYS-01", "fallo interno")
		return
	}
	w.Header().Set("Content-Type", "application/octet-stream")
	w.Header().Set("Content-Length", strconv.Itoa(len(out)))
	_, _ = w.Write(out)
}

// --- C3: eventos que solo se añaden ----------------------------------------

func (s *Server) syncEvents(w http.ResponseWriter, r *http.Request) {
	env, ops, ok := s.readEnvelope(w, r)
	if !ok {
		return
	}
	nuevos := 0
	for _, op := range ops {
		// Se guardan TAL CUAL, sin interpretarlos: guardar el hecho y derivar
		// después es lo que permite cambiar de planificador sin volver a
		// pedirle nada al aparato.
		buf, err := opfmt.Encode(nil, op)
		if err != nil {
			s.fail(w, http.StatusBadRequest, "NET-02", "evento ilegible")
			return
		}
		n, err := s.db.AppendEvent(op.AuthorID, op.Lamport, env.DatasetID, op.Schema, buf)
		if err != nil {
			s.fail(w, http.StatusInternalServerError, "STORE-04", "no se pudo añadir el evento")
			return
		}
		if n {
			nuevos++
		}
	}
	w.Header().Set("Content-Type", "application/json")
	_ = json.NewEncoder(w).Encode(map[string]any{
		"accepted": len(ops), "new": nuevos, "server_time": s.cfg.Now().Unix(),
	})
}
