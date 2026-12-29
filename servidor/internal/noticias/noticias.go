// Package noticias lleva las noticias del aparato: las guarda, las limpia y
// publica la EDICIÓN, que es el documento único con todas las que hay ahora.
//
// CÓMO LLEGAN AL APARATO. Como un banco de preguntas: los bytes van al almacén de
// contenido por su hash, y en el registro solo va el puntero, una entidad que se
// reutiliza. Así cien días de noticias son una entidad y no mil, y los textos no
// ocupan el registro del aparato, que es pequeño. Ver store/noticias.go.
//
// CÓMO VUELVE EL «LEÍDA». En la misma entidad, en otro campo que solo escribe el
// aparato: la lista de los id leídos. Cada campo tiene un único escritor, así que
// no hay conflicto posible, y una noticia nueva nace sin leer porque su id es nuevo.
package noticias

import (
	"bytes"
	"encoding/binary"
	"fmt"
	"regexp"
	"strings"
	"sync"
	"time"
	"unicode"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Los mismos números que firmware/nucleo/almacen.c.
const (
	Tipo        uint16 = 50
	CampoHash   uint16 = 1 // qué edición es la vigente
	CampoLeidas uint16 = 2 // id de las leídas, 4 bytes cada uno; solo lo escribe el aparato
)

// Los topes. Los pone el aparato: la app reserva sitio para MaxNoticias titulares y
// el buffer del contenido son 96 KB. Se rechaza aquí, diciendo qué hacer, en vez de
// publicar una edición que allí no se puede abrir.
const (
	MaxNoticias  = 40
	MaxTitular   = 160
	MaxFuente    = 40
	MaxContenido = 12000
	MaxEdicion   = 90000
)

const cabecera = "nitr0s-noticias 1\n"

// Error es un «no» con código, para que la API lo pueda contar tal cual.
type Error struct{ Codigo, Mensaje string }

func (e *Error) Error() string { return e.Mensaje }

// Entrada es lo que manda quien escribe.
type Entrada struct {
	Titular   string
	Contenido string
	Fuente    string
	Fecha     time.Time // cero: ahora
}

// Noticia es una de las que hay, con lo que ha dicho el aparato.
type Noticia struct {
	store.Noticia
	Leida bool
}

// Autor es quién firma la operación.
type Autor struct {
	ID   uint64
	Tipo opfmt.AuthorKind
}

type Servicio struct {
	db       *store.DB
	esquema  merge.Schema
	serverID uint64
	ahora    func() time.Time
}

func Nuevo(db *store.DB, esquema merge.Schema, serverID uint64, ahora func() time.Time) *Servicio {
	if ahora == nil {
		ahora = time.Now
	}
	if serverID == 0 {
		serverID = 1
	}
	return &Servicio{db: db, esquema: esquema, serverID: serverID, ahora: ahora}
}

// Uno para todos: la consola y la API tienen cada una su Servicio sobre la misma
// base, y leer-decidir-escribir no puede cruzarse entre las dos.
var cerrojo sync.Mutex

// Lista devuelve las que hay, en el orden de lectura.
func (s *Servicio) Lista() ([]Noticia, error) {
	filas, err := s.db.Noticias()
	if err != nil {
		return nil, err
	}
	e, hay, err := s.entidad()
	if err != nil {
		return nil, err
	}
	leidas := map[uint64]bool{}
	if hay {
		if v, ok := e.Field(CampoLeidas); ok {
			for ; len(v) >= 4; v = v[4:] {
				leidas[uint64(binary.BigEndian.Uint32(v))] = true
			}
		}
	}
	out := make([]Noticia, 0, len(filas))
	for _, f := range filas {
		out = append(out, Noticia{Noticia: f, Leida: leidas[f.ID]})
	}
	return out, nil
}

// Anadir pone noticias. EL TITULAR ES LA IDENTIDAD: mandar otra vez uno que ya está
// actualiza esa noticia y conserva su id, así que repetir una petición no duplica
// nada ni devuelve a «sin leer» lo ya leído. Con `reemplazar`, las que no vengan en
// la lista se borran.
func (s *Servicio) Anadir(a Autor, entradas []Entrada, reemplazar bool) ([]uint64, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	hay, err := s.db.Noticias()
	if err != nil {
		return nil, err
	}
	ids := map[string]uint64{}
	for _, n := range hay {
		ids[n.Titular] = n.ID
	}
	ahora := s.ahora()
	var poner []store.Noticia
	vistas := map[string]bool{}
	for i, en := range entradas {
		n, err := s.preparar(en)
		if err != nil {
			if e, ok := err.(*Error); ok && len(entradas) > 1 {
				return nil, &Error{e.Codigo, fmt.Sprintf("noticia %d de la lista: %s", i+1, e.Mensaje)}
			}
			return nil, err
		}
		if vistas[n.Titular] {
			return nil, &Error{"REPETIDA", "dos noticias de la lista llevan el mismo titular: «" + n.Titular + "»"}
		}
		vistas[n.Titular] = true
		n.ID, n.Autor, n.CreadoEn = ids[n.Titular], a.ID, ahora
		poner = append(poner, n)
	}
	var quitar []uint64
	if reemplazar {
		for _, n := range hay {
			if !vistas[n.Titular] {
				quitar = append(quitar, n.ID)
			}
		}
	}
	return s.cambiar(a, hay, poner, quitar)
}

// Cambio es una edición parcial: nil es «no lo toques».
type Cambio struct {
	Titular, Contenido, Fuente *string
	Fecha                      *time.Time
}

func (s *Servicio) Editar(a Autor, id uint64, c Cambio) error {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	hay, err := s.db.Noticias()
	if err != nil {
		return err
	}
	for _, v := range hay {
		if v.ID != id {
			continue
		}
		en := Entrada{v.Titular, v.Cuerpo, v.Fuente, v.Fecha}
		if c.Titular != nil {
			en.Titular = *c.Titular
		}
		if c.Contenido != nil {
			en.Contenido = *c.Contenido
		}
		if c.Fuente != nil {
			en.Fuente = *c.Fuente
		}
		if c.Fecha != nil {
			en.Fecha = *c.Fecha
		}
		n, err := s.preparar(en)
		if err != nil {
			return err
		}
		for _, otra := range hay {
			if otra.ID != id && otra.Titular == n.Titular {
				return &Error{"REPETIDA", "ya hay otra noticia con ese titular"}
			}
		}
		n.ID = id
		_, err = s.cambiar(a, hay, []store.Noticia{n}, nil)
		return err
	}
	return &Error{"NO-ESTA", "no hay ninguna noticia con esa clave"}
}

// Borrar quita las que cumplan `cual` y dice cuántas eran.
func (s *Servicio) Borrar(a Autor, cual func(Noticia) bool) (int, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	hay, err := s.Lista()
	if err != nil {
		return 0, err
	}
	var quitar []uint64
	filas := make([]store.Noticia, 0, len(hay))
	for _, n := range hay {
		filas = append(filas, n.Noticia)
		if cual(n) {
			quitar = append(quitar, n.ID)
		}
	}
	if len(quitar) == 0 {
		return 0, nil
	}
	_, err = s.cambiar(a, filas, nil, quitar)
	return len(quitar), err
}

// cambiar comprueba que lo que quedaría cabe en el aparato ANTES de tocar nada.
func (s *Servicio) cambiar(a Autor, hay, poner []store.Noticia, quitar []uint64) ([]uint64, error) {
	fuera := map[uint64]bool{}
	for _, id := range quitar {
		fuera[id] = true
	}
	for _, n := range poner {
		if n.ID != 0 {
			fuera[n.ID] = true
		}
	}
	futuro := append([]store.Noticia{}, poner...)
	for _, n := range hay {
		if !fuera[n.ID] {
			futuro = append(futuro, n)
		}
	}
	if len(poner) > 0 {
		const ayuda = "; borra antes las viejas, o manda la edición entera con PUT"
		if len(futuro) > MaxNoticias {
			return nil, &Error{"NO-CABE", fmt.Sprintf("quedarían %d noticias y el dispositivo admite %d%s",
				len(futuro), MaxNoticias, ayuda)}
		}
		if n := len(Componer(futuro)); n > MaxEdicion {
			return nil, &Error{"NO-CABE", fmt.Sprintf("entre todas ocuparían %d bytes y el dispositivo admite %d%s",
				n, MaxEdicion, ayuda)}
		}
	}
	ids, err := s.db.CambiarNoticias(poner, quitar)
	if err != nil {
		return nil, err
	}
	return ids, s.publicar(a)
}

// publicar deja el puntero en la edición que corresponde a lo que hay en la tabla.
func (s *Servicio) publicar(a Autor) error {
	filas, err := s.db.Noticias()
	if err != nil {
		return err
	}
	hash, err := s.db.Publicar("noticias", "Noticias", Componer(filas), a.ID)
	if err != nil {
		return err
	}
	e, hay, err := s.entidad()
	if err != nil {
		return err
	}
	id := opfmt.EntityID{CreatorID: s.serverID}
	if hay {
		id = e.ID
		if v, ok := e.Field(CampoHash); ok && string(v) == hash {
			return nil
		}
	} else {
		if id.CreatorSeq, err = s.db.NextCreatorSeq(s.serverID); err != nil {
			return err
		}
		if err := s.emitir(a, id, opfmt.OpCreate, nil); err != nil {
			return err
		}
	}
	if err := s.emitir(a, id, opfmt.OpSetField, []byte(hash)); err != nil {
		return err
	}
	return s.db.PodarContenido("noticias", hash, s.ahora().Add(-time.Hour))
}

func (s *Servicio) entidad() (merge.Entity, bool, error) {
	ops, err := s.db.Ops()
	if err != nil {
		return merge.Entity{}, false, err
	}
	set := merge.New(s.esquema)
	set.ApplyAll(ops)
	for _, e := range set.Entities() {
		if e.Type == Tipo && !e.Deleted() {
			return *e, true, nil
		}
	}
	return merge.Entity{}, false, nil
}

func (s *Servicio) emitir(a Autor, e opfmt.EntityID, kind opfmt.OpKind, valor []byte) error {
	lam, err := s.db.NextLamport(s.serverID)
	if err != nil {
		return err
	}
	op := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: kind, AuthorID: a.ID, AuthorKind: a.Tipo,
		Lamport: lam, WallClock: s.ahora().Unix(), EntityType: Tipo, Entity: e, Value: valor,
	}
	if kind == opfmt.OpSetField {
		op.FieldID = CampoHash
		if op.FieldVersion, err = s.db.NextFieldVersion(e, CampoHash); err != nil {
			return err
		}
	}
	_, err = s.db.PutOps([]opfmt.Op{op})
	return err
}

