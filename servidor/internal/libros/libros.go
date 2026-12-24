// Package libros lleva los libros que se suben al panel hasta la tarjeta del aparato.
//
// Los bytes van al almacén de contenido y se bajan por su hash, como un banco. En el registro
// va una sola entidad con dos campos, cada uno con un único escritor: la LISTA de los que
// tiene que haber, que la pone la Pi, y los que TIENE, que los dice el aparato. Con una lista
// y no una entidad por libro, quitar uno no deja nada detrás.
//
// Lo que se quita aquí se borra de la tarjeta, pero solo lo que se mandó desde aquí: los que
// haya puesto otro no son nuestros. Esos solo se enseñan: el aparato dice en otra entidad, la
// ESTANTERÍA, todos los que tiene, vengan de donde vengan, y por dónde va cada uno.
package libros

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"fmt"
	"path"
	"strings"
	"sync"
	"time"
	"unicode"
	"unicode/utf8"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// Los mismos números que firmware/nucleo/almacen.c.
const (
	Tipo       uint16 = 90
	CampoLista uint16 = 1
	CampoTiene uint16 = 2 // los 8 primeros bytes de cada hash; solo lo escribe el aparato

	TipoEstante  uint16 = 91
	CampoEstante uint16 = 1
)

const (
	clase = "libro"

	// Max es lo que cabe en un valor del registro, con títulos y autores enteros.
	Max       = 24
	MaxBytes  = 30 << 20
	maxTitulo = 63 // bytes: n0_libro_t, en firmware/nucleo/app.h
	maxAutor  = 47

	version = 1
)

// Error es algo que tiene que arreglar quien sube el libro, dicho para él.
type Error string

func (e Error) Error() string { return string(e) }

type Libro struct {
	Hash    string
	Titulo  string
	Autor   string
	Tamano  int
	EPUB    bool
	EnSitio bool // el aparato ya lo tiene
	Contado bool // y ha dicho cuánto se lleva leído
	Leido   int  // de 0 a 100
}

