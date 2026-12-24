package libros

import (
	"archive/zip"
	"bytes"
	"encoding/hex"
	"path/filepath"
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
	return Nuevo(db, merge.MapSchema{Tipo: merge.OwnerShared}, 1, nil), db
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
	ls, _ := s.Lista()
	if len(ls) != 2 || ls[0] != nota || ls[1] != moby {
		t.Fatalf("lista: %+v", ls)
	}

	// El aparato dice cuáles tiene.
	h, _ := hex.DecodeString(moby.Hash)
	id, _, _ := s.leer()
	if _, err := db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: 7, AuthorKind: opfmt.AuthorDevice,
		Lamport: 99, EntityType: Tipo, Entity: id, FieldID: CampoTiene, FieldVersion: 1, Value: h[:8]}}); err != nil {
		t.Fatal(err)
	}
	if ls, _ = s.Lista(); ls[0].EnSitio || !ls[1].EnSitio {
		t.Fatalf("en su sitio: %+v", ls)
	}

	if _, ok, err := s.Quitar(moby.Hash); !ok || err != nil {
		t.Fatal(ok, err)
	}
	if _, _, hay := db.Bajar(moby.Hash); hay {
		t.Fatal("los bytes se quedan")
	}
	if ls, _ = s.Lista(); len(ls) != 1 || ls[0].Hash != nota.Hash {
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

// El valor más largo posible cabe en una operación, y se corta entre caracteres.
func TestLibrosCabenTodos(t *testing.T) {
	s, _ := nuevo(t)
	for i := 0; i < Max; i++ {
		l, err := s.Anadir("x.epub", epub(t, strings.Repeat("ñ", 40+i), strings.Repeat("é", 60)))
		if err != nil || len(l.Titulo) != 62 || len(l.Autor) != 46 {
			t.Fatalf("%d: %+v %v", i, l, err)
		}
	}
	if _, err := s.Anadir("x.txt", []byte("uno más")); err == nil {
		t.Fatal("cabe uno de más")
	}
	ls, err := s.Lista()
	if n := len(aBytes(ls)); err != nil || len(ls) != Max || n > opfmt.MaxValueLen {
		t.Fatalf("%d libros, %d bytes, %v", len(ls), n, err)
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
