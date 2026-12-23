package store

import (
	"database/sql"
	"time"
)

// --- Horario ------------------------------------------------------------------
//
// Una fila por día: siete de la semana que se repite («semana-1» es el lunes) y una por
// cada fecha con algo suyo. Lo que llevan dentro, y cómo se mezclan, es del paquete
// `horario`; aquí solo se guarda.

const schemaHorario = `
CREATE TABLE IF NOT EXISTS horario (
  clave       TEXT PRIMARY KEY,
  sin_semana  INTEGER NOT NULL DEFAULT 0,
  bloques     TEXT NOT NULL,
  autor       INTEGER NOT NULL,
  cambiado_en INTEGER NOT NULL
);
`

type FilaHorario struct {
	Clave     string
	SinSemana bool
	Bloques   string // JSON
	Autor     uint64
}

func (d *DB) Horario() ([]FilaHorario, error) {
	rows, err := d.sql.Query(`SELECT clave,sin_semana,bloques,autor FROM horario ORDER BY clave`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []FilaHorario
	for rows.Next() {
		var f FilaHorario
		if err := rows.Scan(&f.Clave, &f.SinSemana, &f.Bloques, &f.Autor); err != nil {
			return nil, err
		}
		out = append(out, f)
	}
	return out, rows.Err()
}

// CambiarHorario pone y quita días en UNA transacción.
func (d *DB) CambiarHorario(poner []FilaHorario, quitar []string, cuando time.Time) error {
	tx, err := d.sql.Begin()
	if err != nil {
		return err
	}
	defer func() { _ = tx.Rollback() }()
	for _, k := range quitar {
		if _, err := tx.Exec(`DELETE FROM horario WHERE clave=?`, k); err != nil {
			return err
		}
	}
	for _, f := range poner {
		if _, err := tx.Exec(`INSERT OR REPLACE INTO horario (clave,sin_semana,bloques,autor,cambiado_en)
			VALUES (?,?,?,?,?)`, f.Clave, f.SinSemana, f.Bloques, f.Autor, cuando.Unix()); err != nil {
			return err
		}
	}
	return tx.Commit()
}

// PodarHorario olvida las fechas anteriores a `fecha` (2026-12-24). La semana tipo no se
// toca: en orden de texto, «semana-…» va detrás de cualquier fecha.
func (d *DB) PodarHorario(fecha string) error {
	_, err := d.sql.Exec(`DELETE FROM horario WHERE clave<?`, fecha)
	if err == sql.ErrNoRows {
		return nil
	}
	return err
}
