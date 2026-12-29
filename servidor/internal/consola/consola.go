// Package consola es la web de la Pi.
//
// SOBRE SU ASPECTO: durante mucho tiempo estas plantillas fueron HTML
// semántico sin ninguna hoja de estilo, y era a propósito. La sección 12.3 del
// brief fija el orden de la fase visual —primero el inventario de pantallas,
// después la pantalla del aparato, y "la consola se hace después, tomando los
// mismos tokens"—, así que inventar aquí una tipografía o unos espaciados
// habría sido decidir por omisión lo que el autor se reservaba.
//
// Ya hay tokens, y son los suyos: la consola es un TERMINAL —blanco sobre
// negro, ángulos rectos, bordes de 2 px, sombra dura y rótulos
// monoespaciados—, que es el reverso exacto del aparato, que es papel. Las
// dos caras del mismo sistema: lo que se lleva encima está impreso, lo que lo
// administra es una terminal.
//
// El estilo va EMPOTRADO en la propia página, no en un fichero aparte. La
// consola se abre desde la Pi, muchas veces desde fuera de casa y con mala
// cobertura, y una hoja de estilo que no llega deja la pantalla de entrada
// irreconocible. Son unos kilobytes y se acabó la petición de más.
//
// La web es un cliente de la MISMA API, con las mismas reglas y los mismos
// datos: todo lo que escribe pasa por el registro de operaciones.
package consola

