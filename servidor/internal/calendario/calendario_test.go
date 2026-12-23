package calendario

import (
	"errors"
	"fmt"
	"path/filepath"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

var consola = Autor{ID: 1, Tipo: opfmt.AuthorConsole}

type fix struct {
	*Servicio
	t     *testing.T
	ahora time.Time
}

func nuevo(t *testing.T) *fix {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "c.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	f := &fix{t: t, ahora: time.Date(2026, 12, 30, 11, 20, 0, 0, time.Local)}
	f.Servicio = Nuevo(db, merge.MapSchema{Tipo: merge.OwnerServer}, 1, func() time.Time { return f.ahora })
	return f
}

func (f *fix) crea(es ...Evento) []Evento {
	f.t.Helper()
	out, err := f.Crear(consola, es...)
	if err != nil {
		f.t.Fatal(err)
	}
	return out
}

func (f *fix) campos() (c [Campos][]byte, ops int) {
	f.t.Helper()
	l, err := f.db.Ops()
	if err != nil {
		f.t.Fatal(err)
	}
	set := merge.New(f.pub.Esquema)
	set.ApplyAll(l)
	if es := set.Entities(); len(es) == 1 {
		for i := range c {
			c[i], _ = es[0].Field(uint16(i + 1))
		}
	} else if len(es) > 1 {
		f.t.Fatal("hay más de una entidad: el aparato solo mira una")
	}
	return c, len(l)
}

func entero(t string, dia, hasta Fecha) Evento {
	return Evento{Titulo: t, Dia: dia, Hasta: hasta, Inicio: SinHora, Fin: SinHora}
}

// EL MISMO VECTOR está en firmware/pruebas/test_nucleo.c (CALENDARIO): si un lado cambia el
// formato, falla el otro.
func TestVectorDelAparato(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	f.crea(Evento{Titulo: "Examen", Lugar: "Aula 3", Dia: hoy, Inicio: 600, Fin: 720},
		entero("Vacaciones Marta", hoy-2, hoy+3),
		Evento{Titulo: "Viaje", Dia: hoy + 4, Hasta: hoy + 5, Inicio: 1080, Fin: 720},
		Evento{Titulo: "Médico", Dia: hoy, Inicio: 1020, Fin: SinHora})
	c, _ := f.campos()
	const v = "01511652bf" + "514f05ffffffff1000" + "5661636163696f6e6573204d61727461" +
		"515100025802d00606" + "4578616d656e41756c612033" + "51510003fcffff0700" + "4dc3a96469636f" +
		"515501043802d00500" + "5669616a65"
	if s := fmt.Sprintf("%x", c[0]); s != v {
		t.Errorf("sale   %s\nespera %s", s, v)
	}
	if fmt.Sprintf("%x", c[2]) != "01511652bf" {
		t.Errorf("un campo sin nada es %x", c[2])
	}
}

func TestLoQueNoValeNoSeGuarda(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	for codigo, es := range map[string][]Evento{
		"SIN-TITULO":      {entero(" \n ", hoy, hoy)},
		"DEMASIADO-LARGO": {entero(strings.Repeat("ñ", 31), hoy, hoy), {Titulo: "a", Lugar: strings.Repeat("a", 41), Dia: hoy, Inicio: 0, Fin: SinHora}},
		"FECHA":           {entero("a", hoy, hoy-1)},
		"LEJOS":           {entero("a", 0, 0), entero("a", hoy, hoy+251), entero("a", hoy+4000, 0)},
		"HORA": {{Titulo: "a", Dia: hoy, Inicio: SinHora, Fin: 60}, {Titulo: "a", Dia: hoy, Inicio: 600, Fin: 600},
			{Titulo: "a", Dia: hoy, Inicio: 1380, Fin: 60}, {Titulo: "a", Dia: hoy, Inicio: 1440, Fin: SinHora}},
	} {
		for _, e := range es {
			var x *Error
			// Con otro bueno delante: entran todos o ninguno.
			if _, err := f.Crear(consola, entero("bueno", hoy, hoy), e); !errors.As(err, &x) || x.Codigo != codigo {
				t.Errorf("%+v tenía que ser %s, y es %v", e, codigo, err)
			}
		}
	}
	if es, _ := f.Leer(); len(es) != 0 {
		t.Errorf("se han guardado %d", len(es))
	}
}

func TestRepetirCambiarYQuitar(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	a := f.crea(entero("Cumple", hoy, 0))[0]
	_, antes := f.campos()
	if b := f.crea(entero("Cumple", hoy, hoy))[0]; b.ID != a.ID {
		t.Error("el mismo evento se ha guardado dos veces")
	}
	if _, ops := f.campos(); ops != antes {
		t.Error("repetirlo ha escrito algo en el registro")
	}
	e, err := f.Cambiar(consola, a.ID, func(e *Evento) error { e.Inicio, e.Fin = 1200, 1440; return nil })
	if err != nil || e.EnDia(hoy) != "20:00-24:00" {
		t.Errorf("queda %q: %v", e.EnDia(hoy), err)
	}
	if _, err := f.Cambiar(consola, a.ID, func(e *Evento) error { e.Hasta = hoy - 5; return nil }); err == nil {
		t.Error("ha dejado que acabe antes de empezar")
	}
	if _, err := f.Quitar(consola, a.ID); err != nil {
		t.Fatal(err)
	}
	if _, err := f.Quitar(consola, a.ID); err == nil {
		t.Error("quitar lo que no está tiene que decirlo")
	}
	if c, _ := f.campos(); len(c[0]) != 5 {
		t.Errorf("al aparato le sigue llegando: %x", c[0])
	}
}

func TestDelDia(t *testing.T) {
	d := Fecha(20000)
	es := []Evento{
		{Titulo: "viene", Dia: d - 1, Hasta: d, Inicio: 1080, Fin: 720}, {Titulo: "tarde", Dia: d, Hasta: d, Inicio: 900, Fin: 960},
		{Titulo: "pronto", Dia: d, Hasta: d, Inicio: 480, Fin: SinHora}, entero("entero", d, d),
		{Titulo: "pasa", Dia: d - 1, Hasta: d + 1, Inicio: 60, Fin: 120}, {Titulo: "empieza", Dia: d, Hasta: d + 1, Inicio: 1000, Fin: SinHora},
		entero("otro", d+1, d+1),
	}
	var s []string
	for _, e := range DelDia(es, d) {
		s = append(s, e.Titulo+" "+e.EnDia(d))
	}
	const espera = "entero Todo el día, viene Hasta las 12:00, pasa Todo el día, pronto 08:00, tarde 15:00-16:00, empieza Desde las 16:40"
	if x := strings.Join(s, ", "); x != espera {
		t.Errorf("sale   %s\nespera %s", x, espera)
	}
}

// Con más de lo que cabe se pierde primero lo pasado y luego lo más lejano, y la ventana lo dice.
func TestLoQueNoCabe(t *testing.T) {
	f := nuevo(t)
	hoy := f.Hoy()
	var es []Evento
	for i := Fecha(-25); i < 340; i++ {
		es = append(es, Evento{Titulo: strings.Repeat("x", 25), Dia: hoy + i, Inicio: 600, Fin: 660})
	}
	f.crea(es...)
	c, _ := f.campos()
	for i, b := range c {
		if len(b) > opfmt.MaxValueLen {
			t.Errorf("el campo %d ocupa %d", i+1, len(b))
		}
	}
	// Son 34 bytes cada uno: sin los que han pasado, caben todos hasta el final.
	if d, h, _ := f.Ventana(); d != hoy || h != horario.FechaDe(time.Date(2027, 12, 31, 0, 0, 0, 0, time.UTC)) {
		t.Errorf("la ventana va de %d a %d días desde hoy", d-hoy, h-hoy)
	}
	for i := range es {
		es[i].Titulo, es[i].Lugar = strings.Repeat("y", 60), strings.Repeat("z", 40)
	}
	f.crea(es...)
	if d, h, _ := f.Ventana(); d != hoy || h <= hoy+30 || h >= hoy+200 {
		t.Errorf("la ventana va de %d a %d días desde hoy", d-hoy, h-hoy)
	}
}
