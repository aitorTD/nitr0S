package libros

import (
	"archive/zip"
	"bytes"
	"encoding/xml"
	"io"
	"strings"
)

const topeFicha = 2 << 20 // lo que se descomprime para leer su ficha

// fichaEPUB saca el título y el autor, y de paso comprueba que el aparato podrá con él.
func fichaEPUB(datos []byte) (titulo, autor string, err error) {
	const roto = Error("no es un EPUB que se pueda abrir")
	z, err := zip.NewReader(bytes.NewReader(datos), int64(len(datos)))
	if err != nil {
		return "", "", roto
	}
	porNombre := map[string]*zip.File{}
	for _, f := range z.File {
		porNombre[f.Name] = f
		// Los libros comprados con protección llevan dentro su licencia.
		if n := strings.ToLower(f.Name); n == "meta-inf/rights.xml" || n == "meta-inf/sinf.xml" || n == "meta-inf/license.lcpl" {
			return "", "", Error("está protegido contra copia y el dispositivo no puede abrirlo")
		}
	}
	var indice struct {
		Rutas []struct {
			Ruta string `xml:"full-path,attr"`
		} `xml:"rootfiles>rootfile"`
	}
	if !leerXML(porNombre["META-INF/container.xml"], &indice) || len(indice.Rutas) == 0 {
		return "", "", roto
	}
	opf := porNombre[indice.Rutas[0].Ruta]
	if opf == nil {
		return "", "", roto
	}
	var ficha struct {
		Titulos []string `xml:"metadata>title"`
		Autores []string `xml:"metadata>creator"`
	}
	// Una ficha que no se entiende no es motivo para dejar fuera el libro.
	if leerXML(opf, &ficha) {
		if len(ficha.Titulos) > 0 {
			titulo = ficha.Titulos[0]
		}
		if len(ficha.Autores) > 0 {
			autor = ficha.Autores[0]
		}
	}
	return titulo, autor, nil
}

func leerXML(f *zip.File, dst any) bool {
	if f == nil {
		return false
	}
	r, err := f.Open()
	if err != nil {
		return false
	}
	defer r.Close()
	d := xml.NewDecoder(io.LimitReader(r, topeFicha))
	d.Strict = false
	// Los que no son UTF-8 dicen cuál son; con la ficha basta con no atragantarse.
	d.CharsetReader = func(_ string, in io.Reader) (io.Reader, error) { return in, nil }
	return d.Decode(dst) == nil
}