import (
	"bytes"
	"context"
	"crypto/sha256"
	"embed"
	"encoding/base64"
	"encoding/hex"
	"encoding/json"
	"errors"
	"fmt"
	"html/template"
	"log"
	"net/http"
	"strconv"
	"strings"
	"sync"
	"time"
	"unicode"
	"unicode/utf8"

	"github.com/aitorTD/nitr0S/servidor/internal/ajustes"
	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/calendario"
	"github.com/aitorTD/nitr0S/servidor/internal/cambios"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/libros"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/noticias"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

//go:embed plantillas/*.html
var plantillas embed.FS

const (
	cookieNombre = "nitr0s_sesion"
	sesionTTL    = 30 * 24 * time.Hour

	// Tipos de entidad, de la tabla de propiedad del estado.
	TipoItem         uint16 = 10
	TipoRecordatorio uint16 = 12
	CampoCuando      uint16 = 4
	TipoBanco        uint16 = 20
	// Campos del puntero de un banco: dónde están sus bytes, cómo se llama y
	// de qué es.
	CampoHash   uint16 = 1
	CampoNombre uint16 = 2
	// LA CATEGORÍA VA EN LA ENTIDAD Y NO EN EL JSON DEL BANCO, a propósito.
	//
	// Meterla en el JSON habría obligado a tocar banco.Validar, que es el
	// contrato que el aparato también aplica, y la regla del manifiesto §6.4 es
	// que la consola nunca acepte datos que el aparato rechazaría. Un campo
	// nuevo en el JSON convierte en inválido todo banco escrito antes, que es
	// exactamente lo que la política «solo hacia delante y solo aditiva» quiere
	// evitar.
	//
	// Y hay una razón de fondo mejor: la categoría NO es una propiedad del
	// contenido. El mismo banco de preguntas podría servir para dos sitios, y
	// mover un banco de TAI a Psicología no debería cambiar sus bytes ni, por
	// tanto, su hash. Es una propiedad del PUNTERO, que es donde está.
	CampoCategoria uint16 = 3
	// Campos del ítem de lista.
	CampoTexto   uint16 = 1
	CampoHecho   uint16 = 2
	campoBorrado        = opfmt.FieldDeleted
)

type Config struct {
	// Version es la del sistema, la que estampa el despliegue. La consola la
	// enseña en el pie, y es la de verdad: ver una versión en pantalla sirve
	// para saber qué tienes delante cuando algo falla, y un número escrito a
	// mano deja de servir para eso en cuanto envejece.
	Version string
	// DBPath es el fichero del registro, solo para poder decir cuánto ocupa.
	DBPath       string
	ServerID     uint64
	Schema       merge.Schema
	DeviceID     uint64 // de qué aparato se habla; cero, el último que se conectó
	Now          func() time.Time
	SecureCookie bool
	Tiempo       Cielo // sin él, el panel no enseña el tiempo
	Cambios      *cambios.Aviso
}

// Cielo es de dónde sale el tiempo: *tiempo.Servicio, menos en los tests.
type Cielo interface {
	Actual(context.Context) (tiempo.Dato, error)
	Lugar() tiempo.Lugar
	Poner(codigo string, sigue bool) (tiempo.Lugar, error)
}

type Consola struct {
	cfg            Config
	db             *store.DB
	tmpl           *template.Template
	noticias       *noticias.Servicio
	bancos         *bancos.Servicio
	libros         *libros.Servicio
	horario        *horario.Servicio
	calendario     *calendario.Servicio
	ajustesAparato *ajustes.Servicio

	mu     sync.Mutex
	freno  *freno
	avisos map[string]aviso // por sesión: lo que hay que decir en la página siguiente
	medias map[string]*aMedias
	altas  map[string]alta // por sesión
}

func New(db *store.DB, cfg Config) (*Consola, error) {
	if cfg.Now == nil {
		cfg.Now = time.Now
	}
	if cfg.Cambios == nil {
		cfg.Cambios = cambios.Nuevo()
	}
	t, err := template.New("").Funcs(template.FuncMap{
		"fecha": fecha,
		"hace":  func(ts int64) string { return hace(cfg.Now(), time.Unix(ts, 0)) },
		// Para darle varias cosas a una plantilla: nombre, valor, nombre, valor…
		"con": func(kv ...any) map[string]any {
			m := map[string]any{}
			for i := 0; i+1 < len(kv); i += 2 {
				m[kv[i].(string)] = kv[i+1]
			}
			return m
		},
		"peso": peso,
		"json": func(v any) (string, error) {
			b, err := json.Marshal(v)
			return string(b), err
		},
		"guionTema":  func() template.JS { return guionTema },
		"tiempo":     tiempoLargo,
		"fechaCorta": func(f horario.Fecha) string { return fmt.Sprintf("%d %s", f.Time().Day(), mesCorto(f)) },
		"cielos":     func() map[string]string { return dibujosCielo },
		"letra":      func(i int) string { return string(rune('A' + i)) },
		"inicial": func(s string) string {
			for _, r := range s {
				return string(r)
			}
			return ""
		},
		"cuenta": func(n int, uno, varios string) string {
			if n == 1 {
				return "1 " + uno
			}
			return fmt.Sprintf("%d %s", n, varios)
		},
	}).ParseFS(plantillas, "plantillas/*.html")
	if err != nil {
		return nil, err
	}
	c := &Consola{cfg: cfg, db: db, tmpl: t, avisos: map[string]aviso{}, medias: map[string]*aMedias{}, altas: map[string]alta{}, freno: nuevoFreno(),
		noticias:       noticias.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		bancos:         bancos.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		libros:         libros.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		horario:        horario.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		calendario:     calendario.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now),
		ajustesAparato: ajustes.Nuevo(db, cfg.Schema, cfg.ServerID, cfg.Now)}
	return c, c.libros.Mudar()
}

