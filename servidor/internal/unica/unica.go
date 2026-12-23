// Package unica publica lo que en el registro es UNA sola entidad que se reutiliza, con
// unos cuantos campos binarios que escribe la Pi y el aparato solo lee: el horario y el
// calendario.
package unica

import (
	"bytes"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

type Campo struct {
	ID    uint16
	Valor []byte
}

type Publicador struct {
	DB       *store.DB
	Esquema  merge.Schema
	ServerID uint64
	Ahora    func() time.Time
	Tipo     uint16
}

// Publicar escribe los campos que hayan cambiado. Si la entidad no existe la crea, salvo que
// `vacio` diga que no hay nada que contar. Quien llama tiene su cerrojo echado.
func (p Publicador) Publicar(autor uint64, tipo opfmt.AuthorKind, vacio bool, campos ...Campo) error {
	ops, err := p.DB.Ops()
	if err != nil {
		return err
	}
	set := merge.New(p.Esquema)
	set.ApplyAll(ops)
	var e *merge.Entity
	for _, x := range set.Entities() {
		if x.Type == p.Tipo && !x.Deleted() {
			e = x
			break
		}
	}
	emitir := func(id opfmt.EntityID, kind opfmt.OpKind, campo uint16, valor []byte) error {
		lam, err := p.DB.NextLamport(p.ServerID)
		if err != nil {
			return err
		}
		op := opfmt.Op{
			Schema: opfmt.SchemaVersion, Kind: kind, AuthorID: autor, AuthorKind: tipo,
			Lamport: lam, WallClock: p.Ahora().Unix(), EntityType: p.Tipo, Entity: id, FieldID: campo, Value: valor,
		}
		if kind == opfmt.OpSetField {
			if op.FieldVersion, err = p.DB.NextFieldVersion(id, campo); err != nil {
				return err
			}
		}
		_, err = p.DB.PutOps([]opfmt.Op{op})
		return err
	}

	id := opfmt.EntityID{CreatorID: p.ServerID}
	if e == nil {
		if vacio {
			return nil
		}
		if id.CreatorSeq, err = p.DB.NextCreatorSeq(p.ServerID); err != nil {
			return err
		}
		if err := emitir(id, opfmt.OpCreate, 0, nil); err != nil {
			return err
		}
	} else {
		id = e.ID
	}
	for _, c := range campos {
		if e != nil {
			if v, ok := e.Field(c.ID); ok && bytes.Equal(v, c.Valor) {
				continue
			}
		}
		if err := emitir(id, opfmt.OpSetField, c.ID, c.Valor); err != nil {
			return err
		}
	}
	return nil
}
