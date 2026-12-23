package store

import "time"

// --- Calendario ---------------------------------------------------------------
//
// Una fila por evento. Los días van contados desde 1970 y las horas en minutos, con -1 para
// «no tiene»; qué significa cada cosa es del paquete `calendario`.

const schemaEventos = `
CREATE TABLE IF NOT EXISTS eventos (
  id          INTEGER PRIMARY KEY AUTOINCREMENT,
  titulo      TEXT NOT NULL,
  lugar       TEXT NOT NULL DEFAULT '',
  dia         INTEGER NOT NULL,
  hasta       INTEGER NOT NULL,
  inicio      INTEGER NOT NULL DEFAULT -1,
  fin         INTEGER NOT NULL DEFAULT -1,
  autor       INTEGER NOT NULL,
  cambiado_en INTEGER NOT NULL
);
`

type FilaEvento struct {
	ID            int64
	Titulo, Lugar string
	Dia, Hasta    int32
	Inicio, Fin   int
	Autor         uint64
}

func (d *DB) EventosCalendario() ([]FilaEvento, error) {
	rows, err := d.sql.Query(`SELECT id,titulo,lugar,dia,hasta,inicio,fin,autor FROM eventos ORDER BY dia,inicio,id`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []FilaEvento
	for rows.Next() {
		var f FilaEvento
		if err := rows.Scan(&f.ID, &f.Titulo, &f.Lugar, &f.Dia, &f.Hasta, &f.Inicio, &f.Fin, &f.Autor); err != nil {
			return nil, err
		}
		out = append(out, f)
	}
	return out, rows.Err()
}

// PonerEvento cambia el que tenga ese ID, o crea uno si es cero. Devuelve su ID.
func (d *DB) PonerEvento(f FilaEvento, cuando time.Time) (int64, error) {
	if f.ID != 0 {
		_, err := d.sql.Exec(`UPDATE eventos SET titulo=?,lugar=?,dia=?,hasta=?,inicio=?,fin=?,autor=?,cambiado_en=? WHERE id=?`,
			f.Titulo, f.Lugar, f.Dia, f.Hasta, f.Inicio, f.Fin, f.Autor, cuando.Unix(), f.ID)
		return f.ID, err
	}
	r, err := d.sql.Exec(`INSERT INTO eventos (titulo,lugar,dia,hasta,inicio,fin,autor,cambiado_en) VALUES (?,?,?,?,?,?,?,?)`,
		f.Titulo, f.Lugar, f.Dia, f.Hasta, f.Inicio, f.Fin, f.Autor, cuando.Unix())
	if err != nil {
		return 0, err
	}
	return r.LastInsertId()
}

func (d *DB) QuitarEvento(id int64) error {
	_, err := d.sql.Exec(`DELETE FROM eventos WHERE id=?`, id)
	return err
}
