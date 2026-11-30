package store

import (
	"database/sql"
	"fmt"
	"sort"
	"strings"
)

// --- Alinear la base con lo declarado -----------------------------------------
//
// Esto arregla un fallo que ya se nos escapó a producción y que volvería a
// escaparse: «CREATE TABLE IF NOT EXISTS» no toca una tabla que ya existe. Si
// se añade una columna a la declaración, las bases NUEVAS la tienen y las VIEJAS
// no, y nadie se entera hasta que alguien abre la página que la lee y le sale un
// error de SQL en la cara.
//
// Fue literalmente eso: los ámbitos de agente añadieron la columna «ambitos» a
// la declaración de la tabla «agentes», la Pi tenía la tabla creada de antes, y
// /ajustes empezó a contestar «no such column: ambitos».
//
// La forma declarada NO SE PARSEA. Montar un parseador de SQL para esto es
// garantizarse un segundo fallo del mismo tipo el día que una declaración lleve
// un CHECK con una coma dentro. En vez de eso se crea el esquema declarado en
// una base EN MEMORIA y se le pregunta a SQLite qué significa: la misma SQLite
// que va a ejecutar las consultas, así que su opinión es la única que cuenta.
//
// Lo que hace y lo que NO hace:
//
//   · Añade las columnas declaradas que falten, con su tipo y su valor por
//     defecto. Es lo que resuelve el caso real.
//   · NO borra las columnas que sobran. Una columna de más no rompe nada, y
//     borrarla sí podría: si la base es de una versión más nueva que el binario
//     —un despliegue a medias, una vuelta atrás— tirar datos sería el daño de
//     verdad. Se avisa y se sigue.
//   · NO transforma datos. Renombrar una columna o cambiar qué significa un
//     valor no es forma, es contenido, y eso necesita un paso numerado escrito
//     a mano. El día que haga falta, aquí es donde se engancha.
//   · NO adivina. Una columna NOT NULL sin valor por defecto no se puede añadir
//     a una tabla con filas, y SQLite tiene razón en no dejarlo: no existe el
//     dato que habría que poner. Se dice qué columna y se para, que es mejor
//     que arrancar a medias.

type cambio struct{ tabla, columna, detalle string }

func (c cambio) String() string {
	if c.columna == "" {
		return c.tabla + ": " + c.detalle
	}
	return c.tabla + "." + c.columna + ": " + c.detalle
}

type columna struct {
	nombre    string
	tipo      string
	noNula    bool
	porDefect sql.NullString
	clave     bool
}

// declaracion reconstruye el trozo de SQL que define la columna, para el ALTER.
func (c columna) declaracion() string {
	s := `"` + c.nombre + `" ` + c.tipo
	if c.noNula {
		s += " NOT NULL"
	}
	if c.porDefect.Valid {
		s += " DEFAULT " + c.porDefect.String
	}
	return s
}