// Ajeno es uno que está en la tarjeta y no en la lista: lo ha puesto otro, o SeBorra porque
// se acaba de quitar de aquí.
type Ajeno struct {
	Titulo, Autor string
	Leido         int
	SeBorra       bool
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

var cerrojo sync.Mutex

// Lista son los que se han subido aquí, y ajenos los demás que hay en la tarjeta.
func (s *Servicio) Lista() (ls []Libro, ajenos []Ajeno, err error) {
	_, ls, estante, err := s.leer()
	for _, e := range estante {
		mio := false
		for i := range ls {
			if e.hash != "" && strings.HasPrefix(ls[i].Hash, e.hash) {
				ls[i].Contado, ls[i].Leido, mio = true, e.Leido, true
			}
		}
		if !mio {
			e.SeBorra = e.hash != ""
			ajenos = append(ajenos, e.Ajeno)
		}
	}
	return ls, ajenos, err
}

// Anadir guarda un libro y lo pone el primero de la lista. Uno que ya está no se repite.
func (s *Servicio) Anadir(fichero string, datos []byte) (Libro, error) {
	l, datos, err := mirar(fichero, datos)
	if err != nil {
		return l, err
	}
	cerrojo.Lock()
	defer cerrojo.Unlock()
	id, ls, _, err := s.leer()
	if err != nil {
		return l, err
	}
	if l.Hash, err = s.db.Publicar(clase, l.Titulo, datos, s.serverID); err != nil {
		return l, err
	}
	for _, hay := range ls {
		if hay.Hash == l.Hash {
			return hay, Error("ya estaba")
		}
	}
	if len(ls) >= Max {
		_ = s.db.BorrarContenido(clase, l.Hash)
		return l, Error(fmt.Sprintf("no caben más de %d; quita antes alguno", Max))
	}
	return l, s.escribir(id, append([]Libro{l}, ls...))
}

// Quitar lo borra de aquí y, al sincronizar, de la tarjeta.
func (s *Servicio) Quitar(hash string) (Libro, bool, error) {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	id, ls, _, err := s.leer()
	if err != nil {
		return Libro{}, false, err
	}
	for i, l := range ls {
		if l.Hash != hash {
			continue
		}
		if err := s.escribir(id, append(ls[:i:i], ls[i+1:]...)); err != nil {
			return l, true, err
		}
		return l, true, s.db.BorrarContenido(clase, hash)
	}
	return Libro{}, false, nil
}

func (s *Servicio) leer() (id opfmt.EntityID, ls []Libro, estante []enEstante, err error) {
	ops, err := s.db.Ops()
	if err != nil {
		return id, nil, nil, err
	}
	set := merge.New(s.esquema)
	set.ApplyAll(ops)
	for _, e := range set.Entities() {
		if e.Type == TipoEstante {
			v, _ := e.Field(CampoEstante)
			estante = deEstante(v)
		}
		if e.Type != Tipo || e.Deleted() || id.CreatorSeq != 0 {
			continue
		}
		id = e.ID
		v, _ := e.Field(CampoLista)
		ls = deBytes(v)
		tiene, _ := e.Field(CampoTiene)
		for i := range ls {
			for t := tiene; len(t) >= 8; t = t[8:] {
				ls[i].EnSitio = ls[i].EnSitio || strings.HasPrefix(ls[i].Hash, hex.EncodeToString(t[:8]))
			}
		}
	}
	return id, ls, estante, nil
}

func (s *Servicio) escribir(id opfmt.EntityID, ls []Libro) error {
	var ops []opfmt.Op
	pon := func(kind opfmt.OpKind, campo uint16, valor []byte) error {
		lam, err := s.db.NextLamport(s.serverID)
		if err != nil {
			return err
		}
		op := opfmt.Op{
			Schema: opfmt.SchemaVersion, Kind: kind, AuthorID: s.serverID, AuthorKind: opfmt.AuthorConsole,
			Lamport: lam, WallClock: s.ahora().Unix(), EntityType: Tipo, Entity: id, FieldID: campo, Value: valor,
		}
		if kind == opfmt.OpSetField {
			if op.FieldVersion, err = s.db.NextFieldVersion(id, campo); err != nil {
				return err
			}
		}
		ops = append(ops, op)
		return nil
	}
	if id.CreatorSeq == 0 {
		var err error
		id.CreatorID = s.serverID
		if id.CreatorSeq, err = s.db.NextCreatorSeq(s.serverID); err != nil {
			return err
		}
		if err := pon(opfmt.OpCreate, 0, nil); err != nil {
			return err
		}
	}
	if err := pon(opfmt.OpSetField, CampoLista, aBytes(ls)); err != nil {
		return err
	}
	_, err := s.db.PutOps(ops)
	return err
}

// --- La lista, en bytes ---------------------------------------------------------------
//
// La versión, y por cada libro: 1 si es EPUB o 2 si es texto, el tamaño en cuatro bytes, el
// hash en 32, y el título y el autor, cada uno con su largo delante en un byte. La lee
// n0_almacen_libro_pi, en firmware/nucleo/almacen.c.

func aBytes(ls []Libro) []byte {
	b := []byte{version}
	for _, l := range ls {
		h, _ := hex.DecodeString(l.Hash)
		clase := byte(2)
		if l.EPUB {
			clase = 1
		}
		b = append(b, clase)
		b = binary.BigEndian.AppendUint32(b, uint32(l.Tamano))
		b = append(b, h...)
		for _, t := range []string{l.Titulo, l.Autor} {
			b = append(append(b, byte(len(t))), t...)
		}
	}
	return b
}

func deBytes(b []byte) (out []Libro) {
	if len(b) == 0 || b[0] != version {
		return nil
	}
	r := bytes.NewBuffer(b[1:])
	for r.Len() >= 37 {
		cab := r.Next(37)
		l := Libro{EPUB: cab[0] == 1, Tamano: int(binary.BigEndian.Uint32(cab[1:])), Hash: hex.EncodeToString(cab[5:])}
		for _, t := range []*string{&l.Titulo, &l.Autor} {
			n, _ := r.ReadByte()
			*t = string(r.Next(int(n)))
		}
		out = append(out, l)
	}
	return out
}

type enEstante struct {
	Ajeno
	hash string // el principio, o vacío si no se mandó desde aquí
}

// deEstante lee lo que escribe librospi_contar, en el firmware: la versión, y por cada libro su
// porcentaje, los cuatro primeros bytes del hash o ceros, y el título y el autor como arriba.
func deEstante(b []byte) (out []enEstante) {
	if len(b) == 0 || b[0] != version {
		return nil
	}
	r := bytes.NewBuffer(b[1:])
	for r.Len() >= 7 {
		cab := r.Next(5)
		e := enEstante{Ajeno: Ajeno{Leido: min(int(cab[0]), 100)}}
		if binary.BigEndian.Uint32(cab[1:]) != 0 {
			e.hash = hex.EncodeToString(cab[1:])
		}
		for _, t := range []*string{&e.Titulo, &e.Autor} {
			n, _ := r.ReadByte()
			*t = strings.ToValidUTF8(string(r.Next(int(n))), "")
		}
		out = append(out, e)
	}
	return out
}

// --- Lo que llega ------------------------------------------------------------------------

// mirar comprueba que el aparato lo va a poder abrir, y saca su título y su autor.
func mirar(fichero string, datos []byte) (Libro, []byte, error) {
	fichero = path.Base(strings.ReplaceAll(fichero, `\`, "/"))
	ext := strings.ToLower(path.Ext(fichero))
	l := Libro{EPUB: ext == ".epub"}
	switch {
	case ext != ".epub" && ext != ".txt":
		return l, nil, Error("tiene que ser un .epub o un .txt")
	case len(datos) == 0:
		return l, nil, Error("está vacío")
	case len(datos) > MaxBytes:
		return l, nil, Error(fmt.Sprintf("pesa más de %d MB", MaxBytes>>20))
	}
	var err error
	if l.EPUB {
		l.Titulo, l.Autor, err = fichaEPUB(datos)
	} else {
		datos, err = texto(datos)
	}
	if err != nil {
		return l, nil, err
	}
	if l.Titulo = limpio(l.Titulo, maxTitulo); l.Titulo == "" {
		l.Titulo = limpio(strings.ReplaceAll(fichero[:len(fichero)-len(ext)], "_", " "), maxTitulo)
	}
	if l.Titulo == "" {
		l.Titulo = "Sin título"
	}
	l.Autor, l.Tamano = limpio(l.Autor, maxAutor), len(datos)
	return l, datos, nil
}

// limpio lo deja en un renglón y lo corta en lo que le cabe al aparato, entre caracteres.
func limpio(s string, max int) string {
	s = strings.ToValidUTF8(s, "")
	s = strings.Join(strings.FieldsFunc(s, func(r rune) bool { return unicode.IsSpace(r) || unicode.IsControl(r) }), " ")
	if len(s) <= max {
		return s
	}
	for max > 0 && !utf8.RuneStart(s[max]) {
		max--
	}
	return strings.TrimSpace(s[:max])
}

// Lo que Windows-1252 pone entre 0x80 y 0x9F; lo demás es igual que en Unicode.
var ventanas = []rune("€\u0081‚ƒ„…†‡ˆ‰Š‹Œ\u008dŽ\u008f\u0090‘’“”•–—˜™š›œ\u009džŸ")

// texto lo deja en UTF-8, que es lo que entiende el aparato.
func texto(b []byte) ([]byte, error) {
	b = bytes.TrimPrefix(b, []byte("\xEF\xBB\xBF"))
	if bytes.IndexByte(b, 0) >= 0 {
		return nil, Error("no es texto, o está en UTF-16; guárdalo en UTF-8")
	}
	if len(bytes.TrimSpace(b)) == 0 {
		return nil, Error("está vacío")
	}
	if utf8.Valid(b) {
		return b, nil
	}
	out := make([]rune, len(b))
	for i, c := range b {
		if out[i] = rune(c); c >= 0x80 && c < 0xA0 {
			out[i] = ventanas[c-0x80]
		}
	}
	return []byte(string(out)), nil
}
