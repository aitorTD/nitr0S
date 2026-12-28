// Package dospasos es la verificación en dos pasos: los códigos de seis cifras de las apps de
// autenticación (RFC 6238) y los de recuperación, que son para cuando no se tiene el teléfono.
//
// Todo se hace aquí. Ni el secreto ni el código QR pasan por ningún servicio de fuera.
package dospasos

import (
	"crypto/hmac"
	"crypto/rand"
	"crypto/sha1"
	"crypto/sha256"
	"crypto/subtle"
	"encoding/base32"
	"encoding/binary"
	"fmt"
	"net/url"
	"strings"
	"time"

	"rsc.io/qr"
)

// SHA-1, seis cifras y treinta segundos es lo único que entienden todas las apps: varias aceptan
// otra cosa al escanear y luego dan códigos que no valen. En un HMAC, SHA-1 sigue siendo seguro.
const (
	Dura     = 30 // segundos
	cifras   = 6
	margen   = 1  // intervalos de más a cada lado, por si los relojes no van iguales
	nSecreto = 20 // lo que pide la RFC para SHA-1
)

func Nuevo() []byte {
	b := make([]byte, nSecreto)
	if _, err := rand.Read(b); err != nil {
		panic(err) // sin azar no se puede seguir
	}
	return b
}

func codigo(secreto []byte, intervalo int64) string {
	var c [8]byte
	binary.BigEndian.PutUint64(c[:], uint64(intervalo))
	h := hmac.New(sha1.New, secreto)
	h.Write(c[:])
	s := h.Sum(nil)
	o := s[len(s)-1] & 15
	return fmt.Sprintf("%0*d", cifras, (binary.BigEndian.Uint32(s[o:])&0x7fffffff)%1_000_000)
}

// Codigo es el que toca en ese momento.
func Codigo(secreto []byte, t time.Time) string { return codigo(secreto, t.Unix()/Dura) }

// Cual dice de qué intervalo es un código, si es de los que valen ahora. Quien lo acepta tiene que
// apuntar el intervalo y no admitir ninguno igual o anterior: cada código vale una vez.
func Cual(secreto []byte, escrito string, t time.Time) (intervalo int64, vale bool) {
	escrito = Limpio(escrito)
	for i := t.Unix()/Dura - margen; i <= t.Unix()/Dura+margen; i++ {
		// Se miran todos siempre, para que lo que se tarda no diga cuál era.
		if subtle.ConstantTimeCompare([]byte(codigo(secreto, i)), []byte(escrito)) == 1 {
			intervalo, vale = i, true
		}
	}
	return intervalo, vale
}

// Limpio quita los espacios con los que las apps separan las cifras.
func Limpio(s string) string { return strings.Join(strings.Fields(s), "") }

// Clave es el secreto para escribirlo a mano, de cuatro en cuatro.
func Clave(secreto []byte) string { return deCuatro(enBase32(secreto), " ") }

func enBase32(b []byte) string {
	return base32.StdEncoding.WithPadding(base32.NoPadding).EncodeToString(b)
}

func deCuatro(s, con string) string {
	var p []string
	for ; len(s) > 4; s = s[4:] {
		p = append(p, s[:4])
	}
	return strings.Join(append(p, s), con)
}

// URL es lo que lleva dentro el QR.
func URL(secreto []byte, usuario string) string {
	return "otpauth://totp/" + url.PathEscape("nitr0S:"+usuario) + "?secret=" + enBase32(secreto) + "&issuer=nitr0S"
}

// Dibujo es un QR en un solo trazo de SVG, y cuánto mide el lado con su margen.
func Dibujo(texto string) (trazo string, lado int, err error) {
	c, err := qr.Encode(texto, qr.M)
	if err != nil {
		return "", 0, err
	}
	const borde = 4
	var b strings.Builder
	for y := 0; y < c.Size; y++ {
		for x := 0; x < c.Size; x++ {
			if !c.Black(x, y) {
				continue
			}
			n := 1
			for c.Black(x+n, y) {
				n++
			}
			fmt.Fprintf(&b, "M%d %dh%dv1h-%dz", x+borde, y+borde, n, n)
			x += n
		}
	}
	return b.String(), c.Size + 2*borde, nil
}

// --- Códigos de recuperación -----------------------------------------------------

const (
	NRecuperacion = 10
	nRecup        = 12 // letras: 60 bits
	// Sin las que se confunden a mano: i, l, o, u.
	alfabeto = "0123456789abcdefghjkmnpqrstvwxyz"
)

func NuevosRecuperacion() []string {
	out := make([]string, NRecuperacion)
	for i := range out {
		b := make([]byte, nRecup)
		if _, err := rand.Read(b); err != nil {
			panic(err)
		}
		for j := range b {
			b[j] = alfabeto[b[j]&31]
		}
		out[i] = deCuatro(string(b), "-")
	}
	return out
}

// EsRecuperacion dice si lo escrito tiene la forma de uno de estos códigos, y no de uno de la app.
func EsRecuperacion(s string) bool { return len(llano(s)) == nRecup }

// Huella es lo que se guarda. Sin estirar: son 60 bits al azar, no una palabra que se pueda adivinar.
func Huella(s string) []byte {
	h := sha256.Sum256([]byte(llano(s)))
	return h[:]
}

func llano(s string) string {
	s = strings.ToLower(strings.ReplaceAll(Limpio(s), "-", ""))
	return strings.NewReplacer("o", "0", "i", "1", "l", "1").Replace(s)
}
