package libros

import (
	"archive/zip"
	"bytes"
	"encoding/hex"
	"path/filepath"
	"slices"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func epub(t *testing.T, titulo, autor string, mas ...string) []byte {
	t.Helper()
	var b bytes.Buffer
	z := zip.NewWriter(&b)
	pon := func(n, s string) {
		w, err := z.Create(n)
		if err != nil {
			t.Fatal(err)
		}
		_, _ = w.Write([]byte(s))
	}
	pon("META-INF/container.xml", `<?xml version="1.0"?><container xmlns="urn:oasis:names:tc:opendocument:xmlns:container"><rootfiles><rootfile full-path="OEBPS/x.opf"/></rootfiles></container>`)
	pon("OEBPS/x.opf", `<?xml version="1.0" encoding="utf-8"?><package xmlns="http://www.idpf.org/2007/opf"><metadata xmlns:dc="http://purl.org/dc/elements/1.1/"><dc:title>`+titulo+`</dc:title><dc:creator>`+autor+`</dc:creator></metadata></package>`)
	for _, m := range mas {
		pon(m, "x")
	}
	if err := z.Close(); err != nil {
		t.Fatal(err)
	}
	return b.Bytes()
}

func nuevo(t *testing.T) (*Servicio, *store.DB) {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "x.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	return Nuevo(db, merge.MapSchema{Tipo: merge.OwnerShared, TipoEstante: merge.OwnerDevice}, 1, nil), db
}

// dice es lo que cuenta el aparato de su tarjeta, en una de sus páginas.
func dice(t *testing.T, db *store.DB, pagina uint16, version uint64, libros ...[]byte) {
	t.Helper()
	id := opfmt.EntityID{CreatorID: 0x03000000, CreatorSeq: 1000}
	if _, err := db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: 7, AuthorKind: opfmt.AuthorDevice,
		Lamport: version*10 + uint64(pagina), EntityType: TipoEstante, Entity: id, FieldID: CampoEstante + pagina, FieldVersion: version, Value: append([]byte{1}, bytes.Join(libros, nil)...)}}); err != nil {
		t.Fatal(err)
	}
}

func contado(pct byte, hash, titulo, autor string) []byte {
	h := make([]byte, 4)
	if hash != "" {
		h, _ = hex.DecodeString(hash[:8])
	}
	b := append([]byte{pct}, h...)
	b = append(append(b, byte(len(titulo))), titulo...)
	return append(append(b, byte(len(autor))), autor...)
}

func (s *Servicio) lista(t *testing.T) Estanteria {
	t.Helper()
	e, err := s.Lista()
	if err != nil {
		t.Fatal(err)
	}
	return e
}

func TestLibrosIdaYVuelta(t *testing.T) {
	s, db := nuevo(t)
	moby, err := s.Anadir("lo que sea.epub", epub(t, " Moby\n Dick ", "Herman Melville"))
	if err != nil || moby.Titulo != "Moby Dick" || moby.Autor != "Herman Melville" || !moby.EPUB {
		t.Fatalf("%+v %v", moby, err)
	}
	nota, err := s.Anadir(`C:\mis libros\El_niño.TXT`, []byte("Era una vez"))
	if err != nil || nota.Titulo != "El niño" || nota.EPUB {
		t.Fatalf("%+v %v", nota, err)
	}
	if _, err := s.Anadir("otro.epub", epub(t, " Moby\n Dick ", "Herman Melville")); err != Error("ya estaba") {
		t.Fatalf("repetido: %v", err)
	}
	ls := s.lista(t).Libros
	if len(ls) != 2 || ls[0] != nota || ls[1] != moby {
		t.Fatalf("lista: %+v", ls)
	}

	// El aparato dice cuáles tiene.
	dice(t, db, 0, 1, contado(0, moby.Hash, "", ""))
	if ls = s.lista(t).Libros; ls[0].EnSitio || !ls[1].EnSitio {
		t.Fatalf("en su sitio: %+v", ls)
	}

	if _, ok, err := s.Quitar(moby.Hash); !ok || err != nil {
		t.Fatal(ok, err)
	}
	if _, _, hay := db.Bajar(moby.Hash); hay {
		t.Fatal("los bytes se quedan")
	}
	if ls = s.lista(t).Libros; len(ls) != 1 || ls[0].Hash != nota.Hash {
		t.Fatalf("queda %+v", ls)
	}
	if _, ok, _ := s.Quitar(moby.Hash); ok {
		t.Fatal("se quita dos veces")
	}
}

func TestLibrosQueNoValen(t *testing.T) {
	s, _ := nuevo(t)
	for nombre, b := range map[string][]byte{
		"a.pdf": []byte("%PDF"), "b.epub": []byte("no es un zip"), "c.txt": nil, "d.txt": []byte("a\x00b"), "e.txt": []byte(" \n"),
		"f.epub": epub(t, "x", "y", "META-INF/rights.xml"), "sin": []byte("x"),
	} {
		if _, err := s.Anadir(nombre, b); err == nil {
			t.Errorf("%s tenía que dar error", nombre)
		} else if _, mio := err.(Error); !mio {
			t.Errorf("%s: %v", nombre, err)
		}
	}
	// Un texto de Windows sale con sus tildes.
	l, err := s.Anadir("viejo.txt", []byte("Ni\xf1o \x93hola\x94"))
	if b, _, _ := s.db.Bajar(l.Hash); err != nil || string(b) != "Niño “hola”" {
		t.Errorf("%q %v", b, err)
	}
}

