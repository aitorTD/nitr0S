package agente

import (
	"encoding/binary"
	"strconv"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/repetir"
)

// --- Qué sabe escribir un agente ----------------------------------------------
//
// Una sola descripción por tipo de entidad, y todas las rutas salen de aquí.
// La alternativa era un manejador copiado por cada app, y con tres apps ya se
// ve cómo acaba eso: la validación de una se arregla y la de la otra no.
//
// Lo que NO se generaliza es la propiedad. Quién gana un conflicto lo decide
// la tabla del brief, no este fichero: aquí solo se dice qué campos existen y
// cómo se escriben.

type campo struct {
	id     uint16
	nombre string           // como viaja en el JSON
	leer   func([]byte) any // del registro al JSON
	meter  func(any) ([]byte, error)
}

type recurso struct {
	tipo   uint16
	ruta   string // el trozo de URL: «items», «recordatorios»
	uno    string // cómo se llama uno, para los mensajes
	ella   bool   // «una nota», y no «un nota»
	campos []campo
}

// un, ningun y borrado ponen el artículo que le toca.
func (r recurso) un() string {
	if r.ella {
		return "una " + r.uno
	}
	return "un " + r.uno
}

func (r recurso) ningun() string {
	if r.ella {
		return "ninguna " + r.uno
	}
	return "ningún " + r.uno
}

func (r recurso) borrado() string {
	if r.ella {
		return "esa " + r.uno + " está borrada; crea otra en vez de resucitarla"
	}
	return "ese " + r.uno + " está borrado; crea otro en vez de resucitarlo"
}

// texto es el campo que casi todo tiene: lo que la cosa dice que es.
//
// El tope no es una manía: el valor viaja dentro de una operación y el aparato
// la recibe en un buffer de tamaño fijo. Vive aquí, en la definición del
// campo, y no en el manejador de una app: así vale para todas, que es justo lo
// que se perdió la primera vez que esto se escribió app por app.
func campoTexto(id uint16) campo { return campoTextoDe(id, MaxTexto) }

func campoTextoDe(id uint16, tope int) campo {
	return campo{id: id, nombre: "texto",
		leer: func(b []byte) any { return string(b) },
		meter: func(v any) ([]byte, error) {
			s, err := comoTexto(v)
			if err != nil {
				return nil, err
			}
			if len(s) > tope {
				return nil, errCampo(strconv.Itoa(len(s)) + " bytes, y el tope son " +
					strconv.Itoa(tope))
			}
			return []byte(s), nil
		}}
}

// hecho es un byte y no un texto: lo escribe el aparato, que no tiene por qué
// cargar con un parseador para decir que sí.
func campoHecho(id uint16) campo {
	return campo{id: id, nombre: "hecho",
		leer: func(b []byte) any { return len(b) > 0 && b[0] == 1 },
		meter: func(v any) ([]byte, error) {
			b, ok := v.(bool)
			if !ok {
				return nil, errCampo("«hecho» es verdadero o falso")
			}
			if b {
				return []byte{1}, nil
			}
			return []byte{0}, nil
		}}
}

// cuando es una hora, en segundos desde la época y en ocho bytes.
//
// Entero y no texto a propósito: el documento del planificador fija que la
// aritmética con fechas sea entera para que el C del aparato y el Go del
// servidor den el MISMO resultado. Un «2026-12-24T09:00» obliga a los dos a
// parsear, y dos parseadores distintos acaban discrepando en el borde.
func campoCuando(id uint16) campo {
	return campo{id: id, nombre: "cuando",
		leer: func(b []byte) any {
			if len(b) != 8 {
				return nil
			}
			return time.Unix(int64(binary.BigEndian.Uint64(b)), 0).UTC().Format(time.RFC3339)
		},
		meter: func(v any) ([]byte, error) {
			s, err := comoTexto(v)
			if err != nil {
				return nil, err
			}
			if s == "" {
				return nil, nil // sin hora: se quita
			}
			t, err := time.Parse(time.RFC3339, s)
			if err != nil {
				return nil, errCampo("«cuando» es una hora en RFC 3339, como 2026-12-24T09:00:00Z")
			}
			var b [8]byte
			binary.BigEndian.PutUint64(b[:], uint64(t.Unix()))
			return b[:], nil
		}}
}

