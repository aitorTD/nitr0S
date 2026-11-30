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
  ambitos      TEXT NOT NULL DEFAULT 'leer',
  creado_en    INTEGER NOT NULL,
  usado_en     INTEGER,
  revocado_en  INTEGER
);
`

// --- Ámbitos ------------------------------------------------------------------
//
// Lista CERRADA, como las capacidades del manifiesto de app: un conjunto
// abierto no se puede revisar de un vistazo, y lo que no se puede revisar no
// protege de nada.
//
// Se acumulan de menos a más y cada uno incluye al anterior, porque las
// combinaciones sueltas —borrar sin poder leer— no significan nada y solo dan
// sitio a equivocarse al darlo de alta.
type Ambito string

const (
	AmbitoLeer     Ambito = "leer"     // ver la lista
	AmbitoEscribir Ambito = "escribir" // y añadir y cambiar
	AmbitoBorrar   Ambito = "borrar"   // y borrar
)

// Ambitos es el orden en que se acumulan. El índice ES el nivel.
var Ambitos = []Ambito{AmbitoLeer, AmbitoEscribir, AmbitoBorrar}

func nivel(a Ambito) int {
	for i, x := range Ambitos {
		if x == a {
			return i
		}
	}
	return -1
}

// AmbitoValido dice si el texto es uno de los tres.
func AmbitoValido(s string) bool { return nivel(Ambito(s)) >= 0 }

// AmbitoCompleto es el ámbito que lo incluye todo —leer, añadir, editar y
// borrar—, y es el que se da cuando no se dice otra cosa.
//
// Sale del FINAL de la lista en vez de estar escrito a mano, porque la lista ya
// dice que los ámbitos se acumulan y que el último incluye a todos los
// anteriores. Escribir «borrar» aquí sería repetir ese hecho en un segundo
// sitio, y dos sitios que dicen lo mismo acaban diciendo cosas distintas.
//
// Consecuencia, que es deliberada: el día que se añada un ámbito más al final,
// el de por defecto crece con él. Es lo que «todos los permisos» quiere decir.
// Si alguna vez hace falta uno que NO entre en el paquete, ese no va al final
// de esta lista: la lista es una escalera, no un cajón.
func AmbitoCompleto() Ambito { return Ambitos[len(Ambitos)-1] }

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
	Ambito     Ambito
	CreadoEn   time.Time
	UsadoEn    time.Time // cero si no ha entrado nunca
	Revocado   bool
	RevocadoEn time.Time
	Escrituras int // cuántas operaciones lleva escritas, para saber qué se
	// pierde al borrarlo: sus escrituras se quedan en el registro, pero sin
	// nombre que ponerles.
}

// Puede dice si este agente alcanza el ámbito pedido. Un agente con «borrar»
// puede escribir y leer; uno con «leer» no puede nada más.
func (a Agente) Puede(pide Ambito) bool {
	n, p := nivel(a.Ambito), nivel(pide)
	return n >= 0 && p >= 0 && n >= p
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
func (d *DB) CrearAgente(nombre string, ambito Ambito) (uint64, string, error) {
	if nombre == "" {
		return 0, "", errors.New("un agente necesita un nombre, para poder revocarlo a sabiendas")
	}
	if nivel(ambito) < 0 {
		return 0, "", fmt.Errorf("«%s» no es un ámbito; son leer, escribir o borrar", ambito)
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
		`INSERT INTO agentes (author_id,nombre,hash,ambitos,creado_en) VALUES (?,?,?,?,?)`,
		id, nombre, huella(token), string(ambito), time.Now().Unix()); err != nil {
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
		`SELECT author_id,nombre,hash,ambitos,creado_en,usado_en,revocado_en FROM agentes`)
	if err != nil {
		return Agente{}, false
	}
	defer rows.Close()
	for rows.Next() {
		var a Agente
		var hash []byte
		var creado int64
		var usado, revocado *int64
		var amb string
		if err := rows.Scan(&a.AuthorID, &a.Nombre, &hash, &amb, &creado, &usado, &revocado); err != nil {
			continue
		}
		if subtle.ConstantTimeCompare(hash, h) != 1 {
			continue
		}
		if revocado != nil {
			return Agente{}, false
		}
		a.Ambito = Ambito(amb)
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
	// Las escrituras se cuentan en la MISMA consulta. Una por agente sería una
	// consulta dentro de un bucle, que es lento por costumbre y no por
	// necesidad; y hacen falta para poder decir qué se pierde al borrar uno.
	rows, err := d.sql.Query(
		`SELECT a.author_id, a.nombre, a.ambitos, a.creado_en, a.usado_en, a.revocado_en,
		        (SELECT count(*) FROM ops o WHERE o.author_id = a.author_id)
		 FROM agentes a ORDER BY a.author_id`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []Agente
	for rows.Next() {
		var a Agente
		var creado int64
		var usado, revocado *int64
		var amb string
		if err := rows.Scan(&a.AuthorID, &a.Nombre, &amb, &creado, &usado, &revocado,
			&a.Escrituras); err != nil {
			return nil, err
		}
		a.Ambito = Ambito(amb)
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

// BorrarAgente quita la fila entera. Solo de uno YA REVOCADO.
//
// Revocar y borrar son dos cosas distintas y el orden importa: revocar apaga el
// token y deja la fila, borrar quita la fila. Exigir lo primero antes de lo
// segundo evita el paso en falso de creer que se ha quitado un acceso cuando lo
// que se ha quitado es el nombre.
//
// Lo que se pierde al borrar: sus escrituras SIGUEN en el registro —son hechos,
// y un hecho no se borra porque se borre quien lo contó—, pero se quedan sin
// nombre. La auditoría las enseña con su identificador y dice que el agente
// está borrado, porque la alternativa era enseñarlas con el nombre en blanco, y
// un hueco no se lee como «no se sabe»: se lee como un fallo.
func (d *DB) BorrarAgente(authorID uint64) error {
	res, err := d.sql.Exec(`DELETE FROM agentes WHERE author_id=? AND revocado_en IS NOT NULL`,
		authorID)
	if err != nil {
		return err
	}
	if n, _ := res.RowsAffected(); n == 0 {
		// Se separan los dos motivos porque llevan a sitios distintos: uno se
		// arregla revocando, el otro es que ya no está.
		var revocado *int64
		err := d.sql.QueryRow(`SELECT revocado_en FROM agentes WHERE author_id=?`, authorID).
			Scan(&revocado)
		if err != nil {
			return fmt.Errorf("no hay ningún agente con el identificador %d", authorID)
		}
		return fmt.Errorf("el agente %d está activo: revócalo antes de borrarlo, "+
			"que borrar la fila quita el nombre y no el acceso", authorID)
	}
	return nil
}
