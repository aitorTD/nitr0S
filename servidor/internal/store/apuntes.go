package store

import (
	"database/sql"
	"errors"
)

// Los apuntes sueltos del servidor, en `meta`: lo que es uno solo y no se sincroniza, como de
// qué sitio se pide el tiempo. Van con su prefijo para no pisar los de la propia base.
const prefijoApunte = "apunte:"

// Apunte da lo apuntado, o vacío si no hay nada.
func (d *DB) Apunte(clave string) (string, error) {
	var v string
	err := d.sql.QueryRow(`SELECT v FROM meta WHERE k=?`, prefijoApunte+clave).Scan(&v)
	if errors.Is(err, sql.ErrNoRows) {
		return "", nil
	}
	return v, err
}

func (d *DB) Apuntar(clave, valor string) error {
	_, err := d.sql.Exec(`INSERT OR REPLACE INTO meta (k,v) VALUES (?,?)`, prefijoApunte+clave, valor)
	return err
}
