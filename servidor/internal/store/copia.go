package store

import (
	"database/sql"
	"fmt"
	"os"
	"time"
)

// --- La copia de seguridad ------------------------------------------------------
//
// LA COPIA SALE DE LA PI SIN NINGÚN SECRETO. En la base están los de todos los
// aparatos, y una copia va a parar a un portátil, a un disco y a la copia de ese
// disco. Lo que no se puede volver a hacer son los datos; un aparato se da de alta
// otra vez en un minuto, un usuario también, y un token se cambia.
//
// Y SALE LISTA PARA PONERLA EN SU SITIO. Volver a una base de anteayer hace retroceder
// los contadores: el servidor repartiría números que el aparato ya ha visto, y el
// aparato se los saltaría por repetidos, sin un solo error. Por eso los de la copia van
// adelantados: restaurar es copiar un fichero, sin un paso que se pueda olvidar. Los que
// no son un contador sino un MAX sobre `ops` (las entidades y las versiones) llevan un
// suelo en `meta`.

// saltoDeCopia es más de lo que se puede escribir entre una copia y perder la Pi.
const saltoDeCopia = 1_000_000

const (
	sueloEntidad = "suelo_entidad"
	sueloVersion = "suelo_version"
)

// suelo es de dónde no se baja. Sin apunte, 0: esta base nunca se ha restaurado.
func suelo(q interface {
	QueryRow(string, ...any) *sql.Row
}, clave string) (int64, error) {
	var v int64
	err := q.QueryRow(`SELECT CAST(v AS INTEGER) FROM meta WHERE k=?`, clave).Scan(&v)
	if err == sql.ErrNoRows {
		return 0, nil
	}
	return v, err
}

// Copia deja en `destino`, que no puede existir, la base entera menos los secretos.
// Se puede hacer con el servicio en marcha.
func (d *DB) Copia(destino string) (err error) {
	if _, err := os.Stat(destino); err == nil {
		return fmt.Errorf("%q ya existe", destino)
	}
	defer func() {
		if err != nil {
			os.Remove(destino)
		}
	}()
	if _, err := d.sql.Exec(`VACUUM INTO ?`, destino); err != nil {
		return err
	}
	h, err := sql.Open("sqlite", destino)
	if err != nil {
		return err
	}
	defer h.Close()
	h.SetMaxOpenConns(1)
	for _, q := range []struct {
		sql  string
		args []any
	}{
		{`PRAGMA journal_mode=DELETE`, nil},
		{`DELETE FROM device_secrets`, nil},
		{`DELETE FROM users`, nil},
		{`DELETE FROM sessions`, nil},
		{`DELETE FROM dos_pasos`, nil},
		{`DELETE FROM codigos_recuperacion`, nil},
		{`DELETE FROM accesos`, nil}, // no es un secreto, pero dice desde dónde se entra
		// Las filas se quedan, que dicen quién escribió cada cosa; el token no.
		{`UPDATE agentes SET hash=randomblob(32), revocado_en=COALESCE(revocado_en,?)`,
			[]any{time.Now().Unix()}},
		// Ni el firmware ni los libros: son megas que ya están en otro sitio.
		{`DELETE FROM contenido WHERE tipo IN ('firmware','libro')`, nil},
		{`UPDATE counters SET lamport=lamport+?`, []any{saltoDeCopia}},
		{`INSERT OR REPLACE INTO meta (k,v)
			SELECT ?, COALESCE(MAX(entity_seq),0)+? FROM ops`, []any{sueloEntidad, saltoDeCopia}},
		{`INSERT OR REPLACE INTO meta (k,v)
			SELECT ?, COALESCE(MAX(field_version),0)+? FROM ops`, []any{sueloVersion, saltoDeCopia}},
		{`UPDATE sqlite_sequence SET seq=seq+?`, []any{saltoDeCopia}},
		// Borrar una fila no borra sus bytes: rehacer el fichero, sí.
		{`VACUUM`, nil},
	} {
		if _, err := h.Exec(q.sql, q.args...); err != nil {
			return fmt.Errorf("%s: %w", q.sql, err)
		}
	}
	var dice string
	if err := h.QueryRow(`PRAGMA integrity_check`).Scan(&dice); err != nil {
		return err
	}
	if dice != "ok" {
		return fmt.Errorf("la copia no está entera: %s", dice)
	}
	return nil
}