func (c *Consola) Rutas(mux *http.ServeMux) {
	mux.HandleFunc("GET /login", puerta(c.loginForm))
	mux.HandleFunc("POST /login", puerta(c.login))
	mux.HandleFunc("GET /login/codigo", puerta(c.codigoForm))
	mux.HandleFunc("POST /login/codigo", puerta(c.codigoEntrar))
	mux.HandleFunc("POST /logout", puerta(c.logout))
	mux.HandleFunc("GET /seguridad", c.proteger(c.seguridad))
	mux.HandleFunc("POST /seguridad/clave", c.proteger(c.cambiarClave))
	mux.HandleFunc("POST /seguridad/sesion", c.proteger(c.cerrarSesion))
	mux.HandleFunc("GET /seguridad/dos-pasos", c.proteger(c.dosPasosForm))
	mux.HandleFunc("POST /seguridad/dos-pasos", c.proteger(c.dosPasosEmpezar))
	mux.HandleFunc("POST /seguridad/dos-pasos/confirmar", c.proteger(c.dosPasosConfirmar))
	mux.HandleFunc("POST /seguridad/dos-pasos/cambiar", c.proteger(c.dosPasosCambiar))
	mux.HandleFunc("GET /{$}", c.proteger(c.panel))
	mux.HandleFunc("GET /letra/{fichero}", letra)
	mux.HandleFunc("GET /estatico/{fichero}", estatico)
	mux.HandleFunc("GET /sw.js", servirTrabajador)
	mux.HandleFunc("GET /app.webmanifest", c.manifiesto)
	mux.HandleFunc("GET /cascaron", c.proteger(c.cascaron))
	mux.HandleFunc("GET /cambios", c.proteger(c.escuchar))
	mux.HandleFunc("GET /clima", c.proteger(c.verClima))
	mux.HandleFunc("GET /clima/lugares", c.proteger(c.buscarLugar))
	mux.HandleFunc("POST /clima/lugar", c.proteger(c.ponerLugar))
	mux.HandleFunc("POST /clima/aqui", c.proteger(c.ponerAqui))
	mux.HandleFunc("GET /buscar", c.proteger(c.buscarTodo))
	mux.HandleFunc("GET /bancos/ver", c.proteger(c.verBanco))
	mux.HandleFunc("POST /bancos/nuevo", c.proteger(c.bancoNuevo))
	mux.HandleFunc("POST /bancos/mazo", c.proteger(c.mazoNuevo))
	mux.HandleFunc("POST /bancos/pregunta", c.proteger(c.bancoPregunta))
	mux.HandleFunc("POST /bancos/varias", c.proteger(c.mazoVarias))
	mux.HandleFunc("POST /bancos/nombre", c.proteger(c.bancoNombre))
	mux.HandleFunc("GET /tiempo", c.proteger(c.verTiempo))
	mux.HandleFunc("GET /aparato/sw.js", despedirMovil)
	mux.HandleFunc("GET /aparato/", aLaConsola)
	c.rutasLista(mux, compra)
	c.rutasLista(mux, tareas)
	mux.HandleFunc("GET /notas", c.proteger(c.verNotas))
	mux.HandleFunc("POST /notas/guardar", c.proteger(c.guardarNota))
	mux.HandleFunc("POST /notas/borrar", c.proteger(c.borrarNota))
	mux.HandleFunc("POST /notas/recuperar", c.proteger(c.recuperarNota))
	mux.HandleFunc("POST /bancos/retirar", c.proteger(c.bancosRetirar))
	mux.HandleFunc("GET /horario", c.proteger(c.verHorario))
	mux.HandleFunc("POST /horario/crear", c.proteger(c.crearBloque))
	mux.HandleFunc("POST /horario/cambiar", c.proteger(c.tocarBloque))
	mux.HandleFunc("POST /horario/dia", c.proteger(c.diaHorarioA))
	mux.HandleFunc("GET /calendario", c.proteger(c.verCalendario))
	mux.HandleFunc("POST /calendario/crear", c.proteger(c.crearEvento))
	mux.HandleFunc("POST /calendario/cambiar", c.proteger(c.cambiarEvento))
	mux.HandleFunc("GET /noticias", c.proteger(c.verNoticias))
	mux.HandleFunc("POST /noticias/crear", c.proteger(c.crearNoticia))
	mux.HandleFunc("POST /noticias/editar", c.proteger(c.editarNoticia))
	mux.HandleFunc("POST /noticias/borrar", c.proteger(c.borrarNoticias))
	mux.HandleFunc("GET /libros", c.proteger(c.verLibros))
	mux.HandleFunc("POST /libros/subir", c.proteger(c.subirLibros))
	mux.HandleFunc("POST /libros/quitar", c.proteger(c.quitarLibro))
	mux.HandleFunc("GET /resultados", c.proteger(c.resultados))
	mux.HandleFunc("GET /bateria", c.proteger(c.verBateria))
	mux.HandleFunc("GET /estadisticas", c.proteger(c.verEstadisticas))
	mux.HandleFunc("GET /conflictos", c.proteger(c.conflictos))
	mux.HandleFunc("POST /conflictos/visto", c.proteger(c.conflictoVisto))
	mux.HandleFunc("POST /conflictos/recuperar", c.proteger(c.conflictoRecuperar))
	mux.HandleFunc("GET /ajustes", c.proteger(c.ajustes))
	mux.HandleFunc("POST /ajustes/sincronizar", c.proteger(c.ponerSinc))
	mux.HandleFunc("GET /temas", c.proteger(c.verTemas))
	mux.HandleFunc("POST /temas", c.proteger(c.ponerTema))
	mux.HandleFunc("GET /apps", c.proteger(c.verApps))
	mux.HandleFunc("POST /apps/poner", c.proteger(c.ponerApp))
	mux.HandleFunc("GET /captura/{fichero}", c.proteger(captura))
	mux.HandleFunc("POST /agentes/crear", c.proteger(c.crearAgente))
	mux.HandleFunc("POST /agentes/revocar", c.proteger(c.revocarAgente))
	mux.HandleFunc("POST /agentes/borrar", c.proteger(c.borrarAgente))
	mux.HandleFunc("GET /agentes", c.proteger(c.auditoria))
	mux.HandleFunc("GET /versiones", c.proteger(c.versiones))
	mux.HandleFunc("GET /bancos", c.proteger(c.bancosForm))
	mux.HandleFunc("POST /bancos", c.proteger(c.bancosPublicar))
}

