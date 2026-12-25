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
	if _, err := d.Login(bg, "aitor", "otra", time.Hour); !errors.Is(err, ErrBadLogin) || tiene() {
		t.Fatalf("con la contraseña mal: %v", err)
	}
	if _, err := d.Login(bg, "aitor", "contraseña-larga", time.Hour); err != nil {
		t.Fatal(err)
	}
	for i := 0; !tiene(); i++ {
		if i > 200 {
			t.Fatal("no ha pasado a la huella rápida")
		}
		time.Sleep(50 * time.Millisecond)
	}
	if _, err := d.Login(bg, "aitor", "contraseña-larga", time.Hour); err != nil {
		t.Error("con la rápida ya no entra:", err)
	}
	if _, err := d.Login(bg, "aitor", "otra", time.Hour); !errors.Is(err, ErrBadLogin) {
		t.Error("con la rápida entra cualquiera:", err)
	}
	if _, err := d.Login(bg, "nadie", "otra", time.Hour); !errors.Is(err, ErrBadLogin) {
		t.Error("alguien que no existe:", err)
	}
}

// Si quien entra se va, no se sigue comprobando.
func TestEntrarSeDejaAMedias(t *testing.T) {
	d := conAitor(t)
	ctx, fuera := context.WithCancel(context.Background())
	fuera()
	if _, err := d.Login(ctx, "aitor", "contraseña-larga", time.Hour); !errors.Is(err, context.Canceled) {
		t.Errorf("ha seguido: %v", err)
	}
}
