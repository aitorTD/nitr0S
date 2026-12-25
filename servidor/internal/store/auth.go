package store

import (
	"bytes"
	"context"
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha256"
	"crypto/sha512"
	"crypto/subtle"
	"database/sql"
	"errors"
	"hash"
	"time"
)

// Autenticación humana: usuario y contraseña, con PBKDF2.
//
// Con SHA-512 y no con SHA-256: a igual resistencia (son las vueltas que recomienda OWASP para cada
// una), la Pi 3, que no tiene instrucciones para ninguna de las dos, tarda la mitad. La de SHA-256 se
// sigue guardando: es la que entiende una versión anterior del servidor, si se vuelve a ella.
const (
	vueltas256 = 600_000
	vueltas512 = 220_000
)

var ErrBadLogin = errors.New("store: usuario o contraseña incorrectos")

// derivar es PBKDF2 con un solo bloque, que es lo que ocupa la huella. Va aquí y no con crypto/pbkdf2
// para poder dejarlo a medias: en la Pi es más de un segundo, y quien lo pidió puede haberse ido.
func derivar(ctx context.Context, h func() hash.Hash, vueltas int, clave string, sal []byte) ([]byte, error) {
	prf := hmac.New(h, []byte(clave))
	prf.Write(sal)
	prf.Write([]byte{0, 0, 0, 1})
	u := prf.Sum(nil)
	t := bytes.Clone(u)
	for i := 1; i < vueltas; i++ {
		if i%2048 == 0 && ctx.Err() != nil {
			return nil, ctx.Err()
		}
		prf.Reset()
		prf.Write(u)
		u = prf.Sum(u[:0])
		subtle.XORBytes(t, t, u)
	}
	return t, nil
}

func derivar512(ctx context.Context, clave string, sal []byte) ([]byte, error) {
	return derivar(ctx, sha512.New, vueltas512, clave, sal)
}

func (d *DB) AddUser(username, password string) error {
	salt := make([]byte, 16)
	if _, err := rand.Read(salt); err != nil {
		return err
	}
	h, err := derivar(context.Background(), sha256.New, vueltas256, password, salt)
	if err != nil {
		return err
	}
	h512, err := derivar512(context.Background(), password, salt)
	if err != nil {
		return err
	}
	if _, err = d.sql.Exec(`INSERT OR REPLACE INTO users (username,salt,hash,hash512,created_at)
		VALUES (?,?,?,?,?)`, username, salt, h, h512, time.Now().Unix()); err != nil {
		return err
	}
	// Cambiar la contraseña echa a quien estuviera dentro con la de antes.
	_, err = d.sql.Exec(`DELETE FROM sessions WHERE username=?`, username)
	return err
}

func (d *DB) CountUsers() (int, error) {
	var n int
	err := d.sql.QueryRow(`SELECT COUNT(*) FROM users`).Scan(&n)
	return n, err
}

// Login verifica la contraseña en tiempo constante y abre una sesión. Si quien entra se va mientras
// se comprueba, lo deja y devuelve el error de ctx.
func (d *DB) Login(ctx context.Context, username, password string, ttl time.Duration) ([]byte, error) {
	var salt, vieja, want []byte
	err := d.sql.QueryRow(`SELECT salt,hash,hash512 FROM users WHERE username=?`, username).Scan(&salt, &vieja, &want)
	if err == sql.ErrNoRows {
		// Se deriva igualmente para no filtrar por tiempo si el usuario existe.
		if _, err := derivar512(ctx, password, make([]byte, 16)); err != nil {
			return nil, err
		}
		return nil, ErrBadLogin
	}
	if err != nil {
		return nil, err
	}
	var got []byte
	if want != nil {
		got, err = derivar512(ctx, password, salt)
	} else {
		want = vieja
		got, err = derivar(ctx, sha256.New, vueltas256, password, salt)
	}
	if err != nil {
		return nil, err
	}
	if subtle.ConstantTimeCompare(got, want) != 1 {
		return nil, ErrBadLogin
	}
	if len(want) == sha256.Size {
		go d.pasarA512(username, password, salt, vieja)
	}
	tok := make([]byte, 32)
	if _, err := rand.Read(tok); err != nil {
		return nil, err
	}
	if _, err := d.sql.Exec(`INSERT INTO sessions (token,username,expires_at) VALUES (?,?,?)`,
		tok, username, time.Now().Add(ttl).Unix()); err != nil {
		return nil, err
	}
	return tok, nil
}

// pasarA512 le pone la huella rápida a un usuario de antes, aparte para no hacerle esperar. Solo si
// mientras tanto no ha cambiado de contraseña.
func (d *DB) pasarA512(username, password string, salt, vieja []byte) {
	if h, err := derivar512(context.Background(), password, salt); err == nil {
		_, _ = d.sql.Exec(`UPDATE users SET hash512=? WHERE username=? AND salt=? AND hash=?`, h, username, salt, vieja)
	}
}

// Session devuelve el usuario de un token vigente.
func (d *DB) Session(token []byte) (string, bool) {
	var user string
	var exp int64
	err := d.sql.QueryRow(`SELECT username,expires_at FROM sessions WHERE token=?`,
		token).Scan(&user, &exp)
	if err != nil || exp < time.Now().Unix() {
		return "", false
	}
	return user, true
}

func (d *DB) Logout(token []byte) error {
	_, err := d.sql.Exec(`DELETE FROM sessions WHERE token=?`, token)
	return err
}

// PurgeSessions borra las caducadas. Se llama al arrancar.
func (d *DB) PurgeSessions() error {
	_, err := d.sql.Exec(`DELETE FROM sessions WHERE expires_at < ?`, time.Now().Unix())
	return err
}
