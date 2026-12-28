package store

import (
	"database/sql"
	"fmt"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

// --- Pasos: migraciones de DATOS ----------------------------------------------
//
// `alinear` pone al día la FORMA de la base: añade las columnas que falten. Lo
// que no puede hacer es cambiar lo que los datos DICEN, porque eso no se deduce
// de la declaración: hay que decidirlo.
//
// Aquí van esas decisiones. Cada paso corre UNA vez y se apunta en `meta`, así
// que reabrir la base no lo repite. Se identifican por nombre y no por número:
// un número hace creer que hay un orden que importa, y lo que importa es que
// cada uno sea idempotente por su cuenta.
//
// La regla al escribir uno: tiene que poder correr sobre una base donde el
// cambio ya está hecho sin estropear nada. El apunte en `meta` es para no
// trabajar de más, no es lo que lo hace seguro.

type paso struct {
	nombre string
	hacer  func(*sql.Tx) (int64, error)
}

var pasos = []paso{
	{
		// Decisión de producto: un token es un token y todos pueden lo mismo.
		// La consola dejó de ofrecer el selector, pero los que ya estaban dados
		// de alta se habían quedado con el ámbito que les tocó entonces —y el
		// de por defecto de antes era el más corto, «leer», que es justo el que
		// no sirve para lo que se da de alta un agente.
		//
		// Sin esto, «todos tienen los mismos permisos» sería verdad solo para
		// los nuevos, y la frase más peligrosa de un sistema de permisos es la
		// que es verdad a medias.
		nombre: "agentes-todos-los-permisos",
		hacer: func(tx *sql.Tx) (int64, error) {
			res, err := tx.Exec(`UPDATE agentes SET ambitos=? WHERE ambitos<>?`,
				string(AmbitoCompleto()), string(AmbitoCompleto()))
			if err != nil {
				return 0, err
			}
			n, _ := res.RowsAffected()
			return n, nil
		},
	},
	{
		// Las operaciones que ya escribió un agente llevaban un lamport sacado
		// del contador DEL AGENTE, no del servidor, y por eso no salían hacia el
		// aparato: la cadena de salida es una sola secuencia y las suyas estaban
		// en otra. El arreglo está en agente.emitir(), pero solo vale para lo
		// que se escriba a partir de ahora; lo que ya estaba escrito se quedaría
		// fuera para siempre, que es justo el dato que el dueño creía guardado.
		//
		// Se les da un número nuevo POR ENCIMA del tope de la cadena, en su
		// orden de siempre. Así entran, y además quedan por encima de la marca
		// de agua del aparato, con lo que en la siguiente sincronización le
		// llegan. Que es lo que tenía que haber pasado el día que se escribieron.
		//
		// NO SE TOCA EL author_id: es el registro de autoría y de ahí saca
		// Auditoria() de quién fue cada apunte. Tampoco el creador de la entidad,
		// así que no cambian ni las claves de la API ni de quién es cada cosa.
		//
		// Se renumeran UNA A UNA y no con un «+tope» de golpe porque con dos
		// agentes un desplazamiento igual para todos les daría el mismo número a
		// dos operaciones distintas, y entonces la cadena dejaría de ser
		// estrictamente creciente.
		nombre: "ops-de-agente-a-la-cadena-del-servidor",
		hacer: func(tx *sql.Tx) (int64, error) {
			// El tope de la cadena de salida tal como está hoy.
			var tope sql.NullInt64
			if err := tx.QueryRow(`SELECT MAX(lamport) FROM ops WHERE author_kind<>?`,
				int(opfmt.AuthorDevice)).Scan(&tope); err != nil {
				return 0, err
			}
			// Las de agente que están POR DEBAJO del tope son las que no pueden
			// estar donde están. Se cogen en su orden original.
			filas, err := tx.Query(`SELECT author_id,lamport FROM ops
				WHERE author_kind=? AND lamport<=? ORDER BY author_id,lamport`,
				int(opfmt.AuthorAgent), tope.Int64)
			if err != nil {
				return 0, err
			}
			type clave struct{ autor, lam int64 }
			var mover []clave
			for filas.Next() {
				var c clave
				if err := filas.Scan(&c.autor, &c.lam); err != nil {
					filas.Close()
					return 0, err
				}
				mover = append(mover, c)
			}
			filas.Close()
			if err := filas.Err(); err != nil {
				return 0, err
			}
			if len(mover) == 0 {
				return 0, nil
			}
			siguiente := tope.Int64
			for _, c := range mover {
				siguiente++
				if _, err := tx.Exec(`UPDATE ops SET lamport=? WHERE author_id=? AND lamport=?`,
					siguiente, c.autor, c.lam); err != nil {
					return 0, err
				}
			}
			// Y el contador del servidor tiene que quedar por encima de lo que
			// se acaba de meter, o la siguiente operación de la consola
			// reutilizaría un número que ya está en la cadena.
			var servidor sql.NullInt64
			if err := tx.QueryRow(`SELECT author_id FROM ops WHERE author_kind=? LIMIT 1`,
				int(opfmt.AuthorConsole)).Scan(&servidor); err != nil && err != sql.ErrNoRows {
				return 0, err
			}
			if servidor.Valid {
				if _, err := tx.Exec(`INSERT INTO counters (author_id,lamport) VALUES (?,?)
					ON CONFLICT(author_id) DO UPDATE SET lamport=max(lamport,excluded.lamport)`,
					servidor.Int64, siguiente); err != nil {
					return 0, err
				}
			}
			return int64(len(mover)), nil
		},
	},
	{
		// Los conflictos se apuntaban otra vez en cada sincronización. De cada grupo de
		// copias idénticas queda la primera, y reconocida si alguna lo estaba.
		nombre: "conflictos-repetidos",
		hacer: func(tx *sql.Tx) (int64, error) {
			const grupo = `entity_creator,entity_seq,field_id,loser_author,loser_value,winner_value`
			if _, err := tx.Exec(`UPDATE conflicts SET acknowledged=1 WHERE id IN
				(SELECT MIN(id) FROM conflicts GROUP BY ` + grupo + ` HAVING MAX(acknowledged)=1)`); err != nil {
				return 0, err
			}
			res, err := tx.Exec(`DELETE FROM conflicts WHERE id NOT IN
				(SELECT MIN(id) FROM conflicts GROUP BY ` + grupo + `)`)
			if err != nil {
				return 0, err
			}
			n, _ := res.RowsAffected()
			return n, nil
		},
	},
	{
		// Las sesiones se guardaban con su token tal cual. Las que haya siguen abiertas, por su
		// huella. Las ya cambiadas se distinguen en que llevan la fecha en que se abrieron.
		nombre: "sesiones-en-huella",
		hacer: func(tx *sql.Tx) (int64, error) {
			filas, err := tx.Query(`SELECT token,expires_at FROM sessions WHERE abierta_en=0`)
			if err != nil {
				return 0, err
			}
			type vieja struct {
				token []byte
				hasta int64
			}
			var vs []vieja
			for filas.Next() {
				var v vieja
				if err := filas.Scan(&v.token, &v.hasta); err != nil {
					filas.Close()
					return 0, err
				}
				vs = append(vs, v)
			}
			filas.Close()
			if err := filas.Err(); err != nil {
				return 0, err
			}
			const duraban = 30 * 24 * 60 * 60
			for _, v := range vs {
				if _, err := tx.Exec(`UPDATE sessions SET token=?, abierta_en=?, vista_en=? WHERE token=?`,
					huellaDe(v.token), v.hasta-duraban, v.hasta-duraban, v.token); err != nil {
					return 0, err
				}
			}
			return int64(len(vs)), nil
		},
	},
}

// darPasos corre los que falten. Devuelve lo que ha hecho, para decirlo en voz
// alta igual que los cambios de forma: un dato que cambia solo tiene que
// aparecer en el registro.
func darPasos(h *sql.DB) ([]cambio, error) {
	var cambios []cambio
	for _, p := range pasos {
		var hecho string
		err := h.QueryRow(`SELECT v FROM meta WHERE k=?`, "paso:"+p.nombre).Scan(&hecho)
		if err == nil {
			continue // ya está dado
		}
		if err != sql.ErrNoRows {
			return nil, err
		}

		tx, err := h.Begin()
		if err != nil {
			return nil, err
		}
		n, err := p.hacer(tx)
		if err != nil {
			tx.Rollback()
			return nil, fmt.Errorf("paso %q: %w", p.nombre, err)
		}
		// El apunte va DENTRO de la misma transacción: si se apuntara aparte,
		// un corte entre las dos cosas dejaría el paso dado y sin apuntar, o
		// apuntado y sin dar.
		if _, err := tx.Exec(`INSERT INTO meta (k,v) VALUES (?,?)`, "paso:"+p.nombre, "dado"); err != nil {
			tx.Rollback()
			return nil, fmt.Errorf("apuntando el paso %q: %w", p.nombre, err)
		}
		if err := tx.Commit(); err != nil {
			return nil, err
		}
		if n > 0 {
			fila := "filas"
			if n == 1 {
				fila = "fila"
			}
			cambios = append(cambios, cambio{tabla: p.nombre,
				detalle: fmt.Sprintf("%d %s al día", n, fila)})
		}
	}
	return cambios, nil
}