// --- Sesión ------------------------------------------------------------------

func (c *Consola) proteger(h http.HandlerFunc) http.HandlerFunc {
	return puerta(func(w http.ResponseWriter, r *http.Request) {
		ck, err := r.Cookie(cookieNombre)
		if err != nil {
			http.Redirect(w, r, "/login", http.StatusSeeOther)
			return
		}
		tok, err := hex.DecodeString(ck.Value)
		if err != nil {
			http.Redirect(w, r, "/login", http.StatusSeeOther)
			return
		}
		usuario, ok := c.db.Session(tok)
		if !ok {
			http.Redirect(w, r, "/login", http.StatusSeeOther)
			return
		}
		// Antes de leer nada: si algo cambia mientras se pinta, la página sale ya vieja y lo sabe.
		marca, _, _ := c.cfg.Cambios.Va()
		h(w, r.WithContext(context.WithValue(conQuien(r.Context(), usuario, tok), claveMarca{}, marca)))
		if r.Method != http.MethodGet && r.Method != http.MethodHead {
			c.cfg.Cambios.Toca()
		}
	})
}

// claveMarca lleva por dónde iba la cuenta de cambios al empezar la petición.
type claveMarca struct{}

func (c *Consola) loginForm(w http.ResponseWriter, r *http.Request) {
	malo := ""
	switch r.URL.Query().Get("error") {
	case "":
	case "2":
		malo = "Escribe otra vez la contraseña para pedir otro código."
	default:
		malo = "El usuario o la contraseña no son correctos."
	}
	c.render(w, r, "login.html", map[string]any{"Error": malo})
}

// esperar es la página de entrar cuando se ha probado demasiado.
func (c *Consola) esperar(w http.ResponseWriter, r *http.Request, falta time.Duration) {
	w.Header().Set("Retry-After", strconv.Itoa(int(falta/time.Second)+1))
	c.renderCon(w, r, http.StatusTooManyRequests, "login.html",
		map[string]any{"Error": "Has superado el número de intentos. Vuelve a intentarlo en " + cuantoFalta(falta) + "."})
}

