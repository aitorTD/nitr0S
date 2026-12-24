package ajustes

import (
	"fmt"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
)

// --- Cuándo se sincroniza solo ------------------------------------------------------
//
// Lo mismo que Ajustes › Sincronizar en el aparato. Los valores son los octetos de
// firmware/nucleo/agenda.{h,c}, y los textos, los suyos.

const idSinc uint64 = 10 // más su puesto en Sinc

type Opcion struct {
	Valor int
	Texto string
}

type Sincro struct {
	Clave, Nombre string
	Fabrica       int
	Opciones      []Opcion
}

func lista(textos ...string) (out []Opcion) {
	for i, t := range textos {
		out = append(out, Opcion{i, t})
	}
	return out
}

var Sinc = [...]Sincro{
	{"sola", "Automática", 1, []Opcion{{1, "Activada"}, {0, "Desactivada"}}},
	{"casa", "En casa", 1, lista("Cada 15 min", "Cada 30 min", "Cada hora", "Cada 2 horas", "Cada 3 horas")},
	{"fuera", "Fuera de casa", 2, lista("Cada 30 min", "Cada hora", "Cada 3 horas", "Cada 6 horas", "Cada 12 horas", "Una vez al día")},
	// La hora y el minuto de la de cada día no tienen lista: se escriben. La hora va de 1 a 24,
	// que son las 0:00, y 0 es que no hay.
	{"hora", "Todos los días", 7, nil},
	{"minuto", "Todos los días", 0, nil},
}

const sincHora, sincMinuto = 3, 4

func (s Sincro) vale(v int) bool {
	switch s.Clave {
	case "hora":
		return v >= 0 && v <= 24
	case "minuto":
		return v >= 0 && v <= 59
	}
	for _, o := range s.Opciones {
		if o.Valor == v {
			return true
		}
	}
	return false
}

// ValorSinc es lo elegido en Sinc[k]. Algo que esta Pi no conozca es lo de fábrica.
func ValorSinc(set *merge.Set, k int) int {
	if v, ok := valor(set, idSinc+uint64(k)); ok && Sinc[k].vale(v) {
		return v
	}
	return Sinc[k].Fabrica
}

func (s *Servicio) PonerSinc(k, v int) error {
	if k < 0 || k >= len(Sinc) || !Sinc[k].vale(v) {
		return fmt.Errorf("ese valor no está entre los que hay")
	}
	return s.poner(idSinc+uint64(k), byte(v), Sinc[k].Fabrica)
}

// HoraSinc es a qué hora se sincroniza cada día, como «07:00», y si lo hace. Aunque no, dice
// la que se le va a proponer.
func HoraSinc(set *merge.Set) (string, bool) {
	h, m := ValorSinc(set, sincHora), ValorSinc(set, sincMinuto)
	if h == 0 {
		return fmt.Sprintf("%02d:%02d", Sinc[sincHora].Fabrica, m), false
	}
	return fmt.Sprintf("%02d:%02d", h%24, m), true
}

// PonerHoraSinc guarda «22:35», o que no haya ninguna si `txt` está vacío.
func (s *Servicio) PonerHoraSinc(txt string) error {
	if txt == "" {
		return s.PonerSinc(sincHora, 0)
	}
	t, err := time.Parse("15:04", txt)
	if err != nil {
		return fmt.Errorf("«%s» no es una hora", txt)
	}
	h := t.Hour()
	if h == 0 {
		h = 24
	}
	if err := s.PonerSinc(sincMinuto, t.Minute()); err != nil {
		return err
	}
	return s.PonerSinc(sincHora, h)
}

// EsperaSinc dice si hay algo de esto que `pendiente` da por no entregado.
func EsperaSinc(set *merge.Set, pendiente func(*merge.Entity) bool) bool {
	for k := range Sinc {
		if e, ok := set.Entity(entidad(idSinc + uint64(k))); ok && pendiente(e) {
			return true
		}
	}
	return false
}
