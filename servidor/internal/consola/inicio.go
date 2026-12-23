package consola

import (
	"net/http"
	"sort"

	"github.com/aitorTD/nitr0S/servidor/internal/bateria"
	"github.com/aitorTD/nitr0S/servidor/internal/calendario"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/repasos"
)

// --- Inicio ------------------------------------------------------------------
//
// Lo de hoy en una sola tira, venga de donde venga, y la compra y los recordatorios para
// marcar y añadir sin salir de aquí.

// cosaDia es un renglón de la tira del día.
type cosaDia struct {
	Clase        string // «evento», «bloque» o «aviso-de», que es la que se marca
	Estado       string // «ahora» o nada
	De, A        string
	Titulo, Meta string
	Ruta, Clave  string
	orden        int
}

// enElDia junta el calendario, el horario y los recordatorios de un día. De lo de hoy, solo
// lo que queda.
func enElDia(f, hoy horario.Fecha, minuto int, es []calendario.Evento, bs []cosaHorario, rs []fila) []cosaDia {
	var out []cosaDia
	for _, e := range calendario.DelDia(es, f) {
		x := cosaDia{Clase: "evento", De: "Todo", A: "el día", Titulo: e.Titulo, Meta: e.Lugar,
			Ruta: "/calendario?dia=" + f.String(), orden: -1}
		empieza, acaba := e.Dia == f && !e.TodoElDia(), e.Hasta == f && e.Fin != calendario.SinHora
		switch {
		case empieza && acaba:
			x.De, x.A = horario.Hora(e.Inicio), horario.Hora(e.Fin)
		case empieza:
			x.De, x.A = horario.Hora(e.Inicio), ""
		case acaba:
			x.De, x.A = "Hasta", horario.Hora(e.Fin)
		}
		if empieza {
			x.orden = e.Inicio
		}
		if f == hoy {
			if acaba && e.Fin <= minuto {
				continue
			}
			if acaba && e.Inicio <= minuto && empieza {
				x.Estado = "ahora"
			}
		}
		out = append(out, x)
	}
	for _, b := range bs {
		if b.Cuando == "pasado" {
			continue
		}
		out = append(out, cosaDia{Clase: "bloque", Estado: b.Cuando, De: b.De, A: b.A, Titulo: b.Titulo, Meta: b.Lugar,
			Ruta: "/horario?dia=" + f.String(), orden: b.Inicio})
	}
	for _, r := range rs {
		h, dia := r.enSuDia()
		if dia != f {
			continue
		}
		x := cosaDia{Clase: "aviso-de", De: horario.Hora(h), Titulo: r.Texto, Meta: r.Cada, Clave: r.Clave, orden: h}
		if r.Vencido {
			x.Meta = "Vencido"
		}
		out = append(out, x)
	}
	sort.SliceStable(out, func(i, j int) bool { return out[i].orden < out[j].orden })
	return out
}

const enElInicio = 7 // cosas de cada lista

func (c *Consola) panel(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	es, err := c.calendario.Leer()
	if err != nil {
		c.fallo(w, err)
		return
	}
	h, err := c.horario.Leer()
	if err != nil {
		c.fallo(w, err)
		return
	}
	ap, hoy, minuto := c.aparato(), c.horario.Hoy(), c.horario.Minuto()
	faltan, clases := porEntregar(set, ap.Acked)
	com := vista(c.filas(set, compra, ap.Acked), verPendientes)
	rec := vista(c.filas(set, tareas, ap.Acked), verPendientes)

	// Si hoy ya no queda nada, se enseña mañana.
	f := hoy
	tira := enElDia(f, hoy, minuto, es, c.cosasDe(h, f), rec)
	if len(tira) == 0 {
		if tira = enElDia(hoy+1, hoy, minuto, es, c.cosasDe(h, hoy+1), rec); len(tira) > 0 {
			f = hoy + 1
		}
	}
	// Los que ya salen en la tira no se repiten al lado.
	otros := rec[:0:0]
	for _, x := range rec {
		if _, dia := x.enSuDia(); dia != f {
			otros = append(otros, x)
		}
	}
	datos := map[string]any{
		"Faltan": faltan, "Clases": clases, "Letra": enLetra(hoy), "Tira": tira, "EsHoy": f == hoy,
		"Compra": com[:min(enElInicio, len(com))], "NCompra": len(com), "MasCompra": len(com) - enElInicio,
		"Recordatorios": otros[:min(enElInicio, len(otros))], "NRecordatorios": len(rec), "MasRecordatorios": len(otros) - enElInicio,
		"MaxTexto": maxTexto, "Inicio": enInicio,
	}
	if ns, err := c.noticias.Lista(); err == nil {
		sin := 0
		for _, n := range ns {
			if !n.Leida {
				sin++
			}
		}
		datos["Noticias"], datos["SinLeer"] = len(ns), sin
	}
	if res, err := repasos.Resumir(c.db, c.cfg.Now(), 0); err == nil {
		datos["Tests"] = res
	}
	if b, err := bateria.Resumir(c.db, ap.ID, c.cfg.Now().AddDate(0, 0, -diasGrafica)); err == nil && len(b.Muestras) > 0 {
		u := b.Ultima()
		datos["Bateria"], datos["Quedan"] = &u, quedan(b)
	}
	c.render(w, r, "panel.html", datos)
}