// alinear compara la forma real con la declarada y añade lo que falte.
// Devuelve lo que ha cambiado, para que quien arranca lo pueda decir en voz
// alta: un cambio de esquema en marcha es exactamente lo que tiene que salir en
// el registro.
func alinear(h *sql.DB, esquemas []string) ([]cambio, error) {
	// La forma declarada, según SQLite y no según nosotros.
	patron, err := sql.Open("sqlite", ":memory:")
	if err != nil {
		return nil, err
	}
	defer patron.Close()
	for _, s := range esquemas {
		if _, err := patron.Exec(s); err != nil {
			// Si la declaración no se puede ni crear en vacío, el error no es de
			// la base de la Pi: es nuestro, y se ve en la primera prueba.
			return nil, fmt.Errorf("la declaración del esquema no es válida: %w", err)
		}
	}

	tablas, err := nombresDeTabla(patron)
	if err != nil {
		return nil, err
	}

	var cambios []cambio
	var faltanDuras []string
	for _, t := range tablas {
		quiere, err := columnasDe(patron, t)
		if err != nil {
			return nil, err
		}
		tiene, err := columnasDe(h, t)
		if err != nil {
			return nil, err
		}
		if len(tiene) == 0 {
			// Acaba de crearla el CREATE TABLE IF NOT EXISTS: ya está bien.
			continue
		}
		hay := map[string]columna{}
		for _, c := range tiene {
			hay[c.nombre] = c
		}
		for _, c := range quiere {
			vieja, estaba := hay[c.nombre]
			if !estaba {
				if c.clave {
					// Una clave primaria no se añade con ALTER. Si falta, la
					// tabla no es una versión vieja de esta: es otra tabla.
					faltanDuras = append(faltanDuras,
						t+"."+c.nombre+" (es clave primaria y no se puede añadir)")
					continue
				}
				if c.noNula && !c.porDefect.Valid {
					faltanDuras = append(faltanDuras,
						t+"."+c.nombre+" (es NOT NULL y no tiene valor por defecto, "+
							"así que no hay dato que poner en las filas que ya existen)")
					continue
				}
				if _, err := h.Exec(`ALTER TABLE "` + t + `" ADD COLUMN ` + c.declaracion()); err != nil {
					return nil, fmt.Errorf("añadiendo %s.%s: %w", t, c.nombre, err)
				}
				cambios = append(cambios, cambio{t, c.nombre, "columna añadida"})
				continue
			}
			if !mismoTipo(vieja.tipo, c.tipo) {
				cambios = append(cambios, cambio{t, c.nombre,
					"el tipo declarado es " + c.tipo + " y en la base es " + vieja.tipo +
						"; SQLite no lo impone, así que se deja"})
			}
			delete(hay, c.nombre)
		}
		sobran := make([]string, 0, len(hay))
		for n := range hay {
			sobran = append(sobran, n)
		}
		sort.Strings(sobran)
		for _, n := range sobran {
			cambios = append(cambios, cambio{t, n,
				"está en la base y no en la declaración; no se borra"})
		}
	}

	if faltanDuras != nil {
		sort.Strings(faltanDuras)
		return cambios, fmt.Errorf("al almacén le faltan columnas que no se pueden "+
			"añadir sin decidir qué dato llevan: %s. Hace falta un paso de migración "+
			"escrito a mano", strings.Join(faltanDuras, "; "))
	}
	return cambios, nil
}

func nombresDeTabla(h *sql.DB) ([]string, error) {
	rows, err := h.Query(
		`SELECT name FROM sqlite_master WHERE type='table' AND name NOT LIKE 'sqlite_%' ORDER BY name`)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []string
	for rows.Next() {
		var n string
		if err := rows.Scan(&n); err != nil {
			return nil, err
		}
		out = append(out, n)
	}
	return out, rows.Err()
}

// columnasDe pregunta a SQLite. Si la tabla no existe devuelve la lista vacía
// sin error, que es la respuesta honesta: no es un fallo preguntar.
func columnasDe(h *sql.DB, tabla string) ([]columna, error) {
	rows, err := h.Query(`SELECT name,type,"notnull",dflt_value,pk FROM pragma_table_info(?)`, tabla)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []columna
	for rows.Next() {
		var c columna
		var noNula, pk int
		if err := rows.Scan(&c.nombre, &c.tipo, &noNula, &c.porDefect, &pk); err != nil {
			return nil, err
		}
		c.noNula, c.clave = noNula != 0, pk != 0
		out = append(out, c)
	}
	return out, rows.Err()
}

// mismoTipo compara como compara SQLite: sin distinguir mayúsculas y sin
// espacios de sobra. No se intenta ir más allá, porque en SQLite el tipo de una
// columna es una sugerencia y no una regla.
func mismoTipo(a, b string) bool {
	return strings.EqualFold(strings.TrimSpace(a), strings.TrimSpace(b))
}
