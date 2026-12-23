package repetir

import (
	"testing"
	"time"
)

// Los mismos casos que test_repetir en firmware/pruebas/test_nucleo.c.
func TestSiguiente(t *testing.T) {
	madrid, err := time.LoadLocation("Europe/Madrid")
	if err != nil {
		t.Skip(err)
	}
	a := func(s string) int64 {
		x, err := time.ParseInLocation("2006-01-02 15:04", s, madrid)
		if err != nil {
			t.Fatal(err)
		}
		return x.Unix()
	}
	for _, c := range []struct {
		m                    Modo
		dia                  int
		cuando, ahora, luego string
	}{
		{Dia, 0, "2026-12-24 09:00", "2026-12-24 09:05", "2026-12-25 09:00"},
		{Dia, 0, "2026-12-24 09:00", "2026-12-24 08:00", "2026-12-25 09:00"}, // antes de su hora
		{Dia, 0, "2026-12-20 09:00", "2026-12-24 10:00", "2026-12-25 09:00"}, // olvidado
		{Dia, 0, "2026-12-20 09:00", "2026-12-24 08:00", "2026-12-24 09:00"},
		{Dia, 0, "2027-03-27 09:00", "2027-03-27 09:01", "2027-03-28 09:00"}, // cambia la hora
		{Dia, 0, "2027-10-30 09:00", "2027-10-30 09:01", "2027-10-31 09:00"},
		{Semana, 0, "2026-12-24 20:30", "2026-12-24 21:00", "2026-12-31 20:30"},
		{Semana, 0, "2026-10-22 20:30", "2026-12-24 21:00", "2026-12-31 20:30"},
		{Mes, 31, "2027-01-31 08:00", "2027-01-31 08:01", "2027-02-28 08:00"},
		{Mes, 31, "2027-02-28 08:00", "2027-02-28 08:01", "2027-03-31 08:00"}, // vuelve al 31
		{Mes, 0, "2026-12-05 08:00", "2026-12-24 08:01", "2027-01-05 08:00"},
		{Mes, 0, "2025-01-05 08:00", "2026-12-24 08:01", "2027-01-05 08:00"},
		{Mes, 29, "2028-01-29 08:00", "2028-01-29 08:01", "2028-02-29 08:00"}, // bisiesto
	} {
		if s := Siguiente(c.m, c.dia, a(c.cuando), a(c.ahora), madrid); s != a(c.luego) {
			t.Errorf("%s desde %s, a las %s: %s y no %s", c.m.Nombre(), c.cuando, c.ahora,
				time.Unix(s, 0).In(madrid).Format("2006-01-02 15:04"), c.luego)
		}
	}
	if Siguiente(No, 0, 5, 100, madrid) != 5 {
		t.Error("lo que no se repite no se mueve")
	}
}

func TestLeer(t *testing.T) {
	for s, m := range map[string]Modo{"": No, "no": No, "Diario": Dia, " semanal ": Semana, "mensual": Mes} {
		if x, ok := Leer(s); !ok || x != m {
			t.Errorf("%q: %v", s, x)
		}
	}
	if _, ok := Leer("anual"); ok {
		t.Error("«anual» no existe")
	}
	if m, d := De(Valor(Mes, time.Date(2026, 1, 31, 0, 0, 0, 0, time.UTC))); m != Mes || d != 31 {
		t.Error("el día del mes se pierde")
	}
	if m, _ := De([]byte{9}); m != No {
		t.Error("un modo que no se conoce no repite")
	}
}
