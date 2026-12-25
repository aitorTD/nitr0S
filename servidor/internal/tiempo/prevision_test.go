package tiempo

import (
	"bytes"
	"testing"
	"time"
)

// Los mismos vectores que PREVISION y DETALLE en firmware/pruebas/test_nucleo.c.
func TestVectorDelAparato(t *testing.T) {
	p := Prevision{Desfase: 3600, Primer: time.Date(2026, 12, 22, 0, 0, 0, 0, time.UTC), Ciudad: "Granada",
		Elaborada: time.Date(2026, 12, 22, 9, 3, 7, 0, madrid),
		Dias: []Dia{{CieloLluvia, 13, 3, 85, 43, 18, 60, 501, 1081, [2]Mitad{sinMitad, {CieloLluvia, 85}}},
			{CieloDespejado, 0, -4, SinDato, SinLitros, 7, SinDato, 501, 1082, [2]Mitad{{CieloNiebla, 5}, {CieloDespejado, SinDato}}}}}
	for i := int8(0); i < 7; i++ {
		p.Tramos = append(p.Tramos, Tramo{CieloNublado, 1 + 3*i, byte(2 + 3*i)})
	}
	p.Tramos = append(p.Tramos, Tramo{CieloDespejado, 22, 0}, Tramo{CieloNieve, -2, SinDato})
	p.Tramos[0].Prob = 1
	quiero := append([]byte{1, 4, 0x51, 0x49, 2, 9, 7}, "Granada"...)
	quiero = append(quiero,
		5, 13, 3, 85, 0, 43, 18, 60, 0x01, 0xF5, 0x04, 0x39,
		0, 0, 0xFC, 255, 0, 0, 7, 255, 0x01, 0xF5, 0x04, 0x3A,
		2, 1, 1, 2, 4, 5, 2, 7, 8, 2, 10, 11, 2, 13, 14, 2, 16, 17, 2, 19, 20, 0, 22, 0,
		7, 0xFE, 255)
	if b := p.Bytes(); !bytes.Equal(b, quiero) {
		t.Errorf("% x\nquería\n% x", b, quiero)
	}
	if b, q := p.Detalle(), []byte{1, 0x51, 0x49, 0x6B, 0x2A, 0x2E, 0xBB, 1, 2, 255, 255, 5, 85, 3, 5, 0, 255}; !bytes.Equal(b, q) {
		t.Errorf("detalle % x\nquería  % x", b, q)
	}
}

func TestRedondeaTambienEnNegativo(t *testing.T) {
	for _, c := range []struct {
		v    float64
		quie int
	}{{13.4, 13}, {13.5, 14}, {-3.4, -3}, {-3.5, -4}, {0, 0}} {
		if got := redondear(c.v); got != c.quie {
			t.Errorf("redondear(%v) = %d, quería %d", c.v, got, c.quie)
		}
	}
}
