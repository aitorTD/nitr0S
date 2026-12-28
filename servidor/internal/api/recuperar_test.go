package api_test

import (
	"bytes"
	"net/http"
	"sync"
	"sync/atomic"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/api"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/wire"
)

// registro es lo que el aparato guarda en la tarjeta: 60 es una respuesta y 61 una muestra de batería.
func registro(autor, lam uint64, tipo uint16) opfmt.Op {
	return opfmt.Op{Schema: opfmt.SchemaVersion, Kind: opfmt.OpCreate, AuthorID: autor, AuthorKind: opfmt.AuthorDevice,
		Lamport: lam, EntityType: tipo, Entity: opfmt.EntityID{CreatorID: autor, CreatorSeq: lam}, FieldID: 1, FieldVersion: 1,
		Value: bytes.Repeat([]byte{byte(lam)}, 58)}
}

// Con una tarjeta nueva vuelve todo lo suyo. A un aparato nuevo le llega lo contestado en el de
// antes, y no su batería.
func TestElAparatoRecuperaLasRespuestas(t *testing.T) {
	const nuevoID uint64 = 0xD1
	f := nuevo(t)
	if err := f.db.AddSecret(nuevoID, []byte("otro-secreto")); err != nil {
		t.Fatal(err)
	}
	var suyos []opfmt.Op
	for i := uint64(1); i <= 300; i++ {
		tipo := uint16(60)
		if i%3 == 0 {
			tipo = 61
		}
		suyos = append(suyos, registro(devID, i, tipo))
	}
	f.post("/v1/sync/events", sobre(1, 0), suyos, secreto).Body.Close()
	// Uno de otro tamaño no cabe en un fichero de registros iguales: ese no se manda.
	raro := registro(devID, 999, 60)
	raro.Value = raro.Value[:10]
	f.post("/v1/sync/events", sobre(2, 0), []opfmt.Op{raro}, secreto).Body.Close()

	pide := func(id uint64, sec []byte, seq uint64) (todo []opfmt.Op, viajes int) {
		for ; ; seq++ {
			env := sobre(seq, uint64(len(todo)))
			env.SenderID = id
			resp := f.post("/v1/sync/events?mias=1&tope=16000", env, nil, sec)
			_, ops, err := wire.Unmarshal(leerTodo(t, resp.Body), [][]byte{sec})
			resp.Body.Close()
			if err != nil {
				t.Fatal(err)
			}
			if len(ops) == 0 {
				return todo, viajes
			}
			todo, viajes = append(todo, ops...), viajes+1
		}
	}
	todo, viajes := pide(devID, secreto, 10)
	if len(todo) != 300 || viajes < 3 {
		t.Fatalf("vuelven %d en %d viajes", len(todo), viajes)
	}
	for i, o := range todo {
		if o.Lamport != uint64(i+1) || !bytes.Equal(o.Value, suyos[i].Value) {
			t.Fatalf("el %d: %+v", i+1, o)
		}
	}
	todo, _ = pide(nuevoID, []byte("otro-secreto"), 1)
	if len(todo) != 200 {
		t.Fatalf("al aparato nuevo le llegan %d", len(todo))
	}
	for _, o := range todo {
		if o.EntityType != 60 {
			t.Fatal("le llega la batería del otro")
		}
	}
}

// El secreto de un aparato firma lo suyo: ni lo de la consola, ni lo de un agente.
func TestUnAparatoNoEscribeEnNombreDeOtro(t *testing.T) {
	f := nuevo(t)
	agente, _, err := f.db.CrearAgente("asistente", "borrar")
	if err != nil {
		t.Fatal(err)
	}
	de := func(autor uint64, k opfmt.AuthorKind) opfmt.Op { return op(autor, k, 5, autor, 1, 1, "colado") }
	lote := []opfmt.Op{
		de(serverID, opfmt.AuthorConsole), de(serverID, opfmt.AuthorDevice), de(agente, opfmt.AuthorAgent), de(agente, opfmt.AuthorDevice),
		op(devID, opfmt.AuthorConsole, 6, devID, 1, 1, "colado"), de(devID, opfmt.AuthorDevice),
	}
	r := f.post("/v1/sync/ops", sobre(1, 0), lote, secreto)
	r.Body.Close()
	if ops, _ := f.db.Ops(); r.StatusCode != http.StatusOK || len(ops) != 1 || ops[0].AuthorID != devID {
		t.Errorf("con %d entran %d operaciones", r.StatusCode, len(ops))
	}
	f.post("/v1/sync/events", sobre(2, 0), lote, secreto).Body.Close()
	if n, _ := f.db.CountEvents(); n != 1 {
		t.Errorf("entran %d eventos", n)
	}
}

// El mismo sobre muchas veces a la vez entra una.
func TestElAntirreplayNoTieneHueco(t *testing.T) {
	f := nuevo(t)
	var bien atomic.Int32
	var todos sync.WaitGroup
	for range 12 {
		todos.Add(1)
		go func() {
			defer todos.Done()
			r := f.post("/v1/sync/ops", sobre(7, 0), nil, secreto)
			r.Body.Close()
			if r.StatusCode == http.StatusOK {
				bien.Add(1)
			}
		}()
	}
	todos.Wait()
	if bien.Load() != 1 {
		t.Errorf("entra %d veces", bien.Load())
	}
}

func TestLoQueNoCabeNoSeLee(t *testing.T) {
	f := nuevo(t)
	r, err := http.Post(f.srv.URL+"/v1/sync/ops", "application/octet-stream", bytes.NewReader(make([]byte, api.MaxBody+1)))
	if err != nil {
		t.Fatal(err)
	}
	r.Body.Close()
	if r.StatusCode != http.StatusRequestEntityTooLarge {
		t.Errorf("da %d", r.StatusCode)
	}
}
