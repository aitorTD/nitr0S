package store

import (
	"database/sql"
	"encoding/json"
	"errors"
	"fmt"
	"time"
)

// --- Localizador --------------------------------------------------------------
//
// Dónde han oído al aparato los iPhone que pasaban cerca. Lo trae
// despliegue/localizador/recoger.py. Es de lo más delicado que hay aquí —dice por dónde se
// mueve alguien—, así que caduca al mes y no va en la copia de seguridad.

const schemaPosiciones = `
CREATE TABLE IF NOT EXISTS posiciones (
  t      INTEGER NOT NULL,
  lat    REAL    NOT NULL,
  lon    REAL    NOT NULL,
  metros INTEGER NOT NULL,
  PRIMARY KEY (t, lat, lon)
);
`

const (
	caducaPosicion = 30 * 24 * time.Hour
	claveMirada    = "localizador"
)

type Posicion struct {
	T      int64   `json:"t"`
	Lat    float64 `json:"lat"`
	Lon    float64 `json:"lon"`
	Metros int     `json:"metros"`
}

// Mirada es la última vez que se preguntó a Apple. Error: "" si contestó, "cuenta" si ya
// no acepta la cuenta (hay que volver a entrar) y "apple" para lo demás.
type Mirada struct {
	Mirado int64  `json:"mirado"`
	Error  string `json:"error"`
}

func (d *DB) ApuntarPosiciones(m Mirada, ps []Posicion, ahora time.Time) error {
	if m.Error != "" && m.Error != "cuenta" && m.Error != "apple" {
		return fmt.Errorf("error desconocido: %q", m.Error)
	}
	vieja := ahora.Add(-caducaPosicion).Unix()
	tx, err := d.sql.Begin()
	if err != nil {
		return err
	}
	defer func() { _ = tx.Rollback() }()
	for _, p := range ps {
		// Escrito al derecho para que un NaN tampoco pase.
		if !(p.Lat >= -90 && p.Lat <= 90 && p.Lon >= -180 && p.Lon <= 180) || p.Metros < 0 ||
			p.T > ahora.Add(time.Hour).Unix() {
			return fmt.Errorf("posición imposible, del %d", p.T)
		}
		if p.T < vieja {
			continue
		}
		if _, err := tx.Exec(`INSERT OR IGNORE INTO posiciones (t,lat,lon,metros) VALUES (?,?,?,?)`,
			p.T, p.Lat, p.Lon, p.Metros); err != nil {
			return err
		}
	}
	if _, err := tx.Exec(`DELETE FROM posiciones WHERE t<?`, vieja); err != nil {
		return err
	}
	b, _ := json.Marshal(m)
	if _, err := tx.Exec(`INSERT INTO meta (k,v) VALUES (?,?) ON CONFLICT(k) DO UPDATE SET v=excluded.v`,
		claveMirada, string(b)); err != nil {
		return err
	}
	return tx.Commit()
}

// Posiciones da las del último mes, la más reciente primero, y la última mirada, a cero si
// no se ha mirado nunca.
func (d *DB) Posiciones(ahora time.Time) ([]Posicion, Mirada, error) {
	var m Mirada
	var v string
	err := d.sql.QueryRow(`SELECT v FROM meta WHERE k=?`, claveMirada).Scan(&v)
	if err != nil && !errors.Is(err, sql.ErrNoRows) {
		return nil, m, err
	}
	if v != "" {
		if err := json.Unmarshal([]byte(v), &m); err != nil {
			return nil, m, err
		}
	}
	rows, err := d.sql.Query(`SELECT t,lat,lon,metros FROM posiciones WHERE t>=? ORDER BY t DESC, metros`,
		ahora.Add(-caducaPosicion).Unix())
	if err != nil {
		return nil, m, err
	}
	defer rows.Close()
	var out []Posicion
	for rows.Next() {
		var p Posicion
		if err := rows.Scan(&p.T, &p.Lat, &p.Lon, &p.Metros); err != nil {
			return nil, m, err
		}
		out = append(out, p)
	}
	return out, m, rows.Err()
}
