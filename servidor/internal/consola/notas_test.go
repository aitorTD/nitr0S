package consola_test

import (
	"encoding/binary"
	"net/url"
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/notas"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

func (f *fix) nota(id opfmt.EntityID) *merge.Entity {
	f.t.Helper()
	ops, err := f.db.Ops()
	if err != nil {
		f.t.Fatal(err)
	}
	set := merge.New(merge.MapSchema{notas.Tipo: merge.OwnerShared})
	set.ApplyAll(ops)
	e, ok := set.Entity(id)
	if !ok {
		f.t.Fatalf("no está la nota %v", id)
	}
	return e
}

// trozo saca de la página lo que hay entre dos cosas.
func trozo(t *testing.T, h, a, b string) string {
	t.Helper()
	i := strings.Index(h, a)
	if i < 0 {
		t.Fatalf("falta %q", a)
	}
	h = h[i+len(a):]
	return h[:strings.Index(h, b)]
}

func TestNotas(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, h := f.get("/notas")
	debe(t, h, "No hay notas")

	_, h = f.post("/notas/guardar", url.Values{"texto": {"  Matrícula <b>\r\n\r\nLlevar el DNI.\t \r\n"}})
	debe(t, h, "Nota guardada", `<span class="nombre">Matrícula &lt;b&gt;</span>`, `<span class="meta">Llevar el DNI.</span>`, "1 nota.")
	noDebe(t, h, "<b>\n")
	id := opfmt.EntityID{CreatorID: serverID, CreatorSeq: 1}
	e := f.nota(id)
	if s := notas.Texto(e); s != "Matrícula <b>\n\nLlevar el DNI." {
		t.Errorf("queda %q", s)
	}
	if v, _ := e.Field(notas.CampoTocada); len(v) != 8 || binary.BigEndian.Uint64(v) != 1764300000 {
		t.Errorf("tocada es %x", v)
	}

	version := trozo(t, h, `name="version" value="`, `"`)
	_, h = f.post("/notas/guardar", url.Values{"id": {"1-1"}, "version": {version}, "texto": {"Matrícula\nHecha"}})
	debe(t, h, "Nota guardada")
	if s := notas.Texto(f.nota(id)); s != "Matrícula\nHecha" {
		t.Errorf("queda %q", s)
	}
	// La página de antes ya no vale: lo escrito no pisa nada y tampoco se pierde.
	_, h = f.post("/notas/guardar", url.Values{"id": {"1-1"}, "version": {version}, "texto": {"Lo mío"}})
	debe(t, h, "se ha modificado mientras la editabas", `placeholder="La primera línea es el título">Lo mío</textarea>`)
	if s := notas.Texto(f.nota(id)); s != "Matrícula\nHecha" {
		t.Errorf("la ha pisado: %q", s)
	}
	_, h = f.get("/notas")
	noDebe(t, h, "Lo mío")

	version = trozo(t, h, `name="version" value="`, `"`)
	larga := strings.Repeat("ñ", 1000)
	_, h = f.post("/notas/guardar", url.Values{"id": {"1-1"}, "version": {version}, "texto": {larga}})
	debe(t, h, "admite 1999", `open data-borrador`, larga+"</textarea>")
	_, h = f.post("/notas/guardar", url.Values{"texto": {larga}})
	debe(t, h, "admite 1999", `id="nueva" data-borrador`, larga+"</textarea>")
	_, h = f.post("/notas/guardar", url.Values{"texto": {" \n "}})
	debe(t, h, "está vacía")

	_, h = f.get("/buscar?q=matricula")
	debe(t, h, "<h2>Notas</h2>", `/notas?mira=1-1`)

	_, h = f.post("/notas/borrar", url.Values{"id": {"1-1"}})
	debe(t, h, "«Matrícula» borrada", "Deshacer", "No hay notas")
	_, h = f.post("/notas/guardar", url.Values{"id": {"1-1"}, "version": {version}, "texto": {"Tarde"}})
	debe(t, h, "La nota ya no existe", ">Tarde</textarea>")
	_, h = f.post("/notas/recuperar", url.Values{"id": {"1-1"}})
	debe(t, h, "«Matrícula» recuperada", `<span class="nombre">Matrícula</span>`)
	// Por este camino no se toca lo que no es una nota.
	f.post("/listas/crear", url.Values{"texto": {"Pan"}})
	_, h = f.post("/notas/borrar", url.Values{"id": {"1-3"}})
	debe(t, h, "Esa nota ya no existe")
}

func TestNoCabenMasNotasQueEnElAparato(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	larga := strings.Repeat("x", notas.Max)
	for i := 0; i < notas.MaxTodas/notas.Max; i++ {
		f.post("/notas/guardar", url.Values{"texto": {larga}})
	}
	_, h := f.post("/notas/guardar", url.Values{"texto": {larga}})
	debe(t, h, "Entre todas las notas pasarían", "sin enviar")
	version := trozo(t, h, `name="version" value="`, `"`)
	k := trozo(t, h, `name="id" value="`, `"`)
	_, h = f.post("/notas/guardar", url.Values{"id": {k}, "version": {version}, "texto": {"corta"}})
	debe(t, h, "Nota guardada")
}

// El aparato cambia una nota y la consola también, sin verse: gana el aparato, y se ofrece lo
// otro una vez, no dos.
func TestUnaNotaQueChoca(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	f.post("/notas/guardar", url.Values{"texto": {"Una"}})
	id := opfmt.EntityID{CreatorID: serverID, CreatorSeq: 1}
	op := func(campo uint16, v []byte, lam uint64) opfmt.Op {
		return opfmt.Op{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: devID, AuthorKind: opfmt.AuthorDevice,
			Lamport: lam, WallClock: 1764300100, EntityType: notas.Tipo, Entity: id, FieldID: campo, FieldVersion: f.nota(id).Fields[campo].FieldVersion, Value: v}
	}
	ops := []opfmt.Op{op(notas.CampoTexto, []byte("Una\ndel aparato"), 1), op(notas.CampoTocada, binary.BigEndian.AppendUint64(nil, 1764300100), 2)}
	if _, err := f.db.PutOps(ops); err != nil {
		t.Fatal(err)
	}
	todas, _ := f.db.Ops()
	set := merge.New(merge.MapSchema{notas.Tipo: merge.OwnerShared})
	set.ApplyAll(todas)
	if err := f.db.PutConflicts(set.Conflicts); err != nil {
		t.Fatal(err)
	}
	if cs, _ := f.db.Conflicts(10); len(cs) != 1 {
		t.Fatalf("salen %d conflictos: %+v", len(cs), cs)
	}
	_, h := f.get("/conflictos")
	debe(t, h, "La nota", "Una\ndel aparato", "Recuperar el valor descartado")
	_, h = f.post("/conflictos/recuperar", url.Values{"id": {trozo(t, h, `name="id" value="`, `"`)}})
	debe(t, h, "«Una» guardado")
}

func TestMazos(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, h := f.post("/bancos/mazo", url.Values{"nombre": {"Capitales"}, "varias": {"Francia | París\nItalia"}})
	debe(t, h, "En la línea 2 falta el anverso o el reverso", `value="Capitales"`, "Francia | París\nItalia</textarea>")
	_, h = f.post("/bancos/mazo", url.Values{"nombre": {"Capitales"}, "varias": {"Francia | París\r\n\r\nItalia\tRoma; o lo que sea\r\nUno;Dos"}})
	debe(t, h, "Mazo creado, con 3 tarjetas", "<h2>Tarjetas</h2>", "Añadir varias a la vez", "Roma; o lo que sea", ">París<")
	noDebe(t, h, "Test de destino", "Pregunta</label>")
	hash := func() string { return trozo(t, h, `name="hash" value="`, `"`) }

	_, h = f.post("/bancos/pregunta", url.Values{"hash": {hash()}, "enunciado": {"España"}, "reverso": {"Madrid\r\nla villa"}})
	debe(t, h, "Tarjeta añadida", "Madrid\nla villa</textarea>")
	_, h = f.post("/bancos/pregunta", url.Values{"hash": {hash()}, "enunciado": {"Portugal"}, "reverso": {" "}})
	debe(t, h, "Falta el reverso")
	_, h = f.post("/bancos/pregunta", url.Values{"hash": {hash()}, "enunciado": {"Portugal"}, "reverso": {strings.Repeat("ñ", 400)}})
	debe(t, h, "el reverso ocupa 800 bytes")
	_, h = f.post("/bancos/varias", url.Values{"hash": {hash()}, "varias": {"a|b\nc|d"}})
	debe(t, h, "2 tarjetas más", "6 tarjetas")
	_, h = f.post("/bancos/varias", url.Values{"hash": {hash()}, "varias": {"mal"}})
	debe(t, h, "No se han añadido", ">mal</textarea>")

	// Un mazo no pasa a ser un test, ni un test un mazo.
	_, h = f.post("/bancos/nombre", url.Values{"hash": {hash()}, "nombre": {"Capitales"}, "categoria": {"tai"}})
	debe(t, h, "no puede convertirse en un mazo")
	_, h = f.post("/bancos/nombre", url.Values{"hash": {hash()}, "nombre": {"Capitales de Europa"}})
	debe(t, h, "Guardado", "Capitales de Europa")
	_, h = f.get("/buscar?q=madrid")
	debe(t, h, "<h2>Tarjetas</h2>", "España")
	noDebe(t, h, "<h2>Preguntas</h2>")
	_, h = f.post("/bancos", url.Values{"categoria": {"tarjetas"}, "json": {`{"bank_id":90,"nombre":"x","preguntas":[{"question_id":90001,"bank_id":90,"enunciado":"e","opciones":["a","b"],"correcta":0}]}`}})
	debe(t, h, "una sola opción")
}