func (c *Consola) login(w http.ResponseWriter, r *http.Request) {
	r.Body = http.MaxBytesReader(w, r.Body, 8<<10)
	v := deDonde(r)
	if e := c.freno.espera(v, c.cfg.Now()); e > 0 {
		c.esperar(w, r, e)
		return
	}
	// Antes de ponerse a la cola: hasta que no se ha leído todo, el servidor no se entera de que el
	// navegador ha colgado, y quien pulsaba «Iniciar sesión» tres veces se esperaba a sí mismo.
	usuario, clave := r.FormValue("usuario"), r.FormValue("clave")
	soltar, ok := c.freno.turno(r, v)
	if !ok {
		c.renderCon(w, r, http.StatusServiceUnavailable, "login.html",
			map[string]any{"Error": "El servidor está ocupado. Vuelve a intentarlo."})
		return
	}
	defer soltar()
	// Otra vez, ya con el turno: mientras esperaba han podido fallar los de delante.
	if e := c.freno.espera(v, c.cfg.Now()); e > 0 {
		c.esperar(w, r, e)
		return
	}
	err := c.db.Comprobar(r.Context(), usuario, clave)
	if r.Context().Err() != nil {
		return // ya no hay nadie al otro lado
	}
	if errors.Is(err, store.ErrBadLogin) {
		c.freno.fallo(v, c.cfg.Now())
		c.apuntar(r, store.AccesoClave)
		// Sin el usuario: a veces lo que se escribe ahí es la contraseña.
		log.Printf("consola: intento de entrar fallido desde %s (internet: %t)", v.Sitio, v.Fuera)
		http.Redirect(w, r, "/login?error=1", http.StatusSeeOther)
		return
	}
	if err != nil {
		c.falloDeEntrar(w, err)
		return
	}
	// Con la contraseña buena no se perdonan los fallos hasta que también lo sea el código.
	switch secreto, err := c.db.DosPasos(usuario); {
	case err != nil:
		c.falloDeEntrar(w, err)
	case secreto != nil:
		c.pedirCodigo(w, r, usuario)
	default:
		c.abrir(w, r, usuario, store.AccesoEntra, nil)
	}
}

func (c *Consola) logout(w http.ResponseWriter, r *http.Request) {
	if ck, err := r.Cookie(cookieNombre); err == nil {
		if tok, err := hex.DecodeString(ck.Value); err == nil {
			_ = c.db.Logout(tok)
		}
		c.recoger(r)
	}
	http.SetCookie(w, &http.Cookie{Name: cookieNombre, Value: "", Path: "/", MaxAge: -1})
	http.Redirect(w, r, "/login", http.StatusSeeOther)
}

// --- Utilidades ---------------------------------------------------------------

// El título de cada página, en un sitio: lo usan la pestaña del navegador y la marca de
// la navegación. La lista y los recordatorios comparten plantilla y ponen el suyo.
var titulos = map[string]string{
	"login.html":        "Iniciar sesión",
	"codigo.html":       "Iniciar sesión",
	"panel.html":        "Inicio",
	"conflictos.html":   "Conflictos",
	"bancos.html":       "Preguntas de test",
	"resultados.html":   "Resultados",
	"bateria.html":      "Batería",
	"estadisticas.html": "Estadísticas",
	"ajustes.html":      "Ajustes",
	"seguridad.html":    "Seguridad",
	"dospasos.html":     "Verificación en dos pasos",
	"horario.html":      "Horario",
	"calendario.html":   "Calendario",
	"noticias.html":     "Noticias",
	"libros.html":       "Libros",
	"notas.html":        "Notas",
	"agentes.html":      "Agentes",
	"versiones.html":    "Versiones",
	"clima.html":        "Tiempo",
	"buscar.html":       "Buscar",
	"banco.html":        "Preguntas de test",
	"temas.html":        "Temas",
	"apps.html":         "Aplicaciones",
	"app.html":          "Aplicaciones",
}

// De dónde cuelgan las páginas que no están en el menú.
var padres = map[string]*enlace{
	"agentes.html":   {Ruta: "/ajustes", Rotulo: "Ajustes"},
	"versiones.html": {Ruta: "/ajustes", Rotulo: "Ajustes"},
	"seguridad.html": {Ruta: "/ajustes", Rotulo: "Ajustes"},
	"dospasos.html":  {Ruta: "/seguridad", Rotulo: "Seguridad"},
	"banco.html":     {Ruta: "/bancos", Rotulo: "Preguntas de test"},
	"app.html":       {Ruta: "/apps", Rotulo: "Aplicaciones"},
}

