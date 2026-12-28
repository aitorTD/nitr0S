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
	"fmt"
	"hash"
	"strings"
	"time"
	"unicode/utf8"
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

// MinClave es lo más corta que puede ser una contraseña nueva. El panel puede estar en internet.
const MinClave = 12

// ClaveVale dice por qué una contraseña nueva no sirve. nil, que sirve.
func ClaveVale(username, password string) error {
	distintas := map[rune]bool{}
	for _, r := range password {
		distintas[r] = true
	}
	switch {
	case utf8.RuneCountInString(password) < MinClave:
		return fmt.Errorf("la contraseña tiene que tener al menos %d caracteres", MinClave)
	case len(distintas) < 5:
		return errors.New("la contraseña repite demasiado los mismos caracteres")
	case username != "" && strings.Contains(strings.ToLower(password), strings.ToLower(username)) &&
		utf8.RuneCountInString(password)-utf8.RuneCountInString(username) < 8:
		return errors.New("la contraseña no puede ser el usuario con poco más")
	}
	return nil
}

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

// AddUser da de alta a alguien, o le cambia la contraseña. La verificación en dos pasos no la toca.
func (d *DB) AddUser(username, password string) error { return d.PonerClave(username, password, nil) }

// PonerClave es lo mismo, y deja abierta la sesión de quien la cambia. Las demás se cierran: son de
// quien entró con la de antes.
func (d *DB) PonerClave(username, password string, menos []byte) error {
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
	return d.CerrarOtras(username, menos)
}

func (d *DB) CountUsers() (int, error) {
	var n int
	err := d.sql.QueryRow(`SELECT COUNT(*) FROM users`).Scan(&n)
	return n, err
}

// Comprobar mira la contraseña en tiempo constante: nil si es la buena y ErrBadLogin si no. Si quien
// pregunta se va mientras tanto, lo deja y devuelve el error de ctx.
func (d *DB) Comprobar(ctx context.Context, username, password string) error {
	var salt, vieja, want []byte
	err := d.sql.QueryRow(`SELECT salt,hash,hash512 FROM users WHERE username=?`, username).Scan(&salt, &vieja, &want)
	if err == sql.ErrNoRows {
		// Se deriva igualmente para no filtrar por tiempo si el usuario existe.
		if _, err := derivar512(ctx, password, make([]byte, 16)); err != nil {
			return err
		}
		return ErrBadLogin
	}
	if err != nil {
		return err
	}
	var got []byte
	if want != nil {
		got, err = derivar512(ctx, password, salt)
	} else {
		want = vieja
		got, err = derivar(ctx, sha256.New, vueltas256, password, salt)
	}
	if err != nil {
		return err
	}
	if subtle.ConstantTimeCompare(got, want) != 1 {
		return ErrBadLogin
	}
	if len(want) == sha256.Size {
		go d.pasarA512(username, password, salt, vieja)
	}
	return nil
}

// pasarA512 le pone la huella rápida a un usuario de antes, aparte para no hacerle esperar. Solo si
// mientras tanto no ha cambiado de contraseña.
func (d *DB) pasarA512(username, password string, salt, vieja []byte) {
	if h, err := derivar512(context.Background(), password, salt); err == nil {
		_, _ = d.sql.Exec(`UPDATE users SET hash512=? WHERE username=? AND salt=? AND hash=?`, h, username, salt, vieja)
	}
}

// --- Sesiones -------------------------------------------------------------------

// Sesion es un navegador que ha entrado. Del token solo se guarda la huella: con la base de datos en
// la mano no se entra en ninguna.
type Sesion struct {
	Huella         []byte
	Usuario        string
	Con            string // qué navegador
	Fuera          bool   // entró desde internet
	Abierta, Vista time.Time
}

// cadaCuantoVista es lo que tarda en volver a apuntarse que una sesión se usa.
const cadaCuantoVista = 5 * time.Minute

// AbrirSesion devuelve el token, que no se vuelve a ver.
func (d *DB) AbrirSesion(username, con string, fuera bool, ttl time.Duration) ([]byte, error) {
	tok := make([]byte, 32)
	if _, err := rand.Read(tok); err != nil {
		return nil, err
	}
	ya := time.Now()
	_, err := d.sql.Exec(`INSERT INTO sessions (token,username,expires_at,abierta_en,vista_en,fuera,con) VALUES (?,?,?,?,?,?,?)`,
		huellaDe(tok), username, ya.Add(ttl).Unix(), ya.Unix(), ya.Unix(), boolToInt(fuera), con)
	if err != nil {
		return nil, err
	}
	return tok, nil
}