// --- El documento ---------------------------------------------------------------

// Componer escribe la edición. Por cada noticia, una línea con su id y tres largos
// en bytes, y detrás el titular, el detalle («El País · 22 dic») y el texto listo
// para leer. Con los largos por delante el aparato salta de una a otra sin mirar
// dentro, y ningún carácter de un texto puede descuadrar la lectura.
//
// El lector está en firmware/nucleo/edicion.c.
func Componer(filas []store.Noticia) []byte {
	var b bytes.Buffer
	b.WriteString(cabecera)
	for _, n := range filas {
		det := detalle(n)
		// 0x01 es la marca de título del compositor de páginas del aparato.
		texto := "\x01" + n.Titular + "\n" + det + "\n" + marcas(n.Cuerpo)
		fmt.Fprintf(&b, "%d %d %d %d\n%s%s%s\n", n.ID, len(n.Titular), len(det), len(texto),
			n.Titular, det, texto)
	}
	return b.Bytes()
}

var meses = [...]string{"ene", "feb", "mar", "abr", "may", "jun", "jul", "ago", "sep", "oct", "nov", "dic"}

func detalle(n store.Noticia) string {
	f := n.Fecha.Local()
	d := fmt.Sprintf("%d %s", f.Day(), meses[f.Month()-1])
	if n.Fuente != "" {
		return n.Fuente + " · " + d
	}
	return d
}

