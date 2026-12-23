package horario

import (
	"bytes"
	"errors"
	"fmt"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

var consola = Autor{1, opfmt.AuthorConsole}

type fix struct {
	*Servicio
	t     *testing.T
	ahora time.Time
}

func nuevo(t *testing.T) *fix {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "h.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	// Miércoles.
	f := &fix{t: t, ahora: time.Date(2026, 12, 30, 11, 20, 0, 0, time.Local)}
	f.Servicio = Nuevo(db, merge.MapSchema{Tipo: merge.OwnerServer}, 1, func() time.Time { return f.ahora })
	return f
}

func (f *fix) cambia(g func(*Horario)) {
	f.t.Helper()
	if err := f.Cambiar(consola, func(h *Horario) error { g(h); return nil }); err != nil {
		f.t.Fatal(err)
	}
}

func (f *fix) niega(codigo string, g func(*Horario)) {
	f.t.Helper()
	var e *Error
	if err := f.Cambiar(consola, func(h *Horario) error { g(h); return nil }); !errors.As(err, &e) || e.Codigo != codigo {
		f.t.Fatalf("tenía que ser %s, y es %v", codigo, err)
	}
}

// campos es lo que vería el aparato, y cuántas operaciones han hecho falta.
func (f *fix) campos() (semana, dias []byte, ops int) {
	f.t.Helper()
	l, err := f.db.Ops()
	if err != nil {
		f.t.Fatal(err)
	}
	set := merge.New(f.esquema)
	set.ApplyAll(l)
	es := set.Entities()
	if len(es) > 1 {
		f.t.Fatal("hay más de una entidad: el aparato solo mira una")
	}
	if len(es) == 1 {
		semana, _ = es[0].Field(CampoSemana)
		dias, _ = es[0].Field(CampoDias)
	}
	return semana, dias, len(l)
}

func b(i, f int, t string) Bloque { return Bloque{Inicio: i, Fin: f, Titulo: t} }

func dice(vs []Visto) string {
	var s []string
	for _, v := range vs {
		s = append(s, v.Horas()+" "+v.Titulo+map[bool]string{true: "*"}[v.DeSemana])
	}
	return strings.Join(s, ", ")
}

func TestElDiaVaEncimaDeLaSemana(t *testing.T) {
	h := &Horario{Dias: map[Fecha]Dia{}}
	f := FechaDe(time.Date(2026, 12, 30, 0, 0, 0, 0, time.UTC))
	h.Semana[2] = []Bloque{b(540, 660, "Clase"), b(960, 1080, "Repaso")}
	for _, c := range []struct {
		dia    Dia
		espera string
	}{
		{Dia{}, "09:00-11:00 Clase*, 16:00-18:00 Repaso*"},
		{Dia{Bloques: []Bloque{b(720, 780, "Comida")}}, "09:00-11:00 Clase*, 12:00-13:00 Comida, 16:00-18:00 Repaso*"},
		{Dia{Bloques: []Bloque{b(600, 630, "Médico")}}, "09:00-10:00 Clase*, 10:00-10:30 Médico, 10:30-11:00 Clase*, 16:00-18:00 Repaso*"},
		// Pegado no es pisarse, y un trozo de cinco minutos no se enseña.
		{Dia{Bloques: []Bloque{b(660, 700, "Pegado"), b(965, 1080, "Cine")}}, "09:00-11:00 Clase*, 11:00-11:40 Pegado, 16:05-18:00 Cine"},
		{Dia{Bloques: []Bloque{b(500, 1200, "Excursión")}}, "08:20-20:00 Excursión"},
		{Dia{SinSemana: true}, ""},
		{Dia{SinSemana: true, Bloques: []Bloque{b(840, 1440, "Fiesta")}}, "14:00-24:00 Fiesta"},
	} {
		h.Dias[f] = c.dia
		if s := dice(h.Dia(f)); s != c.espera {
			t.Errorf("sale  %q\nespera %q", s, c.espera)
		}
	}
}

// EL MISMO VECTOR está en firmware/pruebas/test_nucleo.c (HORARIO_SEMANA y HORARIO_DIAS):
// si un lado cambia el formato, falla el otro.
func TestVectorDelAparato(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	f.cambia(func(h *Horario) {
		h.Semana[2] = []Bloque{{540, 660, "Clase", "Aula 3"}}
		h.Semana[3] = []Bloque{b(600, 720, "Física")}
		h.Dias[hoy] = Dia{Bloques: []Bloque{b(1410, 1440, "Leer"), b(630, 700, "Médico")}}
		h.Dias[hoy+2] = Dia{SinSemana: true}
	})
	semana, dias, _ := f.campos()
	const (
		vs = "01000007000000000100000201021c02940506436c61736541756c612033000301025802d0070046c3ad73696361000400000500000600"
		vd = "01516a02515103021c02760506436c61736541756c612033027602bc07004dc3a96469636f058205a004004c656572515300"
	)
	if s := fmt.Sprintf("%x", semana); s != vs {
		t.Errorf("semana\nsale   %s\nespera %s", s, vs)
	}
	if s := fmt.Sprintf("%x", dias); s != vd {
		t.Errorf("días\nsale   %s\nespera %s", s, vd)
	}
}

func TestLoQueNoValeNoSeGuarda(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	dia := func(bs ...Bloque) func(*Horario) {
		return func(h *Horario) { h.Dias[hoy] = Dia{Bloques: bs} }
	}
	f.niega("SE-PISAN", dia(b(600, 700, "a"), b(660, 720, "b")))
	f.niega("HORA", dia(b(600, 600, "a")))
	f.niega("HORA", dia(b(1380, 60, "Noche")))
	f.niega("HORA", dia(b(600, 603, "a")))
	f.niega("SIN-TITULO", dia(b(600, 660, " \n ")))
	f.niega("DEMASIADO-LARGO", dia(b(600, 660, strings.Repeat("ñ", 31))))
	f.niega("DEMASIADO-LARGO", dia(Bloque{600, 660, "a", strings.Repeat("a", 41)}))
	f.niega("PASADA", func(h *Horario) { h.Dias[hoy-1] = Dia{Bloques: []Bloque{b(600, 660, "a")}} })
	f.niega("LEJOS", func(h *Horario) { h.Dias[hoy+400] = Dia{Bloques: []Bloque{b(600, 660, "a")}} })
	muchos := func(n int, largo int) (bs []Bloque) {
		for i := 0; i < n; i++ {
			bs = append(bs, Bloque{i * 60, i*60 + 60, strings.Repeat("x", largo), strings.Repeat("y", 40)})
		}
		return
	}
	f.niega("NO-CABE", dia(muchos(17, 5)...))
	f.niega("NO-CABE", func(h *Horario) {
		for d := range h.Semana {
			h.Semana[d] = muchos(8, 60)
		}
	})
	if _, _, n := f.campos(); n != 0 {
		t.Fatalf("se han escrito %d operaciones de cosas que no valían", n)
	}
	if h, _ := f.Leer(); !h.vacio() {
		t.Fatal("se ha guardado algo que no valía")
	}
}

func TestSoloSePublicaLoQueCambia(t *testing.T) {
	f := nuevo(t)
	if err := f.repasar(); err != nil {
		t.Fatal(err)
	}
	if _, _, n := f.campos(); n != 0 {
		t.Fatal("sin horario no hay nada que mandar")
	}
	pon := func(h *Horario) { h.Dias[f.Hoy()+1] = Dia{Bloques: []Bloque{b(600, 660, "a")}} }
	f.cambia(pon)
	s1, d1, n1 := f.campos()
	f.cambia(pon)
	if err := f.repasar(); err != nil {
		t.Fatal(err)
	}
	if _, _, n := f.campos(); n != n1 {
		t.Fatalf("repetir lo mismo ha escrito %d operaciones", n-n1)
	}
	f.cambia(func(h *Horario) { h.Semana[0] = []Bloque{b(600, 660, "Lunes")} })
	s2, d2, n2 := f.campos()
	if n2 != n1+1 || bytes.Equal(s1, s2) || !bytes.Equal(d1, d2) {
		t.Errorf("cambiar la semana tenía que tocar solo su campo (%d operaciones)", n2-n1)
	}
	// Vaciarlo todo también tiene que llegar.
	f.cambia(func(h *Horario) { *h = Horario{Dias: map[Fecha]Dia{}} })
	if s, d, _ := f.campos(); len(d) != 4 || bytes.Equal(s, s2) {
		t.Error("el horario vacío no ha llegado")
	}
}

func TestLaVentanaAvanzaSola(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	lejos := hoy.Lunes() + 28
	f.cambia(func(h *Horario) {
		h.Dias[hoy] = Dia{Bloques: []Bloque{b(600, 660, "hoy")}}
		h.Dias[lejos] = Dia{Bloques: []Bloque{b(600, 660, "lejos")}}
	})
	if _, d, _ := f.campos(); bytes.Contains(d, []byte("lejos")) || !bytes.Contains(d, []byte("hoy")) {
		t.Fatal("a cuatro semanas justas todavía no se manda")
	}
	f.ahora = f.ahora.AddDate(0, 0, 5) // el lunes siguiente
	if err := f.repasar(); err != nil {
		t.Fatal(err)
	}
	if _, d, _ := f.campos(); !bytes.Contains(d, []byte("lejos")) || bytes.Contains(d, []byte("hoy")) {
		t.Fatal("al pasar de semana entra una y sale la anterior")
	}
	f.ahora = f.ahora.AddDate(0, 3, 0)
	if err := f.repasar(); err != nil {
		t.Fatal(err)
	}
	if h, _ := f.Leer(); len(h.Dias) != 0 {
		t.Error("lo de hace meses se guarda para siempre")
	}
}

// Si no caben todos los días, el aparato tiene que saber hasta dónde se puede fiar.
func TestSiNoCabeSeDiceHastaDonde(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	f.cambia(func(h *Horario) {
		for d := Fecha(0); d < 20; d++ {
			var bs []Bloque
			for i := 0; i < 10; i++ {
				bs = append(bs, Bloque{i * 60, i*60 + 60, strings.Repeat("t", 40), ""})
			}
			h.Dias[hoy+d] = Dia{Bloques: bs}
		}
	})
	_, d, _ := f.campos()
	hasta := Fecha(int(d[1])<<8 | int(d[2]))
	if len(d) > opfmt.MaxValueLen || int(d[3]) != int(hasta-hoy)+1 || hasta >= hoy+19 || hasta <= hoy {
		t.Errorf("%d bytes, %d días y hasta hoy+%d", len(d), d[3], hasta-hoy)
	}
}

func TestFechasYHoras(t *testing.T) {
	hoy := FechaDe(time.Date(2026, 12, 30, 23, 59, 0, 0, time.Local))
	for s, q := range map[string]Fecha{"hoy": hoy, "mañana": hoy + 1, "Manana": hoy + 1, "2027-01-01": hoy + 2} {
		if f, err := LeerFecha(s, hoy); err != nil || f != q {
			t.Errorf("%s: %v %v", s, f, err)
		}
	}
	if hoy.Semana() != 2 || hoy.String() != "2026-12-30" {
		t.Errorf("%s es el día %d", hoy, hoy.Semana())
	}
	for _, s := range []string{"", "ayer", "2026-02-30", "30-12-2026"} {
		if _, err := LeerFecha(s, hoy); err == nil {
			t.Errorf("%q ha valido como fecha", s)
		}
	}
	for s, q := range map[string]int{"9:05": 545, "09:05": 545, "00:00": 1440, "24:00": 1440} {
		if m, err := Minuto(s, true); err != nil || m != q {
			t.Errorf("%s: %d %v", s, m, err)
		}
	}
	for _, s := range []string{"24:00", "9", "9:60", "25:00", "9.30", "-1:00"} {
		if _, err := Minuto(s, false); err == nil {
			t.Errorf("%q ha valido como hora de empezar", s)
		}
	}
	for _, s := range []string{"miercoles", "Miércoles", "MIÉRCOLES "} {
		if d, ok := DiaDeSemana(s); !ok || d != 2 {
			t.Errorf("%q: %d %v", s, d, ok)
		}
	}
}
