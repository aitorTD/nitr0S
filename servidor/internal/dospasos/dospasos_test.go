package dospasos

import (
	"bytes"
	"strings"
	"testing"
	"time"
)

// Los ejemplos de la RFC 6238, que son de ocho cifras: aquí, las seis últimas.
func TestLosDeLaRFC(t *testing.T) {
	s := []byte("12345678901234567890")
	for seg, quiere := range map[int64]string{
		59: "287082", 1111111109: "081804", 1111111111: "050471", 1234567890: "005924", 2000000000: "279037", 20000000000: "353130",
	} {
		if c := Codigo(s, time.Unix(seg, 0)); c != quiere {
			t.Errorf("en %d da %s y es %s", seg, c, quiere)
		}
	}
}

func TestValeElDeAhoraYLosDeAlLado(t *testing.T) {
	s, ya := Nuevo(), time.Unix(1_800_000_000, 0)
	for d, vale := range map[int]bool{-60: false, -30: true, 0: true, 30: true, 60: false} {
		c := Codigo(s, ya.Add(time.Duration(d)*time.Second))
		i, ok := Cual(s, c[:3]+" "+c[3:], ya)
		if ok != vale || ok && i != (ya.Unix()+int64(d))/Dura {
			t.Errorf("el de %+d s: %v, intervalo %d", d, ok, i)
		}
	}
	for _, malo := range []string{"", "12345", "1234567", "abcdef"} {
		if _, ok := Cual(s, malo, ya); ok {
			t.Errorf("%q vale", malo)
		}
	}
}

func TestLosDeRecuperacion(t *testing.T) {
	cs, vistos := NuevosRecuperacion(), map[string]bool{}
	for _, c := range cs {
		if len(c) != 14 || !EsRecuperacion(c) || vistos[c] {
			t.Errorf("%q no es un código, o se repite", c)
		}
		vistos[c] = true
	}
	if len(cs) != NRecuperacion {
		t.Errorf("son %d", len(cs))
	}
	if !bytes.Equal(Huella("0123-1abc-dEfg"), Huella(" o1231ABC defg ")) || !bytes.Equal(Huella("1110"), Huella("IlLo")) {
		t.Error("escrito a mano tiene que ser el mismo")
	}
	if EsRecuperacion("123 456") {
		t.Error("ese es de la app")
	}
}

func TestLaDireccionYElDibujo(t *testing.T) {
	s := []byte("12345678901234567890")
	u := URL(s, "quien sea")
	if u != "otpauth://totp/nitr0S:quien%20sea?secret=GEZDGNBVGY3TQOJQGEZDGNBVGY3TQOJQ&issuer=nitr0S" {
		t.Error(u)
	}
	if c := Clave(s); c != "GEZD GNBV GY3T QOJQ GEZD GNBV GY3T QOJQ" {
		t.Error(c)
	}
	d, lado, err := Dibujo(u)
	if err != nil || lado < 29 || !strings.HasPrefix(d, "M4 4h7v1h-7z") {
		t.Errorf("no es un QR: %d, %v", lado, err)
	}
}
