package store_test

import (
	"path/filepath"
	"sync"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func abrir(t *testing.T) *store.DB {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "nitr0s.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	return db
}

func op(author, lam uint64, ak opfmt.AuthorKind, creator, seq uint64, field uint16, ver uint64, v []byte) opfmt.Op {
	return opfmt.Op{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: author,
		AuthorKind: ak, Lamport: lam, EntityType: 10,
		Entity:  opfmt.EntityID{CreatorID: creator, CreatorSeq: seq},
		FieldID: field, FieldVersion: ver, Value: v}
}

// Las operaciones tienen que volver del almacén exactamente como entraron, y
// fusionar al mismo estado: si no, el servidor y el aparato divergen.
func TestIdaYVueltaPorSQLite(t *testing.T) {
	db := abrir(t)
	ops := []opfmt.Op{
		op(0xD0, 1, opfmt.AuthorDevice, 0xD0, 1, 1, 3, []byte("leche")),
		op(0xC0, 1, opfmt.AuthorConsole, 0xD0, 1, 1, 2, []byte("leche entera")),
		op(0xC0, 2, opfmt.AuthorConsole, 0xC0, 1, 1, 1, []byte("pan")),
	}
	n, err := db.PutOps(ops)
	if err != nil {
		t.Fatal(err)
	}
	if n != 3 {
		t.Fatalf("se esperaban 3 nuevas, salieron %d", n)
	}

	schema := merge.MapSchema{10: merge.OwnerShared}
	directo, desdeDB := merge.New(schema), merge.New(schema)
	directo.ApplyAll(ops)
	leidas, err := db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	desdeDB.ApplyAll(leidas)
	if !merge.Equal(directo, desdeDB) {
		t.Fatal("el estado fusionado desde SQLite debe ser idéntico al fusionado en memoria")
	}
}

// El reenvío lo deduplica el almacén, porque la clave primaria ES la clave de
// idempotencia (author_id, lamport).
func TestReenvioDeduplicadoPorLaClavePrimaria(t *testing.T) {
	db := abrir(t)
	ops := []opfmt.Op{op(0xD0, 1, opfmt.AuthorDevice, 0xD0, 1, 1, 1, []byte("x"))}
	if n, err := db.PutOps(ops); err != nil || n != 1 {
		t.Fatalf("primera vez: n=%d err=%v", n, err)
	}
	for i := 0; i < 3; i++ {
		n, err := db.PutOps(ops)
		if err != nil {
			t.Fatal(err)
		}
		if n != 0 {
			t.Fatalf("un reenvío no inserta nada, salió n=%d", n)
		}
	}
	todas, err := db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	if len(todas) != 1 {
		t.Fatalf("debe haber una sola operación, hay %d", len(todas))
	}
}

func TestConflictosYMarcasDeAgua(t *testing.T) {
	db := abrir(t)
	s := merge.New(merge.MapSchema{10: merge.OwnerShared})
	s.ApplyAll([]opfmt.Op{
		op(0xC0, 1, opfmt.AuthorConsole, 0xD0, 1, 1, 7, []byte("leche entera")),
		op(0xD0, 1, opfmt.AuthorDevice, 0xD0, 1, 1, 7, []byte("leche")),
	})
	if len(s.Conflicts) != 1 {
		t.Fatalf("se esperaba 1 conflicto, hay %d", len(s.Conflicts))
	}
	if err := db.PutConflicts(s.Conflicts); err != nil {
		t.Fatal(err)
	}
	if n, err := db.CountConflicts(); err != nil || n != 1 {
		t.Fatalf("n=%d err=%v", n, err)
	}
	// La sincronización siguiente refusiona todo y trae el mismo: ni se repite, ni
	// vuelve a aparecer uno que ya se reconoció.
	cs, _ := db.Conflicts(10)
	if err := db.AckConflict(cs[0].ID); err != nil {
		t.Fatal(err)
	}
	if err := db.PutConflicts(s.Conflicts); err != nil {
		t.Fatal(err)
	}
	if cs, err := db.Conflicts(10); err != nil || len(cs) != 0 {
		t.Fatalf("un conflicto reconocido ha vuelto: %v err=%v", cs, err)
	}
	if n, _ := db.CountConflicts(); n != 1 {
		t.Fatalf("el mismo conflicto está apuntado %d veces", n)
	}

	if seq, err := db.PeerSeq(0xD0); err != nil || seq != 0 {
		t.Fatalf("un par desconocido empieza en 0: seq=%d err=%v", seq, err)
	}
	if ok, err := db.SetPeerSeq(0xD0, 42); err != nil || !ok {
		t.Fatal(err)
	}
	if seq, err := db.PeerSeq(0xD0); err != nil || seq != 42 {
		t.Fatalf("seq=%d err=%v", seq, err)
	}
}

// Clase C3: un evento con schema desconocido se guarda igual y se marca como no
// interpretado. Perderlo sería perder un hecho.
func TestEventosSoloAnadirYSchemaDesconocido(t *testing.T) {
	db := abrir(t)
	if nuevo, err := db.AppendEvent(0xD0, 1, 2002, opfmt.SchemaVersion, []byte("repaso")); err != nil || !nuevo {
		t.Fatalf("nuevo=%v err=%v", nuevo, err)
	}
	if nuevo, err := db.AppendEvent(0xD0, 1, 2002, opfmt.SchemaVersion, []byte("repaso")); err != nil || nuevo {
		t.Fatal("el mismo evento dos veces no se duplica")
	}
	if nuevo, err := db.AppendEvent(0xD0, 2, 2002, 99, []byte("del futuro")); err != nil || !nuevo {
		t.Fatal("un schema desconocido se guarda igual")
	}
	if n, err := db.CountEvents(); err != nil || n != 2 {
		t.Fatalf("n=%d err=%v", n, err)
	}
}

// El registro se guarda en memoria, y no solo escribe quien lo guarda: `nitr0sd -firmware` publica
// desde otro proceso con el servidor en marcha.
func TestElRegistroEnMemoriaSeEnteraDeLoQueEscribeOtro(t *testing.T) {
	ruta := t.TempDir() + "/n.db"
	uno, err := store.Open(ruta)
	if err != nil {
		t.Fatal(err)
	}
	defer uno.Close()
	otro, err := store.Open(ruta)
	if err != nil {
		t.Fatal(err)
	}
	defer otro.Close()

	cuantas := func(d *store.DB) int {
		t.Helper()
		ops, err := d.Ops()
		if err != nil {
			t.Fatal(err)
		}
		return len(ops)
	}
	pon := func(d *store.DB, lam uint64) {
		t.Helper()
		if _, err := d.PutOps([]opfmt.Op{op(1, lam, opfmt.AuthorConsole, 1, 1, 1, lam, []byte("x"))}); err != nil {
			t.Fatal(err)
		}
	}
	for i := 1; i <= 6; i++ {
		escribe := uno
		if i%2 == 0 {
			escribe = otro
		}
		pon(escribe, uint64(i))
		if a, b := cuantas(uno), cuantas(otro); a != i || b != i {
			t.Fatalf("tras %d escrituras, uno ve %d y el otro %d", i, a, b)
		}
	}
	// Mientras no cambia nada no se vuelve a leer, y un reenvío no es un cambio.
	antes, _ := uno.Ops()
	pon(otro, 6)
	despues, _ := uno.Ops()
	if &antes[0] != &despues[0] {
		t.Error("se ha vuelto a leer el registro sin que haya cambiado")
	}
}

// El aparato sincroniza mientras alguien usa el panel: nadie se queda sin guardar.
func TestLeerYEscribirElRegistroALaVez(t *testing.T) {
	d := abrir(t)
	var quien sync.WaitGroup
	for h := range 4 {
		quien.Add(2)
		go func() {
			defer quien.Done()
			for i := range 25 {
				if _, err := d.PutOps([]opfmt.Op{op(uint64(h+1), uint64(i+1), opfmt.AuthorConsole, 1, 1, 1, 1, nil)}); err != nil {
					t.Error(err)
				}
				if _, err := d.NextLamport(1); err != nil {
					t.Error(err)
				}
			}
		}()
		go func() {
			defer quien.Done()
			van := 0
			for range 60 {
				ops, err := d.Ops()
				if err != nil {
					t.Error(err)
				}
				if len(ops) < van {
					t.Errorf("el registro ha encogido: de %d a %d", van, len(ops))
				}
				van = len(ops)
			}
		}()
	}
	quien.Wait()
	if ops, _ := d.Ops(); len(ops) != 100 {
		t.Errorf("hay %d operaciones y se han escrito 100", len(ops))
	}
	if n, _ := d.NextLamport(1); n != 101 {
		t.Errorf("tras repartir 100 números toca el %d", n)
	}
}
