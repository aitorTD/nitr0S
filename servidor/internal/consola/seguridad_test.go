package consola_test

import (
	"encoding/base32"
	"net/http"
	"net/http/cookiejar"
	"net/url"
	"regexp"
	"strings"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/dospasos"
)

// La consola de los tests vive en este momento.
var ahora = time.Unix(1764300000, 0)

// activar pone la verificación en dos pasos por donde lo hace una persona.
func (f *fix) activar() (secreto []byte, recuperacion []string) {
	f.t.Helper()
	_, cuerpo := f.post("/seguridad/dos-pasos", url.Values{"clave": {clave}})
	m := regexp.MustCompile(`id="clave-app">([A-Z2-7 ]+)<`).FindStringSubmatch(cuerpo)
	if m == nil || !strings.Contains(cuerpo, `<svg class="qr"`) || !strings.Contains(cuerpo, `href="otpauth://totp/nitr0S:aitor?secret=`) {
		f.t.Fatalf("no enseña el QR, la clave y el enlace: %.300s", cuerpo)
	}
	secreto, err := base32.StdEncoding.WithPadding(base32.NoPadding).DecodeString(strings.ReplaceAll(m[1], " ", ""))
	if err != nil {
		f.t.Fatal(err)
	}
	// Con un código que no es no se activa.
	if _, c := f.post("/seguridad/dos-pasos/confirmar", url.Values{"codigo": {"000000"}}); !strings.Contains(c, "El código no es correcto") {
		f.t.Fatal("acepta cualquier código")
	}
	if s, _ := f.db.DosPasos("aitor"); s != nil {
		f.t.Fatal("se activa sin confirmar")
	}
	// El del intervalo anterior, para que quede el de ahora.
	_, cuerpo = f.post("/seguridad/dos-pasos/confirmar", url.Values{"codigo": {dospasos.Codigo(secreto, ahora.Add(-30*time.Second))}})
	m = regexp.MustCompile(`(?s)id="codigos">([^<]+)<`).FindStringSubmatch(cuerpo)
	if m == nil {
		f.t.Fatal("no enseña los códigos de recuperación")
	}
	return secreto, strings.Fields(m[1])
}

func (f *fix) salir() {
	f.t.Helper()
	f.post("/logout", nil)
}

func (f *fix) login() (ruta, cuerpo string) {
	f.t.Helper()
	r, c := f.post("/login", url.Values{"usuario": {"aitor"}, "clave": {clave}})
	return r.Request.URL.Path, c
}

func (f *fix) codigo(c string) (ruta, cuerpo string) {
	f.t.Helper()
	r, b := f.post("/login/codigo", url.Values{"codigo": {c}})
	return r.Request.URL.Path, b
}

func TestEntrarEnDosPasos(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	otra := nuevoCliente(f)
	secreto, recuperacion := f.activar()
	if len(recuperacion) != dospasos.NRecuperacion {
		t.Fatalf("códigos de recuperación: %d", len(recuperacion))
	}
	if r, _ := f.get("/"); r.Request.URL.Path != "/" {
		t.Error("quien la activa no tiene por qué salir")
	}
	if r, _ := otra.get("/"); r.Request.URL.Path != "/login" {
		t.Error("las sesiones que entraron sin código siguen abiertas")
	}
	if _, c := f.get("/seguridad"); strings.Contains(c, recuperacion[0]) {
		t.Error("los códigos se enseñan más de una vez")
	}
	f.salir()

	// La contraseña sola no abre nada.
	ruta, _ := f.login()
	if ruta != "/login/codigo" {
		t.Fatalf("con la contraseña se va a %s", ruta)
	}
	if r, _ := f.get("/listas"); r.Request.URL.Path != "/login" {
		t.Fatal("con la contraseña sola ya se ve la lista")
	}
	if ruta, c := f.codigo("000000"); ruta != "/login/codigo" || !strings.Contains(c, "no es correcto") {
		t.Fatalf("un código malo lleva a %s", ruta)
	}
	// El que se usó para activarla ya no vale.
	if ruta, _ := f.codigo(dospasos.Codigo(secreto, ahora.Add(-30*time.Second))); ruta != "/login/codigo" {
		t.Fatal("un código vale dos veces")
	}
	bueno := dospasos.Codigo(secreto, ahora)
	if ruta, _ := f.codigo(bueno); ruta != "/" {
		t.Fatalf("con el código bueno se va a %s", ruta)
	}
	f.salir()
	f.login()
	if ruta, _ := f.codigo(bueno); ruta == "/" {
		t.Fatal("el mismo código entra otra vez")
	}

	// Sin el teléfono.
	ruta, c := f.codigo(strings.ToUpper(recuperacion[3]))
	if ruta != "/" || !strings.Contains(c, "Quedan 9") {
		t.Fatalf("el de recuperación lleva a %s", ruta)
	}
	f.salir()
	f.login()
	if ruta, _ := f.codigo(recuperacion[3]); ruta == "/" {
		t.Fatal("el de recuperación vale dos veces")
	}
	// Y sin haber escrito la contraseña, el código no sirve.
	if ruta, _ := nuevoCliente(f).codigo(recuperacion[4]); ruta != "/login" {
		t.Fatalf("con el código solo se va a %s", ruta)
	}
}

// Otro navegador, que entra antes de que haya dos pasos.
func nuevoCliente(f *fix) *fix {
	o := *f
	o.cl = &http.Client{Jar: galletas()}
	if s, _ := f.db.DosPasos("aitor"); s == nil {
		o.entrar()
	}
	return &o
}

