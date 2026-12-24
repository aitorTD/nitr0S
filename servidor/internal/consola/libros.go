package consola

import (
	"errors"
	"fmt"
	"io"
	"net/http"
	"strings"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/libros"
)

// --- Libros ---------------------------------------------------------------------------
//
// Se suben aquí y el aparato se los baja a la tarjeta al sincronizar. Salen todos los que hay
// en ella, también los que no se han subido aquí. Ver internal/libros.

const topeSubida = 4 * libros.MaxBytes // de una vez, entre todos los que se elijan

func (c *Consola) verLibros(w http.ResponseWriter, r *http.Request) {
	ls, ajenos, err := c.libros.Lista()
	if err != nil {
		c.fallo(w, err)
		return
	}
	faltan := 0
	for _, l := range ls {
		if !l.EnSitio {
			faltan++
		}
	}
	c.render(w, r, "libros.html", map[string]any{"Libros": ls, "Ajenos": ajenos, "Total": len(ls) + len(ajenos), "Faltan": faltan, "Max": libros.Max, "MaxMB": libros.MaxBytes >> 20})
}

func (c *Consola) subirLibros(w http.ResponseWriter, r *http.Request) {
	// Muchos megas desde un teléfono no llegan en el minuto que tienen los demás.
	plazo, hasta := http.NewResponseController(w), time.Now().Add(15*time.Minute)
	_, _ = plazo.SetReadDeadline(hasta), plazo.SetWriteDeadline(hasta)
	r.Body = http.MaxBytesReader(w, r.Body, topeSubida)
	if err := r.ParseMultipartForm(1 << 20); err != nil {
		malo := "No se ha subido: ha llegado a medias. Prueba otra vez."
		if mucho := (*http.MaxBytesError)(nil); errors.As(err, &mucho) {
			malo = fmt.Sprintf("No se ha subido: es demasiado de una vez. Caben %d MB por libro; súbelos de uno en uno.", libros.MaxBytes>>20)
		}
		c.ir(w, r, "/libros", malo)
		return
	}
	defer func() { _ = r.MultipartForm.RemoveAll() }()
	var bien, mal []string
	for _, f := range r.MultipartForm.File["libro"] {
		datos, err := leerSubido(f.Open)
		var l libros.Libro
		if err == nil {
			l, err = c.libros.Anadir(f.Filename, datos)
		}
		var no libros.Error
		switch {
		case errors.As(err, &no):
			mal = append(mal, "«"+f.Filename+"» "+no.Error())
		case err != nil:
			c.fallo(w, err)
			return
		default:
			bien = append(bien, "«"+l.Titulo+"»")
		}
	}
	a := aviso{Malo: len(mal) > 0}
	switch len(bien) {
	case 0:
	case 1:
		a.Texto = bien[0] + " se descarga en el aparato al sincronizar. "
	default:
		a.Texto = fmt.Sprintf("%d libros subidos. Se descargan en el aparato al sincronizar. ", len(bien))
	}
	if a.Malo {
		a.Texto += "No se ha subido: " + strings.Join(mal, "; ") + "."
	} else if a.Texto == "" {
		a = aviso{Texto: "Elige antes un libro.", Malo: true}
	}
	c.avisar(r, a)
	c.ir(w, r, "/libros", "")
}

func leerSubido[F io.ReadCloser](abrir func() (F, error)) ([]byte, error) {
	f, err := abrir()
	if err != nil {
		return nil, err
	}
	defer f.Close()
	return io.ReadAll(io.LimitReader(f, libros.MaxBytes+1))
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
			a.Texto = "«" + l.Titulo + "» se borra del aparato al sincronizar."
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
