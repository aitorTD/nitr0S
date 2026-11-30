package store

import (
	"database/sql"
	"fmt"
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