// repetir es cada cuánto vuelve a tocar un recordatorio. Al completarlo no se queda hecho:
// su hora pasa a la siguiente vez.
func campoRepetir(id uint16) campo {
	return campo{id: id, nombre: "repetir",
		leer: func(b []byte) any { m, _ := repetir.De(b); return m.Clave() },
		meter: func(v any) ([]byte, error) {
			s, err := comoTexto(v)
			if err != nil {
				return nil, err
			}
			m, ok := repetir.Leer(s)
			if !ok {
				return nil, errCampo("es «diario», «semanal», «mensual» o vacío")
			}
			// El día del mes lo pone quien lo guarda, que sabe la hora.
			return repetir.Valor(m, time.Time{}), nil
		}}
}

// lista es a qué lista pertenece un artículo. Texto porque todavía no existe
// la entidad «lista»: hoy un artículo lleva el nombre escrito.
func campoLista(id uint16) campo {
	return campo{id: id, nombre: "lista",
		leer: func(b []byte) any { return string(b) },
		meter: func(v any) ([]byte, error) {
			s, err := comoTexto(v)
			return []byte(s), err
		}}
}

// tocada es cuándo se escribió una nota por última vez. Se lee, pero no se manda: la pone el
// servidor al guardar.
func campoTocada(id uint16) campo {
	c := campoCuando(id)
	c.nombre = "tocada"
	c.meter = func(any) ([]byte, error) { return nil, errCampo("la pone el servidor al guardar") }
	return c
}

// Los recursos de v1. Los números de tipo salen de la tabla de propiedad del
// estado del brief y no se eligen aquí.
var recursos = []recurso{
	{
		tipo: TipoItem, ruta: "items", uno: "artículo",
		campos: []campo{campoTexto(1), campoHecho(2), campoLista(3)},
	},
	{
		// Recordatorios: compartidos y gana el aparato, igual que la compra.
		// Son objetivo de v1 desde la primera línea del brief, y hasta ahora
		// la portada del móvil decía literalmente que no existían.
		tipo: TipoRecordatorio, ruta: "recordatorios", uno: "recordatorio",
		campos: []campo{campoTexto(1), campoHecho(2), campoCuando(4), campoRepetir(repetir.Campo)},
	},
	{
		// Notas: el primer renglón es el título. Compartidas y gana el aparato, igual que
		// la compra.
		tipo: notas.Tipo, ruta: "notas", uno: "nota", ella: true,
		campos: []campo{campoTextoDe(notas.CampoTexto, notas.Max), campoTocada(notas.CampoTocada)},
	},
}

func recursoDe(ruta string) (recurso, bool) {
	for _, r := range recursos {
		if r.ruta == ruta {
			return r, true
		}
	}
	return recurso{}, false
}

func (r recurso) campo(nombre string) (campo, bool) {
	for _, c := range r.campos {
		if c.nombre == nombre {
			return c, true
		}
	}
	return campo{}, false
}

type errorCampo string

func (e errorCampo) Error() string { return string(e) }
func errCampo(s string) error      { return errorCampo(s) }

func comoTexto(v any) (string, error) {
	switch t := v.(type) {
	case string:
		return t, nil
	case nil:
		return "", nil
	case float64:
		// Un número donde se espera texto se acepta y se escribe como tal: un
		// recordatorio que diga «2» es raro, pero rechazarlo sería peor que
		// guardarlo.
		return strconv.FormatFloat(t, 'f', -1, 64), nil
	}
	return "", errCampo("se esperaba texto")
}
