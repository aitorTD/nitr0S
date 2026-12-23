package consola

import (
	"encoding/json"
	"fmt"
	"net/http"
	"sort"

	"github.com/aitorTD/nitr0S/servidor/internal/banco"
	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- Bancos -------------------------------------------------------------------

func rotuloCategoria(clave string) string {
	if r, ok := bancos.Rotulo(clave); ok {
		return r
	}
	return "sin categoría"
}

func (c *Consola) bancosForm(w http.ResponseWriter, r *http.Request) {
	datos := map[string]any{"Publicados": c.publicados(), "Categorias": bancos.Categorias}
	// Corregir uno es volver a publicarlo: se trae su JSON al formulario.
	if h := r.URL.Query().Get("editar"); h != "" {
		if crudo, tipo, ok := c.db.Bajar(h); ok && tipo == "banco" {
			cats, _ := c.bancos.PorHash()
			datos["JSON"], datos["Categoria"], datos["Editando"] = string(crudo), cats[h], true
		}
	}
	c.render(w, r, "bancos.html", datos)
}

func (c *Consola) bancosPublicar(w http.ResponseWriter, r *http.Request) {
	crudo := []byte(r.FormValue("json"))
	cat := r.FormValue("categoria")
	b, errs := banco.Validar(crudo, nil)
	// La categoría se comprueba JUNTO a lo demás y no antes, para que quien
	// pega un JSON malo y además se deja la categoría vea los dos problemas de
	// una vez. Es la misma razón por la que Validar devuelve todos los errores
	// y no el primero.
	if _, ok := bancos.Rotulo(cat); !ok {
		errs = append(errs, "hay que elegir de qué son estas preguntas: Test TAI o Test Psicología")
	}
	if errs != nil {
		c.render(w, r, "bancos.html", map[string]any{
			"Errores": errs, "JSON": string(crudo), "Categoria": cat,
			"Categorias": bancos.Categorias, "Publicados": c.publicados()})
		return
	}
	// Publicar de verdad, no solo validar. Los BYTES van al almacén de
	// contenido —clase C1, direccionada por hash y sin fusión— y lo que va al
	// registro es el puntero que le dice al aparato dónde buscarlos.
	if _, err := c.bancos.Publicar(c.autorBancos(), b, crudo, cat); err != nil {
		c.fallo(w, err)
		return
	}
	// Se redirige, y así recargar la página no lo publica otra vez.
	c.avisar(r, aviso{Texto: fmt.Sprintf("«%s» publicado en %s, con %s. El aparato se lo baja al sincronizar.",
		b.Nombre, rotuloCategoria(cat), preguntas(len(b.Preguntas)))})
	http.Redirect(w, r, "/bancos", http.StatusSeeOther)
}

func preguntas(n int) string {
	if n == 1 {
		return "1 pregunta"
	}
	return fmt.Sprintf("%d preguntas", n)
}

func (c *Consola) autorBancos() bancos.Autor {
	return bancos.Autor{ID: c.cfg.ServerID, Tipo: opfmt.AuthorConsole}
}

// bancosMover cambia un banco de puerta sin volver a pegar su JSON.
func (c *Consola) bancosMover(w http.ResponseWriter, r *http.Request) {
	cat := r.FormValue("categoria")
	if _, ok := bancos.Rotulo(cat); ok {
		if _, err := c.bancos.Mover(c.autorBancos(), r.FormValue("hash"), cat); err != nil {
			c.fallo(w, err)
			return
		}
	}
	http.Redirect(w, r, "/bancos", http.StatusSeeOther)
}

func (c *Consola) bancosRetirar(w http.ResponseWriter, r *http.Request) {
	hash := r.FormValue("hash")
	nombre := "El banco"
	for _, p := range c.publicados() {
		if p.Hash == hash {
			nombre = "«" + p.Nombre + "»"
		}
	}
	hay, err := c.bancos.Retirar(c.autorBancos(), hash)
	if err != nil {
		c.fallo(w, err)
		return
	}
	if hay {
		c.avisar(r, aviso{Texto: nombre + " retirado. Desaparece del aparato al sincronizar; sus resultados se quedan."})
	}
	http.Redirect(w, r, "/bancos", http.StatusSeeOther)
}

// Un banco vigente: los bytes vienen del almacén de contenido y la categoría de la
// entidad que los apunta.
type BancoPublicado struct {
	store.Contenido
	Clave, Rotulo string
	Preguntas     string
}

// publicados son los que hay ahora. Las versiones viejas siguen guardadas, porque las
// respuestas que se dieron las necesitan, pero ya no apunta nadie a ellas y no se enseñan.
func (c *Consola) publicados() []BancoPublicado {
	p, err := c.db.Publicados("banco")
	if err != nil {
		return nil
	}
	cats, err := c.bancos.PorHash()
	if err != nil {
		return nil
	}
	var out []BancoPublicado
	for _, k := range p {
		cat, vigente := cats[k.Hash]
		if !vigente {
			continue
		}
		var b banco.Banco
		if crudo, _, ok := c.db.Bajar(k.Hash); ok {
			_ = json.Unmarshal(crudo, &b)
		}
		out = append(out, BancoPublicado{k, cat, rotuloCategoria(cat), preguntas(len(b.Preguntas))})
	}
	sort.SliceStable(out, func(i, j int) bool { return out[i].Nombre < out[j].Nombre })
	return out
}
