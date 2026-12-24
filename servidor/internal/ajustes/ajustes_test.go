package ajustes

import (
	"fmt"
	"path/filepath"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

const (
	servidor = 1
	aparato  = 208
)

var esquema = merge.MapSchema{Tipo: merge.OwnerShared}

func nuevo(t *testing.T) (*Servicio, *store.DB) {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "a.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	return Nuevo(db, esquema, servidor, func() time.Time { return time.Unix(1764300000, 0) }), db
}

func todo(t *testing.T, db *store.DB) (*merge.Set, int) {
	t.Helper()
	ops, err := db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	set := merge.New(esquema)
	set.ApplyAll(ops)
	return set, len(ops)
}

func bien(t *testing.T, err error) {
	t.Helper()
	if err != nil {
		t.Fatal(err)
	}
}

func TestElCatalogoEstaEntero(t *testing.T) {
	if len(Temas) != 11 || EnElAparato < 7 || EnElAparato > len(Temas) || len(Apps) < 11 {
		t.Fatalf("%d temas, %d en el aparato, y %d apps", len(Temas), EnElAparato, len(Apps))
	}
	mira := func(de string) {
		for i := range Temas {
			if _, err := Capturas.ReadFile(fmt.Sprintf("capturas/%s-%d.png", de, i)); err != nil {
				t.Error(err)
			}
		}
	}
	mira("inicio")
	numeros := map[int]bool{}
	for _, a := range Apps {
		if a.ID == "" || a.Nombre == "" || a.Categoria == "" || a.Subtitulo == "" || a.Texto == "" || a.Version == "" || numeros[a.Numero] {
			t.Errorf("ficha incompleta o repetida: %+v", a)
		}
		numeros[a.Numero] = true
		mira(a.ID)
	}
}

func TestSinTocarNadaValeLoDeFabrica(t *testing.T) {
	s, db := nuevo(t)
	set, _ := todo(t, db)
	if s.Tema() != 0 {
		t.Error("de fábrica es el primer tema")
	}
	for _, a := range Apps {
		if Puesta(set, a) != a.DeFabrica {
			t.Errorf("%s: puesta %v", a.ID, Puesta(set, a))
		}
	}
}

func TestPonerYQuitar(t *testing.T) {
	s, db := nuevo(t)
	notas, _ := Buscar("notas")
	pomodoro, _ := Buscar("pomodoro")
	bien(t, s.PonerTema(6))
	bien(t, s.PonerApp(notas, true))
	bien(t, s.PonerApp(pomodoro, false))
	set, n := todo(t, db)
	if s.Tema() != 6 || Tema(set) != 6 || !Puesta(set, notas) || Puesta(set, pomodoro) {
		t.Errorf("tema %d, notas %v, pomodoro %v", s.Tema(), Puesta(set, notas), Puesta(set, pomodoro))
	}
	// Repetirlo no escribe nada; deshacerlo, solo el cambio.
	bien(t, s.PonerTema(6))
	bien(t, s.PonerApp(notas, true))
	if _, m := todo(t, db); m != n {
		t.Errorf("repetir ha escrito %d operaciones", m-n)
	}
	bien(t, s.PonerApp(notas, false))
	if set, m := todo(t, db); m != n+1 || Puesta(set, notas) {
		t.Errorf("deshacer: %d operaciones, puesta %v", m-n, Puesta(set, notas))
	}
	// Y dejar una como viene de fábrica, sin que nadie la haya tocado, tampoco escribe.
	libros, _ := Buscar("libros")
	bien(t, s.PonerApp(libros, true))
	if _, m := todo(t, db); m != n+1 {
		t.Error("ha escrito una que ya estaba")
	}
	if s.PonerTema(len(Temas)) == nil || s.PonerTema(-1) == nil {
		t.Error("ha puesto un tema que no existe")
	}
}

// del escribe como lo haría el aparato: crear y fijar, sin saber nada de la consola.
func del(t *testing.T, db *store.DB, lamport uint64, cual uint64, version uint64, v byte) {
	t.Helper()
	op := opfmt.Op{Schema: opfmt.SchemaVersion, AuthorID: aparato, AuthorKind: opfmt.AuthorDevice, Lamport: lamport,
		WallClock: 1764300000, EntityType: Tipo, Entity: entidad(cual), Kind: opfmt.OpCreate}
	fija := op
	fija.Lamport, fija.Kind, fija.FieldID, fija.FieldVersion, fija.Value = lamport+1, opfmt.OpSetField, CampoValor, version, []byte{v}
	_, err := db.PutOps([]opfmt.Op{op, fija})
	bien(t, err)
}

func TestLosDosCambianLoMismoYGanaElAparato(t *testing.T) {
	s, db := nuevo(t)
	bien(t, s.PonerTema(3))
	del(t, db, 1, idTema, 1, 5) // sin haberse visto: la misma versión
	if s.Tema() != 5 {
		t.Errorf("tema %d, y manda el aparato", s.Tema())
	}
	set, _ := todo(t, db)
	bien(t, db.PutConflicts(set.Conflicts))
	if cs, err := db.Conflicts(10); err != nil || len(cs) != 0 {
		t.Errorf("un tema no es un conflicto que mirar: %v %v", cs, err)
	}
	// Después de haberlo visto, manda quien lo cambie el último.
	bien(t, s.PonerTema(2))
	if s.Tema() != 2 {
		t.Errorf("tema %d después de cambiarlo aquí", s.Tema())
	}
}

func TestLoQueNoConoceNoSeUsa(t *testing.T) {
	s, db := nuevo(t)
	del(t, db, 1, idTema, 1, 200)
	if s.Tema() != 0 {
		t.Error("un tema de un firmware más nuevo se ve como el de fábrica")
	}
}