// marcas pone la marca de título donde el texto guardado lleva «# ».
func marcas(s string) string {
	ls := strings.Split(s, "\n")
	for i, l := range ls {
		if t, ok := strings.CutPrefix(l, "# "); ok {
			ls[i] = "\x01" + t
		}
	}
	return strings.Join(ls, "\n")
}

// --- Limpiar lo que llega ---------------------------------------------------------

func (s *Servicio) preparar(en Entrada) (store.Noticia, error) {
	n := store.Noticia{Fecha: en.Fecha}
	n.Titular = strings.TrimPrefix(strings.ReplaceAll(Limpiar(en.Titular), "\n", " "), "# ")
	n.Fuente = strings.ReplaceAll(Limpiar(en.Fuente), "\n", " ")
	n.Cuerpo = Limpiar(en.Contenido)
	if n.Fecha.IsZero() {
		n.Fecha = s.ahora()
	}
	switch {
	case n.Titular == "":
		return n, &Error{"SIN-TITULAR", "una noticia necesita «titular»"}
	case n.Cuerpo == "":
		return n, &Error{"SIN-CONTENIDO", "una noticia necesita «contenido»: es lo que se lee en el aparato"}
	case len(n.Titular) > MaxTitular:
		return n, demasiado("titular", len(n.Titular), MaxTitular)
	case len(n.Fuente) > MaxFuente:
		return n, demasiado("fuente", len(n.Fuente), MaxFuente)
	case len(n.Cuerpo) > MaxContenido:
		return n, demasiado("contenido", len(n.Cuerpo), MaxContenido)
	}
	return n, nil
}

