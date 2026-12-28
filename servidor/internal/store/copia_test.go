package store_test

import (
	"bytes"
	"os"
	"path/filepath"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func falla(t *testing.T, err error) {
	t.Helper()
	if err != nil {
		t.Fatal(err)
	}
}

// Se restaura de verdad: la copia se abre como base y se sigue trabajando con ella.
func TestLaCopiaSeRestauraYNoLlevaSecretos(t *testing.T) {
	db := abrir(t)
	secreto := bytes.Repeat([]byte("S3CRETO!"), 4)
	falla(t, db.AddSecret(0xD0, secreto))
	falla(t, db.AddUser("quien-sea", "una contraseña larga"))
	pasos, uno := bytes.Repeat([]byte("DOSPASOS"), 3), bytes.Repeat([]byte("RESCATE!"), 4)
	falla(t, db.PonerDosPasos("quien-sea", pasos, 1, [][]byte{uno}))
	falla(t, db.ApuntarAcceso(store.Acceso{Cuando: time.Now(), Que: store.AccesoEntra, Desde: "203.0.113.99"}))
	_, token, err := db.CrearAgente("asistente", store.AmbitoCompleto())
	falla(t, err)
	_, err = db.PutOps([]opfmt.Op{
		op(1, 1, opfmt.AuthorConsole, 1, 7, 1, 40, []byte("pan")),
		op(0xD0, 1, opfmt.AuthorDevice, 0xD0, 1, 1, 3, []byte("leche")),
	})
	falla(t, err)
	_, err = db.AppendEvent(0xD0, 9, 2001, 1, []byte("una respuesta"))
	falla(t, err)
	for i := 0; i < 5; i++ {
		_, err = db.NextLamport(1)
		falla(t, err)
	}
	n := store.Noticia{Titular: "t", Cuerpo: "c", Fecha: time.Now(), Autor: 1, CreadoEn: time.Now()}
	_, err = db.CambiarNoticias([]store.Noticia{n}, nil)
	falla(t, err)

	hash, err := db.Publicar("firmware", "nitr0S", []byte("un firmware"), 1)
	falla(t, err)

	ruta := filepath.Join(t.TempDir(), "copia.db")
	falla(t, db.Copia(ruta))
	if db.Copia(ruta) == nil {
		t.Fatal("pisa una copia que ya estaba")
	}
	bruto, err := os.ReadFile(ruta)
	falla(t, err)
	for _, x := range [][]byte{secreto, []byte("quien-sea"), pasos, uno, []byte("203.0.113.99")} {
		if bytes.Contains(bruto, x) {
			t.Fatalf("queda %q en los bytes de la copia", x)
		}
	}

	c, err := store.Open(ruta)
	falla(t, err)
	defer c.Close()
	if _, _, hay := c.Bajar(hash); hay {
		t.Fatal("la copia se lleva el firmware")
	}
	if s, _ := c.Secrets(0xD0); len(s) != 0 {
		t.Fatal("la copia lleva el secreto del aparato")
	}
	if _, ok := c.AgentePorToken(token); ok {
		t.Fatal("el token vale en la copia")
	}
	if a, _ := c.Agentes(); len(a) != 1 {
		t.Fatal("se ha perdido quién era el agente")
	}
	antes, _ := db.Ops()
	despues, _ := c.Ops()
	ev, _ := c.Eventos()
	if len(antes) != 2 || len(despues) != 2 || len(ev) != 1 || !bytes.Equal(despues[0].Value, antes[0].Value) {
		t.Fatalf("faltan datos: %d ops y %d registros", len(despues), len(ev))
	}

	// Lo que se escriba después no puede llevar un número que el aparato ya haya visto.
	lam, err := c.NextLamport(1)
	falla(t, err)
	seq, err := c.NextCreatorSeq(1)
	falla(t, err)
	ver, err := c.NextFieldVersion(opfmt.EntityID{CreatorID: 1, CreatorSeq: 7}, 1)
	falla(t, err)
	ids, err := c.CambiarNoticias([]store.Noticia{n}, nil)
	falla(t, err)
	for nombre, v := range map[string]uint64{"lamport": lam, "entidad": seq, "versión": ver, "noticia": ids[0]} {
		if v < 1_000_000 {
			t.Errorf("%s retrocede al restaurar: %d", nombre, v)
		}
	}

	// Y la de siempre sigue como estaba.
	if s, _ := db.Secrets(0xD0); len(s) != 1 {
		t.Fatal("la copia ha tocado la base de verdad")
	}
	if l, _ := db.NextLamport(1); l != 6 {
		t.Fatalf("el contador de verdad salta: %d", l)
	}
}
