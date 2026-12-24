package store

import (
	"database/sql"
	"errors"
	"time"
)

// --- Noticias -----------------------------------------------------------------
//
// Van en su tabla y NO como una entidad del registro por cada una, que es como va
// la lista de la compra. La razón es el aparato: tiene sitio para 96 entidades en
// total y una borrada sigue ocupando el suyo para siempre. A diez noticias al día
// se quedaba sin sitio en una semana, y lo que dejaba de caber era la compra.
//
// Aquí se añaden y se borran de verdad. Al aparato le llega UNA entidad que apunta
// al documento con las que hay ahora; lo compone el paquete `noticias`.

const schemaNoticias = `
CREATE TABLE IF NOT EXISTS noticias (
  id        INTEGER PRIMARY KEY AUTOINCREMENT,
  titular   TEXT NOT NULL,
  cuerpo    TEXT NOT NULL,
  fuente    TEXT NOT NULL DEFAULT '',
  fecha     INTEGER NOT NULL,
  autor     INTEGER NOT NULL,
  creado_en INTEGER NOT NULL
);
`

// Noticia es una fila. El id no se reutiliza nunca (AUTOINCREMENT): el aparato
// apunta las leídas por su id, y uno reciclado nacería leído.
type Noticia struct {
	ID       uint64
	Titular  string
	Cuerpo   string
	Fuente   string
	Fecha    time.Time
	Autor    uint64
	CreadoEn time.Time
}

// Noticias las devuelve en el orden en que se leen: el día más nuevo primero y,
// dentro del mismo momento, como las mandó quien las escribió.
func (d *DB) Noticias() ([]Noticia, error) {
	rows, err := d.sql.Query(`SELECT id,titular,cuerpo,fuente,fecha,autor,creado_en
		FROM noticias ORDER BY fecha DESC, id ASC`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []Noticia
	for rows.Next() {
		var n Noticia
		var fecha, creado int64
		if err := rows.Scan(&n.ID, &n.Titular, &n.Cuerpo, &n.Fuente, &fecha, &n.Autor, &creado); err != nil {
			return nil, err
		}
		n.Fecha, n.CreadoEn = time.Unix(fecha, 0), time.Unix(creado, 0)
		out = append(out, n)
	}
	return out, rows.Err()
}

// CambiarNoticias guarda y borra en UNA transacción: una edición a medias, con
// las de ayer borradas y las de hoy sin poner, no llega a existir. Una noticia con
// ID 0 es nueva; con ID, sustituye a la que hay. Devuelve los id de `poner`.
func (d *DB) CambiarNoticias(poner []Noticia, quitar []uint64) ([]uint64, error) {
	tx, err := d.sql.Begin()
	if err != nil {
		return nil, err
	}
	defer func() { _ = tx.Rollback() }()
	for _, id := range quitar {
		if _, err := tx.Exec(`DELETE FROM noticias WHERE id=?`, id); err != nil {
			return nil, err
		}
	}
	ids := make([]uint64, 0, len(poner))
	for _, n := range poner {
		if n.ID != 0 {
			res, err := tx.Exec(`UPDATE noticias SET titular=?,cuerpo=?,fuente=?,fecha=? WHERE id=?`,
				n.Titular, n.Cuerpo, n.Fuente, n.Fecha.Unix(), n.ID)
			if err != nil {
				return nil, err
			}
			if k, _ := res.RowsAffected(); k == 0 {
				return nil, errors.New("esa noticia ya no está")
			}
			ids = append(ids, n.ID)
			continue
		}
		res, err := tx.Exec(`INSERT INTO noticias (titular,cuerpo,fuente,fecha,autor,creado_en)
			VALUES (?,?,?,?,?,?)`, n.Titular, n.Cuerpo, n.Fuente, n.Fecha.Unix(), n.Autor, n.CreadoEn.Unix())
		if err != nil {
			return nil, err
		}
		id, err := res.LastInsertId()
		if err != nil {
			return nil, err
		}
		ids = append(ids, uint64(id))
	}
	return ids, tx.Commit()
}

// BorrarContenido tira uno.
func (d *DB) BorrarContenido(tipo, hash string) error {
	_, err := d.sql.Exec(`DELETE FROM contenido WHERE tipo=? AND hash=?`, tipo, hash)
	return err
}

// PodarContenido tira los objetos de un tipo que ya no apunta nadie. `salvo` es el
// vigente. Los de después de `antes` se quedan: un aparato puede estar en mitad de
// una sincronización con el puntero anterior en la mano.
func (d *DB) PodarContenido(tipo, salvo string, antes time.Time) error {
	_, err := d.sql.Exec(`DELETE FROM contenido WHERE tipo=? AND hash<>? AND creado_en<?`,
		tipo, salvo, antes.Unix())
	if err == sql.ErrNoRows {
		return nil
	}
	return err
}
