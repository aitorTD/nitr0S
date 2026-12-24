package ajustes

import (
	"fmt"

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
	{"manana", "Por la mañana", 7, func() []Opcion {
		out := []Opcion{{0, "No"}}
		for h := 5; h <= 11; h++ {
			out = append(out, Opcion{h, fmt.Sprintf("A las %d:00", h)})
		}
		return out
	}()},
}

func (s Sincro) vale(v int) bool {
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

// EsperaSinc dice si hay algo de esto que `pendiente` da por no entregado.
func EsperaSinc(set *merge.Set, pendiente func(*merge.Entity) bool) bool {
	for k := range Sinc {
		if e, ok := set.Entity(entidad(idSinc + uint64(k))); ok && pendiente(e) {
			return true
		}
	}
	return false
}
