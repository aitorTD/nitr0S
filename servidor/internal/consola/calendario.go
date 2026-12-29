package consola

import (
	"errors"
	"net/http"
	"net/url"
	"sort"
	"strconv"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/calendario"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/repetir"
)

// --- Calendario ------------------------------------------------------------------
//
// Lo mismo que en el aparato: el mes arriba, con un punto bajo los días que tienen algo, y
// debajo lo del día elegido, que aquí además se escribe. Los recordatorios salen con un aro en
// vez de un punto, y se cambian en su página.

type diaMes struct {
	F                          calendario.Fecha
	Num                        int
	Hoy, Elegido, Finde, Fuera bool
	N                          int // eventos, hasta 3
	Avisa                      bool
	Dice                       string
}

type eventoVisto struct {
	calendario.Evento
	Cuando string
	Aviso  bool   // es un recordatorio
	Cada   string // «cada semana»
}

// avisosEntre son los recordatorios sin hacer que tocan de `de` a `a`, los dos inclusive, con
// todas sus veces. Los diarios no: llenarían el mes de aros.
func avisosEntre(fs []fila, de, a horario.Fecha) []eventoVisto {
	var out []eventoVisto
	for _, f := range fs {
		if f.cuando <= 0 || f.modo == repetir.Dia {
			continue
		}
		for g := f; ; {
			m, d := g.enSuDia()
			if d > a {
				break
			}
			if d >= de {
				out = append(out, eventoVisto{calendario.Evento{Titulo: f.Texto, Dia: d, Hasta: d, Inicio: m, Fin: calendario.SinHora},
					horario.Hora(m), true, f.Cada})
			}
			if f.modo == repetir.No {
				break
			}
			// De golpe hasta el día antes de lo que se mira.
			g.cuando = repetir.Siguiente(f.modo, f.diaMes, f.cuando, max(g.cuando, (int64(de)-2)*86400), time.Local)
		}
	}
	return out
}

// empieza ordena lo de un día: lo que dura todo el día o viene de antes, delante.
func (e eventoVisto) empieza(f calendario.Fecha) int {
	if e.Dia != f || e.Inicio == calendario.SinHora {
		return -1
	}
	return e.Inicio
}

func (e eventoVisto) DeHora() string { return horaCampo(e.Inicio) }
func (e eventoVisto) AHora() string  { return horaCampo(e.Fin) }
func (e eventoVisto) Largo() bool    { return e.Hasta != e.Dia }
func (e eventoVisto) Fechas() string {
	return diaCorto(e.Dia) + " – " + diaCorto(e.Hasta)
}

func diaCorto(f calendario.Fecha) string {
	return strconv.Itoa(f.Time().Day()) + " " + mesCorto(f)
}

func horaCampo(m int) string {
	if m == calendario.SinHora {
		return ""
	}
	return horario.Hora(m % horario.Medianoche)
}

func vistos(es []calendario.Evento, f calendario.Fecha) []eventoVisto {
	var out []eventoVisto
	for _, e := range calendario.DelDia(es, f) {
		out = append(out, eventoVisto{Evento: e, Cuando: e.EnDia(f)})
	}
	return out
}

// proximos son los que vienen después de ese día, por orden.
func proximos(es []calendario.Evento, rs []fila, f calendario.Fecha, tope int) []eventoVisto {
	var out []eventoVisto
	for _, e := range es {
		if e.Dia > f {
			out = append(out, eventoVisto{Evento: e, Cuando: e.EnDia(e.Dia)})
		}
	}
	// De los recordatorios que se repiten, solo la próxima vez.
	for _, r := range rs {
		if a := avisosEntre([]fila{r}, f+1, f+400); len(a) > 0 {
			out = append(out, a[0])
		}
	}
	sort.SliceStable(out, func(i, j int) bool {
		a, b := out[i], out[j]
		return a.Dia < b.Dia || a.Dia == b.Dia && a.Inicio < b.Inicio
	})
	return out[:min(len(out), tope)]
}

func (e eventoVisto) EnLetra() string { return semana[e.Dia.Time().Weekday()] + " " + diaCorto(e.Dia) }

