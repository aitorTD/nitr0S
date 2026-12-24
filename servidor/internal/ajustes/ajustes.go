// Package ajustes es lo que se cambia en el aparato y también en la consola: el tema, qué
// aplicaciones están puestas y cuándo se sincroniza solo (sinc.go).
//
// CÓMO SE GUARDA. Cada ajuste es una entidad del registro con un octeto, y su identificador
// se sabe de antemano (Creador y un número): la escribe primero quien antes la cambie, sin
// esperar a que el otro la haya creado, y poner una app aquí no pisa la que se quita allí a
// la vez. Si los dos cambian la misma sin verse, gana el aparato, que es lo que se lleva en
// la mano. Lo que nadie ha tocado no está en el registro: vale lo de fábrica.
//
// QUÉ HAY PARA ELEGIR no se escribe aquí: lo dice el propio firmware en catalogo.json, y las
// capturas salen de su simulador. Lo hace herramientas/catalogo.py.
package ajustes

import (
	"embed"
	"encoding/json"
	"fmt"
	"slices"
	"sync"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Los mismos números que firmware/nucleo/almacen.{c,h}.
const (
	Tipo       uint16 = 30
	CampoValor uint16 = 1

	idTema uint64 = 1
	idApp  uint64 = 100 // más su número en el registro de apps
)

// App es una de las que se ponen y se quitan, con su ficha.
type App struct {
	Numero    int    `json:"numero"`
	ID        string `json:"id"`
	Nombre    string `json:"nombre"`
	DeFabrica bool   `json:"de_fabrica"`
	Categoria string `json:"categoria"`
	Subtitulo string `json:"subtitulo"`
	Texto     string `json:"texto"`
	Novedades string `json:"novedades"`
	Version   string `json:"version"`
	Datos     string `json:"datos"`
}

//go:embed catalogo.json
var catalogo []byte

// Capturas: «app-tema.png», y el inicio como «inicio-tema.png».
//
//go:embed capturas/*.png
var Capturas embed.FS

// nuevos son los temas que el panel ya sabe vestir y el firmware todavía no. Van detrás de los
// suyos, con el número que tendrán. Si se elige uno, el aparato no conoce ese número y sigue con
// el que lleva. El día que catalogo.json lo traiga, de aquí no hay que quitar nada.
var nuevos = []string{"Abisal", "Vinilo", "Alhambra", "Menhir"}

// Temas, por su número, y Apps, en el orden del firmware. EnElAparato son cuántos de esos temas
// tiene ya el firmware.
var Temas, EnElAparato, Apps = func() ([]string, int, []App) {
	var c struct {
		Temas []string
		Apps  []App
	}
	if err := json.Unmarshal(catalogo, &c); err != nil {
		panic("catalogo.json: " + err.Error())
	}
	n := len(c.Temas)
	for _, t := range nuevos {
		if !slices.Contains(c.Temas, t) {
			c.Temas = append(c.Temas, t)
		}
	}
	return c.Temas, n, c.Apps
}()

// Buscar la app que se llama así.
func Buscar(id string) (App, bool) {
	for _, a := range Apps {
		if a.ID == id {
			return a, true
		}
	}
	return App{}, false
}

func entidad(cual uint64) opfmt.EntityID {
	return opfmt.EntityID{CreatorID: store.CreadorAjustes, CreatorSeq: cual}
}

func valor(set *merge.Set, cual uint64) (int, bool) {
	e, ok := set.Entity(entidad(cual))
	if !ok || e.Type != Tipo || e.Deleted() {
		return 0, false
	}
	v, ok := e.Field(CampoValor)
	if !ok || len(v) != 1 {
		return 0, false
	}
	return int(v[0]), true
}

// Tema es el que hay puesto. Uno que esta Pi no conozca es el de fábrica.
func Tema(set *merge.Set) int {
	if v, ok := valor(set, idTema); ok && v < len(Temas) {
		return v
	}
	return 0
}

// Puesta dice si esa app está en el inicio del aparato.
func Puesta(set *merge.Set, a App) bool {
	if v, ok := valor(set, idApp+uint64(a.Numero)); ok {
		return v != 0
	}
	return a.DeFabrica
}

// EntidadTema y EntidadApp son para saber si al aparato le ha llegado ya. Falso si nadie la ha
// cambiado nunca.
func EntidadTema(set *merge.Set) (*merge.Entity, bool) { return set.Entity(entidad(idTema)) }
func EntidadApp(set *merge.Set, a App) (*merge.Entity, bool) {
	return set.Entity(entidad(idApp + uint64(a.Numero)))
}

type Servicio struct {
	mu       sync.Mutex
	db       *store.DB
	esquema  merge.Schema
	serverID uint64
	ahora    func() time.Time
}

func Nuevo(db *store.DB, esquema merge.Schema, serverID uint64, ahora func() time.Time) *Servicio {
	return &Servicio{db: db, esquema: esquema, serverID: serverID, ahora: ahora}
}

// Tema es el que hay puesto, sin leer el registro entero: lo pide cada página.
func (s *Servicio) Tema() int {
	set, err := s.uno(idTema)
	if err != nil {
		return 0
	}
	return Tema(set)
}

func (s *Servicio) uno(cual uint64) (*merge.Set, error) {
	ops, err := s.db.OpsDe(entidad(cual))
	if err != nil {
		return nil, err
	}
	set := merge.New(s.esquema)
	set.ApplyAll(ops)
	return set, nil
}

func (s *Servicio) PonerTema(n int) error {
	if n < 0 || n >= len(Temas) {
		return fmt.Errorf("no hay ningún tema con el número %d", n)
	}
	return s.poner(idTema, byte(n), -1)
}

func (s *Servicio) PonerApp(a App, puesta bool) error {
	v, fabrica := byte(0), 0
	if puesta {
		v = 1
	}
	if a.DeFabrica {
		fabrica = 1
	}
	return s.poner(idApp+uint64(a.Numero), v, fabrica)
}

// poner escribe el valor si no lo tenía ya. `fabrica` es lo que vale sin que nadie lo haya
// escrito, o -1 si aun así hay que escribirlo: el tema puede ser otro en un aparato que no
// ha sincronizado desde que esto existe.
func (s *Servicio) poner(cual uint64, v byte, fabrica int) error {
	s.mu.Lock()
	defer s.mu.Unlock()
	set, err := s.uno(cual)
	if err != nil {
		return err
	}
	id := entidad(cual)
	if hay, ok := valor(set, cual); ok && hay == int(v) || !ok && fabrica == int(v) {
		return nil
	}
	op := opfmt.Op{Schema: opfmt.SchemaVersion, AuthorID: s.serverID, AuthorKind: opfmt.AuthorConsole,
		WallClock: s.ahora().Unix(), EntityType: Tipo, Entity: id}
	var ops []opfmt.Op
	if e, ok := set.Entity(id); !ok || e.CreateOp == nil {
		op.Kind = opfmt.OpCreate
		if op.Lamport, err = s.db.NextLamport(s.serverID); err != nil {
			return err
		}
		ops = append(ops, op)
	}
	op.Kind, op.FieldID, op.Value = opfmt.OpSetField, CampoValor, []byte{v}
	if op.Lamport, err = s.db.NextLamport(s.serverID); err != nil {
		return err
	}
	if op.FieldVersion, err = s.db.NextFieldVersion(id, CampoValor); err != nil {
		return err
	}
	_, err = s.db.PutOps(append(ops, op))
	return err
}