type enlace struct {
	Ruta, Rotulo, Icono string
	Grupo               string // con él empieza un apartado
	Abajo               bool   // está en la barra del teléfono
	Activo              bool
	N                   int // cosas por mirar
}

func navegacion(titulo string, choques int) []enlace {
	n := []enlace{
		{Ruta: "/", Rotulo: "Inicio", Icono: "inicio", Abajo: true},
		{Ruta: "/listas", Rotulo: "Compra", Icono: "compra", Abajo: true, Grupo: "Uso diario"},
		{Ruta: "/recordatorios", Rotulo: "Recordatorios", Icono: "recordatorios", Abajo: true},
		{Ruta: "/calendario", Rotulo: "Calendario", Icono: "calendario", Abajo: true},
		{Ruta: "/horario", Rotulo: "Horario", Icono: "horario"},
		{Ruta: "/notas", Rotulo: "Notas", Icono: "notas"},
		{Ruta: "/clima", Rotulo: "Tiempo", Icono: "tiempo"},
		{Ruta: "/noticias", Rotulo: "Noticias", Icono: "noticias"},
		{Ruta: "/libros", Rotulo: "Libros", Icono: "libros"},
		{Ruta: "/estadisticas", Rotulo: "Estadísticas", Icono: "estadisticas"},
		{Ruta: "/bancos", Rotulo: "Preguntas de test", Icono: "bancos", Grupo: "Estudio"},
		{Ruta: "/resultados", Rotulo: "Resultados", Icono: "resultados"},
		{Ruta: "/apps", Rotulo: "Aplicaciones", Icono: "tienda", Grupo: "Dispositivo"},
		{Ruta: "/temas", Rotulo: "Temas", Icono: "temas"},
		{Ruta: "/bateria", Rotulo: "Batería", Icono: "bateria"},
		{Ruta: "/conflictos", Rotulo: "Conflictos", Icono: "conflictos", N: choques},
		{Ruta: "/ajustes", Rotulo: "Ajustes", Icono: "ajustes"},
	}
	switch titulo {
	case "Agentes", "Versiones", "Seguridad", "Verificación en dos pasos":
		titulo = "Ajustes" // se llega desde ahí
	}
	for i := range n {
		n[i].Activo = n[i].Rotulo == titulo
	}
	return n
}

// aviso es lo que se dice en la página siguiente, una vez. Va en memoria y no en la URL
// porque uno de ellos es el token de un agente, y lo que va en la URL se queda en el
// historial del navegador.
type aviso struct {
	Texto  string
	Malo   bool
	Volver *deshacer
	Agente string
	Token  string
	// Los de recuperación: como el token, se enseñan una vez.
	Codigos []string
	// Lo que se había escrito y no se ha guardado, para que siga en su formulario: el de la
	// cosa que dice De o, sin ella, el de añadir.
	Borrador, De string
}

// deshacer es el formulario que devuelve las cosas a como estaban.
type deshacer struct {
	Ruta, ID, Hecho string
	Cuando          int64  // la hora que tenía lo que se repite
	A               string // a qué página se vuelve, si no es la suya
}

func sesion(r *http.Request) string {
	if ck, err := r.Cookie(cookieNombre); err == nil {
		return ck.Value
	}
	return ""
}

func (c *Consola) avisar(r *http.Request, a aviso) {
	c.mu.Lock()
	c.avisos[sesion(r)] = a
	c.mu.Unlock()
}

func (c *Consola) recoger(r *http.Request) *aviso {
	c.mu.Lock()
	defer c.mu.Unlock()
	a, hay := c.avisos[sesion(r)]
	if !hay {
		return nil
	}
	delete(c.avisos, sesion(r))
	return &a
}

// ir redirige diciendo, si hay error, qué ha pasado.
func (c *Consola) ir(w http.ResponseWriter, r *http.Request, destino, malo string) {
	if malo != "" {
		c.avisar(r, aviso{Texto: malo, Malo: true})
	}
	http.Redirect(w, r, destino, http.StatusSeeOther)
}

