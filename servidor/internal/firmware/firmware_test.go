package firmware_test

import (
	"bytes"
	"crypto/sha256"
	"encoding/binary"
	"net/http"
	"net/http/httptest"
	"path/filepath"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/api"
	"github.com/aitorTD/nitr0S/servidor/internal/firmware"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

var esquema = merge.MapSchema{firmware.Tipo: merge.OwnerServer}

func imagen(version string, fecha uint32) []byte {
	b := make([]byte, 5000)
	b[0], b[12], b[23] = 0xE9, 9, 1
	binary.LittleEndian.PutUint32(b[32:], 0xABCD5432)
	copy(b[48:], version)
	copy(b[80:], "nitr0s")
	binary.LittleEndian.PutUint32(b[288:], 0x3053726E)
	binary.LittleEndian.PutUint32(b[292:], fecha)
	return sellar(b)
}

func sellar(b []byte) []byte {
	s := sha256.Sum256(b)
	return append(b, s[:]...)
}

func TestSoloPasaUnNitr0sEntero(t *testing.T) {
	im, err := firmware.Leer(imagen("0.2.0+abc", 1700000000))
	if err != nil || im.Version != "0.2.0+abc" || im.Fecha.Unix() != 1700000000 || im.Tamano != 5032 {
		t.Fatalf("%+v %v", im, err)
	}
	for nombre, tocar := range map[string]func([]byte) []byte{
		"vacío":       func(b []byte) []byte { return nil },
		"cortado":     func(b []byte) []byte { return b[:len(b)-1] },
		"un bit":      func(b []byte) []byte { b[4000] ^= 1; return b },
		"otro chip":   func(b []byte) []byte { b[12] = 0; return sellar(b[:5000]) },
		"otro":        func(b []byte) []byte { copy(b[80:], "ensayo"); return sellar(b[:5000]) },
		"sin marca":   func(b []byte) []byte { b[288] = 0; return sellar(b[:5000]) },
		"sin versión": func(b []byte) []byte { b[48] = 0; return sellar(b[:5000]) },
		"enorme":      func(b []byte) []byte { return make([]byte, firmware.MaxImagen+1) },
	} {
		if _, err := firmware.Leer(tocar(imagen("0.2.0", 1700000000))); err == nil {
			t.Errorf("%s: lo da por bueno", nombre)
		}
	}
}

func TestSePublicaSeSustituyeYSeBajaPorTrozos(t *testing.T) {
	db, err := store.Open(filepath.Join(t.TempDir(), "f.db"))
	if err != nil {
		t.Fatal(err)
	}
	defer db.Close()
	pub := func(b []byte) firmware.Imagen {
		t.Helper()
		im, err := firmware.Publicar(db, esquema, 1, b)
		if err != nil {
			t.Fatal(err)
		}
		return im
	}
	vieja := pub(imagen("0.2.0", 1700000000))
	antes, _ := db.Ops()
	pub(imagen("0.2.0", 1700000000))
	if ops, _ := db.Ops(); len(ops) != len(antes) {
		t.Error("publicar lo mismo escribe otra vez")
	}
	b := imagen("0.9.27+abc", 1700000100)
	nueva := pub(b)
	if _, err := firmware.Publicar(db, esquema, 1, imagen("0.2.0", 1700000000)); err == nil {
		t.Error("deja publicar una más vieja, que el aparato no vería")
	}

	ops, _ := db.Ops()
	set := merge.New(esquema)
	set.ApplyAll(ops)
	n := 0
	for _, e := range set.Entities() {
		n++
		h, _ := e.Field(firmware.CampoHash)
		v, _ := e.Field(firmware.CampoVersion)
		f, _ := e.Field(firmware.CampoFecha)
		s, _ := e.Field(firmware.CampoTamano)
		c, _ := e.Field(firmware.CampoNotas)
		if string(h) != nueva.Hash || string(v) != "0.9.27+abc" || string(c) != "· Tema nuevo: Menhir." || binary.BigEndian.Uint64(f) != 1700000100 ||
			int(binary.BigEndian.Uint32(s)) != len(b) {
			t.Errorf("el anuncio dice %s %s %x %x %s", h, v, f, s, c)
		}
	}
	if n != 1 {
		t.Errorf("hay %d anuncios", n)
	}
	if ops[len(ops)-1].FieldID != firmware.CampoHash {
		t.Error("el hash no es lo último que se escribe")
	}
	if _, _, hay := db.Bajar(vieja.Hash); hay {
		t.Error("se queda la anterior")
	}

	mux := api.New(db, api.Config{ServerID: 1, DatasetID: 2001, Schema: esquema}).Routes()
	r := httptest.NewRequest("GET", "/v1/content/"+nueva.Hash, nil)
	r.Header.Set("Range", "bytes=1000-")
	w := httptest.NewRecorder()
	mux.ServeHTTP(w, r)
	if w.Code != http.StatusPartialContent || !bytes.Equal(w.Body.Bytes(), b[1000:]) {
		t.Errorf("a medias da %d y %d bytes", w.Code, w.Body.Len())
	}
}