func huellaDe(token []byte) []byte {
	h := sha256.Sum256(token)
	return h[:]
}

// Session devuelve el usuario de un token vigente.
func (d *DB) Session(token []byte) (string, bool) {
	var user string
	var exp, vista int64
	h, ya := huellaDe(token), time.Now()
	err := d.sql.QueryRow(`SELECT username,expires_at,vista_en FROM sessions WHERE token=?`, h).Scan(&user, &exp, &vista)
	if err != nil || exp < ya.Unix() {
		return "", false
	}
	if ya.Sub(time.Unix(vista, 0)) > cadaCuantoVista {
		_, _ = d.sql.Exec(`UPDATE sessions SET vista_en=? WHERE token=?`, ya.Unix(), h)
	}
	return user, true
}

// Sesiones son las abiertas de alguien, la última usada primero. `esta` es la del token.
func (d *DB) Sesiones(username string, token []byte) (todas []Sesion, esta int, err error) {
	rows, err := d.sql.Query(`SELECT token,con,fuera,abierta_en,vista_en FROM sessions
		WHERE username=? AND expires_at>=? ORDER BY vista_en DESC, abierta_en DESC`, username, time.Now().Unix())
	if err != nil {
		return nil, -1, err
	}
	defer rows.Close()
	esta = -1
	for rows.Next() {
		s := Sesion{Usuario: username}
		var abierta, vista int64
		if err := rows.Scan(&s.Huella, &s.Con, &s.Fuera, &abierta, &vista); err != nil {
			return nil, -1, err
		}
		s.Abierta, s.Vista = time.Unix(abierta, 0), time.Unix(vista, 0)
		if bytes.Equal(s.Huella, huellaDe(token)) {
			esta = len(todas)
		}
		todas = append(todas, s)
	}
	return todas, esta, rows.Err()
}

func (d *DB) Logout(token []byte) error {
	_, err := d.sql.Exec(`DELETE FROM sessions WHERE token=?`, huellaDe(token))
	return err
}

// CerrarSesion cierra la de esa huella, si es de ese usuario.
func (d *DB) CerrarSesion(username string, huella []byte) error {
	_, err := d.sql.Exec(`DELETE FROM sessions WHERE username=? AND token=?`, username, huella)
	return err
}

// CerrarOtras cierra todas las de alguien menos la de ese token. Con nil, todas.
func (d *DB) CerrarOtras(username string, menos []byte) error {
	h := []byte{}
	if menos != nil {
		h = huellaDe(menos)
	}
	_, err := d.sql.Exec(`DELETE FROM sessions WHERE username=? AND token<>?`, username, h)
	return err
}

// PurgeSessions borra las caducadas. Se llama al arrancar.
func (d *DB) PurgeSessions() error {
	_, err := d.sql.Exec(`DELETE FROM sessions WHERE expires_at < ?`, time.Now().Unix())
	return err
}

// --- Verificación en dos pasos ----------------------------------------------------

// DosPasos devuelve el secreto de la app de autenticación, o nil si no la tiene puesta.
func (d *DB) DosPasos(username string) ([]byte, error) {
	var s []byte
	err := d.sql.QueryRow(`SELECT secreto FROM dos_pasos WHERE username=?`, username).Scan(&s)
	if err == sql.ErrNoRows {
		return nil, nil
	}
	return s, err
}

// PonerDosPasos la activa. `intervalo` es el del código con el que se ha confirmado, que ya no vale
// para entrar.
func (d *DB) PonerDosPasos(username string, secreto []byte, intervalo int64, recuperacion [][]byte) error {
	return d.enUna(func(tx *sql.Tx) error {
		if _, err := tx.Exec(`INSERT OR REPLACE INTO dos_pasos (username,secreto,puesto_en,ultimo) VALUES (?,?,?,?)`,
			username, secreto, time.Now().Unix(), intervalo); err != nil {
			return err
		}
		return cambiarRecuperacion(tx, username, recuperacion)
	})
}

// PonerRecuperacion cambia los códigos de recuperación: los de antes dejan de valer.
func (d *DB) PonerRecuperacion(username string, huellas [][]byte) error {
	return d.enUna(func(tx *sql.Tx) error { return cambiarRecuperacion(tx, username, huellas) })
}

