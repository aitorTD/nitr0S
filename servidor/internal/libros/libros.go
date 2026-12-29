// Package libros lleva los libros que se suben al panel hasta la tarjeta del aparato.
//
// Los bytes van al almacén de contenido y se bajan por su hash, como un banco. Y la LISTA de los
// que tiene que haber, también: en el registro solo va una entidad con el hash de la lista. Así
// caben cientos sin que el registro crezca, y quitar uno no deja nada detrás.
//
// Lo que se quita aquí se borra de la tarjeta, pero solo lo que se mandó desde aquí: los que
// haya puesto otro no son nuestros. Esos solo se enseñan: el aparato dice en otra entidad, la
// ESTANTERÍA, todos los que tiene, vengan de donde vengan, y por dónde va cada uno.
package libros

import (
	"bytes"
	"encoding/binary"
	"encoding/hex"
	"errors"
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
	Tipo          uint16 = 90
	campoLista    uint16 = 1 // hasta la 0.9.24, la lista entera. El 2 era lo que había en la tarjeta
	CampoCatalogo uint16 = 3

	TipoEstante    uint16 = 91
	CampoEstante   uint16 = 1 // y los siguientes, uno por página
	paginasEstante        = 4
)

const (
	clase      = "libro"
	claseLista = "libros"

	// Max cabe en lo que el aparato lee de una vez (LISTA_MAX, en librospi.c) con los títulos y
	// los autores enteros.
	Max       = 300
	MaxBytes  = 30 << 20
	MaxTotal  = int64(4) << 30 // entre todos: la Pi también vive en una SD
	maxTitulo = 63             // bytes: n0_libro_t, en firmware/nucleo/app.h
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
	EnSitio bool // ya está en la tarjeta
	Leido   int  // de 0 a 100
}

// Ajeno es uno que está en la tarjeta y no se ha subido aquí.
type Ajeno struct {
	Titulo, Autor string
	Leido         int
}

type Estanteria struct {
	Libros   []Libro // los que se han subido aquí
	Ajenos   []Ajeno
	SeBorran int // los que se han quitado de aquí y siguen en la tarjeta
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

// Lista es lo que hay y lo que tiene que haber en la tarjeta.
func (s *Servicio) Lista() (Estanteria, error) {
	_, ls, estante, err := s.leer()
	out := Estanteria{Libros: ls}
	cual := map[string]int{}
	for i, l := range ls {
		cual[l.Hash[:8]] = i
	}
	for _, e := range estante {
		if e.hash == "" {
			out.Ajenos = append(out.Ajenos, e.Ajeno)
		} else if i, mio := cual[e.hash]; mio {
			ls[i].EnSitio, ls[i].Leido = true, e.Leido
		} else {
			out.SeBorran++
		}
	}
	return out, err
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
	total := int64(len(datos))
	for _, hay := range ls {
		total += int64(hay.Tamano)
	}
	if len(ls) >= Max || total > MaxTotal {
		_ = s.db.BorrarContenido(clase, l.Hash)
		if total > MaxTotal {
			return l, Error(fmt.Sprintf("no cabe: entre todos superan los %d GB", MaxTotal>>30))
		}
		return l, Error(fmt.Sprintf("supera el máximo de %d libros; elimina antes alguno", Max))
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
		for p := uint16(0); e.Type == TipoEstante && p < paginasEstante; p++ {
			v, _ := e.Field(CampoEstante + p)
			estante = append(estante, deEstante(v)...)
		}
		if e.Type != Tipo || e.Deleted() || id.CreatorSeq != 0 {
			continue
		}
		id = e.ID
		v, _ := e.Field(campoLista)
		if h, ok := e.Field(CampoCatalogo); ok {
			if v, _, ok = s.db.Bajar(hex.EncodeToString(h)); !ok {
				return id, nil, nil, errors.New("falta la lista de libros")
			}
		}
		ls = deBytes(v)
	}
	return id, ls, estante, nil
}

// Mudar pasa a su sitio la lista que dejó una versión anterior.
func (s *Servicio) Mudar() error {
	cerrojo.Lock()
	defer cerrojo.Unlock()
	ops, err := s.db.Ops()
	if err != nil {
		return err
	}
	set := merge.New(s.esquema)
	set.ApplyAll(ops)
	for _, e := range set.Entities() {
		if _, ya := e.Field(CampoCatalogo); e.Type != Tipo || e.Deleted() || ya {
			continue
		}
		v, _ := e.Field(campoLista)
		return s.escribir(e.ID, deBytes(v))
	}
	return nil
}

func (s *Servicio) escribir(id opfmt.EntityID, ls []Libro) error {
	lista, err := s.db.Publicar(claseLista, "Libros", aBytes(ls), s.serverID)
	if err != nil {
		return err
	}
	catalogo, _ := hex.DecodeString(lista)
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
	if err := pon(opfmt.OpSetField, CampoCatalogo, catalogo); err != nil {
		return err
	}
	if _, err = s.db.PutOps(ops); err != nil {
		return err
	}
	// Las de hace poco se quedan: el aparato puede estar a media sincronización con la anterior.
	return s.db.PodarContenido(claseLista, lista, s.ahora().Add(-time.Hour))
}

// --- La lista, en bytes ---------------------------------------------------------------
//
// La versión, y por cada libro: 1 si es EPUB o 2 si es texto, el tamaño en cuatro bytes, el
// hash en 32, y el título y el autor, cada uno con su largo delante en un byte. La lee
// n0_libro_pi_leer, en firmware/nucleo/almacen.c.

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
// porcentaje, los cuatro primeros bytes del hash o ceros, y el título y el autor como arriba;
// vacíos si se mandó desde aquí.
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
		return l, nil, Error("debe ser EPUB o TXT")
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
