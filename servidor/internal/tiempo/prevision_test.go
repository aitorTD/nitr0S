package tiempo

import (
	"bytes"
	"context"
	"fmt"
	"net/http"
	"strings"
	"testing"
	"time"
)

func lista(n int, f func(int) string) string {
	v := make([]string, n)
	for i := range v {
		v[i] = f(i)
	}
	return "[" + strings.Join(v, ",") + "]"
}

// Una respuesta con la forma de la de Open-Meteo: dos días buenos y un tercero al que
// el modelo no llega.
func semana() string {
	return fmt.Sprintf(`{"utc_offset_seconds":3600,
	 "current":{"time":"2026-12-22T21:45","temperature_2m":6.2,"relative_humidity_2m":80,"weather_code":71},
	 "daily":{"time":["2026-12-22","2026-12-23","2026-12-24"],
	  "weather_code":[63,0,null],"temperature_2m_max":[12.6,-0.4,null],"temperature_2m_min":[3.4,-3.6,null],
	  "precipitation_probability_max":[85,null,null],"precipitation_sum":[4.25,0,null],
	  "wind_speed_10m_max":[18.4,7,null],
	  "sunrise":["2026-12-22T08:21","2026-12-23T08:21","2026-12-24T08:22"],
	  "sunset":["2026-12-22T18:01","2026-12-23T18:02","2026-12-24T18:02"]},
	 "hourly":{"temperature_2m":%s,"relative_humidity_2m":%s,"precipitation_probability":%s,"weather_code":%s}}`,
		lista(72, func(i int) string {
			if i >= 48 {
				return "null"
			}
			return fmt.Sprint(i)
		}),
		lista(72, func(int) string { return "60" }),
		lista(72, func(i int) string { return fmt.Sprint(i % 24) }),
		lista(72, func(i int) string {
			if i == 4 {
				return "95"
			}
			return "3"
		}))
}

func TestPrevision(t *testing.T) {
	var pedido string
	s, srv := servicioContra(t, func(w http.ResponseWriter, r *http.Request) {
		pedido = r.URL.RawQuery
		w.Write([]byte(semana()))
	})
	// La dirección de verdad, contra el servidor de mentira.
	s.origen = srv.URL + strings.TrimPrefix(Nuevo().origen, "https://api.open-meteo.com")
	d, err := s.Actual(context.Background())
	if err != nil {
		t.Fatal(err)
	}
	if !strings.Contains(pedido, "timezone=Europe%2FMadrid") {
		t.Errorf("la consulta salió mal escrita: %s", pedido)
	}
	if q := time.Date(2026, 12, 22, 20, 45, 0, 0, time.UTC).Unix(); d.MedidoEn != q {
		t.Errorf("medido %d, quería %d: la hora de Madrid no es UTC", d.MedidoEn, q)
	}
	p := d.Prevision
	if d.Cielo != CieloNieve || p == nil || len(p.Dias) != 2 || len(p.Tramos) != 16 {
		t.Fatalf("cielo %d, previsión %+v", d.Cielo, p)
	}
	if q := (Dia{CieloLluvia, 13, 3, 85, 43, 18, 60, 8*60 + 21, 18*60 + 1}); p.Dias[0] != q {
		t.Errorf("día 0 %+v, quería %+v", p.Dias[0], q)
	}
	if x := p.Dias[1]; x.Cielo != CieloNublado || x.Max != 0 || x.Min != -4 || x.Prob != SinDato {
		t.Errorf("día 1 %+v", x)
	}
	if q := (Tramo{CieloTormenta, 4, 5}); p.Tramos[1] != q {
		t.Errorf("tramo de las 3 %+v, quería %+v", p.Tramos[1], q)
	}
	b := p.Bytes()
	if len(b) != 7+len(Ciudad)+2*12+16*3 {
		t.Errorf("ocupa %d bytes", len(b))
	}
	if !bytes.HasPrefix(b, []byte{1, 4, 0x51, 0x49, 2, 16, 7}) {
		t.Errorf("la cabecera es % x", b[:7])
	}
}

func TestSinPrevisionQuedaLaMedida(t *testing.T) {
	s, _ := servicioContra(t, func(w http.ResponseWriter, r *http.Request) { w.Write([]byte(cuerpoOK)) })
	if d, err := s.Actual(context.Background()); err != nil || d.Prevision != nil || d.Grados != 13 {
		t.Errorf("%+v %v", d, err)
	}
}

// El mismo vector que PREVISION en firmware/pruebas/test_nucleo.c.
func TestVectorDelAparato(t *testing.T) {
	p := Prevision{Desfase: 3600, Primer: time.Date(2026, 12, 22, 0, 0, 0, 0, time.UTC), Ciudad: "Granada",
		Dias: []Dia{{CieloLluvia, 13, 3, 85, 43, 18, 60, 501, 1081},
			{CieloDespejado, 0, -4, SinDato, 0, 7, SinDato, 501, 1082}}}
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
}
