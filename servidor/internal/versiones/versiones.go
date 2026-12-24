// Package versiones es lo que trajo cada versión de nitr0S, en el aparato y en el panel.
//
// Se escribe una sola vez, en versiones.json, de la más nueva a la más vieja. De ahí sale la
// página «Versiones» del panel, lo que se anuncia al publicar un firmware y, con
// herramientas/cambios.py, las notas que el aparato lleva dentro.
package versiones

import (
	_ "embed"
	"encoding/json"
	"strings"
)

// Version es una de ellas. Una lista vacía es que por ese lado no cambió nada.
type Version struct {
	Numero  string   `json:"version"`
	Fecha   string   `json:"fecha"` // AAAA-MM-DD
	Aparato []string `json:"aparato"`
	Panel   []string `json:"panel"`
}

//go:embed versiones.json
var crudo []byte

// Todas, de la más nueva a la más vieja.
var Todas = func() (v []Version) {
	if err := json.Unmarshal(crudo, &v); err != nil {
		panic(err)
	}
	return v
}()

// Numero quita el commit: de «0.9.29+7a77721» deja «0.9.29».
func Numero(version string) string {
	n, _, _ := strings.Cut(version, "+")
	return n
}

// MaxNotas es lo que le cabe al aparato (N0_FIRMWARE_NOTAS, en firmware/nucleo/almacen.h).
const MaxNotas = 1199

// Notas es lo que trae para el aparato esa versión, un cambio por renglón: lo mismo que
// escribe herramientas/cambios.py. Vacío si no se sabe.
func Notas(version string) string {
	for _, v := range Todas {
		if v.Numero == Numero(version) && len(v.Aparato) > 0 {
			return "· " + strings.Join(v.Aparato, "\n· ")
		}
	}
	return ""
}