// render pinta una página, con lo que llevan todas: versión, navegación y cuándo se vio
// al aparato por última vez.
func (c *Consola) render(w http.ResponseWriter, r *http.Request, nombre string, datos map[string]any) {
	c.renderCon(w, r, http.StatusOK, nombre, datos)
}

func (c *Consola) renderCon(w http.ResponseWriter, r *http.Request, codigo int, nombre string, datos map[string]any) {
	if datos == nil {
		datos = map[string]any{}
	}
	datos["Version"] = c.cfg.Version
	datos["Host"], datos["Estilo"], datos["Piel"] = r.Host, versionEstatica, c.piel()
	datos["Padre"] = padres[nombre]
	if datos["Titulo"] == nil {
		datos["Titulo"] = titulos[nombre]
	}
	entrar := nombre == "login.html" || nombre == "codigo.html" // la entrada se centra, no lleva nav
	datos["Entrar"] = entrar
	if !entrar {
		choques := 0
		if nombre != "cascaron.html" { // ese se guarda en el navegador: sin nada de nadie
			cs, _ := c.db.Conflicts(topeConflictos)
			choques, datos["Aparato"] = len(cs), c.aparato()
		}
		nav := navegacion(datos["Titulo"].(string), choques)
		enMas := true
		for _, n := range nav {
			enMas = enMas && !(n.Abajo && n.Activo)
		}
		datos["Nav"], datos["EnMas"], datos["Choques"] = nav, enMas, choques
		datos["Marca"], _ = r.Context().Value(claveMarca{}).(string)
		// La página que se pone al día sola no se queda con el aviso de otra pestaña.
		if r.Header.Get("X-Callado") == "" {
			datos["Aviso"] = c.recoger(r)
		}
	}
	// A un buffer antes: si la plantilla falla a medias, que salga un error y no media página.
	var b bytes.Buffer
	if err := c.tmpl.ExecuteTemplate(&b, nombre, datos); err != nil {
		c.fallo(w, err)
		return
	}
	w.Header().Set("Content-Type", "text/html; charset=utf-8")
	w.Header().Set("Cache-Control", "no-store")
	w.Header().Set("Content-Security-Policy", "default-src 'self'; script-src 'self' '"+huellaGuion+"'; "+
		"style-src 'self' 'unsafe-inline'; img-src 'self' data:; form-action 'self'; frame-ancestors 'none'; base-uri 'none'")
	comprimir(w, r, codigo, b.Bytes())
}

// EL ÚNICO GUION QUE VA DENTRO DE LA PÁGINA pone, antes de pintar, el modo claro u oscuro, el color
// de la barra del teléfono y si se maneja con el dedo. La CSP lo deja pasar por su huella; ningún
// otro se ejecuta.
const guionTema = `(function () {
  var d = document.documentElement, oscuro = matchMedia('(prefers-color-scheme: dark)');
  window.tema = function (t) {
    try { if (t) localStorage.setItem('nitr0s_tema', t); t = localStorage.getItem('nitr0s_tema'); } catch (e) {}
    t = d.dataset.tema = t === 'claro' || t === 'oscuro' ? t : oscuro.matches ? 'oscuro' : 'claro';
    var m = document.querySelector('meta[name=theme-color]');
    m.content = m.dataset[t];
    return t;
  };
  tema();
  oscuro.addEventListener('change', function () { tema(); });
  d.classList.add('js');
  d.classList.toggle('dedo', matchMedia('(hover: none)').matches);
})();`

var huellaGuion = func() string {
	h := sha256.Sum256([]byte(guionTema))
	return "sha256-" + base64.StdEncoding.EncodeToString(h[:])
}()

func (c *Consola) fallo(w http.ResponseWriter, err error) {
	http.Error(w, "SYS-01: "+err.Error(), http.StatusInternalServerError)
}

// frase escribe el motivo de un error como una frase: con mayúscula y con su punto.
func frase(s string) string {
	r, n := utf8.DecodeRuneInString(s)
	return string(unicode.ToUpper(r)) + strings.TrimSuffix(s[n:], ".") + "."
}
