package ajustes

import (
	"os"
	"strings"
	"testing"
)

func TestCuandoSeSincroniza(t *testing.T) {
	s, db := nuevo(t)
	set, _ := todo(t, db)
	for k, x := range Sinc {
		if ValorSinc(set, k) != x.Fabrica || !x.vale(x.Fabrica) {
			t.Errorf("%s: de fábrica %d", x.Clave, ValorSinc(set, k))
		}
		bien(t, s.PonerSinc(k, x.Fabrica))
	}
	if _, n := todo(t, db); n != 0 {
		t.Error("lo de fábrica se escribe")
	}
	bien(t, s.PonerSinc(1, 0))
	bien(t, s.PonerSinc(3, 0))
	for _, v := range [][2]int{{1, 5}, {3, 25}, {0, 2}, {4, 60}, {5, 0}, {-1, 0}} {
		if s.PonerSinc(v[0], v[1]) == nil {
			t.Errorf("%v vale", v)
		}
	}
	set, _ = todo(t, db)
	if ValorSinc(set, 0) != 1 || ValorSinc(set, 1) != 0 || ValorSinc(set, 2) != 2 || ValorSinc(set, 3) != 0 {
		t.Error("no se guarda lo elegido")
	}
}

func TestLaHoraDeSincronizar(t *testing.T) {
	s, db := nuevo(t)
	set, _ := todo(t, db)
	if a, si := HoraSinc(set); a != "07:00" || !si {
		t.Error("de fábrica", a, si)
	}
	for _, h := range []string{"22:35", "00:05", "07:00"} {
		bien(t, s.PonerHoraSinc(h))
		set, _ = todo(t, db)
		if a, si := HoraSinc(set); a != h || !si {
			t.Errorf("%s se lee %s, %v", h, a, si)
		}
	}
	bien(t, s.PonerHoraSinc(""))
	set, _ = todo(t, db)
	if _, si := HoraSinc(set); si {
		t.Error("no se quita")
	}
	for _, h := range []string{"24:00", "7", "ahora"} {
		if s.PonerHoraSinc(h) == nil {
			t.Error("vale", h)
		}
	}
}

// Las dos listas están escritas en los dos lados. Esto mira que el firmware diga lo mismo.
func TestLasOpcionesSonLasDelFirmware(t *testing.T) {
	b, err := os.ReadFile("../../../firmware/nucleo/agenda.c")
	if err != nil {
		t.Skip("sin el firmware al lado")
	}
	minutos := map[string]string{"Cada 15 min": "15", "Cada 30 min": "30", "Cada hora": "60", "Cada 2 horas": "120",
		"Cada 3 horas": "180", "Cada 6 horas": "360", "Cada 12 horas": "720", "Una vez al día": "1440"}
	for k, nombre := range map[int]string{1: "CASA", 2: "FUERA"} {
		var v []string
		for _, o := range Sinc[k].Opciones {
			v = append(v, minutos[o.Texto])
		}
		if q := nombre + "[] = {" + strings.Join(v, ", ") + "}"; !strings.Contains(string(b), q) {
			t.Errorf("el firmware no tiene %s", q)
		}
	}
	if !strings.Contains(string(b), "case N0_SINC_HORA: return v <= 24;") || !strings.Contains(string(b), "case N0_SINC_MINUTO: return v <= 59;") {
		t.Error("las horas que valen son otras")
	}
}
