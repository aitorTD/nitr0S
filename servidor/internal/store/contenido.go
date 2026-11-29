package store

import (
	"crypto/sha256"
	"encoding/hex"
	"errors"
	"time"
)

// --- Contenido, la clase C1 ---------------------------------------------------
//
// El documento de sincronización lo deja dicho en una línea: los bancos de
// preguntas y los paquetes de apps son «versionado, direccionado por hash, se
// reemplaza entero, SIN FUSIÓN». Son lo contrario de la lista de la compra.
//
// Por eso NO van en el registro de operaciones. Fusionar dos versiones de un
// banco campo a campo daría un banco que nadie escribió: con la pregunta 3 de
// una versión y la 7 de otra. Un banco es una cosa entera o no es nada.
//
// Lo que sí va en el registro es el PUNTERO: una entidad que dice «el banco
// 1001 está ahora en el hash H». Eso sí se fusiona bien —es un solo campo, y
// gana el último— y es lo que permite al aparato saber qué tiene que bajarse.
//
// El hash es la identidad: dos publicaciones del mismo contenido son el mismo
// objeto y no ocupan dos veces. Y el aparato puede comprobar lo que baja.

const schemaContenido = `
CREATE TABLE IF NOT EXISTS contenido (
  hash       TEXT PRIMARY KEY,
  tipo       TEXT NOT NULL,
  nombre     TEXT NOT NULL,
  bytes      BLOB NOT NULL,
  autor      INTEGER NOT NULL,
  creado_en  INTEGER NOT NULL
);
`

// Contenido es lo que se sabe de un objeto publicado, sin sus bytes.
type Contenido struct {
	Hash     string
	Tipo     string // «banco», hoy; «app» cuando exista el paquete
	Nombre   string
	Tamano   int
	Autor    uint64
	CreadoEn time.Time
}

// Publicar guarda un objeto y devuelve su hash. Publicar lo mismo dos veces
// devuelve el mismo hash y no duplica: el contenido ES su identidad.
func (d *DB) Publicar(tipo, nombre string, datos []byte, autor uint64) (string, error) {
	if len(datos) == 0 {
		return "", errors.New("no se publica un objeto vacío")
	}
	suma := sha256.Sum256(datos)
	h := hex.EncodeToString(suma[:])
	_, err := d.sql.Exec(
		`INSERT INTO contenido (hash,tipo,nombre,bytes,autor,creado_en)
		 VALUES (?,?,?,?,?,?)
		 ON CONFLICT(hash) DO UPDATE SET nombre=excluded.nombre`,
		h, tipo, nombre, datos, autor, time.Now().Unix())
	if err != nil {
		return "", err
	}
	return h, nil
}

// Bajar devuelve los bytes de un objeto. Es lo que sirve /v1/content/{hash}.
func (d *DB) Bajar(hash string) ([]byte, string, bool) {
	var datos []byte
	var tipo string
	err := d.sql.QueryRow(`SELECT bytes,tipo FROM contenido WHERE hash=?`, hash).
		Scan(&datos, &tipo)
	if err != nil {
		return nil, "", false
	}
	return datos, tipo, true
}

// Publicados lista lo que hay, lo más nuevo primero. Si tipo está vacío, todo.
func (d *DB) Publicados(tipo string) ([]Contenido, error) {
	q := `SELECT hash,tipo,nombre,length(bytes),autor,creado_en FROM contenido`
	var args []any
	if tipo != "" {
		q += ` WHERE tipo=?`
		args = append(args, tipo)
	}
	q += ` ORDER BY creado_en DESC`
	rows, err := d.sql.Query(q, args...)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []Contenido
	for rows.Next() {
		var c Contenido
		var creado int64
		if err := rows.Scan(&c.Hash, &c.Tipo, &c.Nombre, &c.Tamano, &c.Autor, &creado); err != nil {
			return nil, err
		}
		c.CreadoEn = time.Unix(creado, 0)
		out = append(out, c)
	}
	return out, rows.Err()
}
