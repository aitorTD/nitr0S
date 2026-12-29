package consola

import (
	"errors"
	"fmt"
	"net/http"
	"net/url"
	"strconv"
	"strings"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

// --- Horario --------------------------------------------------------------------
//
// Una semana cada vez: la rejilla en pantallas anchas y, debajo, el día elegido. Lo que se
// añade es de ese día o, marcando días, de todas las semanas; en la lista se dice de qué es
// cada cosa, porque cambiar una clase la cambia en todas.

var mesesLargos = [...]string{"enero", "febrero", "marzo", "abril", "mayo", "junio", "julio",
	"agosto", "septiembre", "octubre", "noviembre", "diciembre"}

func enLetra(f horario.Fecha) string {
	t := f.Time()
	return fmt.Sprintf("%s %d de %s", horario.NombresDias[f.Semana()], t.Day(), mesesLargos[t.Month()-1])
}

type cosaHorario struct {
	horario.Visto
	De, A string
	// Dónde cae en la rejilla, en tantos por ciento.
	Arriba, Alto float64
	Cuando       string // «ahora», «pasado» o nada
	// Lo escrito de verdad: una clase partida por otra cosa se edita entera.
	Original horario.Bloque
}

func (c cosaHorario) Corto() bool { return c.Fin-c.Inicio <= 30 }
func (c cosaHorario) ODe() string { return horario.Hora(c.Original.Inicio) }
func (c cosaHorario) OA() string  { return horario.Hora(c.Original.Fin % horario.Medianoche) }

type diaHorario struct {
	F                           horario.Fecha
	Corto                       string
	Num                         int
	Hoy, Elegido, Propio, Libre bool
	Cosas                       []cosaHorario
}

func (c *Consola) cosasDe(h *horario.Horario, f horario.Fecha) []cosaHorario {
	hoy, min := c.horario.Hoy(), c.horario.Minuto()
	var out []cosaHorario
	for _, v := range h.Dia(f) {
		x := cosaHorario{Visto: v, De: horario.Hora(v.Inicio), A: horario.Hora(v.Fin), Original: v.Bloque}
		if v.DeSemana {
			for _, b := range h.Semana[f.Semana()] {
				if b.Inicio <= v.Inicio && v.Fin <= b.Fin {
					x.Original = b
				}
			}
		}
		switch {
		case f < hoy || f == hoy && v.Fin <= min:
			x.Cuando = "pasado"
		case f == hoy && v.Inicio <= min:
			x.Cuando = "ahora"
		}
		out = append(out, x)
	}
	return out
}

func (c *Consola) verHorario(w http.ResponseWriter, r *http.Request) {
	h, err := c.horario.Leer()
	if err != nil {
		c.fallo(w, err)
		return
	}
	hoy := c.horario.Hoy()
	f, err := horario.LeerFecha(r.URL.Query().Get("dia"), hoy)
	if err != nil {
		f = hoy
	}
	lunes := f.Lunes()
	dias := make([]diaHorario, 7)
	h0, h1 := 24, 0
	for i := range dias {
		d := lunes + horario.Fecha(i)
		_, propio := h.Dias[d]
		dias[i] = diaHorario{F: d, Corto: []string{"Lun", "Mar", "Mié", "Jue", "Vie", "Sáb", "Dom"}[i], Num: d.Time().Day(),
			Hoy: d == hoy, Elegido: d == f, Propio: propio, Libre: h.Dias[d].SinSemana, Cosas: c.cosasDe(h, d)}
		for _, x := range dias[i].Cosas {
			h0, h1 = min(h0, x.Inicio/60), max(h1, (x.Fin+59)/60)
		}
	}
	var horas []int
	if h1 > h0 {
		for k := h0; k < h1; k++ {
			horas = append(horas, k)
		}
		total := float64(60 * (h1 - h0))
		for i := range dias {
			for k := range dias[i].Cosas {
				x := &dias[i].Cosas[k]
				x.Arriba, x.Alto = 100*float64(x.Inicio-60*h0)/total, 100*float64(x.Fin-x.Inicio)/total
			}
		}
	}
	dom := lunes + 6
	c.render(w, r, "horario.html", map[string]any{
		"Dias": dias, "Dia": dias[f.Semana()], "Letra": enLetra(f), "Hoy": hoy, "EsHoy": f == hoy, "Pasado": f < hoy,
		"Horas": horas, "Nombre": horario.NombresDias[f.Semana()],
		"Rango":    fmt.Sprintf("%d %s – %d %s", lunes.Time().Day(), mesCorto(lunes), dom.Time().Day(), mesCorto(dom)),
		"Anterior": f - 7, "Siguiente": f + 7, "Actual": lunes == hoy.Lunes(), "NombresDias": horario.NombresDias, "Plural": plural(horario.NombresDias[f.Semana()]),
		"MaxTitulo": horario.MaxTitulo, "MaxLugar": horario.MaxLugar, "Desde": horaDeRejilla(r.URL.Query().Get("desde")),
	})
}

// horaDeRejilla es la que se ha tocado en la rejilla, para dejarla puesta al añadir. La de
// fin va una hora detrás.
func horaDeRejilla(s string) []string {
	m, err := horario.Minuto(s, false)
	if err != nil {
		return nil
	}
	return []string{horario.Hora(m), horario.Hora((m + 60) % horario.Medianoche)}
}

func plural(dia string) string {
	if strings.HasSuffix(dia, "s") {
		return dia
	}
	return dia + "s"
}

func mesCorto(f horario.Fecha) string { return mesesLargos[f.Time().Month()-1][:3] }

func (c *Consola) cambiarHorario(w http.ResponseWriter, r *http.Request, bien string, f func(*horario.Horario) error) {
	destino := "/horario?dia=" + url.QueryEscape(r.FormValue("dia"))
	err := c.horario.Cambiar(horario.Autor{ID: c.cfg.ServerID, Tipo: opfmt.AuthorConsole}, f)
	var no *horario.Error
	switch {
	case errors.As(err, &no):
		c.ir(w, r, destino, "No se ha guardado. "+frase(no.Mensaje))
	case err != nil:
		c.fallo(w, err)
	default:
		c.avisar(r, aviso{Texto: bien})
		c.ir(w, r, destino, "")
	}
}

func bloqueDe(r *http.Request) (horario.Bloque, error) {
	b := horario.Bloque{Titulo: r.FormValue("titulo"), Lugar: r.FormValue("lugar")}
	var err error
	if b.Inicio, err = horario.Minuto(r.FormValue("inicio"), false); err != nil {
		return b, err
	}
	b.Fin, err = horario.Minuto(r.FormValue("fin"), true)
	return b, err
}

// crearBloque lo pone en el día que se mira o, si se marcan días, en todas sus semanas.
func (c *Consola) crearBloque(w http.ResponseWriter, r *http.Request) {
	b, malo := bloqueDe(r)
	c.cambiarHorario(w, r, "Añadido.", func(h *horario.Horario) error {
		if malo != nil {
			return malo
		}
		if dias := r.Form["cada"]; len(dias) > 0 {
			for _, s := range dias {
				if d, err := strconv.Atoi(s); err == nil && d >= 0 && d < 7 {
					h.Semana[d] = append(h.Semana[d], b)
				}
			}
			return nil
		}
		f, err := horario.LeerFecha(r.FormValue("dia"), c.horario.Hoy())
		if err != nil {
			return err
		}
		d := h.Dias[f]
		d.Bloques = append(d.Bloques, b)
		h.Dias[f] = d
		return nil
	})
}

var errYaNoEsta = &horario.Error{Codigo: "NO-ESTA", Mensaje: "esa actividad ya no está en el horario"}

// quitarDe saca el que empieza a esa hora. No puede haber dos.
func quitarDe(bs []horario.Bloque, inicio int) ([]horario.Bloque, error) {
	for i, b := range bs {
		if b.Inicio == inicio {
			return append(append([]horario.Bloque{}, bs[:i]...), bs[i+1:]...), nil
		}
	}
	return nil, errYaNoEsta
}

// tocarBloque cambia o quita uno. `ambito` dice de dónde: de la semana, solo del día, o
// «salvo»: quitar una clase solo ese día, que lo despega de la semana.
func (c *Consola) tocarBloque(w http.ResponseWriter, r *http.Request) {
	quitar, bien := r.FormValue("quitar") != "", "Guardado."
	if quitar {
		bien = "Quitado."
	}
	b, malo := bloqueDe(r)
	c.cambiarHorario(w, r, bien, func(h *horario.Horario) error {
		f, err := horario.LeerFecha(r.FormValue("dia"), c.horario.Hoy())
		if err != nil {
			return err
		}
		era, err := strconv.Atoi(r.FormValue("era"))
		if err != nil {
			return errYaNoEsta
		}
		if !quitar && malo != nil {
			return malo
		}
		if r.FormValue("quitar") == "salvo" {
			var quedan []horario.Bloque
			for _, x := range c.cosasDe(h, f) {
				if !x.DeSemana || x.Original.Inicio != era {
					quedan = append(quedan, x.Bloque)
				}
			}
			h.Dias[f] = horario.Dia{SinSemana: true, Bloques: quedan}
			return nil
		}
		d := h.Dias[f]
		bs := d.Bloques
		if r.FormValue("ambito") == "semana" {
			bs = h.Semana[f.Semana()]
		}
		if bs, err = quitarDe(bs, era); err != nil {
			return err
		}
		if !quitar {
			bs = append(bs, b)
		}
		if r.FormValue("ambito") == "semana" {
			h.Semana[f.Semana()] = bs
			return nil
		}
		d.Bloques = bs
		h.Dias[f] = d
		return nil
	})
}

// diaHorarioA deja el día sin la semana, o lo devuelve a ella.
func (c *Consola) diaHorarioA(w http.ResponseWriter, r *http.Request) {
	seguir := r.FormValue("seguir") != ""
	bien := "Ese día queda libre. El horario semanal no se aplica."
	if seguir {
		bien = "Se ha restaurado el horario semanal en ese día."
	}
	c.cambiarHorario(w, r, bien, func(h *horario.Horario) error {
		f, err := horario.LeerFecha(r.FormValue("dia"), c.horario.Hoy())
		if err != nil {
			return err
		}
		if seguir {
			delete(h.Dias, f)
			return nil
		}
		d := h.Dias[f]
		d.SinSemana = true
		h.Dias[f] = d
		return nil
	})
}
