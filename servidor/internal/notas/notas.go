// Package notas es lo que saben de una nota la consola y la API del agente: qué campos
// tiene, qué texto vale y cuántas le caben al aparato.
//
// Una nota es un texto, y su primer renglón es el título. Es una entidad del registro como
// las de la compra, y también la escribe el aparato.
package notas

import (
	"encoding/binary"
	"fmt"
	"strings"
	"time"
	"unicode"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

// Los lee el aparato (firmware/nucleo/almacen.c).
const (
	Tipo        uint16 = 13
	CampoTexto  uint16 = 1
	CampoTocada uint16 = 2 // segundos desde la época, en ocho bytes y orden de red
)

const (
	// Max son los bytes de una: N0_NOTA_MAX, menos el cero final, en firmware/nucleo/app.h.
	Max = 1999
	// Cuantas enseña el aparato: MAX_NOTAS en firmware/apps/notas.c.
	Cuantas = 60
	// MaxTodas es lo que pueden ocupar juntas. En el aparato comparten sitio con todo lo
	// demás del registro —64 KB, VALORES_TAM en su nitr0s.c—, y lo que no cabe allí se pierde.
	MaxTodas = 24 * 1024
)

// Limpiar deja los renglones como están y quita lo que no se ve.
func Limpiar(s string) string {
	s = strings.NewReplacer("\r\n", "\n", "\r", "\n", "\t", " ").Replace(strings.ToValidUTF8(s, ""))
	s = strings.Map(func(r rune) rune {
		if r != '\n' && unicode.IsControl(r) {
			return -1
		}
		return r
	}, s)
	ls := strings.Split(s, "\n")
	for i := range ls {
		ls[i] = strings.TrimRight(ls[i], " \u00a0")
	}
	return strings.TrimSpace(strings.Join(ls, "\n"))
}

// Partir separa el título de lo demás.
func Partir(s string) (titulo, resto string) {
	titulo, resto, _ = strings.Cut(strings.TrimSpace(s), "\n")
	return strings.TrimSpace(titulo), strings.TrimSpace(resto)
}

func Titulo(s string) string {
	t, _ := Partir(s)
	return t
}

func Texto(e *merge.Entity) string {
	v, _ := e.Field(CampoTexto)
	return string(v)
}

// Tocada dice cuándo se escribió por última vez. Cero, si no se sabe.
func Tocada(e *merge.Entity) time.Time {
	v, _ := e.Field(CampoTocada)
	if len(v) != 8 {
		return time.Time{}
	}
	return time.Unix(int64(binary.BigEndian.Uint64(v)), 0)
}

func Ahora(t time.Time) []byte { return binary.BigEndian.AppendUint64(nil, uint64(t.Unix())) }

// Revisar dice qué le pasa al texto que se quiere guardar en `id` —o en una nueva, si es el
// identificador vacío—, o nada si vale.
func Revisar(set *merge.Set, id opfmt.EntityID, texto string) error {
	switch {
	case texto == "":
		return fmt.Errorf("la nota está vacía")
	case len(texto) > Max:
		return fmt.Errorf("la nota ocupa %d bytes y el dispositivo admite %d; divídela en dos", len(texto), Max)
	}
	n, bytes, tenia := 1, len(texto), 0
	for _, e := range set.Entities() {
		if e.Type != Tipo || e.Deleted() {
			continue
		}
		if e.ID == id {
			tenia = len(Texto(e))
			continue
		}
		n++
		bytes += len(Texto(e))
	}
	switch {
	case id == (opfmt.EntityID{}) && n > Cuantas:
		return fmt.Errorf("ya hay %d notas, que son las que caben en el dispositivo; borra alguna", Cuantas)
	case bytes > MaxTodas && len(texto) > tenia: // acortar una siempre se puede
		return fmt.Errorf("entre todas las notas pasarían de los %d KB que caben en el dispositivo; borra alguna", MaxTodas/1024)
	}
	return nil
}
