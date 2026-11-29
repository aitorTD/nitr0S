package store

import (
	"crypto/rand"
	"crypto/sha256"
	"crypto/subtle"
	"encoding/base64"
	"errors"
	"fmt"
	"time"
)

// --- Credenciales de agente ---------------------------------------------------
//
// Un agente es un escritor de fuera —Instinct, hoy— que entra por HTTP con un
// token en vez de por el protocolo del aparato. El formato de operación ya
// reservaba su sitio: `AuthorAgent`.
//
// Cada agente tiene su PROPIO author_id. No es cosmético: el identificador de
// una entidad es (creator_id, creator_seq) y la clave de idempotencia de una
// operación es (author_id, lamport). Dos escritores compartiendo identificador
// producen operaciones distintas con la misma clave, y eso no es un conflicto
// que el motor resuelva: es el registro corrompido.

const schemaAgentes = `
CREATE TABLE IF NOT EXISTS agentes (
  author_id    INTEGER PRIMARY KEY,
  nombre       TEXT NOT NULL,
  hash         BLOB NOT NULL,
  creado_en    INTEGER NOT NULL,
  usado_en     INTEGER,
  revocado_en  INTEGER
);
`

// BaseAgentes es donde empiezan los author_id de los agentes.
//
// Los rangos no se solapan a propósito: el servidor y la consola son el 1, el
// aparato lleva el suyo del aprovisionamiento, el móvil se da uno desde
// 0x02000000, y los agentes van desde aquí. Así, mirando un author_id de una
// operación ya se sabe quién la escribió, aunque sea dentro de tres años.
const BaseAgentes uint64 = 0x0A000000

// Agente es lo que la consola enseña de un agente. Nunca incluye el token:
// del token solo se guarda su huella, y el valor se ve UNA vez, al crearlo.
type Agente struct {
	AuthorID   uint64
	Nombre     string
	CreadoEn   time.Time
	UsadoEn    time.Time // cero si no ha entrado nunca
	Revocado   bool
	RevocadoEn time.Time
}

// huella es SHA-256 del token, sin sal y sin estirar.
//
// Las contraseñas de persona llevan PBKDF2 con 600 000 vueltas porque se
// eligen con la cabeza y hay que encarecer el probarlas una a una. Un token de
// estos son 32 bytes de aleatoriedad: no hay diccionario que recorrer y
// estirarlo solo costaría medio segundo de CPU en CADA petición del agente.
// Lo que hace falta aquí es no guardar el token en claro, y para eso basta un
// resumen.
func huella(token string) []byte {
	h := sha256.Sum256([]byte(token))
	return h[:]
}

// CrearAgente da de alta un agente y devuelve su token EN CLARO, una vez.
func (d *DB) CrearAgente(nombre string) (uint64, string, error) {
	if nombre == "" {
		return 0, "", errors.New("un agente necesita un nombre, para poder revocarlo a sabiendas")
	}
	bruto := make([]byte, 32)
	if _, err := rand.Read(bruto); err != nil {
		return 0, "", err
	}
	token := "nitr0s_" + base64.RawURLEncoding.EncodeToString(bruto)

	var max *uint64
	if err := d.sql.QueryRow(`SELECT MAX(author_id) FROM agentes`).Scan(&max); err != nil {
		return 0, "", err
	}
	id := BaseAgentes
	if max != nil && *max >= BaseAgentes {
		id = *max + 1
	}
	if _, err := d.sql.Exec(
		`INSERT INTO agentes (author_id,nombre,hash,creado_en) VALUES (?,?,?,?)`,
		id, nombre, huella(token), time.Now().Unix()); err != nil {
		return 0, "", err
	}
	return id, token, nil
}

// AgentePorToken devuelve el agente de un token vigente y anota que lo usó.
//
// La comparación va en tiempo constante. Aquí el riesgo es pequeño —son
// huellas, no secretos— pero la costumbre de comparar secretos con == es
// justo la que acaba filtrando uno de verdad en otro sitio.
func (d *DB) AgentePorToken(token string) (Agente, bool) {
	if token == "" {
		return Agente{}, false
	}
	h := huella(token)
	rows, err := d.sql.Query(
		`SELECT author_id,nombre,hash,creado_en,usado_en,revocado_en FROM agentes`)
	if err != nil {
		return Agente{}, false
	}
	defer rows.Close()
	for rows.Next() {
		var a Agente
		var hash []byte
		var creado int64
		var usado, revocado *int64
		if err := rows.Scan(&a.AuthorID, &a.Nombre, &hash, &creado, &usado, &revocado); err != nil {
			continue
		}
		if subtle.ConstantTimeCompare(hash, h) != 1 {
			continue
		}
		if revocado != nil {
			return Agente{}, false
		}
		a.CreadoEn = time.Unix(creado, 0)
		if usado != nil {
			a.UsadoEn = time.Unix(*usado, 0)
		}
		_, _ = d.sql.Exec(`UPDATE agentes SET usado_en=? WHERE author_id=?`,
			time.Now().Unix(), a.AuthorID)
		return a, true
	}
	return Agente{}, false
}

// Agentes lista los agentes dados de alta, revocados incluidos: un agente que
// ha escrito en el registro deja huella para siempre, así que esconder los
// revocados dejaría operaciones sin dueño conocido.
func (d *DB) Agentes() ([]Agente, error) {
	rows, err := d.sql.Query(
		`SELECT author_id,nombre,creado_en,usado_en,revocado_en FROM agentes ORDER BY author_id`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []Agente
	for rows.Next() {
		var a Agente
		var creado int64
		var usado, revocado *int64
		if err := rows.Scan(&a.AuthorID, &a.Nombre, &creado, &usado, &revocado); err != nil {
			return nil, err
		}
		a.CreadoEn = time.Unix(creado, 0)
		if usado != nil {
			a.UsadoEn = time.Unix(*usado, 0)
		}
		if revocado != nil {
			a.Revocado = true
			a.RevocadoEn = time.Unix(*revocado, 0)
		}
		out = append(out, a)
	}
	return out, rows.Err()
}

// RevocarAgente invalida su token. No borra la fila: lo que ya escribió sigue
// en el registro con su author_id, y hace falta poder decir de quién era.
func (d *DB) RevocarAgente(authorID uint64) error {
	res, err := d.sql.Exec(`UPDATE agentes SET revocado_en=? WHERE author_id=? AND revocado_en IS NULL`,
		time.Now().Unix(), authorID)
	if err != nil {
		return err
	}
	if n, _ := res.RowsAffected(); n == 0 {
		return fmt.Errorf("no hay ningún agente activo con el identificador %d", authorID)
	}
	return nil
}