func cambiarRecuperacion(tx *sql.Tx, username string, huellas [][]byte) error {
	if _, err := tx.Exec(`DELETE FROM codigos_recuperacion WHERE username=?`, username); err != nil {
		return err
	}
	for _, h := range huellas {
		if _, err := tx.Exec(`INSERT INTO codigos_recuperacion (username,huella) VALUES (?,?)`, username, h); err != nil {
			return err
		}
	}
	return nil
}

func (d *DB) enUna(f func(*sql.Tx) error) error {
	tx, err := d.sql.Begin()
	if err != nil {
		return err
	}
	defer tx.Rollback()
	if err := f(tx); err != nil {
		return err
	}
	return tx.Commit()
}

// QuitarDosPasos la desactiva. Dice si estaba puesta.
func (d *DB) QuitarDosPasos(username string) (bool, error) {
	var n int64
	err := d.enUna(func(tx *sql.Tx) error {
		r, err := tx.Exec(`DELETE FROM dos_pasos WHERE username=?`, username)
		if err != nil {
			return err
		}
		n, _ = r.RowsAffected()
		return cambiarRecuperacion(tx, username, nil)
	})
	return n > 0, err
}

// GastarIntervalo apunta que el código de ese intervalo se ha usado. Falso si ya lo estaba, o si es
// anterior al último: un código visto por encima del hombro no vale otra vez. Mirar y apuntar es una
// sola orden, así que de dos a la vez entra uno.
func (d *DB) GastarIntervalo(username string, intervalo int64) (bool, error) {
	return d.uno(`UPDATE dos_pasos SET ultimo=? WHERE username=? AND ultimo<?`, intervalo, username, intervalo)
}

// GastarRecuperacion usa un código de recuperación, que se borra. Falso si no es de los que quedan.
func (d *DB) GastarRecuperacion(username string, huella []byte) (bool, error) {
	return d.uno(`DELETE FROM codigos_recuperacion WHERE username=? AND huella=?`, username, huella)
}

func (d *DB) uno(q string, args ...any) (bool, error) {
	r, err := d.sql.Exec(q, args...)
	if err != nil {
		return false, err
	}
	n, err := r.RowsAffected()
	return n == 1, err
}

func (d *DB) QuedanRecuperacion(username string) (n int, err error) {
	err = d.sql.QueryRow(`SELECT COUNT(*) FROM codigos_recuperacion WHERE username=?`, username).Scan(&n)
	return n, err
}

// --- Registro de accesos ----------------------------------------------------------

// Acceso es alguien que ha entrado, o que lo ha intentado.
type Acceso struct {
	Cuando     time.Time
	Que        string // uno de los Acceso…
	Desde, Con string
	Fuera      bool
}

const (
	AccesoEntra        = "entra"
	AccesoClave        = "clave"  // contraseña mal
	AccesoCodigo       = "codigo" // contraseña bien y código mal
	AccesoRecuperacion = "recuperacion"
	AccesoClaveNueva   = "clave-nueva"
	AccesoDosPasosSi   = "dos-pasos-si"
	AccesoDosPasosNo   = "dos-pasos-no"
	AccesoCodigos      = "codigos-nuevos"

	// Lo de internet lo escribe cualquiera: con un tope no se puede llenar el disco.
	topeAccesos = 200
)

func (d *DB) ApuntarAcceso(a Acceso) error {
	r, err := d.sql.Exec(`INSERT INTO accesos (cuando,que,desde,con,fuera) VALUES (?,?,?,?,?)`,
		a.Cuando.Unix(), a.Que, a.Desde, a.Con, boolToInt(a.Fuera))
	if err != nil {
		return err
	}
	id, _ := r.LastInsertId()
	_, err = d.sql.Exec(`DELETE FROM accesos WHERE id<=?`, id-topeAccesos)
	return err
}

// Accesos son los últimos, el más reciente primero.
func (d *DB) Accesos(n int) ([]Acceso, error) {
	rows, err := d.sql.Query(`SELECT cuando,que,desde,con,fuera FROM accesos ORDER BY id DESC LIMIT ?`, n)
	if err != nil {
		return nil, err
	}
	defer rows.Close()
	var out []Acceso
	for rows.Next() {
		var a Acceso
		var t int64
		if err := rows.Scan(&t, &a.Que, &a.Desde, &a.Con, &a.Fuera); err != nil {
			return nil, err
		}
		a.Cuando = time.Unix(t, 0)
		out = append(out, a)
	}
	return out, rows.Err()
}
