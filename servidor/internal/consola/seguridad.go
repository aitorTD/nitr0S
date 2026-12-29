package consola

// La verificación en dos pasos, las sesiones abiertas, la contraseña y quién ha entrado.

import (
	"context"
	"encoding/hex"
	"errors"
	"fmt"
	"html/template"
	"log"
	"net/http"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/dospasos"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

const (
	cookiePaso = "nitr0s_paso"
	// Lo que hay para escribir el código después de la contraseña, y para confirmar el QR.
	esperaCodigo = 5 * time.Minute
	esperaAlta   = 15 * time.Minute
	// Con cuántos códigos mal hay que volver a escribir la contraseña.
	fallosPorPaso = 5
	verAccesos    = 12
)

// aMedias es quien ha acertado la contraseña y aún no ha escrito el código.
type aMedias struct {
	usuario string
	fallos  int
	hasta   time.Time
}

// alta es un secreto que se ha enseñado en un QR y no se ha confirmado. Hasta entonces no se guarda:
// si el teléfono no lo ha leído bien, no puede dejar a nadie fuera.
type alta struct {
	secreto []byte
	hasta   time.Time
}

type claveQuien struct{}

type quien struct {
	usuario string
	token   []byte
}

func deQuien(r *http.Request) quien {
	q, _ := r.Context().Value(claveQuien{}).(quien)
	return q
}

// --- Entrar -----------------------------------------------------------------------

func (c *Consola) galleta(r *http.Request, nombre, valor, ruta string, dura time.Duration, s http.SameSite) *http.Cookie {
	// MaxAge y no Expires: una fecha absoluta se compara contra el reloj del
	// NAVEGADOR, así que un reloj desviado en el portátil tiraría una sesión
	// perfectamente válida. MaxAge es relativo y no depende de ningún reloj.
	return &http.Cookie{Name: nombre, Value: valor, Path: ruta, HttpOnly: true,
		Secure: c.cfg.SecureCookie || segura(r), SameSite: s, MaxAge: int(dura.Seconds())}
}

// abrir deja dentro a quien ya lo ha demostrado todo.
func (c *Consola) abrir(w http.ResponseWriter, r *http.Request, usuario, como string, di *aviso) {
	v := deDonde(r)
	tok, err := c.db.AbrirSesion(usuario, navegador(r.UserAgent()), v.Fuera, sesionTTL)
	if err != nil {
		c.falloDeEntrar(w, err)
		return
	}
	c.freno.acierto(v)
	c.apuntar(r, como)
	ck := hex.EncodeToString(tok)
	if di != nil {
		c.mu.Lock()
		c.avisos[ck] = *di
		c.mu.Unlock()
	}
	http.SetCookie(w, c.galleta(r, cookieNombre, ck, "/", sesionTTL, http.SameSiteLaxMode))
	http.Redirect(w, r, "/", http.StatusSeeOther)
}

func (c *Consola) apuntar(r *http.Request, que string) {
	v := deDonde(r)
	if err := c.db.ApuntarAcceso(store.Acceso{Cuando: c.cfg.Now(), Que: que, Desde: v.Sitio, Con: navegador(r.UserAgent()), Fuera: v.Fuera}); err != nil {
		log.Printf("consola: no se ha podido apuntar el acceso: %v", err)
	}
}

// falloDeEntrar no cuenta nada: lo lee cualquiera.
func (c *Consola) falloDeEntrar(w http.ResponseWriter, err error) {
	log.Printf("consola: fallo al entrar: %v", err)
	http.Error(w, "SYS-01: fallo interno. El detalle está en el registro del servidor.", http.StatusInternalServerError)
}

// pedirCodigo recuerda, cinco minutos, que la contraseña era la buena.
func (c *Consola) pedirCodigo(w http.ResponseWriter, r *http.Request, usuario string) {
	ya, ck := c.cfg.Now(), hex.EncodeToString(dospasos.Nuevo())
	c.mu.Lock()
	for k, m := range c.medias {
		if !ya.Before(m.hasta) {
			delete(c.medias, k)
		}
	}
	c.medias[ck] = &aMedias{usuario: usuario, hasta: ya.Add(esperaCodigo)}
	c.mu.Unlock()
	http.SetCookie(w, c.galleta(r, cookiePaso, ck, "/login", esperaCodigo, http.SameSiteStrictMode))
	http.Redirect(w, r, "/login/codigo", http.StatusSeeOther)
}

// media es quién está a medias en este navegador, o "".
func (c *Consola) media(r *http.Request) (ck, usuario string) {
	k, err := r.Cookie(cookiePaso)
	if err != nil {
		return "", ""
	}
	c.mu.Lock()
	defer c.mu.Unlock()
	if m := c.medias[k.Value]; m != nil && c.cfg.Now().Before(m.hasta) {
		return k.Value, m.usuario
	}
	return "", ""
}

func (c *Consola) codigoForm(w http.ResponseWriter, r *http.Request) {
	if _, u := c.media(r); u == "" {
		http.Redirect(w, r, "/login", http.StatusSeeOther)
		return
	}
	malo, q := "", r.URL.Query()
	if q.Get("error") != "" {
		malo = "El código no es correcto."
	}
	c.render(w, r, "codigo.html", map[string]any{"Error": malo, "Recuperar": q.Get("recuperar") != ""})
}

func (c *Consola) codigoEntrar(w http.ResponseWriter, r *http.Request) {
	r.Body = http.MaxBytesReader(w, r.Body, 8<<10)
	v := deDonde(r)
	if e := c.freno.esperaCodigo(v, c.cfg.Now()); e > 0 {
		c.esperar(w, r, e)
		return
	}
	ck, usuario := c.media(r)
	if usuario == "" {
		http.Redirect(w, r, "/login?error=2", http.StatusSeeOther)
		return
	}
	como, ok, err := c.gastarCodigo(usuario, r.FormValue("codigo"))
	if err != nil {
		c.falloDeEntrar(w, err)
		return
	}
	if !ok {
		c.freno.falloCodigo(v, c.cfg.Now())
		c.apuntar(r, store.AccesoCodigo)
		log.Printf("consola: contraseña correcta y código incorrecto desde %s (internet: %t)", v.Sitio, v.Fuera)
		destino := "/login/codigo?error=1"
		if r.FormValue("recuperar") != "" {
			destino += "&recuperar=1"
		}
		c.mu.Lock()
		if m := c.medias[ck]; m != nil {
			if m.fallos++; m.fallos >= fallosPorPaso {
				delete(c.medias, ck)
				destino = "/login?error=2"
			}
		}
		c.mu.Unlock()
		http.Redirect(w, r, destino, http.StatusSeeOther)
		return
	}
	c.mu.Lock()
	delete(c.medias, ck)
	c.mu.Unlock()
	http.SetCookie(w, &http.Cookie{Name: cookiePaso, Path: "/login", MaxAge: -1})
	var di *aviso
	if como == store.AccesoRecuperacion {
		n, _ := c.db.QuedanRecuperacion(usuario)
		di = &aviso{Texto: "Has entrado con un código de recuperación. " + quedanCodigos(n) + " Puedes crear otros en Ajustes › Seguridad."}
	}
	c.abrir(w, r, usuario, como, di)
}

func quedanCodigos(n int) string {
	switch n {
	case 0:
		return "No queda ninguno."
	case 1:
		return "Queda 1."
	}
	return fmt.Sprintf("Quedan %d.", n)
}

// gastarCodigo da por bueno, una sola vez, el código de la app o uno de recuperación.
func (c *Consola) gastarCodigo(usuario, escrito string) (como string, ok bool, err error) {
	if dospasos.EsRecuperacion(escrito) {
		ok, err = c.db.GastarRecuperacion(usuario, dospasos.Huella(escrito))
		return store.AccesoRecuperacion, ok, err
	}
	secreto, err := c.db.DosPasos(usuario)
	if err != nil || secreto == nil {
		return "", false, err
	}
	i, vale := dospasos.Cual(secreto, escrito, c.cfg.Now())
	if !vale {
		return "", false, nil
	}
	ok, err = c.db.GastarIntervalo(usuario, i)
	return store.AccesoEntra, ok, err
}

// confirmar comprueba que quien pide un cambio de seguridad es el dueño y no alguien con su sesión
// abierta: la contraseña y, si está puesta la verificación en dos pasos, un código. Devuelve lo que
// hay que decirle si no.
func (c *Consola) confirmar(r *http.Request, clave, codigo string) (malo string, err error) {
	v, usuario := deDonde(r), deQuien(r).usuario
	if e := c.freno.esperaCodigo(v, c.cfg.Now()); e > 0 {
		return "Has superado el número de intentos. Vuelve a intentarlo en " + cuantoFalta(e) + ".", nil
	}
	soltar, ok := c.freno.turno(r, v)
	if !ok {
		return "El servidor está ocupado. Vuelve a intentarlo.", nil
	}
	err = c.db.Comprobar(r.Context(), usuario, clave)
	soltar()
	if errors.Is(err, store.ErrBadLogin) {
		c.freno.fallo(v, c.cfg.Now())
		c.apuntar(r, store.AccesoClave)
		return "La contraseña no es correcta.", nil
	}
	if err != nil {
		return "", err
	}
	secreto, err := c.db.DosPasos(usuario)
	if err != nil {
		return "", err
	}
	if secreto != nil {
		_, ok, err = c.gastarCodigo(usuario, codigo)
	}
	if err != nil {
		return "", err
	}
	if !ok {
		c.freno.falloCodigo(v, c.cfg.Now())
		c.apuntar(r, store.AccesoCodigo)
		return "El código no es correcto, o ya se ha usado. Escribe el siguiente.", nil
	}
	c.freno.acierto(v)
	return "", nil
}

// --- Ajustes › Seguridad ------------------------------------------------------------

type sesionVista struct {
	store.Sesion
	ID   string
	Esta bool
}

type accesoVista struct {
	store.Acceso
	Texto string
	Malo  bool
}

var textosAcceso = map[string]string{
	store.AccesoEntra:        "Sesión iniciada",
	store.AccesoRecuperacion: "Sesión iniciada con un código de recuperación",
	store.AccesoClave:        "Contraseña incorrecta",
	store.AccesoCodigo:       "Contraseña correcta y código incorrecto",
	store.AccesoClaveNueva:   "Contraseña cambiada",
	store.AccesoDosPasosSi:   "Verificación en dos pasos activada",
	store.AccesoDosPasosNo:   "Verificación en dos pasos desactivada",
	store.AccesoCodigos:      "Códigos de recuperación nuevos",
}

func (c *Consola) seguridad(w http.ResponseWriter, r *http.Request) {
	q := deQuien(r)
	secreto, err := c.db.DosPasos(q.usuario)
	if err != nil {
		c.fallo(w, err)
		return
	}
	n, _ := c.db.QuedanRecuperacion(q.usuario)
	abiertas, esta, err := c.db.Sesiones(q.usuario, q.token)
	if err != nil {
		c.fallo(w, err)
		return
	}
	ss := make([]sesionVista, len(abiertas))
	for i, s := range abiertas {
		ss[i] = sesionVista{s, hex.EncodeToString(s.Huella), i == esta}
	}
	as, err := c.db.Accesos(verAccesos)
	if err != nil {
		c.fallo(w, err)
		return
	}
	var acc []accesoVista
	for _, a := range as {
		acc = append(acc, accesoVista{a, textosAcceso[a.Que], a.Que == store.AccesoClave || a.Que == store.AccesoCodigo})
	}
	c.render(w, r, "seguridad.html", map[string]any{
		"Usuario": q.usuario, "DosPasos": secreto != nil, "Quedan": n, "Sesiones": ss, "Accesos": acc, "Minimo": store.MinClave,
	})
}

func (c *Consola) cambiarClave(w http.ResponseWriter, r *http.Request) {
	nueva := r.FormValue("nueva")
	if nueva != r.FormValue("repetida") {
		c.ir(w, r, "/seguridad", "Las dos contraseñas nuevas no son iguales.")
		return
	}
	q := deQuien(r)
	if err := store.ClaveVale(q.usuario, nueva); err != nil {
		c.ir(w, r, "/seguridad", mayuscula(err.Error())+".")
		return
	}
	if !c.confirmado(w, r) {
		return
	}
	if err := c.db.PonerClave(q.usuario, nueva, q.token); err != nil {
		c.fallo(w, err)
		return
	}
	c.apuntar(r, store.AccesoClaveNueva)
	c.avisar(r, aviso{Texto: "Contraseña cambiada. Las demás sesiones se han cerrado."})
	http.Redirect(w, r, "/seguridad", http.StatusSeeOther)
}

// confirmado es confirmar con lo que venga en el formulario. Si no, ya ha contestado.
func (c *Consola) confirmado(w http.ResponseWriter, r *http.Request) bool {
	malo, err := c.confirmar(r, r.FormValue("clave"), r.FormValue("codigo"))
	if r.Context().Err() != nil {
		return false
	}
	if err != nil {
		c.fallo(w, err)
		return false
	}
	if malo != "" {
		c.ir(w, r, "/seguridad", malo)
		return false
	}
	return true
}

// dosPasosEmpezar pide la contraseña antes de enseñar nada: si no, con una sesión abierta en un
// ordenador ajeno se podría dejar fuera al dueño.
func (c *Consola) dosPasosEmpezar(w http.ResponseWriter, r *http.Request) {
	q := deQuien(r)
	if s, err := c.db.DosPasos(q.usuario); err != nil {
		c.fallo(w, err)
		return
	} else if s != nil {
		c.ir(w, r, "/seguridad", "")
		return
	}
	if !c.confirmado(w, r) {
		return
	}
	ya := c.cfg.Now()
	c.mu.Lock()
	for k, a := range c.altas {
		if !ya.Before(a.hasta) {
			delete(c.altas, k)
		}
	}
	c.altas[sesion(r)] = alta{dospasos.Nuevo(), ya.Add(esperaAlta)}
	c.mu.Unlock()
	http.Redirect(w, r, "/seguridad/dos-pasos", http.StatusSeeOther)
}

func (c *Consola) altaDe(r *http.Request) []byte {
	c.mu.Lock()
	defer c.mu.Unlock()
	if a, hay := c.altas[sesion(r)]; hay && c.cfg.Now().Before(a.hasta) {
		return a.secreto
	}
	return nil
}

func (c *Consola) dosPasosForm(w http.ResponseWriter, r *http.Request) {
	secreto := c.altaDe(r)
	if secreto == nil {
		http.Redirect(w, r, "/seguridad", http.StatusSeeOther)
		return
	}
	u := dospasos.URL(secreto, deQuien(r).usuario)
	trazo, lado, err := dospasos.Dibujo(u)
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.render(w, r, "dospasos.html", map[string]any{
		"Trazo": trazo, "Lado": lado, "Clave": dospasos.Clave(secreto),
		"URL": template.URL(u), // el plan otpauth: no está entre los que la plantilla da por buenos
	})
}

func (c *Consola) dosPasosConfirmar(w http.ResponseWriter, r *http.Request) {
	q, secreto := deQuien(r), c.altaDe(r)
	if secreto == nil {
		c.ir(w, r, "/seguridad", "Ha pasado demasiado tiempo. Empieza de nuevo.")
		return
	}
	i, vale := dospasos.Cual(secreto, r.FormValue("codigo"), c.cfg.Now())
	if !vale {
		c.ir(w, r, "/seguridad/dos-pasos", "El código no es correcto. Comprueba que el teléfono tiene la hora automática y escribe el que se ve ahora.")
		return
	}
	codigos, huellas := nuevosCodigos()
	if err := c.db.PonerDosPasos(q.usuario, secreto, i, huellas); err != nil {
		c.fallo(w, err)
		return
	}
	// Quien hubiera entrado antes no lo hizo con el código.
	if err := c.db.CerrarOtras(q.usuario, q.token); err != nil {
		c.fallo(w, err)
		return
	}
	c.mu.Lock()
	delete(c.altas, sesion(r))
	c.mu.Unlock()
	c.apuntar(r, store.AccesoDosPasosSi)
	c.avisar(r, aviso{Codigos: codigos})
	http.Redirect(w, r, "/seguridad", http.StatusSeeOther)
}

func nuevosCodigos() (codigos []string, huellas [][]byte) {
	codigos = dospasos.NuevosRecuperacion()
	for _, x := range codigos {
		huellas = append(huellas, dospasos.Huella(x))
	}
	return codigos, huellas
}

// dosPasosCambiar la desactiva o da otros códigos de recuperación.
func (c *Consola) dosPasosCambiar(w http.ResponseWriter, r *http.Request) {
	q := deQuien(r)
	if !c.confirmado(w, r) {
		return
	}
	if r.FormValue("que") == "quitar" {
		if _, err := c.db.QuitarDosPasos(q.usuario); err != nil {
			c.fallo(w, err)
			return
		}
		c.apuntar(r, store.AccesoDosPasosNo)
		c.avisar(r, aviso{Texto: "Verificación en dos pasos desactivada."})
	} else {
		codigos, huellas := nuevosCodigos()
		if err := c.db.PonerRecuperacion(q.usuario, huellas); err != nil {
			c.fallo(w, err)
			return
		}
		c.apuntar(r, store.AccesoCodigos)
		c.avisar(r, aviso{Codigos: codigos})
	}
	http.Redirect(w, r, "/seguridad", http.StatusSeeOther)
}

func (c *Consola) cerrarSesion(w http.ResponseWriter, r *http.Request) {
	q := deQuien(r)
	var err error
	if id := r.FormValue("id"); id == "" {
		err = c.db.CerrarOtras(q.usuario, q.token)
	} else if h, mal := hex.DecodeString(id); mal == nil {
		err = c.db.CerrarSesion(q.usuario, h)
	}
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.ir(w, r, "/seguridad", "")
}

// --- Utilidades ---------------------------------------------------------------------

func cuantoFalta(e time.Duration) string {
	min := int(e/time.Minute) + 1
	switch {
	case min == 1:
		return "un minuto"
	case min < 120:
		return fmt.Sprintf("%d minutos", min)
	}
	return fmt.Sprintf("%d horas", (min+59)/60)
}

func mayuscula(s string) string {
	for i, r := range s {
		return strings.ToUpper(string(r)) + s[i+len(string(r)):]
	}
	return s
}

// navegador dice en dos palabras con qué se ha entrado, para reconocerlo en la lista. Se puede
// falsear: es una pista, no una prueba.
func navegador(ua string) string {
	cual := func(pares ...string) string {
		for i := 0; i < len(pares); i += 2 {
			if strings.Contains(ua, pares[i]) {
				return pares[i+1]
			}
		}
		return ""
	}
	n := cual("Edg", "Edge", "OPR/", "Opera", "FxiOS", "Firefox", "Firefox/", "Firefox", "CriOS", "Chrome", "Chrome/", "Chrome", "Safari/", "Safari")
	s := cual("iPhone", "iPhone", "iPad", "iPad", "Android", "Android", "Windows", "Windows", "Macintosh", "Mac", "Linux", "Linux")
	switch {
	case n != "" && s != "":
		return n + " en " + s
	case s != "":
		return "Un " + s
	}
	return "Otro navegador"
}

// conQuien lleva la sesión hasta las páginas.
func conQuien(ctx context.Context, usuario string, token []byte) context.Context {
	return context.WithValue(ctx, claveQuien{}, quien{usuario, token})
}
