package consola_test

import (
	"strings"
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/diario"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// diario pone un mes como lo sube el aparato.
func (f *fix) diario(mes int, dias map[int]diario.Cuentas, libros string) {
	b := []byte{byte(diario.NCuentas)}
	for d := 1; d <= 31; d++ {
		if c, ok := dias[d]; ok {
			b = append(b, byte(d))
			for _, n := range c {
				b = append(b, byte(n>>8), byte(n))
			}
		}
	}
	id := opfmt.EntityID{CreatorID: store.CreadorAjustes, CreatorSeq: diario.Base + uint64(mes)}
	for i, v := range [][]byte{b, []byte(libros)} {
		if _, err := f.db.PutOps([]opfmt.Op{{Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField, AuthorID: devID, AuthorKind: opfmt.AuthorDevice,
			Lamport: uint64(5000 + mes*2 + i), EntityType: diario.Tipo, Entity: id, FieldID: uint16(1 + i), FieldVersion: 1, Value: v}}); err != nil {
			f.t.Fatal(err)
		}
	}
}

func TestEstadisticas(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	if _, h := f.get("/estadisticas"); !strings.Contains(h, "Aún no hay estadísticas") {
		t.Error("sin datos no lo dice")
	}
	// El reloj de las pruebas está en el viernes 28 de noviembre de 2025.
	nov := 2025*12 + 10
	f.diario(nov, map[int]diario.Cuentas{
		3:  {600, 5},
		26: {1800, 20, 3000, 2, 20, 15, 0, 1},
		27: {5400, 61, 0, 0, 0, 0, 12, 0, 3, 1},
	}, "\x03\x09<Niebla> \x1b\x06Rayuel")
	f.diario(nov-1, map[int]diario.Cuentas{31: {1200, 9}}, "")

	dice := func(ruta string, si ...string) string {
		t.Helper()
		r, h := f.get(ruta)
		if r.StatusCode != 200 {
			t.Fatalf("%s da %d", ruta, r.StatusCode)
		}
		for _, q := range si {
			if !strings.Contains(h, q) {
				t.Errorf("%s no dice %q", ruta, q)
			}
		}
		return h
	}
	h := dice("/estadisticas", "24 al 30 de noviembre", "<b>2 h 00</b>", "1 h 00", "<b>81</b>", "2 días", "Rayuel", "75% de aciertos", "2 sesiones", "jueves 27 · 1 h 30", "15 de 20 bien", "2 en total")
	if strings.Contains(h, "Niebla") || strings.Contains(h, "El siguiente") {
		t.Error("en la semana sale lo de fuera de ella, o se puede ir al futuro")
	}
	dice("/estadisticas?ver=mes", "noviembre de 2025", "<b>2 h 10</b>", "&lt;Niebla&gt;", "Rayuel")
	dice("/estadisticas?ver=anyo", ">2025</h1>", "<b>2 h 30</b>", "octubre · 20 min")
	dice("/estadisticas?ver=mes&de=2025-10-31", "octubre de 2025", "<b>20 min</b>", "El siguiente", "Ningún libro terminado en este periodo")
	dice("/estadisticas?ver=semana&de=2025-10-29", "27 de octubre al 2 de noviembre")
	for _, q := range []string{"?ver=nada&de=nada", "?ver=mes&de=0001-01-01", "?ver=anyo&de=9999-12-31", "?de=%00"} {
		dice("/estadisticas" + q)
	}
}
