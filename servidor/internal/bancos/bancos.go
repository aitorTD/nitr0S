// Package bancos publica los bancos de preguntas: los bytes al almacén de contenido y
// el puntero al registro. Lo usan la consola y la API del agente.
//
// Está aparte porque cada una llevaba su copia y se separaron: la de la API no ponía
// la categoría, y un banco sin categoría no sale en ninguna de las dos puertas de la
// app Test.
//
// EL bank_id NO ES EL IDENTIFICADOR DE LA ENTIDAD. Lo fue, y los dos salen de cuentas
// distintas: el bank_id lo elige quien escribe el banco, y el otro lo reparte el
// servidor de uno en uno para la compra, los recordatorios y todo lo demás. Un banco
// con bank_id 1 caía encima de lo primero que se hubiera creado: el aparato no lo veía
// como banco, porque una entidad no cambia de tipo, y a lo otro le pisaba los campos.
// Ahora va en su propio campo.
package bancos

import (
	"bytes"
	"encoding/binary"
	"log"
	"sync"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/banco"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Los tres primeros los lee el aparato (firmware/nucleo/almacen.c).
const (
	Tipo           uint16 = 20
	CampoHash      uint16 = 1
	CampoNombre    uint16 = 2
	CampoCategoria uint16 = 3
	CampoBankID    uint16 = 4 // cuatro bytes, orden de red
)

// Categoria es dónde sale un banco: una de las puertas de la app Test, o la app Tarjetas.
// La clave viaja al aparato y no se traduce; el rótulo es lo que se lee.
type Categoria struct{ Clave, Rotulo string }

var Categorias = []Categoria{
	{"tai", "Test TAI"},
	{"psicologia", "Test Psicología"},
	{Tarjetas, "Tarjetas"},
}

// Tarjetas es la de los mazos: bancos con una sola opción por pregunta. Un banco de test no
// vale de mazo ni al revés, así que no se pasa de uno a otro.
const Tarjetas = "tarjetas"

// DeTest son las puertas de la app Test.
func DeTest() []Categoria {
	var out []Categoria
	for _, k := range Categorias {
		if k.Clave != Tarjetas {
			out = append(out, k)
		}
	}
	return out
}

// Validar mira un banco según dónde vaya a salir.
func Validar(crudo []byte, categoria string) (*banco.Banco, []string) {
	if categoria == Tarjetas {
		return banco.ValidarMazo(crudo, nil)
	}
	return banco.Validar(crudo, nil)
}

func Rotulo(clave string) (string, bool) {
	for _, k := range Categorias {
		if k.Clave == clave {
			return k.Rotulo, true
		}
	}
	return "", false
}

type Autor struct {
	ID   uint64
	Tipo opfmt.AuthorKind
}

type Servicio struct {
	db       *store.DB
	esquema  merge.Schema
	serverID uint64
	ahora    func() time.Time
}

func Nuevo(db *store.DB, esquema merge.Schema, serverID uint64, ahora func() time.Time) *Servicio {
	if ahora == nil {
		ahora = time.Now
	}
	if serverID == 0 {
		serverID = 1
	}
	return &Servicio{db: db, esquema: esquema, serverID: serverID, ahora: ahora}
}

// La consola y la API tienen cada una su Servicio sobre la misma base.
var cerrojo sync.Mutex

func (s *Servicio) estado() (*merge.Set, []opfmt.Op, error) {
	ops, err := s.db.Ops()
	if err != nil {
		return nil, nil, err
	}
	set := merge.New(s.esquema)
	set.ApplyAll(ops)
	return set, ops, nil
}

func campo(e *merge.Entity, id uint16) string {
	v, _ := e.Field(id)
	return string(v)
}

// buscar da la entidad de un banco. Los publicados antes de que existiera CampoBankID
// se reconocen por el número de la entidad, que era el suyo.
func (s *Servicio) buscar(set *merge.Set, bankID uint32) *merge.Entity {
	for _, e := range set.Entities() {
		if e.Type != Tipo || e.Deleted() {
			continue
		}
		if v, ok := e.Field(CampoBankID); ok {
			if len(v) == 4 && binary.BigEndian.Uint32(v) == bankID {
				return e
			}
		} else if e.ID.CreatorID == s.serverID && e.ID.CreatorSeq == uint64(bankID) {
			return e
		}
	}
	return nil
}

// Categoria dice en qué puerta está un banco, o "" si en ninguna.
func (s *Servicio) Categoria(bankID uint32) (string, error) {
	set, _, err := s.estado()
	if err != nil {
		return "", err
	}
	if e := s.buscar(set, bankID); e != nil {
		return campo(e, CampoCategoria), nil
	}
	return "", nil
}

// PorHash dice la categoría de cada contenido que apunta un banco vigente. Un hash que
// no está es una versión vieja, a la que ya no apunta nadie.
func (s *Servicio) PorHash() (map[string]string, error) {
	set, _, err := s.estado()
	if err != nil {
		return nil, err
	}
	out := map[string]string{}
	for _, e := range set.Entities() {
		if e.Type == Tipo && !e.Deleted() {
			out[campo(e, CampoHash)] = campo(e, CampoCategoria)
		}
	}
	return out, nil
}

// Publicar guarda un banco YA VALIDADO y deja su puntero. Devuelve el hash.
func (s *Servicio) Publicar(a Autor, b *banco.Banco, crudo []byte, categoria string) (string, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	hash, err := s.db.Publicar("banco", b.Nombre, crudo, a.ID)
	if err != nil {
		return "", err
	}
	return hash, s.apuntar(a, b.BankID, hash, b.Nombre, categoria)
}

// Mover cambia de puerta el banco que apunta a ese hash. Devuelve false si no hay.
func (s *Servicio) Mover(a Autor, hash, categoria string) (bool, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	set, _, err := s.estado()
	if err != nil {
		return false, err
	}
	for _, e := range set.Entities() {
		if e.Type == Tipo && !e.Deleted() && campo(e, CampoHash) == hash {
			return true, s.emitir(a, e.ID, Tipo, opfmt.OpSetField, CampoCategoria, []byte(categoria))
		}
	}
	return false, nil
}

// Retirar quita del aparato el banco que apunta a ese hash. Los bytes se quedan: las
// respuestas que ya se dieron siguen necesitando el texto de sus preguntas.
func (s *Servicio) Retirar(a Autor, hash string) (bool, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	set, _, err := s.estado()
	if err != nil {
		return false, err
	}
	for _, e := range set.Entities() {
		if e.Type == Tipo && !e.Deleted() && campo(e, CampoHash) == hash {
			return true, s.emitir(a, e.ID, Tipo, opfmt.OpDelete, opfmt.FieldDeleted, []byte{1})
		}
	}
	return false, nil
}

func (s *Servicio) apuntar(a Autor, bankID uint32, hash, nombre, categoria string) error {
	set, _, err := s.estado()
	if err != nil {
		return err
	}
	var id opfmt.EntityID
	if e := s.buscar(set, bankID); e != nil {
		id = e.ID
	} else {
		id.CreatorID = s.serverID
		if id.CreatorSeq, err = s.db.NextCreatorSeq(s.serverID); err != nil {
			return err
		}
		if err := s.emitir(a, id, Tipo, opfmt.OpCreate, 0, nil); err != nil {
			return err
		}
	}
	campos := []struct {
		id uint16
		v  []byte
	}{
		{CampoBankID, binary.BigEndian.AppendUint32(nil, bankID)},
		{CampoNombre, []byte(nombre)},
		{CampoCategoria, []byte(categoria)},
		{CampoHash, []byte(hash)},
	}
	for _, c := range campos {
		if c.id == CampoCategoria && categoria == "" {
			continue
		}
		if err := s.emitir(a, id, Tipo, opfmt.OpSetField, c.id, c.v); err != nil {
			return err
		}
	}
	return nil
}

func (s *Servicio) emitir(a Autor, e opfmt.EntityID, tipo uint16, kind opfmt.OpKind, campo uint16, valor []byte) error {
	lam, err := s.db.NextLamport(s.serverID)
	if err != nil {
		return err
	}
	op := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: kind, AuthorID: a.ID, AuthorKind: a.Tipo,
		Lamport: lam, WallClock: s.ahora().Unix(), EntityType: tipo, Entity: e, FieldID: campo, Value: valor,
	}
	if kind != opfmt.OpCreate {
		if op.FieldVersion, err = s.db.NextFieldVersion(e, campo); err != nil {
			return err
		}
	}
	_, err = s.db.PutOps([]opfmt.Op{op})
	return err
}

