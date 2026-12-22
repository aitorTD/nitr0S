package bancos_test

import (
	"path/filepath"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/banco"
	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

var (
	esquema = merge.MapSchema{10: merge.OwnerShared, 20: merge.OwnerServer}
	yo      = bancos.Autor{ID: 1, Tipo: opfmt.AuthorConsole}
)

func abrir(t *testing.T) *store.DB {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "b.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	return db
}

func estado(t *testing.T, db *store.DB) *merge.Set {
	t.Helper()
	ops, err := db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	set := merge.New(esquema)
	set.ApplyAll(ops)
	return set
}

// Un artículo de la compra en la entidad 1-1, que es la primera que se reparte.
func leche(t *testing.T, db *store.DB) opfmt.EntityID {
	t.Helper()
	e := opfmt.EntityID{CreatorID: 1, CreatorSeq: 1}
	poner(t, db, e, 10, opfmt.OpCreate, 0, "", 0)
	poner(t, db, e, 10, opfmt.OpSetField, 1, "Leche", 1)
	return e
}

func poner(t *testing.T, db *store.DB, e opfmt.EntityID, tipo uint16, k opfmt.OpKind, campo uint16, v string, ver uint64) {
	t.Helper()
	lam, err := db.NextLamport(1)
	if err != nil {
		t.Fatal(err)
	}
	if _, err := db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: k, AuthorID: 1, AuthorKind: opfmt.AuthorConsole,
		Lamport: lam, WallClock: 1, EntityType: tipo, Entity: e, FieldID: campo, Value: []byte(v), FieldVersion: ver}}); err != nil {
		t.Fatal(err)
	}
}

func texto(t *testing.T, db *store.DB, id opfmt.EntityID, campo uint16) string {
	t.Helper()
	e, ok := estado(t, db).Entity(id)
	if !ok {
		t.Fatal("la entidad no está")
	}
	v, _ := e.Field(campo)
	return string(v)
}

func TestUnBancoConNumeroBajoNoPisaLaCompra(t *testing.T) {
	db := abrir(t)
	e := leche(t, db)
	s := bancos.Nuevo(db, esquema, 1, nil)
	h, err := s.Publicar(yo, &banco.Banco{BankID: 1, Nombre: "Tema 1"}, []byte("{}"), "tai")
	if err != nil {
		t.Fatal(err)
	}
	if v := texto(t, db, e, 1); v != "Leche" {
		t.Errorf("el artículo dice ahora %q", v)
	}
	if m, _ := s.PorHash(); m[h] != "tai" {
		t.Errorf("el banco no está donde debe: %v", m)
	}
	// La versión siguiente del mismo banco sustituye a esta, no se suma.
	h2, _ := s.Publicar(yo, &banco.Banco{BankID: 1, Nombre: "Tema 1"}, []byte("{ }"), "tai")
	if m, _ := s.PorHash(); len(m) != 1 || m[h2] != "tai" {
		t.Errorf("tenía que quedar un solo banco: %v", m)
	}
}

func TestRepararSeparaUnBancoQueCayoEncimaDeOtraCosa(t *testing.T) {
	db := abrir(t)
	e := leche(t, db)
	hash := strings.Repeat("ab", 32)
	poner(t, db, e, 20, opfmt.OpSetField, 1, hash, 2) // como lo hacía la consola
	poner(t, db, e, 20, opfmt.OpSetField, 2, "Tema 1", 1)
	poner(t, db, e, 20, opfmt.OpSetField, 3, "psicologia", 1)
	if texto(t, db, e, 1) != hash {
		t.Fatal("la prueba no reproduce el choque")
	}
	s := bancos.Nuevo(db, esquema, 1, nil)
	if err := s.Reparar(); err != nil {
		t.Fatal(err)
	}
	if v := texto(t, db, e, 1); v != "Leche" {
		t.Errorf("el artículo no ha vuelto: %q", v)
	}
	if v := texto(t, db, e, 2); v != "" {
		t.Errorf("al artículo le queda un resto del banco: %q", v)
	}
	if m, _ := s.PorHash(); len(m) != 1 || m[hash] != "psicologia" {
		t.Errorf("el banco no se ha recuperado: %v", m)
	}
	ops, _ := db.Ops()
	if err := s.Reparar(); err != nil {
		t.Fatal(err)
	}
	if otra, _ := db.Ops(); len(otra) != len(ops) {
		t.Errorf("reparar otra vez ha escrito %d operaciones", len(otra)-len(ops))
	}
}

func TestMover(t *testing.T) {
	db := abrir(t)
	s := bancos.Nuevo(db, esquema, 1, nil)
	h, _ := s.Publicar(yo, &banco.Banco{BankID: 5, Nombre: "X"}, []byte("{}"), "")
	if ok, err := s.Mover(yo, h, "tai"); !ok || err != nil {
		t.Fatal(ok, err)
	}
	if c, _ := s.Categoria(5); c != "tai" {
		t.Errorf("sigue en %q", c)
	}
}