func TestCincoCodigosYOtraVezLaContrasena(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	secreto, _ := f.activar() // con uno que no era, que también cuenta como fallo pero no de entrar
	f.salir()
	f.login()
	for i := 0; i < 4; i++ {
		if ruta, _ := f.codigo("000000"); ruta != "/login/codigo" {
			t.Fatalf("al fallo %d se va a %s", i+1, ruta)
		}
	}
	if ruta, _ := f.codigo("000000"); ruta != "/login" {
		t.Fatalf("al quinto se va a %s", ruta)
	}
	// Y la dirección, a esperar: aunque la contraseña sea la buena, los fallos no se olvidan.
	if r := f.pide("POST", "/login", url.Values{"usuario": {"aitor"}, "clave": {clave}}, nil); r.StatusCode != http.StatusTooManyRequests {
		t.Fatalf("puede seguir probando: %d", r.StatusCode)
	}
	if r := f.pide("POST", "/login/codigo", url.Values{"codigo": {dospasos.Codigo(secreto, ahora)}}, nil); r.StatusCode != http.StatusTooManyRequests {
		t.Fatalf("puede seguir probando códigos: %d", r.StatusCode)
	}
}

// Una sesión robada no basta para quitarla, ni para cambiar la contraseña.
func TestLosCambiosDeSeguridadPidenLaContrasenaYElCodigo(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	if _, c := f.post("/seguridad/dos-pasos", url.Values{"clave": {"otra-que-no-es"}}); !strings.Contains(c, "contraseña no es correcta") {
		t.Fatal("se activa sin saber la contraseña")
	}
	secreto, recuperacion := f.activar()
	quitar := func(clave, codigo string) string {
		_, c := f.post("/seguridad/dos-pasos/cambiar", url.Values{"que": {"quitar"}, "clave": {clave}, "codigo": {codigo}})
		return c
	}
	if c := quitar("otra-que-no-es", recuperacion[0]); !strings.Contains(c, "contraseña no es correcta") {
		t.Error("se quita sin la contraseña")
	}
	if c := quitar(clave, ""); !strings.Contains(c, "código no es correcto") {
		t.Error("se quita sin el código")
	}
	nueva := "otra contraseña larga"
	cambiar := func(nueva, codigo string) string {
		_, c := f.post("/seguridad/clave", url.Values{"clave": {clave}, "codigo": {codigo}, "nueva": {nueva}, "repetida": {nueva}})
		return c
	}
	if c := cambiar("corta", recuperacion[0]); !strings.Contains(c, "al menos 12 caracteres") {
		t.Error("deja poner una contraseña corta")
	}
	if c := cambiar(nueva, "123456"); !strings.Contains(c, "código no es correcto") {
		t.Error("cambia la contraseña sin el código")
	}
	if c := cambiar(nueva, dospasos.Codigo(secreto, ahora)); !strings.Contains(c, "Contraseña cambiada") {
		t.Error("no cambia la contraseña")
	}
	if _, c := f.get("/seguridad"); !strings.Contains(c, "Activada") || !strings.Contains(c, "Contraseña cambiada") {
		t.Error("cambiar la contraseña no puede quitar los dos pasos, y tiene que quedar apuntado")
	}
	if c := quitar(nueva, recuperacion[0]); !strings.Contains(c, "desactivada") {
		t.Error("no se puede quitar")
	}
	f.salir()
	if r, _ := f.post("/login", url.Values{"usuario": {"aitor"}, "clave": {nueva}}); r.Request.URL.Path != "/" {
		t.Error("sin dos pasos, con la contraseña basta")
	}
}

func TestCerrarUnaSesion(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	uno, dos := nuevoCliente(f), nuevoCliente(f)
	_, c := f.get("/seguridad")
	ids := regexp.MustCompile(`name="id" value="([0-9a-f]{64})"`).FindAllStringSubmatch(c, -1)
	if len(ids) != 2 || !strings.Contains(c, "Esta sesión") {
		t.Fatalf("hay %d sesiones más", len(ids))
	}
	f.post("/seguridad/sesion", url.Values{"id": {ids[0][1]}})
	dentro := func(x *fix) bool { r, _ := x.get("/"); return r.Request.URL.Path == "/" }
	if dentro(uno) == dentro(dos) {
		t.Error("se tenía que cerrar una, y solo una")
	}
	f.post("/seguridad/sesion", nil)
	if dentro(uno) || dentro(dos) || !dentro(f) {
		t.Error("se tenían que cerrar todas menos esta")
	}
}

func TestLasCabecerasDeSeguridad(t *testing.T) {
	f := nuevo(t)
	r := f.pide("GET", "/login", nil, deFuera("203.0.113.7"))
	for _, k := range []string{"Strict-Transport-Security", "Content-Security-Policy", "Permissions-Policy", "Cross-Origin-Opener-Policy", "X-Content-Type-Options"} {
		if r.Header.Get(k) == "" {
			t.Errorf("falta %s", k)
		}
	}
	// En la red de casa el certificado es nuestro: con HSTS, quien no lo tenga no podría ni entrar.
	if r := f.pide("GET", "/login", nil, nil); r.Header.Get("Strict-Transport-Security") != "" {
		t.Error("HSTS fuera de Tailscale")
	}
}

func galletas() http.CookieJar { j, _ := cookiejar.New(nil); return j }
