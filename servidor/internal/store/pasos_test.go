package store

import (
	"database/sql"
	"path/filepath"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

// Lo que ya estaba escrito por un agente cuando el fallo estaba vivo: con su
// propio author_id y su propia secuencia de lamport, o sea invisible para la
// sincronización. El paso tiene que traerlo a la cadena del servidor SIN
// perder quién lo escribió, y dejarlo por encima de lo que el aparato ya tiene,
// que es lo único que hace que acabe llegando.
func TestPasoMueveLasOpsDeAgenteALaCadenaDelServidor(t *testing.T) {
	const servidor, agenteID = 1, 77

	h, err := sql.Open("sqlite", filepath.Join(t.TempDir(), "p.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer h.Close()
	for _, s := range []string{schema, schemaSecrets, schemaHumans, schemaAgentes, schemaContenido, schemaNoticias, schemaHorario, schemaEventos} {
		if _, err := h.Exec(s); err != nil {
			t.Fatal(err)
		}
	}

	mete := func(autor uint64, kind opfmt.AuthorKind, lam uint64, seq uint64) {
		t.Helper()
		if _, err := h.Exec(`INSERT INTO ops (author_id,lamport,author_kind,kind,
			entity_creator,entity_seq,entity_type,field_id,field_version,wall_clock,value)
			VALUES (?,?,?,?,?,?,?,?,?,?,?)`,
			int64(autor), int64(lam), int(kind), int(opfmt.OpCreate),
			int64(autor), int64(seq), 1, 0, 0, 0, nil); err != nil {
			t.Fatal(err)
		}
	}
	// Tres de la consola —la cadena buena— y dos de un agente, cada una en su
	// mundo. Los lamport del agente CHOCAN en valor con los de la consola: es
	// exactamente lo que pasaba, y por eso no se puede simplemente juntarlas.
	mete(servidor, opfmt.AuthorConsole, 1, 1)
	mete(servidor, opfmt.AuthorConsole, 2, 2)
	mete(servidor, opfmt.AuthorConsole, 3, 3)
	mete(agenteID, opfmt.AuthorAgent, 1, 1)
	mete(agenteID, opfmt.AuthorAgent, 2, 2)
	if _, err := h.Exec(`INSERT INTO counters (author_id,lamport) VALUES (?,?)`,
		servidor, 3); err != nil {
		t.Fatal(err)
	}

	if _, err := darPasos(h); err != nil {
		t.Fatal(err)
	}

	// Las cinco están en la cadena de salida y ninguna se ha perdido.
	var n int
	if err := h.QueryRow(`SELECT COUNT(*) FROM ops WHERE author_kind<>?`,
		int(opfmt.AuthorDevice)).Scan(&n); err != nil {
		t.Fatal(err)
	}
	if n != 5 {
		t.Fatalf("la cadena de salida tiene %d operaciones y tenía que tener 5", n)
	}
	// El author_id del agente NO se toca: es su registro de autoría.
	if err := h.QueryRow(`SELECT COUNT(*) FROM ops WHERE author_id=?`, agenteID).Scan(&n); err != nil {
		t.Fatal(err)
	}
	if n != 2 {
		t.Fatalf("%d operaciones siguen firmadas por el agente y tenían que ser 2", n)
	}
	// Y siguen diciendo que las escribió un agente.
	if err := h.QueryRow(`SELECT COUNT(*) FROM ops WHERE author_kind=?`,
		int(opfmt.AuthorAgent)).Scan(&n); err != nil {
		t.Fatal(err)
	}
	if n != 2 {
		t.Fatalf("quedan %d operaciones de agente y tenían que quedar 2", n)
	}
	// Y están POR ENCIMA de las de la consola, que es lo que hace que lleguen:
	// el aparato ya confirmó hasta la 3.
	var min sql.NullInt64
	if err := h.QueryRow(`SELECT MIN(lamport) FROM ops WHERE author_kind=?`,
		int(opfmt.AuthorAgent)).Scan(&min); err != nil {
		t.Fatal(err)
	}
	if !min.Valid || min.Int64 <= 3 {
		t.Fatalf("la primera operación del agente quedó en el lamport %v y la consola llegaba a 3",
			min)
	}
	// El creador de la entidad NO se toca: sigue siendo el agente.
	if err := h.QueryRow(`SELECT COUNT(*) FROM ops WHERE entity_creator=?`, agenteID).Scan(&n); err != nil {
		t.Fatal(err)
	}
	if n != 2 {
		t.Fatalf("%d entidades siguen siendo del agente y tenían que ser 2", n)
	}
	// El contador quedó por encima, o la siguiente operación de la consola
	// chocaría con la clave primaria.
	var cont int64
	if err := h.QueryRow(`SELECT lamport FROM counters WHERE author_id=?`, servidor).Scan(&cont); err != nil {
		t.Fatal(err)
	}
	if cont < min.Int64+1 {
		t.Fatalf("el contador del servidor quedó en %d y hay operaciones hasta más arriba", cont)
	}

	// Y la cadena de salida es ESTRICTAMENTE creciente: dos operaciones con el
	// mismo número romperían el significado de «por encima de N».
	var repetidos int
	if err := h.QueryRow(`SELECT COUNT(*) FROM (SELECT lamport FROM ops
		WHERE author_kind<>? GROUP BY lamport HAVING COUNT(*)>1)`,
		int(opfmt.AuthorDevice)).Scan(&repetidos); err != nil {
		t.Fatal(err)
	}
	if repetidos != 0 {
		t.Fatalf("%d números repetidos en la cadena de salida", repetidos)
	}

	// Y correrlo otra vez no vuelve a moverlas: el paso tiene que poder correr
	// sobre una base donde ya está hecho.
	if _, err := darPasos(h); err != nil {
		t.Fatal(err)
	}
	var min2 sql.NullInt64
	if err := h.QueryRow(`SELECT MIN(lamport) FROM ops WHERE author_kind=?`,
		int(opfmt.AuthorAgent)).Scan(&min2); err != nil {
		t.Fatal(err)
	}
	if min2.Int64 != min.Int64 {
		t.Fatalf("el segundo pase las movió otra vez: de %v a %v", min, min2)
	}
}

func TestPasoQuitaLosConflictosRepetidos(t *testing.T) {
	h, err := sql.Open("sqlite", filepath.Join(t.TempDir(), "c.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer h.Close()
	for _, s := range []string{schema, schemaSecrets, schemaHumans, schemaAgentes, schemaContenido, schemaNoticias, schemaHorario, schemaEventos} {
		if _, err := h.Exec(s); err != nil {
			t.Fatal(err)
		}
	}
	// Tres copias de uno, la segunda reconocida; otro igual pero sin valor, dos veces; y
	// uno distinto. Lo distinto no se toca.
	for _, c := range []struct {
		seq   int
		valor any
		visto int
	}{{1, []byte("a"), 0}, {1, []byte("a"), 1}, {1, []byte("a"), 0}, {2, nil, 0}, {2, nil, 0}, {1, []byte("b"), 0}} {
		if _, err := h.Exec(`INSERT INTO conflicts (entity_creator,entity_seq,field_id,reason,
			loser_author,loser_kind,loser_value,winner_value,created_at,acknowledged)
			VALUES (1,?,1,'x',2,1,?,'g',0,?)`, c.seq, c.valor, c.visto); err != nil {
			t.Fatal(err)
		}
	}
	if _, err := darPasos(h); err != nil {
		t.Fatal(err)
	}
	var n, sinVer int
	if err := h.QueryRow(`SELECT COUNT(*), SUM(acknowledged=0) FROM conflicts`).Scan(&n, &sinVer); err != nil {
		t.Fatal(err)
	}
	if n != 3 || sinVer != 2 {
		t.Fatalf("quedan %d y %d sin reconocer; se esperaban 3 y 2", n, sinVer)
	}
}
