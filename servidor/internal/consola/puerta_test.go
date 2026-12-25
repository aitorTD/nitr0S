package consola_test

import (
	"context"
	"net/http"
	"net/url"
	"strings"
	"sync"
	"testing"
	"time"
)

// pide hace una petición como la que llega de Tailscale (que habla desde loopback).
func (f *fix) pide(metodo, ruta string, vals url.Values, cab map[string]string) *http.Response {
	f.t.Helper()
	r, err := http.NewRequest(metodo, f.srv.URL+ruta, strings.NewReader(vals.Encode()))
	if err != nil {
		f.t.Fatal(err)
	}
	r.Header.Set("Content-Type", "application/x-www-form-urlencoded")
	for k, v := range cab {
		r.Header.Set(k, v)
	}
	cl := *f.cl
	cl.CheckRedirect = func(*http.Request, []*http.Request) error { return http.ErrUseLastResponse }
	resp, err := cl.Do(r)
	if err != nil {
		f.t.Fatal(err)
	}
	resp.Body.Close()
	return resp
}

func deFuera(ip string) map[string]string {
	return map[string]string{"X-Forwarded-For": ip, "X-Forwarded-Proto": "https", "Tailscale-Funnel-Request": "?1"}
}

func TestProbarContrasenasTieneUnTope(t *testing.T) {
	f := nuevo(t)
	mala := url.Values{"usuario": {"aitor"}, "clave": {"no-es-esta-clave"}}
	buena := url.Values{"usuario": {"aitor"}, "clave": {clave}}
	for i := 0; i < 5; i++ {
		if r := f.pide("POST", "/login", mala, deFuera("203.0.113.7")); r.StatusCode != http.StatusSeeOther {
			t.Fatalf("el intento %d da %d", i+1, r.StatusCode)
		}
	}
	r := f.pide("POST", "/login", buena, deFuera("203.0.113.7"))
	if r.StatusCode != http.StatusTooManyRequests || r.Header.Get("Retry-After") == "" || len(r.Cookies()) != 0 {
		t.Fatalf("tras cinco fallos ni con la buena: %d", r.StatusCode)
	}
	// A los demás no les afecta.
	if r := f.pide("POST", "/login", buena, deFuera("203.0.113.8")); r.StatusCode != http.StatusSeeOther || len(r.Cookies()) == 0 {
		t.Fatalf("otra dirección tiene que poder entrar: %d", r.StatusCode)
	}
}

func TestLaCookieEsSoloDeHTTPSSiSeEntraPorHTTPS(t *testing.T) {
	f := nuevo(t)
	buena := url.Values{"usuario": {"aitor"}, "clave": {clave}}
	if ck := f.pide("POST", "/login", buena, deFuera("203.0.113.7")).Cookies(); len(ck) != 1 || !ck[0].Secure || !ck[0].HttpOnly {
		t.Error("por HTTPS la cookie tiene que ser Secure y HttpOnly")
	}
	if ck := f.pide("POST", "/login", buena, nil).Cookies(); len(ck) != 1 || ck[0].Secure {
		t.Error("por HTTP no puede ser Secure: el navegador la tiraría")
	}
}

func TestOtraPaginaNoPuedeMandarFormularios(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	vals := url.Values{"texto": {"colado"}}
	for _, cab := range []map[string]string{
		{"Sec-Fetch-Site": "cross-site"}, {"Sec-Fetch-Site": "same-site"},
		{"Origin": "https://malo.example"}, {"Origin": "null"},
	} {
		if r := f.pide("POST", "/listas/crear", vals, cab); r.StatusCode != http.StatusForbidden {
			t.Errorf("%v pasa con %d", cab, r.StatusCode)
		}
	}
	for _, cab := range []map[string]string{
		{"Sec-Fetch-Site": "same-origin", "Origin": f.srv.URL}, {"Origin": f.srv.URL},
		{"Origin": "https://pi.ejemplo.ts.net", "X-Forwarded-Host": "pi.ejemplo.ts.net"},
	} {
		if r := f.pide("POST", "/listas/crear", vals, cab); r.StatusCode != http.StatusSeeOther {
			t.Errorf("%v no pasa: %d", cab, r.StatusCode)
		}
	}
	if r := f.pide("GET", "/login", nil, nil); r.Header.Get("X-Frame-Options") != "DENY" || r.Header.Get("Content-Security-Policy") == "" {
		t.Error("la página de entrar se puede meter en un marco ajeno")
	}
}

// Quien pulsa «Entrar» varias veces no se espera a sí mismo: las que ha dejado el navegador salen
// de la cola, y la última entra en lo que tarda una.
func TestLasPulsacionesDeMasNoHacenCola(t *testing.T) {
	f := nuevo(t)
	datos := url.Values{"usuario": {"aitor"}, "clave": {clave}}
	t0 := time.Now()
	f.entrar()
	una := time.Since(t0)

	var todas sync.WaitGroup
	ctx, colgar := context.WithCancel(context.Background())
	for range 12 {
		todas.Add(1)
		go func() {
			defer todas.Done()
			r, _ := http.NewRequestWithContext(ctx, "POST", f.srv.URL+"/login", strings.NewReader(datos.Encode()))
			r.Header.Set("Content-Type", "application/x-www-form-urlencoded")
			if resp, err := (&http.Client{}).Do(r); err == nil {
				resp.Body.Close()
			}
		}()
	}
	time.Sleep(una / 3)
	colgar()
	todas.Wait()
	t0 = time.Now()
	f.entrar()
	if d := time.Since(t0); d > 5*una {
		t.Errorf("entrar tarda %v después de colgar doce, y suelta tarda %v", d, una)
	}
}
