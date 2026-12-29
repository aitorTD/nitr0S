package consola

import (
	"errors"
	"fmt"
	"io"
	"mime/multipart"
	"net/http"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/libros"
)

// --- Libros ---------------------------------------------------------------------------
//
// Se suben aquí y el aparato se los baja a la tarjeta al sincronizar. Salen todos los que hay
// en ella, también los que no se han subido aquí. Ver internal/libros.

const topeSubida = 1 << 30 // de una vez, entre todos los que se elijan

func (c *Consola) verLibros(w http.ResponseWriter, r *http.Request) {
	e, err := c.libros.Lista()
	if err != nil {
		c.fallo(w, err)
		return
	}
	faltan := 0
	for _, l := range e.Libros {
		if !l.EnSitio {
			faltan++
		}
	}
	c.render(w, r, "libros.html", map[string]any{"E": e, "Total": len(e.Libros) + len(e.Ajenos), "Faltan": faltan, "Max": libros.Max, "MaxMB": libros.MaxBytes >> 20})
}

func (c *Consola) subirLibros(w http.ResponseWriter, r *http.Request) {
	// Muchos megas desde un teléfono no llegan en el minuto que tienen los demás.
	plazo, hasta := http.NewResponseController(w), time.Now().Add(30*time.Minute)
	_, _ = plazo.SetReadDeadline(hasta), plazo.SetWriteDeadline(hasta)
	r.Body = http.MaxBytesReader(w, r.Body, topeSubida)
	// Según van llegando, de uno en uno: cien libros no caben en la memoria de la Pi, ni hace
	// falta que quepan en su disco dos veces.
	partes, err := r.MultipartReader()
	var bien, mal []string
	for err == nil {
		var p *multipart.Part
		if p, err = partes.NextPart(); err != nil {
			break
		}
		if p.FormName() != "libro" || p.FileName() == "" {
			continue
		}
		var datos []byte
		if datos, err = io.ReadAll(io.LimitReader(p, libros.MaxBytes+1)); err != nil {
			break
		}
		l, e := c.libros.Anadir(p.FileName(), datos)
		var no libros.Error
		switch {
		case errors.As(e, &no):
			mal = append(mal, "«"+p.FileName()+"» "+no.Error())
		case e != nil:
			c.fallo(w, e)
			return
		default:
			bien = append(bien, "«"+l.Titulo+"»")
		}
	}
	cortado := ""
	if mucho := (*http.MaxBytesError)(nil); errors.As(err, &mucho) {
		cortado = "El resto no se ha subido porque supera el tamaño máximo por envío. Súbelo en varias partes."
	} else if err != io.EOF {
		cortado = "El resto no se ha subido porque el envío se ha interrumpido. Vuelve a intentarlo."
	}
	if cortado != "" && len(bien)+len(mal) == 0 {
		cortado = strings.Replace(cortado, "El resto no", "No", 1)
	}
	a := aviso{Malo: len(mal) > 0 || cortado != ""}
	switch len(bien) {
	case 0:
	case 1:
		a.Texto = bien[0] + " se ha subido. El dispositivo lo descargará en la próxima sincronización. "
	default:
		a.Texto = fmt.Sprintf("Se han subido %d libros. El dispositivo los descargará en la próxima sincronización. ", len(bien))
	}
	if n := len(mal) - 5; n > 0 {
		mal = append(mal[:5], fmt.Sprintf("y %d más", n))
	}
	switch len(mal) {
	case 0:
	case 1:
		a.Texto += "No se ha subido " + strings.Replace(mal[0], "» ", "». El archivo ", 1) + ". "
	default:
		a.Texto += "No se han subido: " + strings.Join(mal, "; ") + ". "
	}
	if a.Texto += cortado; a.Texto == "" {
		a = aviso{Texto: "Selecciona al menos un libro.", Malo: true}
	}
	c.avisar(r, a)
	c.ir(w, r, "/libros", "")
}

func (c *Consola) quitarLibro(w http.ResponseWriter, r *http.Request) {
	l, estaba, err := c.libros.Quitar(r.FormValue("hash"))
	if err != nil {
		c.fallo(w, err)
		return
	}
	if estaba {
		a := aviso{Texto: "«" + l.Titulo + "» quitado."}
		if l.EnSitio {
			a.Texto = "«" + l.Titulo + "» se borra de la SD al sincronizar."
		}
		c.avisar(r, a)
	}
	c.ir(w, r, "/libros", "")
}

// peso lo dice como se dice de un fichero: «1,2 MB», «340 KB».
func peso(n int) string {
	if n >= 1<<20 {
		return strings.Replace(fmt.Sprintf("%.1f MB", float64(n)/(1<<20)), ".", ",", 1)
	}
	return fmt.Sprintf("%d KB", max(n>>10, 1))
}