// retirado: lo hubo y se quitó a propósito, así que Reparar no lo puede devolver.
func retirado(set *merge.Set, bankID uint32) bool {
	for _, e := range set.Entities() {
		if v, ok := e.Field(CampoBankID); ok && e.Type == Tipo && e.Deleted() &&
			len(v) == 4 && binary.BigEndian.Uint32(v) == bankID {
			return true
		}
	}
	return false
}

// Reparar deshace los choques de cuando el bank_id era el identificador: el banco pasa
// a una entidad propia y a la otra se le devuelve lo que tenía. Se llama al arrancar, y
// una vez reparado no encuentra nada que hacer.
//
// Un choque se reconoce sin adivinar: son operaciones de banco sobre una entidad que
// nació siendo otra cosa.
func (s *Servicio) Reparar() error {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	set, ops, err := s.estado()
	if err != nil {
		return err
	}
	type choque struct {
		banco, suyo map[uint16]opfmt.Op // la última de cada campo
	}
	choques := map[opfmt.EntityID]*choque{}
	var orden []opfmt.EntityID
	for _, op := range ops {
		e, ok := set.Entity(op.Entity)
		if !ok || e.Type == Tipo || op.EntityType != Tipo || op.Kind != opfmt.OpSetField {
			continue
		}
		if choques[op.Entity] == nil {
			choques[op.Entity] = &choque{map[uint16]opfmt.Op{}, map[uint16]opfmt.Op{}}
			orden = append(orden, op.Entity)
		}
	}
	for _, op := range ops {
		c := choques[op.Entity]
		if c == nil || op.Kind != opfmt.OpSetField {
			continue
		}
		m := c.suyo
		if op.EntityType == Tipo {
			m = c.banco
		}
		if v, ok := m[op.FieldID]; !ok || op.FieldVersion >= v.FieldVersion {
			m[op.FieldID] = op
		}
	}
	yo := Autor{s.serverID, opfmt.AuthorConsole}
	for _, id := range orden {
		c, e := choques[id], func() *merge.Entity { e, _ := set.Entity(id); return e }()
		tocado := false
		for f, op := range c.banco {
			// Solo si lo que manda ahora es lo que puso el banco: si alguien ya lo
			// corrigió a mano, se respeta.
			if v, ok := e.Field(f); !ok || !bytes.Equal(v, op.Value) || bytes.Equal(v, c.suyo[f].Value) {
				continue
			}
			tocado = true
			if err := s.emitir(yo, id, e.Type, opfmt.OpSetField, f, c.suyo[f].Value); err != nil {
				return err
			}
		}
		bankID := uint32(id.CreatorSeq)
		if hash := string(c.banco[CampoHash].Value); hash != "" && s.buscar(set, bankID) == nil && !retirado(set, bankID) {
			if err := s.apuntar(yo, bankID, hash, string(c.banco[CampoNombre].Value),
				string(c.banco[CampoCategoria].Value)); err != nil {
				return err
			}
			tocado = true
		}
		if tocado {
			log.Printf("banco %d: compartía identificador con una entidad de tipo %d; separados", bankID, e.Type)
		}
	}
	return nil
}
