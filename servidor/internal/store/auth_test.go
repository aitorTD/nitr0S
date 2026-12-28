package store

import (
	"bytes"
	"context"
	"crypto/pbkdf2"
	"crypto/sha256"
	"crypto/sha512"
	"errors"
	"hash"
	"path/filepath"
	"sync"
	"sync/atomic"
	"testing"
	"time"
)

func conAitor(t *testing.T) *DB {
	t.Helper()
	d, err := Open(filepath.Join(t.TempDir(), "n.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { d.Close() })
	if err := d.AddUser("aitor", "contraseña-larga"); err != nil {
		t.Fatal(err)
	}
	return d
}

// La nuestra se puede dejar a medias; tiene que dar lo mismo que la de la biblioteca.
func TestDerivarEsPBKDF2(t *testing.T) {
	sal := []byte("0123456789abcdef")
	for _, h := range []func() hash.Hash{sha256.New, sha512.New} {
		quiero, err := pbkdf2.Key(h, "una contraseña", sal, 5000, h().Size())
		if err != nil {
			t.Fatal(err)
		}
		tengo, err := derivar(context.Background(), h, 5000, "una contraseña", sal)
		if err != nil || !bytes.Equal(tengo, quiero) {
			t.Errorf("no es PBKDF2 (%v)", err)
		}
	}
}

// Quien se dio de alta con una versión anterior entra igual, y a la primera ya queda con la huella
// rápida.
func TestEntrarConLaHuellaDeAntes(t *testing.T) {
	d, bg := conAitor(t), context.Background()
	tiene := func() bool {
		var h []byte
		if err := d.sql.QueryRow(`SELECT hash512 FROM users`).Scan(&h); err != nil {
			t.Fatal(err)
		}
		return h != nil
	}
	if _, err := d.sql.Exec(`UPDATE users SET hash512=NULL`); err != nil {
		t.Fatal(err)
	}
	if err := d.Comprobar(bg, "aitor", "otra"); !errors.Is(err, ErrBadLogin) || tiene() {
		t.Fatalf("con la contraseña mal: %v", err)
	}
	if err := d.Comprobar(bg, "aitor", "contraseña-larga"); err != nil {
		t.Fatal(err)
	}
	for i := 0; !tiene(); i++ {
		if i > 200 {
			t.Fatal("no ha pasado a la huella rápida")
		}
		time.Sleep(50 * time.Millisecond)
	}
	if err := d.Comprobar(bg, "aitor", "contraseña-larga"); err != nil {
		t.Error("con la rápida ya no entra:", err)
	}
	if err := d.Comprobar(bg, "aitor", "otra"); !errors.Is(err, ErrBadLogin) {
		t.Error("con la rápida entra cualquiera:", err)
	}
	if err := d.Comprobar(bg, "nadie", "otra"); !errors.Is(err, ErrBadLogin) {
		t.Error("alguien que no existe:", err)
	}
}

// Si quien entra se va, no se sigue comprobando.
func TestEntrarSeDejaAMedias(t *testing.T) {
	d := conAitor(t)
	ctx, fuera := context.WithCancel(context.Background())
	fuera()
	if err := d.Comprobar(ctx, "aitor", "contraseña-larga"); !errors.Is(err, context.Canceled) {
		t.Errorf("ha seguido: %v", err)
	}
}

// Con la base de datos en la mano no se entra: del token solo está la huella.
func TestLasSesionesSeGuardanEnHuella(t *testing.T) {
	d := conAitor(t)
	tok, err := d.AbrirSesion("aitor", "Safari en iPhone", true, time.Hour)
	if err != nil {
		t.Fatal(err)
	}
	var guardado []byte
	if err := d.sql.QueryRow(`SELECT token FROM sessions`).Scan(&guardado); err != nil || bytes.Equal(guardado, tok) {
		t.Fatalf("se guarda el token tal cual (%v)", err)
	}
	if u, ok := d.Session(tok); !ok || u != "aitor" {
		t.Error("el token no abre su sesión")
	}
	if _, ok := d.Session(guardado); ok {
		t.Error("la huella vale como token")
	}
	if ss, esta, err := d.Sesiones("aitor", tok); err != nil || len(ss) != 1 || esta != 0 || !ss[0].Fuera || ss[0].Con != "Safari en iPhone" {
		t.Errorf("sesiones: %+v, %d, %v", ss, esta, err)
	}
}

// Quien tenía la sesión abierta al actualizar sigue dentro, y repetir el paso no lo echa.
func TestPasoPoneLasSesionesEnHuella(t *testing.T) {
	d := conAitor(t)
	vieja := bytes.Repeat([]byte{7}, 32)
	if _, err := d.sql.Exec(`INSERT INTO sessions (token,username,expires_at) VALUES (?,?,?)`, vieja, "aitor", time.Now().Add(time.Hour).Unix()); err != nil {
		t.Fatal(err)
	}
	for i := 0; i < 2; i++ {
		if _, err := d.sql.Exec(`DELETE FROM meta WHERE k='paso:sesiones-en-huella'`); err != nil {
			t.Fatal(err)
		}
		if _, err := darPasos(d.sql); err != nil {
			t.Fatal(err)
		}
		if _, ok := d.Session(vieja); !ok {
			t.Fatalf("a la vez %d se ha quedado fuera", i+1)
		}
	}
}

// De dos que mandan el mismo código a la vez entra uno.
func TestUnCodigoValeUnaVezAunqueLleguenALaVez(t *testing.T) {
	d := conAitor(t)
	h := bytes.Repeat([]byte{1}, 32)
	if err := d.PonerDosPasos("aitor", []byte("secreto"), 10, [][]byte{h}); err != nil {
		t.Fatal(err)
	}
	for nombre, gasta := range map[string]func() (bool, error){
		"de la app":       func() (bool, error) { return d.GastarIntervalo("aitor", 11) },
		"de recuperación": func() (bool, error) { return d.GastarRecuperacion("aitor", h) },
	} {
		var n atomic.Int32
		var todos sync.WaitGroup
		for range 8 {
			todos.Add(1)
			go func() {
				defer todos.Done()
				if ok, err := gasta(); err != nil {
					t.Error(err)
				} else if ok {
					n.Add(1)
				}
			}()
		}
		todos.Wait()
		if n.Load() != 1 {
			t.Errorf("el código %s ha valido %d veces", nombre, n.Load())
		}
	}
	if ok, _ := d.GastarIntervalo("aitor", 10); ok {
		t.Error("vale uno anterior al último")
	}
}

func TestQueContrasenasValen(t *testing.T) {
	for c, vale := range map[string]bool{
		"once-letras": false, "aaaaaaaaaaaaaaaa": false, "aitor-2026-ya": true, "Aitor1234567": false, "mesa verde lunes": true, "ñandúñandúña": true,
	} {
		if err := ClaveVale("aitor", c); (err == nil) != vale {
			t.Errorf("%q: %v", c, err)
		}
	}
}

func TestLosAccesosTienenTope(t *testing.T) {
	d := conAitor(t)
	for i := range topeAccesos + 5 {
		if err := d.ApuntarAcceso(Acceso{Cuando: time.Unix(int64(i), 0), Que: AccesoClave}); err != nil {
			t.Fatal(err)
		}
	}
	as, err := d.Accesos(1000)
	if err != nil || len(as) != topeAccesos || as[0].Cuando.Unix() != topeAccesos+4 {
		t.Errorf("%d apuntados, %v", len(as), err)
	}
}
