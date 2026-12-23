package consola

import (
	"net/http"

	"github.com/aitorTD/nitr0S/servidor/internal/repasos"
)

// Lo que se ha contestado en los tests del aparato. Solo se mira: las respuestas son
// hechos y no se corrigen.
func (c *Consola) resultados(w http.ResponseWriter, r *http.Request) {
	res, err := repasos.Resumir(c.db, c.cfg.Now(), 12)
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "resultados.html", map[string]any{"R": res})
}
