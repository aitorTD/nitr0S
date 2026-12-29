package consola

import (
	"net/http"
	"path"
	"strconv"

	"github.com/aitorTD/nitr0S/servidor/internal/ajustes"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
)

// --- El tema: el del aparato es también el de la consola --------------------------

// piel es cómo se llama cada tema del aparato en estatico/temas.css, por su número. Los que
// tienen Modo se pueden ver en claro y en oscuro; los demás son como son.
//
// Fondo es el color de arriba del todo, el que toma la barra del teléfono, en claro y en oscuro.
// Letras, las que usa además de la del logotipo: se piden cuanto antes, para que el texto no salga
// primero en otra.
type piel struct {
	Clase         string
	Modo          bool
	Fondo, Oscuro string
	Letras        []string
}

var pieles = [...]piel{
	{"nitro", true, "#93c572", "#93c572", []string{"Geist", "SpaceGrotesk", "JetBrainsMono"}},
	{"limpio", true, "#ffffff", "#0e0e0e", []string{"Inter"}},
	{"papel", true, "#f8d9c4", "#21150f", []string{"Literata"}},
	{"clasico", false, "#ffffff", "#ffffff", []string{"Jersey15"}},
	{"cupertino", true, "#1449c0", "#060c1f", nil},
	{"win95", false, "#008080", "#008080", nil},
	{"hoguera", false, "#080d1a", "#080d1a", []string{"AoboshiOne", "SpaceMono"}},
	{"inmersion", true, "#eef1f0", "#04070e", []string{"Geist"}},
	{"vinilo", true, "#0a0a0c", "#000000", []string{"Inter"}},
	{"alhambra", true, "#1e3f78", "#121833", []string{"Calamo", "Literata"}},
}

func (c *Consola) piel() piel {
	if t := c.ajustesAparato.Tema(); t < len(pieles) {
		return pieles[t]
	}
	return pieles[0]
}

type temaVisto struct {
	N      int
	Nombre string
	Puesto bool
	Solo   bool // el firmware aún no lo trae: solo se ve en el panel
}

func (c *Consola) verTemas(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	puesto := ajustes.Tema(set)
	var ts []temaVisto
	for i, n := range ajustes.Temas {
		ts = append(ts, temaVisto{N: i, Nombre: n, Puesto: i == puesto, Solo: i >= ajustes.EnElAparato})
	}
	e, hay := ajustes.EntidadTema(set)
	c.render(w, r, "temas.html", map[string]any{
		"Temas": ts, "Solo": puesto >= ajustes.EnElAparato, "Espera": hay && pendiente(e, c.aparato().Acked), "Capturas": versionCapturas,
	})
}

func (c *Consola) ponerTema(w http.ResponseWriter, r *http.Request) {
	n, err := strconv.Atoi(r.FormValue("tema"))
	if err == nil {
		err = c.ajustesAparato.PonerTema(n)
	}
	if err != nil {
		c.ir(w, r, "/temas", "Ese tema no existe.")
		return
	}
	c.ir(w, r, "/temas", "")
}

// --- La App Store ------------------------------------------------------------------

// De cada app, su dibujo y la página de aquí donde se escribe lo que enseña, si la tiene.
var deApp = map[string]struct{ Icono, Ruta string }{
	"tests": {"tests", "/bancos"}, "listas": {"compra", "/listas"}, "tareas": {"recordatorios", "/recordatorios"},
	"noticias": {"noticias", "/noticias"}, "horario": {"horario", "/horario"}, "clima": {"tiempo", "/clima"},
	"pomodoro": {"pomodoro", ""}, "libros": {"libros", "/libros"}, "calendario": {"calendario", "/calendario"},
	"tarjetas": {"tarjetas", "/bancos"}, "notas": {"notas", "/notas"},
}

type appVista struct {
	ajustes.App
	Icono, Ruta string
	Puesta      bool
	Espera      bool // cambiada aquí, y el aparato aún no lo sabe
}

type estante struct {
	Nombre string
	Apps   []appVista
}

func (c *Consola) appVista(set *merge.Set, a ajustes.App, acked uint64) appVista {
	d := deApp[a.ID]
	v := appVista{App: a, Icono: d.Icono, Ruta: d.Ruta, Puesta: ajustes.Puesta(set, a)}
	if e, ok := ajustes.EntidadApp(set, a); ok {
		v.Espera = pendiente(e, acked)
	}
	return v
}

func (c *Consola) verApps(w http.ResponseWriter, r *http.Request) {
	set, _, err := c.estado()
	if err != nil {
		c.fallo(w, err)
		return
	}
	acked := c.aparato().Acked
	if id := r.URL.Query().Get("app"); id != "" {
		a, ok := ajustes.Buscar(id)
		if !ok {
			c.ir(w, r, "/apps", "Esa aplicación no existe.")
			return
		}
		c.render(w, r, "app.html", map[string]any{
			"App": c.appVista(set, a, acked), "Tema": ajustes.Tema(set), "Capturas": versionCapturas,
		})
		return
	}
	var es []estante
	puestas := 0
	for _, a := range ajustes.Apps {
		v := c.appVista(set, a, acked)
		if v.Puesta {
			puestas++
		}
		i := 0
		for i < len(es) && es[i].Nombre != a.Categoria {
			i++
		}
		if i == len(es) {
			es = append(es, estante{Nombre: a.Categoria})
		}
		es[i].Apps = append(es[i].Apps, v)
	}
	c.render(w, r, "apps.html", map[string]any{"Estantes": es, "Puestas": puestas})
}

// ponerApp pone o quita. `hecho` a 1 es ponerla, que así vale el Deshacer de los avisos.
func (c *Consola) ponerApp(w http.ResponseWriter, r *http.Request) {
	a, ok := ajustes.Buscar(r.FormValue("id"))
	if !ok {
		c.ir(w, r, "/apps", "Esa aplicación no existe.")
		return
	}
	pon := r.FormValue("hecho") == "1"
	destino, a2 := "/apps", "lista"
	if r.FormValue("a") != "lista" {
		destino, a2 = "/apps?app="+a.ID, "ficha"
	}
	if err := c.ajustesAparato.PonerApp(a, pon); err != nil {
		c.fallo(w, err)
		return
	}
	dicho, vuelta := a.Nombre+" se quitará del dispositivo al sincronizar. Los datos se conservan.", "1"
	if pon {
		dicho, vuelta = a.Nombre+" se añadirá al dispositivo al sincronizar.", "0"
	}
	c.avisar(r, aviso{Texto: dicho, Volver: &deshacer{Ruta: "/apps/poner", ID: a.ID, Hecho: vuelta, A: a2}})
	c.ir(w, r, destino, "")
}

// versionCapturas va en la dirección de cada una, como la de los estáticos.
var versionCapturas = resumen(ajustes.Capturas, "capturas")

func captura(w http.ResponseWriter, r *http.Request) {
	b, err := ajustes.Capturas.ReadFile("capturas/" + path.Base(r.PathValue("fichero")))
	if err != nil {
		http.NotFound(w, r)
		return
	}
	w.Header().Set("Content-Type", "image/png")
	w.Header().Set("X-Content-Type-Options", "nosniff")
	w.Header().Set("Cache-Control", "private, max-age=31536000, immutable")
	_, _ = w.Write(b)
}