func (c *Consola) verCalendario(w http.ResponseWriter, r *http.Request) {
	es, err := c.calendario.Leer()
	if err != nil {
		c.fallo(w, err)
		return
	}
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	rs := vista(c.filas(set, tareas, 0), verPendientes)
	_, hasta, err := c.calendario.Ventana()
	if err != nil {
		c.fallo(w, err)
		return
	}
	hoy := c.calendario.Hoy()
	f, err := horario.LeerFecha(r.URL.Query().Get("dia"), hoy)
	if err != nil {
		f = hoy
	}
	a, m, d := f.Time().Date()
	uno := horario.FechaDe(time.Date(a, m, 1, 0, 0, 0, 0, time.UTC))
	otro := horario.FechaDe(time.Date(a, m+1, 1, 0, 0, 0, 0, time.UTC))
	avisos := map[calendario.Fecha]int{}
	for _, a := range avisosEntre(rs, uno.Lunes(), otro+7) {
		avisos[a.Dia]++
	}
	var dias []diaMes
	for x := uno.Lunes(); x < otro || x.Semana() != 0; x++ {
		n := len(calendario.DelDia(es, x))
		dias = append(dias, diaMes{F: x, Num: x.Time().Day(), Hoy: x == hoy, Elegido: x == f, Finde: x.Semana() > 4,
			Fuera: x < uno || x >= otro, N: min(n, 3), Avisa: avisos[x] > 0, Dice: enLetra(x) + ", " + cuantos(n, avisos[x])})
	}
	delDia := append(vistos(es, f), avisosEntre(rs, f, f)...)
	sort.SliceStable(delDia, func(i, j int) bool { return delDia[i].empieza(f) < delDia[j].empieza(f) })
	// Al pasar de mes se conserva el día, o el último si ese mes no llega.
	mover := func(k int) calendario.Fecha {
		ini := time.Date(a, m+time.Month(k), 1, 0, 0, 0, 0, time.UTC)
		return horario.FechaDe(ini.AddDate(0, 0, min(d, ini.AddDate(0, 1, -1).Day())-1))
	}
	c.render(w, r, "calendario.html", map[string]any{
		"Dias": dias, "Mes": mesesLargos[m-1], "Anyo": a, "Dia": f, "EsHoy": f == hoy, "Letra": enLetra(f),
		"Nuevo":    eventoVisto{Evento: calendario.Evento{Dia: f, Hasta: f, Inicio: calendario.SinHora, Fin: calendario.SinHora}},
		"Proximos": proximos(es, rs, max(f, hoy), 6), "Eventos": delDia, "Anterior": mover(-1), "Siguiente": mover(1),
		"NoLlega": f > hasta, "Hasta": diaCorto(hasta) + " de " + strconv.Itoa(hasta.Time().Year()),
		"MaxTitulo": calendario.MaxTitulo, "MaxLugar": calendario.MaxLugar,
	})
}

func cuantos(n, avisos int) string {
	s := strconv.Itoa(n) + " eventos"
	switch n {
	case 0:
		s = "sin eventos"
	case 1:
		s = "1 evento"
	}
	switch avisos {
	case 0:
		return s
	case 1:
		return s + ", 1 recordatorio"
	}
	return s + ", " + strconv.Itoa(avisos) + " recordatorios"
}

// eventoDe lee el formulario de añadir y el de cambiar, que son iguales.
func (c *Consola) eventoDe(r *http.Request, e *calendario.Evento) (err error) {
	e.Titulo, e.Lugar = r.FormValue("titulo"), r.FormValue("lugar")
	hoy := c.calendario.Hoy()
	if e.Dia, err = horario.LeerFecha(r.FormValue("dia"), hoy); err != nil {
		return err
	}
	e.Hasta = e.Dia
	if v := r.FormValue("hasta"); v != "" {
		if e.Hasta, err = horario.LeerFecha(v, hoy); err != nil {
			return err
		}
	}
	e.Inicio, e.Fin = calendario.SinHora, calendario.SinHora
	if v := r.FormValue("inicio"); v != "" {
		if e.Inicio, err = horario.Minuto(v, false); err != nil {
			return err
		}
	}
	if v := r.FormValue("fin"); v != "" {
		e.Fin, err = horario.Minuto(v, true)
	}
	return err
}

func (c *Consola) autor() calendario.Autor {
	return calendario.Autor{ID: c.cfg.ServerID, Tipo: opfmt.AuthorConsole}
}

// trasEvento vuelve al día, diciendo cómo ha ido.
func (c *Consola) trasEvento(w http.ResponseWriter, r *http.Request, dia, bien string, err error) {
	destino := "/calendario?dia=" + url.QueryEscape(dia)
	var no *calendario.Error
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

func (c *Consola) crearEvento(w http.ResponseWriter, r *http.Request) {
	var e calendario.Evento
	err := c.eventoDe(r, &e)
	if err == nil {
		_, err = c.calendario.Crear(c.autor(), e)
	}
	c.trasEvento(w, r, r.FormValue("dia"), "Añadido.", err)
}

func (c *Consola) cambiarEvento(w http.ResponseWriter, r *http.Request) {
	id, _ := strconv.ParseInt(r.FormValue("id"), 10, 64)
	if r.FormValue("quitar") != "" {
		e, err := c.calendario.Quitar(c.autor(), id)
		c.trasEvento(w, r, r.FormValue("vista"), "«"+e.Titulo+"» borrado.", err)
		return
	}
	e, err := c.calendario.Cambiar(c.autor(), id, func(e *calendario.Evento) error { return c.eventoDe(r, e) })
	dia := r.FormValue("vista")
	if f, malo := horario.LeerFecha(dia, 0); err == nil && (malo != nil || !e.Cae(f)) {
		dia = e.Dia.String() // se ha movido: se le sigue
	}
	c.trasEvento(w, r, dia, "Guardado.", err)
}