// Caben todos, con los títulos cortados entre caracteres, en lo que el aparato lee de una vez;
// y por el registro no pasa más que el hash.
func TestLibrosCabenTodos(t *testing.T) {
	s, db := nuevo(t)
	for i := 0; i < Max; i++ {
		l, err := s.Anadir("x.epub", epub(t, strings.Repeat("ñ", 40+i), strings.Repeat("é", 60)))
		if err != nil || len(l.Titulo) != 62 || len(l.Autor) != 46 {
			t.Fatalf("%d: %+v %v", i, l, err)
		}
	}
	if _, err := s.Anadir("x.txt", []byte("uno más")); err == nil {
		t.Fatal("cabe uno de más")
	}
	ls := s.lista(t).Libros
	if n := len(aBytes(ls)); len(ls) != Max || n > 64<<10 {
		t.Fatalf("%d libros, %d bytes", len(ls), n)
	}
	ops, _ := db.Ops()
	for _, o := range ops {
		if len(o.Value) > 32 {
			t.Fatalf("una operación de %d bytes", len(o.Value))
		}
	}
}

// La lista que dejó la 0.9.24, entera en el registro, se pasa a su sitio una sola vez.
func TestLibrosDeAntes(t *testing.T) {
	s, db := nuevo(t)
	if err := s.Mudar(); err != nil {
		t.Fatal(err)
	}
	if ops, _ := db.Ops(); len(ops) != 0 {
		t.Fatal("sin nada que mudar escribe algo")
	}
	viejo := Libro{Hash: strings.Repeat("a1", 32), Titulo: "Añil", Tamano: 3}
	id := opfmt.EntityID{CreatorID: 1, CreatorSeq: 5}
	uno, _ := db.NextLamport(1)
	dos, _ := db.NextLamport(1)
	op := opfmt.Op{Schema: opfmt.SchemaVersion, Kind: opfmt.OpCreate, AuthorID: 1, AuthorKind: opfmt.AuthorConsole, Lamport: uno, EntityType: Tipo, Entity: id}
	pon := op
	pon.Kind, pon.Lamport, pon.FieldID, pon.FieldVersion, pon.Value = opfmt.OpSetField, dos, campoLista, 1, aBytes([]Libro{viejo})
	if _, err := db.PutOps([]opfmt.Op{op, pon}); err != nil {
		t.Fatal(err)
	}
	for i := 0; i < 2; i++ {
		if err := s.Mudar(); err != nil {
			t.Fatal(err)
		}
		ops, _ := db.Ops()
		if ls := s.lista(t).Libros; len(ls) != 1 || ls[0] != viejo || len(ops) != 3 || ops[2].FieldID != CampoCatalogo {
			t.Fatalf("%d operaciones, %+v", len(ops), ls)
		}
	}
}

// El mismo ejemplo que test_libros_de_la_pi, en firmware/pruebas/test_nucleo.c.
func TestLibrosEnBytes(t *testing.T) {
	b := aBytes([]Libro{{Hash: strings.Repeat("a1", 32), Titulo: "Añil", Autor: "Yo", Tamano: 70000, EPUB: true},
		{Hash: strings.Repeat("0f", 32), Titulo: "T", Tamano: 3}})
	quiero := "0101" + "00011170" + strings.Repeat("a1", 32) + "0541c3b1696c" + "02596f" +
		"02" + "00000003" + strings.Repeat("0f", 32) + "0154" + "00"
	if hex.EncodeToString(b) != quiero {
		t.Fatalf("%x", b)
	}
}

// Lo que dice el aparato de su tarjeta: por dónde va cada uno, y los que no se subieron aquí.
func TestLosQueYaEstabanEnLaTarjeta(t *testing.T) {
	s, db := nuevo(t)
	moby, err := s.Anadir("x.epub", epub(t, "Moby Dick", "Herman Melville"))
	if err != nil {
		t.Fatal(err)
	}
	dice(t, db, 0, 1, contado(43, moby.Hash, "", ""), contado(100, "", "Secretos y mentiras", ""), contado(5, "01020304", "Quitado", ""))
	dice(t, db, 3, 1, contado(0, "", "Cortado \xc3", "Quien sea"))
	e := s.lista(t)
	if len(e.Libros) != 1 || !e.Libros[0].EnSitio || e.Libros[0].Leido != 43 || e.SeBorran != 1 {
		t.Fatalf("%+v", e)
	}
	if quiero := []Ajeno{{Titulo: "Secretos y mentiras", Leido: 100}, {Titulo: "Cortado ", Autor: "Quien sea"}}; !slices.Equal(e.Ajenos, quiero) {
		t.Fatalf("%+v", e.Ajenos)
	}
	// Quitarlo de aquí no lo pierde de vista hasta que el aparato lo borra.
	if _, _, err := s.Quitar(moby.Hash); err != nil {
		t.Fatal(err)
	}
	if e = s.lista(t); len(e.Libros) != 0 || len(e.Ajenos) != 2 || e.SeBorran != 2 {
		t.Fatalf("%+v", e)
	}
	dice(t, db, 0, 2)
	dice(t, db, 3, 2)
	if e = s.lista(t); len(e.Ajenos) != 0 || e.SeBorran != 0 {
		t.Fatalf("vacía: %+v", e)
	}
	for _, b := range [][]byte{nil, {2, 1}, {1, 3}, {1, 3, 0, 0, 0, 0, 200, 'x'}} {
		deEstante(b) // cortado o de otra versión: que no reviente
	}
}
