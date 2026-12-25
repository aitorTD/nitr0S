package tiempo

import (
	"math"
	"time"
)

func zona(nombre string) *time.Location {
	l, err := time.LoadLocation(nombre)
	if err != nil {
		panic(err) // va dentro, con time/tzdata
	}
	return l
}

var madrid, canarias = zona("Europe/Madrid"), zona("Atlantic/Canary")

func zonaDe(codigo string) *time.Location {
	if codigo[:2] == "35" || codigo[:2] == "38" {
		return canarias
	}
	return madrid
}

// sol da a qué hora sale y se pone un día, en minutos desde la medianoche de allí. AEMET solo lo
// dice de los días que da por horas. Es la ecuación del amanecer, que se queda a menos de un minuto de lo suyo.
func sol(dia int, l Lugar) (sale, pone uint16) {
	const g = math.Pi / 180
	j := float64(dia-10957) - l.Lon/360 // el mediodía de allí, en días desde el 1-1-2000
	m := (357.5291 + 0.98560028*j) * g
	lambda := m + (1.9148*math.Sin(m)+0.02*math.Sin(2*m)+0.0003*math.Sin(3*m)+282.9372)*g
	mediodia := float64(dia) + 0.5 - l.Lon/360 + 0.0053*math.Sin(m) - 0.0069*math.Sin(2*lambda)
	declina := math.Asin(math.Sin(lambda) * math.Sin(23.4397*g))
	medio := math.Acos((math.Sin(-0.833*g)-math.Sin(l.Lat*g)*math.Sin(declina))/(math.Cos(l.Lat*g)*math.Cos(declina))) / g / 360
	minuto := func(d float64) uint16 {
		t := time.Unix(int64(d*86400), 0).In(zonaDe(l.Codigo))
		return uint16(t.Hour()*60 + t.Minute())
	}
	return minuto(mediodia - medio), minuto(mediodia + medio)
}
