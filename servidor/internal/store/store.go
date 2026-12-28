// Package store es la persistencia del servidor: SQLite en Go puro, sin cgo,
// para que compile cruzado a la Pi desde cualquier sitio con una variable de
// entorno y sin compilar nunca EN la Pi (paso 2 de la cola de arranque).
package store

import (
	"database/sql"
	"fmt"
	"math"
	"slices"
	"sync"
	"time"

	_ "modernc.org/sqlite"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

const SchemaVersion = 1

// pragmas. synchronous=NORMAL y no FULL, que era un desacuerdo resuelto del
// brief: en una Pi sin SAI, y siendo la regla de conflicto "gana el
// dispositivo", una escritura perdida de la consola es benigna por
// construcción. WAL por la misma razón, y busy_timeout porque la consola y la
// sincronización escriben a la vez.
//
// Van en la dirección y no en un Exec al abrir porque son de cada CONEXIÓN, y
// database/sql abre las que hagan falta: con el Exec solo esperaba la primera, y
// dos escrituras a la vez daban «database is locked» en el acto. Y las
// transacciones cogen el turno al empezar (immediate): una que lee y luego
// escribe no puede esperar, SQLite la rechaza si alguien ha escrito entre medias.
const pragmas = "?_pragma=busy_timeout(5000)&_pragma=journal_mode(WAL)" +
	"&_pragma=synchronous(NORMAL)&_pragma=foreign_keys(ON)&_txlock=immediate"

const schema = `
CREATE TABLE IF NOT EXISTS meta (
  k TEXT PRIMARY KEY,
  v TEXT NOT NULL
);

-- La clave primaria ES la clave de idempotencia (author_id, lamport), así que
-- un reenvío lo deduplica el almacén y no solo el motor de fusión.
CREATE TABLE IF NOT EXISTS ops (
  author_id      INTEGER NOT NULL,
  lamport        INTEGER NOT NULL,
  author_kind    INTEGER NOT NULL,
  kind           INTEGER NOT NULL,
  entity_creator INTEGER NOT NULL,
  entity_seq     INTEGER NOT NULL,
  entity_type    INTEGER NOT NULL,
  field_id       INTEGER NOT NULL,
  field_version  INTEGER NOT NULL,
  wall_clock     INTEGER NOT NULL,
  value          BLOB,
  PRIMARY KEY (author_id, lamport)
) WITHOUT ROWID;

CREATE INDEX IF NOT EXISTS ops_entity ON ops (entity_creator, entity_seq, field_id);

-- Marcas de agua por par. En el aparato viven en NVS, porque la decisión de
-- sincronizar al cogerlo se toma antes de montar la SD; aquí en la Pi no hay
-- esa restricción.
CREATE TABLE IF NOT EXISTS peers (
  peer_id           INTEGER PRIMARY KEY,
  last_envelope_seq INTEGER NOT NULL DEFAULT 0,
  received_through  INTEGER NOT NULL DEFAULT 0,
  acked_through     INTEGER NOT NULL DEFAULT 0,
  last_seen         INTEGER NOT NULL DEFAULT 0
);

-- Nunca se descarta en silencio una escritura perdedora.
CREATE TABLE IF NOT EXISTS conflicts (
  id             INTEGER PRIMARY KEY AUTOINCREMENT,
  entity_creator INTEGER NOT NULL,
  entity_seq     INTEGER NOT NULL,
  field_id       INTEGER NOT NULL,
  reason         TEXT NOT NULL,
  loser_author   INTEGER NOT NULL,
  loser_kind     INTEGER NOT NULL,
  loser_value    BLOB,
  winner_value   BLOB,
  created_at     INTEGER NOT NULL,
  acknowledged   INTEGER NOT NULL DEFAULT 0
);

-- Clase C3: eventos que solo se añaden, con clave de idempotencia. Se guardan
-- TAL CUAL y se interpretan después; un evento con schema desconocido se
-- guarda igual y se marca, porque perderlo sería perder un hecho.
CREATE TABLE IF NOT EXISTS events (
  author_id  INTEGER NOT NULL,
  lamport    INTEGER NOT NULL,
  dataset_id INTEGER NOT NULL,
  schema     INTEGER NOT NULL,
  payload    BLOB NOT NULL,
  received_at INTEGER NOT NULL,
  interpreted INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY (author_id, lamport)
) WITHOUT ROWID;

CREATE INDEX IF NOT EXISTS conflicts_entity ON conflicts (entity_creator, entity_seq, field_id);
`

type DB struct {
	sql     *sql.DB
	cambios []cambio

	// El registro entero, tal como está en el disco: cada página del panel lo lee varias veces y
	// leerlo es casi todo lo que tarda. Vale mientras no cambie la tanda, que va en la propia base
	// porque no solo escribe este proceso: `nitr0sd -firmware` publica con el servidor en marcha.
	mu    sync.Mutex
	tanda int64
	todas []opfmt.Op
}

func Open(path string) (*DB, error) {
	h, err := sql.Open("sqlite", path+pragmas)
	if err != nil {
		return nil, err
	}
	esquemas := []string{schema, schemaSecrets, schemaHumans, schemaAgentes, schemaContenido, schemaNoticias, schemaHorario, schemaEventos}
	for _, s := range esquemas {
		if _, err := h.Exec(s); err != nil {
			h.Close()
			return nil, fmt.Errorf("esquema: %w", err)
		}
	}
	// Lo de arriba crea lo que no existe; esto arregla lo que existe y se quedó
	// viejo. Hacen falta las dos cosas: «CREATE TABLE IF NOT EXISTS» no añade una
	// columna a una tabla que ya estaba, y por eso una base creada con una
	// versión anterior se queda sin las columnas nuevas para siempre.
	cambios, err := alinear(h, esquemas)
	if err != nil {
		h.Close()
		return nil, err
	}
	// Y los pasos de datos, que es lo que `alinear` no puede hacer: cambiar lo
	// que los datos DICEN. Van después, porque un paso puede necesitar una
	// columna que acabe de aparecer.
	pasosDados, err := darPasos(h)
	if err != nil {
		h.Close()
		return nil, err
	}
	db := &DB{sql: h, cambios: append(cambios, pasosDados...)}
	// La versión se ESCRIBE, no se inserta si falta. Con «INSERT OR IGNORE» una
	// base vieja seguía diciendo que era de la versión con la que nació, que es
	// justo lo contrario de para lo que sirve el número.
	if _, err := h.Exec(`INSERT INTO meta (k,v) VALUES ('schema_version', ?)
		ON CONFLICT(k) DO UPDATE SET v=excluded.v`, fmt.Sprint(SchemaVersion)); err != nil {
		h.Close()
		return nil, err
	}
	return db, nil
}

// CambiosDeEsquema es lo que hubo que tocar al abrir. Normalmente está vacío.
// Cuando no lo está, quien arranca lo dice en voz alta: una base que cambia de
// forma sola es exactamente lo que tiene que aparecer en el registro.
func (d *DB) CambiosDeEsquema() []string {
	out := make([]string, 0, len(d.cambios))
	for _, c := range d.cambios {
		out = append(out, c.String())
	}
	return out
}

func (d *DB) Close() error { return d.sql.Close() }

// PutOps guarda un lote. Devuelve cuántas eran nuevas: un reenvío da 0 sin
// error, que es la idempotencia vista desde el almacén.
func (d *DB) PutOps(ops []opfmt.Op) (nuevas int, err error) {
	tx, err := d.sql.Begin()
	if err != nil {
		return 0, err
	}
	defer tx.Rollback()
	st, err := tx.Prepare(`INSERT OR IGNORE INTO ops
		(author_id,lamport,author_kind,kind,entity_creator,entity_seq,entity_type,
		 field_id,field_version,wall_clock,value) VALUES (?,?,?,?,?,?,?,?,?,?,?)`)
	if err != nil {
		return 0, err
	}
	defer st.Close()
	for _, op := range ops {
		r, err := st.Exec(int64(op.AuthorID), int64(op.Lamport), op.AuthorKind, op.Kind,
			int64(op.Entity.CreatorID), int64(op.Entity.CreatorSeq), op.EntityType,
			op.FieldID, int64(op.FieldVersion), op.WallClock, op.Value)
		if err != nil {
			return 0, err
		}
		if n, _ := r.RowsAffected(); n > 0 {
			nuevas++
		}
	}
	if nuevas > 0 {
		if _, err := tx.Exec(`INSERT INTO meta (k,v) VALUES ('tanda',1)
			ON CONFLICT(k) DO UPDATE SET v=CAST(v AS INTEGER)+1`); err != nil {
			return 0, err
		}
	}
	return nuevas, tx.Commit()
}

// Chocan cuenta las que PutOps dejó fuera sin ser las mismas: otro contenido con un número
// ya usado. Solo pasa cuando el aparato ha perdido su registro y vuelve a contar desde uno.
func (d *DB) Chocan(ops []opfmt.Op) (int, error) {
	n := 0
	for _, op := range ops {
		var igual bool
		err := d.sql.QueryRow(`SELECT kind=? AND entity_creator=? AND entity_seq=? AND field_id=?
			AND field_version=? AND COALESCE(value,x'')=? FROM ops WHERE author_id=? AND lamport=?`,
			op.Kind, int64(op.Entity.CreatorID), int64(op.Entity.CreatorSeq), op.FieldID,
			int64(op.FieldVersion), append([]byte{}, op.Value...), int64(op.AuthorID), int64(op.Lamport)).Scan(&igual)
		if err != nil {
			return n, err
		}
		if !igual {
			n++
		}
	}
	return n, nil
}

// OpsDelAparato es lo que escribió un aparato, por encima de un lamport suyo. Se le devuelve
// cuando ha perdido su registro.
func (d *DB) OpsDelAparato(id, after uint64) ([]opfmt.Op, error) {
	rows, err := d.sql.Query(`SELECT author_id,lamport,author_kind,kind,entity_creator,
		entity_seq,entity_type,field_id,field_version,wall_clock,value
		FROM ops WHERE author_kind=? AND author_id=? AND lamport>? ORDER BY lamport`,
		int(opfmt.AuthorDevice), int64(id), int64(after))
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	return scanOps(rows)
}

// Ops devuelve todas las operaciones en orden determinista. Son compartidas: quien las pide las
// lee y no las cambia.
func (d *DB) Ops() ([]opfmt.Op, error) {
	// La tanda se mira antes de leer: si alguien escribe entre medias, la próxima vez se vuelve a leer.
	var tanda int64
	if err := d.sql.QueryRow(`SELECT COALESCE((SELECT CAST(v AS INTEGER) FROM meta WHERE k='tanda'),0)`).Scan(&tanda); err != nil {
		return nil, err
	}
	d.mu.Lock()
	todas, vale := d.todas, d.tanda == tanda
	d.mu.Unlock()
	if todas != nil && vale {
		return todas, nil
	}
	todas, err := d.leerOps()
	if err != nil {
		return nil, err
	}
	d.mu.Lock()
	if tanda >= d.tanda {
		d.tanda, d.todas = tanda, todas
	}
	d.mu.Unlock()
	return todas, nil
}

func (d *DB) leerOps() ([]opfmt.Op, error) {
	rows, err := d.sql.Query(`SELECT author_id,lamport,author_kind,kind,entity_creator,
		entity_seq,entity_type,field_id,field_version,wall_clock,value
		FROM ops ORDER BY author_id, lamport`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	ops, err := scanOps(rows)
	return slices.Clip(ops), err
}

// OpsDe devuelve lo que se ha escrito en una sola entidad.
func (d *DB) OpsDe(e opfmt.EntityID) ([]opfmt.Op, error) {
	rows, err := d.sql.Query(`SELECT author_id,lamport,author_kind,kind,entity_creator,
		entity_seq,entity_type,field_id,field_version,wall_clock,value
		FROM ops WHERE entity_creator=? AND entity_seq=? ORDER BY author_id, lamport`,
		int64(e.CreatorID), int64(e.CreatorSeq))
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	return scanOps(rows)
}

func scanOps(rows *sql.Rows) ([]opfmt.Op, error) {
	var out []opfmt.Op
	for rows.Next() {
		var op opfmt.Op
		var aid, lam, ec, es, fv int64
		if err := rows.Scan(&aid, &lam, &op.AuthorKind, &op.Kind, &ec, &es,
			&op.EntityType, &op.FieldID, &fv, &op.WallClock, &op.Value); err != nil {
			return nil, err
		}
		op.Schema = opfmt.SchemaVersion
		op.AuthorID, op.Lamport = uint64(aid), uint64(lam)
		op.Entity = opfmt.EntityID{CreatorID: uint64(ec), CreatorSeq: uint64(es)}
		op.FieldVersion = uint64(fv)
		out = append(out, op)
	}
	return out, rows.Err()
}

// OpsDeSalida devuelve la cadena de salida del servidor por encima de una marca
// de agua: lo que el aparato todavía no tiene.
//
// La marca de agua es UN escalar por par, así que todas las operaciones del lado
// del servidor comparten una sola secuencia de lamport bajo el mismo author_id,
// y lo que distingue a la consola del asistente es author_kind. Eso sale de la
// tabla de principales del brief: aparato, humano y agente son PRINCIPALES de
// autenticación, no PARES de replicación. Si el asistente fuese un par aparte,
// una marca de agua escalar no podría describir su estado.
//
// QUÉ ENTRA Y POR QUÉ NO SE FILTRA POR author_id.
//
// Esto filtraba por `author_id = ServerID`, y por eso lo que escribía un agente
// —que lleva SU author_id, porque es su registro de autoría y de ahí sale la
// auditoría— no salía nunca hacia el aparato. Se guardaba en la Pi, la consola
// lo enseñaba, y crear, editar y borrar por la API no hacían nada de la Pi para
// afuera. Ni un error: simplemente no estaban en esta consulta.
//
// Lo que define la cadena de salida no es quién firma, es DE QUÉ CONTADOR sale
// el lamport. Consola y agentes sacan el suyo del contador del servidor —ver
// agente.emitir()—, así que forman una sola secuencia creciente y «por encima
// de N» significa algo. Lo que se excluye es lo que escribió un APARATO, que
// tiene su propio contador y además no hace falta: nadie necesita que le
// cuenten su propio registro.
//
// LÍMITE CONOCIDO: con un segundo aparato, lo que escriba uno no le llegaría al
// otro, porque esto excluye todo lo de clase aparato. Hoy hay uno. El día que
// haya dos hace falta un número de cadena propio en el sobre, y eso es cambiar
// el formato, el servidor y el firmware a la vez.
func (d *DB) OpsDeSalida(after uint64) ([]opfmt.Op, error) {
	rows, err := d.sql.Query(`SELECT author_id,lamport,author_kind,kind,entity_creator,
		entity_seq,entity_type,field_id,field_version,wall_clock,value
		FROM ops WHERE author_kind<>? AND lamport>? ORDER BY lamport`,
		int(opfmt.AuthorDevice), int64(after))
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	return scanOps(rows)
}

// PutConflicts guarda las escrituras perdedoras para que la consola las muestre.
//
// Cada una UNA vez. El estado se refusiona entero en cada sincronización y salen siempre
// los mismos conflictos: antes se volvían a apuntar todos, y uno ya reconocido reaparecía
// en la siguiente.
func (d *DB) PutConflicts(cs []merge.Conflict) error {
	if len(cs) == 0 {
		return nil
	}
	tx, err := d.sql.Begin()
	if err != nil {
		return err
	}
	defer tx.Rollback()
	now := time.Now().Unix()
	for _, c := range cs {
		// La fecha de una nota choca siempre que choca su texto, y no hay nada que elegir.
		if c.Loser.EntityType == notas.Tipo && c.FieldID == notas.CampoTocada {
			continue
		}
		if _, err := tx.Exec(`INSERT INTO conflicts (entity_creator,entity_seq,field_id,
			reason,loser_author,loser_kind,loser_value,winner_value,created_at)
			SELECT ?1,?2,?3,?4,?5,?6,?7,?8,?9 WHERE NOT EXISTS (SELECT 1 FROM conflicts
			WHERE entity_creator=?1 AND entity_seq=?2 AND field_id=?3 AND loser_author=?5
			AND loser_value IS ?7 AND winner_value IS ?8)`,
			int64(c.Entity.CreatorID), int64(c.Entity.CreatorSeq), c.FieldID, c.Reason,
			int64(c.Loser.AuthorID), c.Loser.AuthorKind, c.Loser.Value, c.Winner.Value, now); err != nil {
			return err
		}
	}
	return tx.Commit()
}

func (d *DB) CountConflicts() (int, error) {
	var n int
	err := d.sql.QueryRow(`SELECT COUNT(*) FROM conflicts`).Scan(&n)
	return n, err
}

// Peer lee y escribe las marcas de agua y el último envelope_seq.
func (d *DB) PeerSeq(peerID uint64) (uint64, error) {
	var v int64
	err := d.sql.QueryRow(`SELECT last_envelope_seq FROM peers WHERE peer_id=?`, int64(peerID)).Scan(&v)
	if err == sql.ErrNoRows {
		return 0, nil
	}
	return uint64(v), err
}

// SetPeerSeq apunta el último envelope_seq de un aparato. Falso si no es mayor que el que había:
// mirar y apuntar es una sola orden, así que el mismo sobre mandado dos veces a la vez entra una.
func (d *DB) SetPeerSeq(peerID, seq uint64) (bool, error) {
	return d.uno(`INSERT INTO peers (peer_id,last_envelope_seq,last_seen) VALUES (?,?,?)
		ON CONFLICT(peer_id) DO UPDATE SET last_envelope_seq=excluded.last_envelope_seq,
		last_seen=excluded.last_seen WHERE excluded.last_envelope_seq>peers.last_envelope_seq`,
		int64(peerID), int64(seq), time.Now().Unix())
}

// EsAparato dice si ese identificador es el de un aparato dado de alta alguna vez, aunque ya no lo
// esté.
func (d *DB) EsAparato(id uint64) (bool, error) {
	var n int
	err := d.sql.QueryRow(`SELECT COUNT(*) FROM device_secrets WHERE device_id=?`, int64(id)).Scan(&n)
	return n > 0, err
}

// AppendEvent guarda un evento de la clase C3 tal cual, sin interpretarlo.
func (d *DB) AppendEvent(authorID, lamport, datasetID uint64, schemaVer uint8, payload []byte) (bool, error) {
	r, err := d.sql.Exec(`INSERT OR IGNORE INTO events
		(author_id,lamport,dataset_id,schema,payload,received_at,interpreted)
		VALUES (?,?,?,?,?,?,?)`, int64(authorID), int64(lamport), int64(datasetID),
		schemaVer, payload, time.Now().Unix(), boolToInt(schemaVer <= opfmt.SchemaVersion))
	if err != nil {
		return false, err
	}
	n, _ := r.RowsAffected()
	return n > 0, nil
}

func boolToInt(b bool) int {
	if b {
		return 1
	}
	return 0
}

func (d *DB) CountEvents() (int, error) {
	var n int
	err := d.sql.QueryRow(`SELECT COUNT(*) FROM events`).Scan(&n)
	return n, err
}

// --- Secretos de aparato ------------------------------------------------------
//
// La Pi es la autoridad sobre la validez y la revocación del secreto del
// aparato; el aparato solo lo guarda (tabla de propiedad del estado del brief).
// Se admiten DOS secretos válidos a la vez: es la ventana de solape de la
// rotación de claves, sin la cual rotar deja al aparato fuera sin teclado. Se
// cierra sola en cuanto el aparato usa el nuevo.

const schemaSecrets = `
CREATE TABLE IF NOT EXISTS device_secrets (
  device_id  INTEGER NOT NULL,
  secret     BLOB NOT NULL,
  valid_from INTEGER NOT NULL,
  revoked_at INTEGER NOT NULL DEFAULT 0,
  PRIMARY KEY (device_id, secret)
);

CREATE TABLE IF NOT EXISTS counters (
  author_id INTEGER PRIMARY KEY,
  lamport   INTEGER NOT NULL DEFAULT 0
);
`

// AddSecret da de alta un secreto para un aparato. Queda el primero, también si el de antes es
// de este mismo segundo.
func (d *DB) AddSecret(deviceID uint64, secret []byte) error {
	_, err := d.sql.Exec(`INSERT OR REPLACE INTO device_secrets (device_id,secret,valid_from)
		VALUES (?1,?2,MAX(?3,(SELECT COALESCE(MAX(valid_from),0)+1 FROM device_secrets WHERE device_id=?1)))`,
		int64(deviceID), secret, time.Now().Unix())
	return err
}

// RetirarSecretos deja de aceptar los secretos de un aparato menos `vigente`; con nil, todos. No se
// borran: queda el rastro de que existieron. Dice cuántos ha retirado.
func (d *DB) RetirarSecretos(deviceID uint64, vigente []byte) (int64, error) {
	r, err := d.sql.Exec(`UPDATE device_secrets SET revoked_at=? WHERE device_id=? AND revoked_at=0 AND secret<>?`,
		time.Now().Unix(), int64(deviceID), append([]byte{}, vigente...))
	if err != nil {
		return 0, err
	}
	return r.RowsAffected()
}

// Secrets devuelve los secretos vigentes, el más nuevo primero. Son los que el
// sobre puede llevar firmados durante la ventana de solape.
func (d *DB) Secrets(deviceID uint64) ([][]byte, error) {
	rows, err := d.sql.Query(`SELECT secret FROM device_secrets
		WHERE device_id=? AND revoked_at=0 ORDER BY valid_from DESC`, int64(deviceID))
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out [][]byte
	for rows.Next() {
		var s []byte
		if err := rows.Scan(&s); err != nil {
			return nil, err
		}
		out = append(out, s)
	}
	return out, rows.Err()
}

// NextLamport reserva el siguiente lamport de un autor. Se persiste ANTES de
// usarse, igual que en el aparato: un lamport reutilizado rompe la idempotencia.
func (d *DB) NextLamport(authorID uint64) (uint64, error) {
	tx, err := d.sql.Begin()
	if err != nil {
		return 0, err
	}
	defer tx.Rollback()
	var cur int64
	err = tx.QueryRow(`SELECT lamport FROM counters WHERE author_id=?`, int64(authorID)).Scan(&cur)
	if err != nil && err != sql.ErrNoRows {
		return 0, err
	}
	next := cur + 1
	if _, err := tx.Exec(`INSERT INTO counters (author_id,lamport) VALUES (?,?)
		ON CONFLICT(author_id) DO UPDATE SET lamport=excluded.lamport`,
		int64(authorID), next); err != nil {
		return 0, err
	}
	return uint64(next), tx.Commit()
}

// --- Autenticación humana y estados de entrega -------------------------------

const schemaHumans = `
CREATE TABLE IF NOT EXISTS users (
  username   TEXT PRIMARY KEY,
  salt       BLOB NOT NULL,
  hash       BLOB NOT NULL,
  created_at INTEGER NOT NULL,
  hash512    BLOB
);

-- token es la huella del de verdad, que solo está en la cookie. abierta_en a cero es de cuando
-- se guardaba tal cual: ver el paso «sesiones-en-huella».
CREATE TABLE IF NOT EXISTS sessions (
  token      BLOB PRIMARY KEY,
  username   TEXT NOT NULL,
  expires_at INTEGER NOT NULL,
  abierta_en INTEGER NOT NULL DEFAULT 0,
  vista_en   INTEGER NOT NULL DEFAULT 0,
  fuera      INTEGER NOT NULL DEFAULT 0,
  con        TEXT NOT NULL DEFAULT ''
);

-- ultimo es el intervalo del último código usado: cada uno vale una vez.
CREATE TABLE IF NOT EXISTS dos_pasos (
  username  TEXT PRIMARY KEY,
  secreto   BLOB NOT NULL,
  puesto_en INTEGER NOT NULL,
  ultimo    INTEGER NOT NULL DEFAULT 0
);

CREATE TABLE IF NOT EXISTS codigos_recuperacion (
  username TEXT NOT NULL,
  huella   BLOB NOT NULL,
  PRIMARY KEY (username, huella)
);

CREATE TABLE IF NOT EXISTS accesos (
  id     INTEGER PRIMARY KEY AUTOINCREMENT,
  cuando INTEGER NOT NULL,
  que    TEXT NOT NULL,
  desde  TEXT NOT NULL,
  con    TEXT NOT NULL,
  fuera  INTEGER NOT NULL DEFAULT 0
);
`

// SetPeerAcked guarda la marca de agua que el par dice tener DEL FLUJO DEL SERVIDOR.
// Es lo que permite distinguir "guardado en la Pi" de "entregado al aparato",
// que el brief exige mostrar como dos estados distintos.
func (d *DB) SetPeerAcked(peerID, acked uint64) error {
	_, err := d.sql.Exec(`INSERT INTO peers (peer_id,acked_through,last_seen) VALUES (?,?,?)
		ON CONFLICT(peer_id) DO UPDATE SET
		  acked_through=MAX(peers.acked_through, excluded.acked_through),
		  last_seen=excluded.last_seen`,
		int64(peerID), int64(acked), time.Now().Unix())
	return err
}

func (d *DB) PeerAcked(peerID uint64) (uint64, error) {
	var v int64
	err := d.sql.QueryRow(`SELECT acked_through FROM peers WHERE peer_id=?`, int64(peerID)).Scan(&v)
	if err == sql.ErrNoRows {
		return 0, nil
	}
	return uint64(v), err
}

// Par es alguien que sincroniza.
type Par struct {
	ID    uint64
	Acked uint64 // hasta dónde dice tener lo que escribe el servidor
	Visto int64
}

// Pares devuelve los que se han conectado alguna vez, el último primero.
func (d *DB) Pares() ([]Par, error) {
	rows, err := d.sql.Query(`SELECT peer_id,acked_through,last_seen FROM peers
		WHERE last_seen>0 ORDER BY last_seen DESC`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []Par
	for rows.Next() {
		var id, acked int64
		var p Par
		if err := rows.Scan(&id, &acked, &p.Visto); err != nil {
			return nil, err
		}
		p.ID, p.Acked = uint64(id), uint64(acked)
		out = append(out, p)
	}
	return out, rows.Err()
}

// NextFieldVersion devuelve la versión siguiente de un campo concreto. Se
// calcula desde el registro, que es la verdad, y no desde ningún contador.
func (d *DB) NextFieldVersion(e opfmt.EntityID, field uint16) (uint64, error) {
	var v sql.NullInt64
	err := d.sql.QueryRow(`SELECT MAX(field_version) FROM ops
		WHERE entity_creator=? AND entity_seq=? AND field_id=?`,
		int64(e.CreatorID), int64(e.CreatorSeq), field).Scan(&v)
	if err != nil {
		return 0, err
	}
	min, err := suelo(d.sql, sueloVersion)
	if err != nil {
		return 0, err
	}
	return uint64(max(v.Int64, min)) + 1, nil
}

// NextCreatorSeq reparte el creator_seq del servidor. Un solo asignador, así que
// (creator_id, creator_seq) sigue siendo único por construcción.
func (d *DB) NextCreatorSeq(creatorID uint64) (uint64, error) {
	tx, err := d.sql.Begin()
	if err != nil {
		return 0, err
	}
	defer tx.Rollback()
	var cur sql.NullInt64
	if err := tx.QueryRow(`SELECT MAX(entity_seq) FROM ops WHERE entity_creator=?`,
		int64(creatorID)).Scan(&cur); err != nil {
		return 0, err
	}
	min, err := suelo(tx, sueloEntidad)
	if err != nil {
		return 0, err
	}
	return uint64(max(cur.Int64, min)) + 1, tx.Commit()
}

type Conflicto struct {
	ID         int64
	Entity     opfmt.EntityID
	FieldID    uint16
	Reason     string
	LoserKind  opfmt.AuthorKind
	LoserValue []byte
	WinnerVal  []byte
	CreatedAt  int64
}

// fueChoque separa, de lo apuntado en conflicts (alias c), los choques de verdad de las
// correcciones. La fusión apunta todo valor que pisa otro autor, y ahí entra también quien
// cambia lo que ya había visto: ése escribe con una versión más que la que vio. Dos que
// escriben sin verse dejan la MISMA versión en el campo, y eso es lo que se busca. Si la
// operación perdedora ya no está en el registro, se deja: ante la duda, se enseña.
const fueChoque = `(NOT EXISTS (SELECT 1 FROM ops p WHERE p.entity_creator=c.entity_creator
	AND p.entity_seq=c.entity_seq AND p.field_id=c.field_id AND p.author_id=c.loser_author
	AND p.value IS c.loser_value)
	OR EXISTS (SELECT 1 FROM ops p JOIN ops g ON g.entity_creator=p.entity_creator
	AND g.entity_seq=p.entity_seq AND g.field_id=p.field_id
	AND g.field_version=p.field_version AND g.author_id<>p.author_id AND g.value IS NOT p.value
	WHERE p.entity_creator=c.entity_creator AND p.entity_seq=c.entity_seq
	AND p.field_id=c.field_id AND p.author_id=c.loser_author AND p.value IS c.loser_value))`

// CreadorAjustes es de quién son, en su identificador, las entidades de internal/ajustes: de
// nadie, que así las puede crear cualquiera de los dos lados. Está fuera de los tramos de los
// aparatos, de la app del móvil que hubo y de los agentes.
const CreadorAjustes uint64 = 0x03000000

// Conflicts devuelve los conflictos sin reconocer, los más nuevos primero. Los de los ajustes
// no: que el aparato se quedara con otro tema se ve, y no se ha perdido nada escrito.
func (d *DB) Conflicts(limit int) ([]Conflicto, error) {
	rows, err := d.sql.Query(`SELECT id,entity_creator,entity_seq,field_id,reason,
		loser_kind,loser_value,winner_value,created_at FROM conflicts c
		WHERE acknowledged=0 AND entity_creator<>? AND `+fueChoque+` ORDER BY id DESC LIMIT ?`,
		int64(CreadorAjustes), limit)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []Conflicto
	for rows.Next() {
		var c Conflicto
		var ec, es int64
		if err := rows.Scan(&c.ID, &ec, &es, &c.FieldID, &c.Reason,
			&c.LoserKind, &c.LoserValue, &c.WinnerVal, &c.CreatedAt); err != nil {
			return nil, err
		}
		c.Entity = opfmt.EntityID{CreatorID: uint64(ec), CreatorSeq: uint64(es)}
		out = append(out, c)
	}
	return out, rows.Err()
}

func (d *DB) AckConflict(id int64) error {
	_, err := d.sql.Exec(`UPDATE conflicts SET acknowledged=1 WHERE id=?`, id)
	return err
}

// EventosParaElAparato es lo que un aparato necesita para rehacer su registro: todo lo suyo y, de
// los demás, solo lo del tipo `ajeno` —lo que se ha contestado vale en cualquier aparato; la
// batería, no—. Solo lo que ocupa `tam`, que es lo que mide un registro en la tarjeta.
//
// En el orden en que llegó, que es el de los hechos también cuando cambia de aparato, y a partir de
// `desde`: solo se añade, así que cuántos se tienen dice por dónde se iba.
func (d *DB) EventosParaElAparato(aparato uint64, ajeno uint16, tam int, desde uint64, tope int) ([]opfmt.Op, error) {
	// El tipo va en los bytes 27 y 28 de la carga, detrás de los cuatro de la longitud.
	rows, err := d.sql.Query(`SELECT payload FROM events
		WHERE interpreted=1 AND length(payload)=? AND (author_id=? OR substr(payload,32,2)=?)
		ORDER BY received_at, author_id, lamport LIMIT ? OFFSET ?`,
		tam, int64(aparato), []byte{byte(ajeno), byte(ajeno >> 8)}, tope, int64(desde&math.MaxInt64))
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []opfmt.Op
	for rows.Next() {
		var b []byte
		if err := rows.Scan(&b); err != nil {
			return nil, err
		}
		op, _, err := opfmt.Decode(b)
		if err != nil {
			return nil, err
		}
		out = append(out, op)
	}
	return out, rows.Err()
}

// Eventos devuelve las cargas tal como se guardaron, por autor y en el orden en que pasaron.
func (d *DB) Eventos() ([][]byte, error) {
	rows, err := d.sql.Query(`SELECT payload FROM events ORDER BY author_id, lamport`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out [][]byte
	for rows.Next() {
		var b []byte
		if err := rows.Scan(&b); err != nil {
			return nil, err
		}
		out = append(out, b)
	}
	return out, rows.Err()
}
