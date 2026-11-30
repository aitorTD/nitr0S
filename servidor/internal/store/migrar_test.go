package store

import (
	"database/sql"
	"path/filepath"
	"strings"
	"testing"
)

// El fallo real, tal como pasó: la Pi tenía la tabla «agentes» creada por una
// versión anterior, sin la columna «ambitos». La versión nueva la declaraba,
// pero CREATE TABLE IF NOT EXISTS no toca una tabla que ya existe, así que
// /ajustes contestaba «no such column: ambitos» y no se podía ni ver ni dar de
// alta un agente.
//
// Esta prueba construye esa base a mano, porque es la única forma de comprobar
// que una base VIEJA se arregla: con una recién creada nunca se reproduce.
func TestUnaBaseViejaSinLaColumnaDeAmbitosSeArregla(t *testing.T) {
	path := filepath.Join(t.TempDir(), "vieja.db")

	h, err := sql.Open("sqlite", path)
	if err != nil {
		t.Fatal(err)
	}
	// La declaración EXACTA de antes de los ámbitos (commit 1132baf).
	_, err = h.Exec(`CREATE TABLE agentes (
	  author_id    INTEGER PRIMARY KEY,
	  nombre       TEXT NOT NULL,
	  hash         BLOB NOT NULL,
	  creado_en    INTEGER NOT NULL,
	  usado_en     INTEGER,
	  revocado_en  INTEGER
	);`)
	if err != nil {
		t.Fatal(err)
	}
	// Y un agente dentro, que es lo que hace que el arreglo no pueda ser
	// «borrar la tabla y volver a crearla».
	if _, err := h.Exec(
		`INSERT INTO agentes (author_id,nombre,hash,creado_en) VALUES (?,?,?,?)`,
		BaseAgentes+1, "instinct", []byte("x"), 1); err != nil {
		t.Fatal(err)
	}
	h.Close()

	db, err := Open(path)
	if err != nil {
		t.Fatalf("abrir una base vieja tiene que funcionar, y ha fallado: %v", err)
	}
	defer db.Close()

	// Se dice lo que se ha tocado: un cambio en silencio es peor que el fallo,
	// porque la próxima vez nadie sabe qué pasó. Son dos cosas, y las dos se
	// dicen: aparece la columna (forma) y el agente que ya estaba pasa a tener
	// todos los permisos (datos).
	c := db.CambiosDeEsquema()
	if len(c) != 2 {
		t.Fatalf("se esperaban dos avisos —la columna y el paso—, y hay: %v", c)
	}
	if !strings.Contains(c[0], "agentes.ambitos") {
		t.Fatalf("el primer aviso tenía que ser la columna añadida, y es %q", c[0])
	}
	if !strings.Contains(c[1], "agentes-todos-los-permisos") {
		t.Fatalf("el segundo tenía que ser el paso de los permisos, y es %q", c[1])
	}

	// Y lo que se rompía, funciona: esto es lo que hacía /ajustes.
	ags, err := db.Agentes()
	if err != nil {
		t.Fatalf("listar agentes seguía roto: %v", err)
	}
	if len(ags) != 1 || ags[0].Nombre != "instinct" {
		t.Fatalf("el agente que ya estaba se ha perdido: %+v", ags)
	}
	// Y el que ya estaba acaba con TODOS los permisos, como todos los demás.
	// Un token es un token: si los de antes se quedaran con menos, «todos
	// tienen los mismos permisos» sería verdad solo para los nuevos, y la frase
	// más peligrosa de un sistema de permisos es la que es verdad a medias.
	if ags[0].Ambito != AmbitoCompleto() {
		t.Fatalf("el agente que ya estaba tenía que acabar con todos los permisos "+
			"(%q), y tiene %q", AmbitoCompleto(), ags[0].Ambito)
	}
	if _, _, err := db.CrearAgente("nuevo", AmbitoEscribir); err != nil {
		t.Fatalf("crear un agente seguía roto: %v", err)
	}
}

// Abrir dos veces no vuelve a tocar nada: si el alineado no fuera idempotente,
// el segundo arranque intentaría añadir la columna otra vez y fallaría.
func TestAbrirDosVecesNoCambiaNada(t *testing.T) {
	path := filepath.Join(t.TempDir(), "n.db")
	db, err := Open(path)
	if err != nil {
		t.Fatal(err)
	}
	if c := db.CambiosDeEsquema(); len(c) != 0 {
		t.Fatalf("una base nueva no tiene nada que alinear, y dice: %v", c)
	}
	db.Close()

	db2, err := Open(path)
	if err != nil {
		t.Fatal(err)
	}
	defer db2.Close()
	if c := db2.CambiosDeEsquema(); len(c) != 0 {
		t.Fatalf("al reabrir no hay nada que tocar, y dice: %v", c)
	}
}

// Una columna que sobra NO se borra. Si la base es de una versión más nueva que
// el binario —una vuelta atrás a medias— tirar la columna sería el daño de
// verdad; se avisa y se sigue.
func TestUnaColumnaQueSobraSeAvisaYNoSeBorra(t *testing.T) {
	path := filepath.Join(t.TempDir(), "futura.db")
	db, err := Open(path)
	if err != nil {
		t.Fatal(err)
	}
	db.Close()

	h, _ := sql.Open("sqlite", path)
	if _, err := h.Exec(`ALTER TABLE agentes ADD COLUMN del_futuro TEXT`); err != nil {
		t.Fatal(err)
	}
	h.Close()

	db2, err := Open(path)
	if err != nil {
		t.Fatalf("una columna de más no es motivo para no arrancar: %v", err)
	}
	defer db2.Close()
	c := db2.CambiosDeEsquema()
	if len(c) != 1 || !strings.Contains(c[0], "del_futuro") || !strings.Contains(c[0], "no se borra") {
		t.Fatalf("se esperaba el aviso de la columna de más, y hay: %v", c)
	}

	h2, _ := sql.Open("sqlite", path)
	defer h2.Close()
	var n int
	if err := h2.QueryRow(
		`SELECT count(*) FROM pragma_table_info('agentes') WHERE name='del_futuro'`).Scan(&n); err != nil {
		t.Fatal(err)
	}
	if n != 1 {
		t.Fatal("la columna de más se ha borrado, y no se tenía que borrar")
	}
}
