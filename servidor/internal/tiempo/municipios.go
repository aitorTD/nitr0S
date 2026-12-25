package tiempo

import (
	_ "embed"
	"fmt"
	"math"
	"sort"
	"strconv"
	"strings"
	"sync"
)

// --- Los municipios ---------------------------------------------------------------
//
// AEMET da la previsión por municipios y los conoce por su código del INE. Con la lista dentro se
// buscan sin preguntar a nadie, y la posición de quien mira el panel no sale de la Pi.

// La escribe herramientas/municipios.py.
//
//go:embed municipios.tsv
var lista string

type municipio struct {
	codigo, nombre string
	lat, lon       float64
	extiende       float64 // km; crece con sus habitantes
	claves         []clave // cómo se le llama
	todo           string  // las claves, la provincia y la comunidad, con un espacio delante
}

type clave struct{ llano, dicho string }

var municipios = sync.OnceValue(func() []municipio {
	var ms []municipio
	for l := range strings.Lines(lista) {
		c := strings.Split(strings.TrimRight(l, "\n"), "\t")
		if len(c) < 5 || l[0] == '#' {
			continue
		}
		m := municipio{codigo: c[0], nombre: c[1]}
		m.lat, _ = strconv.ParseFloat(c[2], 64)
		m.lon, _ = strconv.ParseFloat(c[3], 64)
		m.extiende, _ = strconv.ParseFloat(c[4], 64)
		m.extiende /= 10
		nombres := c[1:2]
		if len(c) > 5 {
			nombres = append(nombres[:1:1], strings.Split(c[5], "|")...)
		}
		for _, dicho := range nombres {
			n := llano(dicho)
			m.claves = append(m.claves, clave{n, dicho})
			m.todo += " " + n
			// «La Zubia» también es «Zubia».
			if a, resto, ok := strings.Cut(n, " "); ok && articulos[a] {
				m.claves = append(m.claves, clave{resto, dicho})
			}
		}
		p := provincias[m.codigo[:2]]
		m.todo += " " + llano(p[0]+" "+p[1])
		ms = append(ms, m)
	}
	return ms
})

func (m *municipio) lugar() Lugar {
	l := Lugar{Codigo: m.codigo, Nombre: m.nombre, Lat: m.lat, Lon: m.lon}
	// La provincia distingue a los que se llaman igual; de la capital no diría nada nuevo.
	for _, r := range provincias[m.codigo[:2]] {
		if llano(r) != llano(m.nombre) {
			l.Region = r
			break
		}
	}
	return l
}

func porCodigo(codigo string) (Lugar, bool) {
	ms := municipios()
	i := sort.Search(len(ms), func(i int) bool { return ms[i].codigo >= codigo })
	if i == len(ms) || ms[i].codigo != codigo {
		return Lugar{}, false
	}
	return ms[i].lugar(), true
}

const topeLugares = 8

// Hallado es un municipio y, si no se le ha encontrado por su nombre, por cuál: otra lengua, el que
// tuvo o el del pueblo que se ha separado de él.
type Hallado struct {
	Lugar
	Por string `json:"encontrado_por,omitempty"`
}

// Buscar da los municipios que se llaman así, primero los que mejor encajan y, entre iguales, los
// más grandes. Vale el nombre en cualquiera de sus lenguas, empezado o con la provincia detrás.
func Buscar(texto string) []Hallado {
	q := llano(texto)
	if len(q) < 2 {
		return nil
	}
	type hallado struct {
		*municipio
		encaja int
		por    string
	}
	var hs []hallado
	palabras := strings.Fields(q)
	ms := municipios()
	for i := range ms {
		if e, por := ms[i].encaja(q, palabras); e >= 0 {
			hs = append(hs, hallado{&ms[i], e, por})
		}
	}
	sort.SliceStable(hs, func(i, j int) bool {
		if hs[i].encaja != hs[j].encaja {
			return hs[i].encaja < hs[j].encaja
		}
		return hs[i].extiende > hs[j].extiende
	})
	var ls []Hallado
	for _, h := range hs[:min(len(hs), topeLugares)] {
		l := Hallado{Lugar: h.lugar()}
		if h.por != l.Nombre {
			l.Por = h.por
		}
		ls = append(ls, l)
	}
	return ls
}

// encaja es 0 si se llama así, 1 si empieza así, 2 si empieza así una de sus palabras y 3 si están
// todas, contando la provincia y la comunidad, y por qué nombre. -1, si no es.
func (m *municipio) encaja(q string, palabras []string) (mejor int, por string) {
	mejor, por = -1, m.nombre
	for _, c := range m.claves {
		e := -1
		switch {
		case c.llano == q:
			return 0, c.dicho
		case strings.HasPrefix(c.llano, q):
			e = 1
		case strings.Contains(c.llano, " "+q):
			e = 2
		}
		if e > 0 && (mejor < 0 || e < mejor) {
			mejor, por = e, c.dicho
		}
	}
	if mejor > 0 || len(palabras) < 2 {
		return mejor, por
	}
	for _, p := range palabras {
		if !strings.Contains(m.todo, " "+p) {
			return -1, ""
		}
	}
	mas := 0
	for _, c := range m.claves {
		n := 0
		for _, p := range palabras {
			if strings.Contains(" "+c.llano, " "+p) {
				n++
			}
		}
		if n > mas {
			mas, por = n, c.dicho
		}
	}
	return 3, por
}

