package consola

import (
	"net/http"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/firmware"
	"github.com/aitorTD/nitr0S/servidor/internal/versiones"
)

type versionVista struct {
	versiones.Version
	Cuando string
	Donde  string // dónde está puesta: en el panel, publicada para el aparato
}

// versiones enseña lo que trajo cada una. Se llega desde Ajustes y desde el número del menú.
func (c *Consola) versiones(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	publicada := ""
	for _, e := range set.Entities() {
		if v, ok := e.Field(firmware.CampoVersion); ok && e.Type == firmware.Tipo && !e.Deleted() {
			publicada = versiones.Numero(string(v))
		}
	}
	var out []versionVista
	for _, v := range versiones.Todas {
		dia, _ := time.Parse(time.DateOnly, v.Fecha)
		var donde []string
		if v.Numero == versiones.Numero(c.cfg.Version) {
			donde = append(donde, "En este panel")
		}
		if v.Numero == publicada {
			donde = append(donde, "Publicada para el dispositivo")
		}
		out = append(out, versionVista{v, dia.Format("2/1/2006"), strings.Join(donde, " · ")})
	}
	c.render(w, r, "versiones.html", map[string]any{"Versiones": out})
}
