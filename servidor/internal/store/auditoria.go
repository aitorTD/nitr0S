package store

import (
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

// --- Auditoría de los escritores de fuera -------------------------------------
//
// El brief pide que el contrato de la API de integración tenga «sus ámbitos y
// su auditoría». El DATO ya estaba: toda operación lleva autor, reloj lógico y
// hora de pared, y cada agente tiene identificador propio, así que se puede
// saber qué escribió. Lo que faltaba era poder MIRARLO: un registro que solo
// se puede leer a mano con SQL no es una auditoría, es una esperanza.
//
// Y se junta con el registro de conflictos a propósito. Saber qué escribió un
// agente sirve a medias si no se sabe qué fue de ello: en la lista de la
// compra manda el aparato, así que una parte de lo que escriba puede haber
// perdido. Enseñar lo escrito sin decir que perdió sería enseñar media verdad.

// Apunte es una operación de un agente, ya legible.
type Apunte struct {
	Agente   string
	AuthorID uint64
	Cuando   time.Time
	Accion   string // creó, cambió el texto, marcó, desmarcó, borró
	Clave    string // la entidad, «creador-número»
	Tipo     uint16 // de entidad
	Campo    uint16
	Creo     bool
	Valor    string // lo que escribió, cuando se puede enseñar
	Perdio   bool   // lo pisó otro y está en el registro de conflictos
	GanoOtro string // con qué se quedó el sistema, si perdió
	Borrado  bool   // el agente que lo escribió ya no está dado de alta
}

// Los de noticias, bancos y recordatorios se repiten aquí: esos paquetes usan este, así que
// no se pueden importar.
const (
	tipoRecordatorio = 12
	tipoNota         = notas.Tipo
	tipoBanco        = 20
	tipoNoticias     = 50
	tipoHorario      = 70
	tipoCalendario   = 80
)

// Auditoria devuelve lo último que han escrito los agentes, lo más nuevo
// primero. Si authorID es 0, son todos.
func (d *DB) Auditoria(authorID uint64, limite int) ([]Apunte, error) {
	if limite <= 0 {
		limite = 100
	}
	nombres := map[uint64]string{}
	ags, err := d.Agentes()
	if err != nil {
		return nil, err
	}
	for _, a := range ags {
		nombres[a.AuthorID] = a.Nombre
	}
	// Antes aquí se volvía con las manos vacías si no había ningún agente dado
	// de alta. Era un atajo que se volvió falso en cuanto se pudo BORRAR uno:
	// sus operaciones siguen en el registro —son hechos— y devolver «nada» las
	// escondería justo cuando más falta hace verlas.

	q := `SELECT author_id,lamport,wall_clock,kind,entity_creator,entity_seq,field_id,value,entity_type
	      FROM ops WHERE author_kind=?`
	args := []any{int(opfmt.AuthorAgent)}
	if authorID != 0 {
		q += ` AND author_id=?`
		args = append(args, authorID)
	}
	q += ` ORDER BY wall_clock DESC, lamport DESC LIMIT ?`
	args = append(args, limite)

	rows, err := d.sql.Query(q, args...)
	if err != nil {
		return nil, err
	}
	defer rows.Close()

	var out []Apunte
	for rows.Next() {
		var (
			autor, lam, creador, seq uint64
			wall                     int64
			kind, field, tipo        int
			valor                    []byte
		)
		if err := rows.Scan(&autor, &lam, &wall, &kind, &creador, &seq, &field, &valor, &tipo); err != nil {
			return nil, err
		}
		nombre, dadoDeAlta := nombres[autor]
		ap := Apunte{
			// Un nombre en blanco no se lee como «no se sabe»: se lee como un
			// fallo. Si el agente ya no está, se dice.
			Agente: nombre, Borrado: !dadoDeAlta, AuthorID: autor,
			Cuando: time.Unix(wall, 0),
			Clave:  claveDe(creador, seq),
			Tipo:   uint16(tipo), Campo: uint16(field), Creo: opfmt.OpKind(kind) == opfmt.OpCreate,
			Accion: accionDe(opfmt.OpKind(kind), uint16(tipo), uint16(field), valor),
		}
		// Solo lo que se lee: el campo 1 de un banco y de las noticias es un hash, y el
		// horario y el calendario van en binario.
		if opfmt.OpKind(kind) == opfmt.OpSetField &&
			(tipo == tipoBanco && field == 2 || tipo != tipoBanco && tipo != tipoNoticias && tipo != tipoHorario && tipo != tipoCalendario && field == 1) {
			ap.Valor = string(valor)
		}
		if uint16(tipo) == tipoNota && field == 2 {
			ap.Valor = "" // cuándo se tocó: va en binario y no dice nada
		}
		ap.Perdio, ap.GanoOtro = d.perdio(creador, seq, uint16(field), autor, valor)
		if uint16(tipo) == tipoNota { // con el título basta
			ap.Valor, ap.GanoOtro = notas.Titulo(ap.Valor), notas.Titulo(ap.GanoOtro)
		}
		out = append(out, ap)
	}
	return out, rows.Err()
}

// perdio busca en el registro de conflictos si ESTA escritura es la que
// perdió. Se compara por entidad, campo, autor y valor: el mismo agente puede
// haber escrito el mismo campo varias veces y solo una de ellas haber perdido.
func (d *DB) perdio(creador, seq uint64, field uint16, autor uint64, valor []byte) (bool, string) {
	var ganador []byte
	err := d.sql.QueryRow(
		`SELECT winner_value FROM conflicts c
		 WHERE entity_creator=? AND entity_seq=? AND field_id=? AND loser_author=? AND loser_value=?
		 AND `+fueChoque+` ORDER BY id DESC LIMIT 1`,
		creador, seq, field, autor, valor).Scan(&ganador)
	if err != nil {
		return false, ""
	}
	return true, string(ganador)
}

func claveDe(creador, seq uint64) string {
	return itoa(creador) + "-" + itoa(seq)
}

func itoa(v uint64) string {
	if v == 0 {
		return "0"
	}
	var b [20]byte
	i := len(b)
	for v > 0 {
		i--
		b[i] = byte('0' + v%10)
		v /= 10
	}
	return string(b[i:])
}

// accionDe traduce una operación a lo que una persona diría que pasó. El
// registro guarda números; una pantalla de auditoría que enseñe «kind=2
// field=2 value=01» no la lee nadie, y lo que no se lee no se revisa.
func accionDe(kind opfmt.OpKind, tipo, field uint16, valor []byte) string {
	cosa := "el artículo"
	switch tipo {
	case tipoNoticias:
		return "cambió las noticias"
	case tipoHorario:
		if field == 1 {
			return "cambió el horario de la semana"
		}
		return "cambió el horario de algún día"
	case tipoCalendario:
		return "cambió el calendario"
	case tipoRecordatorio:
		cosa = "el recordatorio"
	case tipoNota:
		cosa = "la nota"
	case tipoBanco:
		cosa = "el banco"
	}
	switch {
	case kind == opfmt.OpCreate:
		return "creó " + cosa
	case kind == opfmt.OpDelete:
		return "borró " + cosa
	case tipo == tipoBanco:
		return "publicó el banco"
	case tipo == tipoNota:
		return "cambió la nota"
	case field == 1:
		return "cambió el texto"
	case field == 2 && len(valor) > 0 && valor[0] == 1:
		return "lo marcó como completado"
	case field == 2:
		return "lo desmarcó"
	case field == 3:
		return "lo movió de lista"
	case field == 4 && len(valor) == 0:
		return "eliminó la hora"
	case field == 4:
		return "le puso hora"
	case field == 5 && len(valor) > 0 && valor[0] != 0:
		return "hizo que se repitiera"
	case field == 5:
		return "hizo que no se repitiera"
	}
	return "cambió algo"
}