// Más lejos que esto de cualquier pueblo no se está en España, ni al lado.
const lejos = 40 // km

// Cercano da el municipio en el que cae un punto, o el de al lado: no hay límites, solo dónde está
// cada pueblo. A la distancia se le quita lo que se extiende, que si no el norte de Madrid sale en
// Alcobendas; así acierta 93 de cada 100 veces, y 86 sin quitarlo.
func Cercano(lat, lon float64) (Lugar, error) {
	if !(math.Abs(lat) <= 90) || !(math.Abs(lon) <= 180) { // así tampoco pasa un NaN
		return Lugar{}, fmt.Errorf("%w: la latitud va de -90 a 90 y la longitud de -180 a 180", ErrLugar)
	}
	var mejor *municipio
	menos := math.Inf(1)
	ms := municipios()
	for i := range ms {
		m := &ms[i]
		if d := distancia(lat, lon, m.lat, m.lon); d < lejos && d-m.extiende < menos {
			mejor, menos = m, d-m.extiende
		}
	}
	if mejor == nil {
		return Lugar{}, fmt.Errorf("%w: AEMET solo da la previsión de los municipios de España", ErrLugar)
	}
	return mejor.lugar(), nil
}

// distancia en kilómetros.
func distancia(lat, lon, lat2, lon2 float64) float64 {
	const r = math.Pi / 180
	a, b := math.Sin((lat2-lat)*r/2), math.Sin((lon2-lon)*r/2)
	return 12742 * math.Asin(math.Sqrt(a*a+math.Cos(lat*r)*math.Cos(lat2*r)*b*b))
}

var sinSignos = strings.NewReplacer("á", "a", "à", "a", "â", "a", "ä", "a", "é", "e", "è", "e", "ê", "e", "ë", "e",
	"í", "i", "ì", "i", "î", "i", "ï", "i", "ó", "o", "ò", "o", "ô", "o", "ö", "o", "ú", "u", "ù", "u", "û", "u", "ü", "u",
	"ñ", "n", "ç", "c", "·", "")

// llano lo deja en minúsculas, sin tildes ni signos: «L'Alcúdia» es «l alcudia».
func llano(s string) string {
	s = strings.Map(func(r rune) rune {
		if r >= 'a' && r <= 'z' || r >= '0' && r <= '9' {
			return r
		}
		return ' '
	}, sinSignos.Replace(strings.ToLower(s)))
	return strings.Join(strings.Fields(s), " ")
}

var articulos = map[string]bool{"el": true, "la": true, "los": true, "las": true, "l": true, "els": true, "les": true,
	"es": true, "sa": true, "ses": true, "a": true, "o": true, "as": true, "os": true}

// provincias, por las dos primeras cifras del código, con su comunidad.
var provincias = map[string][2]string{
	"01": {"Álava", "País Vasco"}, "02": {"Albacete", "Castilla-La Mancha"}, "03": {"Alicante", "Comunitat Valenciana"},
	"04": {"Almería", "Andalucía"}, "05": {"Ávila", "Castilla y León"}, "06": {"Badajoz", "Extremadura"},
	"07": {"Illes Balears", ""}, "08": {"Barcelona", "Cataluña"}, "09": {"Burgos", "Castilla y León"},
	"10": {"Cáceres", "Extremadura"}, "11": {"Cádiz", "Andalucía"}, "12": {"Castellón", "Comunitat Valenciana"},
	"13": {"Ciudad Real", "Castilla-La Mancha"}, "14": {"Córdoba", "Andalucía"}, "15": {"A Coruña", "Galicia"},
	"16": {"Cuenca", "Castilla-La Mancha"}, "17": {"Girona", "Cataluña"}, "18": {"Granada", "Andalucía"},
	"19": {"Guadalajara", "Castilla-La Mancha"}, "20": {"Gipuzkoa", "País Vasco"}, "21": {"Huelva", "Andalucía"},
	"22": {"Huesca", "Aragón"}, "23": {"Jaén", "Andalucía"}, "24": {"León", "Castilla y León"},
	"25": {"Lleida", "Cataluña"}, "26": {"La Rioja", ""}, "27": {"Lugo", "Galicia"},
	"28": {"Madrid", "Comunidad de Madrid"}, "29": {"Málaga", "Andalucía"}, "30": {"Murcia", "Región de Murcia"},
	"31": {"Navarra", ""}, "32": {"Ourense", "Galicia"}, "33": {"Asturias", ""},
	"34": {"Palencia", "Castilla y León"}, "35": {"Las Palmas", "Canarias"}, "36": {"Pontevedra", "Galicia"},
	"37": {"Salamanca", "Castilla y León"}, "38": {"Santa Cruz de Tenerife", "Canarias"}, "39": {"Cantabria", ""},
	"40": {"Segovia", "Castilla y León"}, "41": {"Sevilla", "Andalucía"}, "42": {"Soria", "Castilla y León"},
	"43": {"Tarragona", "Cataluña"}, "44": {"Teruel", "Aragón"}, "45": {"Toledo", "Castilla-La Mancha"},
	"46": {"Valencia", "Comunitat Valenciana"}, "47": {"Valladolid", "Castilla y León"}, "48": {"Bizkaia", "País Vasco"},
	"49": {"Zamora", "Castilla y León"}, "50": {"Zaragoza", "Aragón"}, "51": {"Ceuta", ""}, "52": {"Melilla", ""},
}