func demasiado(campo string, n, tope int) error {
	return &Error{"DEMASIADO-LARGO", fmt.Sprintf("«%s» ocupa %d bytes y el tope son %d", campo, n, tope)}
}

var (
	enlace  = regexp.MustCompile(`!?\[([^\]\n]*)\]\([^)\n]*\)`)
	titulo  = regexp.MustCompile(`^#{1,6}\s+`)
	vineta  = regexp.MustCompile(`^[-*+]\s+`)
	raya    = regexp.MustCompile(`^([-*_]\s*){3,}$`)
	espacio = regexp.MustCompile(`[ \t]+`)
	enfasis = strings.NewReplacer("**", "", "__", "", "`", "")
)

// Limpiar deja texto corrido, un párrafo por línea. Un asistente escribe en
// Markdown sin que se lo pidan, y en el papel los asteriscos se ven. Los títulos se
// guardan como «# » para poder volver a editarlos.
func Limpiar(s string) string {
	s = strings.ReplaceAll(s, "\r\n", "\n")
	s = strings.Map(func(r rune) rune {
		switch {
		case r == '\n':
			return r
		case r == '\u00ad' || r == '\ufeff' || (r >= 0x200b && r <= 0x200f) || (r >= 0xfe00 && r <= 0xfe0f):
			return -1 // guiones blandos y caracteres sin ancho
		case unicode.IsSpace(r):
			return ' '
		case unicode.IsControl(r) || r >= 0x1f000 || (r >= 0x2600 && r <= 0x27bf):
			return -1 // controles, que aquí son marcas del compositor, y emojis
		}
		return r
	}, s)
	s = enfasis.Replace(enlace.ReplaceAllString(s, "$1"))
	var out []string
	for _, l := range strings.Split(s, "\n") {
		l = strings.TrimSpace(espacio.ReplaceAllString(l, " "))
		if l == "" || raya.MatchString(l) {
			continue
		}
		if titulo.MatchString(l) {
			l = "# " + titulo.ReplaceAllString(l, "")
		} else if vineta.MatchString(l) {
			l = "• " + vineta.ReplaceAllString(l, "")
		}
		out = append(out, l)
	}
	return strings.Join(out, "\n")
}
