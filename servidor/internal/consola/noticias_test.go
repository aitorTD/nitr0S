package consola_test

import (
	"net/url"
	"strings"
	"testing"
)

func TestNoticiasSeEscribenSeCorrigenYSeBorran(t *testing.T) {
	f := nuevo(t)
	f.entrar()
	_, html := f.post("/noticias/crear", url.Values{
		"titular": {"Nieva en la <sierra>"}, "contenido": {"Mucho."}, "fuente": {"AEMET"}})
	if !strings.Contains(html, "Nieva en la &lt;sierra&gt;") {
		t.Fatal("la noticia no sale, o sale sin escapar")
	}
	ns, err := f.db.Noticias()
	if err != nil || len(ns) != 1 {
		t.Fatalf("hay %d noticias (%v), tenía que haber una", len(ns), err)
	}
	// Sin contenido no se crea, y se dice por qué.
	resp, _ := f.post("/noticias/crear", url.Values{"titular": {"Vacía"}})
	if resp.Request.URL.Query().Get("error") == "" {
		t.Error("una noticia sin contenido se ha aceptado sin decir nada")
	}
	// Un borrado sin decir cuál no puede llevarse ninguna.
	f.post("/noticias/borrar", url.Values{})
	f.post("/noticias/borrar", url.Values{"cuales": {"leidas"}})
	if ns, _ = f.db.Noticias(); len(ns) != 1 {
		t.Fatalf("quedan %d: se ha borrado una que no se pidió", len(ns))
	}
	f.post("/noticias/borrar", url.Values{"cuales": {"todas"}})
	if ns, _ = f.db.Noticias(); len(ns) != 0 {
		t.Errorf("quedan %d después de borrarlas todas", len(ns))
	}
}
