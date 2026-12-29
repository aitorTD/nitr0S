package consola

import (
	"bytes"
	"encoding/json"
	"fmt"
	"net/http"
	"net/url"
	"strconv"
	"strings"

	"github.com/aitorTD/nitr0S/servidor/internal/banco"
	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/notas"
)

// --- Un banco por dentro -------------------------------------------------------------
//
// Las preguntas, para leerlas y corregirlas de una en una. Por debajo sigue siendo lo mismo:
// cada cambio publica el banco entero otra vez, que es como lo conoce el aparato. El
// question_id de una pregunta no cambia al corregirla, así que su progreso tampoco.

func rutaBanco(hash string) string { return "/bancos/ver?hash=" + url.QueryEscape(hash) }

func rutaPregunta(hash string, id uint64) string {
	n := strconv.FormatUint(id, 10)
	return rutaBanco(hash) + "&mira=" + n + "#p" + n
}

func (c *Consola) leerBanco(hash string) (b banco.Banco, ok bool) {
	crudo, tipo, hay := c.db.Bajar(hash)
	if !hay || tipo != "banco" {
		return b, false
	}
	return b, json.Unmarshal(crudo, &b) == nil
}

func (c *Consola) verBanco(w http.ResponseWriter, r *http.Request) {
	hash := r.URL.Query().Get("hash")
	mira, _ := strconv.ParseUint(r.URL.Query().Get("mira"), 10, 64)
	for _, p := range c.publicados() {
		if p.Hash != hash {
			continue
		}
		b, _ := c.leerBanco(hash)
		varias, _ := c.borrador(r)
		c.render(w, r, "banco.html", map[string]any{"P": p, "B": b, "Mira": mira, "DeTest": bancos.DeTest(), "Varias": varias,
			"MaxEnunciado": banco.MaxEnunciado, "MaxOpcion": banco.MaxOpcion, "Huecos": make([]struct{}, huecosNueva)})
		return
	}
	c.ir(w, r, "/bancos", "El banco se ha modificado o ya no existe. Ábrelo de nuevo desde esta página.")
}

// borrador es lo que se había escrito en «varias» y no se pudo guardar. No se lo lleva: de
// eso se encarga render, que lo recoge con el aviso.
func (c *Consola) borrador(r *http.Request) (texto, de string) {
	c.mu.Lock()
	defer c.mu.Unlock()
	a := c.avisos[sesion(r)]
	return a.Borrador, a.De
}

const huecosNueva = 4 // opciones que trae una pregunta nueva

// deFormulario lee una pregunta. Las opciones en blanco no cuentan, y la correcta se busca
// por la que estaba marcada, no por el sitio en que queda.
func deFormulario(r *http.Request) banco.Pregunta {
	p := banco.Pregunta{Enunciado: strings.TrimSpace(strings.ReplaceAll(r.FormValue("enunciado"), "\r\n", "\n"))}
	marcada := r.FormValue("correcta")
	for i, o := range r.Form["opcion"] {
		if o = limpio(o); o == "" {
			continue
		}
		if marcada == strconv.Itoa(i) {
			n := len(p.Opciones)
			p.Correcta = &n
		}
		p.Opciones = append(p.Opciones, o)
	}
	return p
}

// deTarjeta lee una tarjeta: el anverso es el enunciado, y el reverso su única opción.
func deTarjeta(anverso, reverso string) banco.Pregunta {
	cero := 0
	p := banco.Pregunta{Enunciado: notas.Limpiar(anverso), Correcta: &cero}
	if reverso = notas.Limpiar(reverso); reverso != "" {
		p.Opciones = []string{reverso}
	}
	return p
}

// deVarias lee tarjetas de una en una por renglón, con el anverso y el reverso separados por
// un tabulador —así salen de una hoja de cálculo y de otros programas de tarjetas—, por una
// barra o por un punto y coma. Si algún renglón no se entiende, dice cuál y no da ninguna.
func deVarias(texto string) ([]banco.Pregunta, string) {
	var out []banco.Pregunta
	for i, l := range strings.Split(strings.ReplaceAll(texto, "\r\n", "\n"), "\n") {
		if strings.TrimSpace(l) == "" {
			continue
		}
		var p banco.Pregunta
		for _, sep := range []string{"\t", "|", ";"} {
			if a, b, ok := strings.Cut(l, sep); ok {
				p = deTarjeta(a, b)
				break
			}
		}
		if p.Enunciado == "" || len(p.Opciones) == 0 {
			return nil, fmt.Sprintf("en la línea %d falta el anverso o el reverso. El formato es «anverso | reverso»", i+1)
		}
		out = append(out, p)
	}
	if out == nil {
		return nil, "no hay ninguna tarjeta"
	}
	return out, ""
}

// usados son todos los números que se han gastado alguna vez: los de las versiones viejas y
// los bancos retirados también cuentan, porque hay respuestas que apuntan a ellos.
func (c *Consola) usados() (preguntas map[uint64]bool, mayorBanco uint32, err error) {
	preguntas = map[uint64]bool{}
	ps, err := c.db.Publicados("banco")
	for _, p := range ps {
		b, _ := c.leerBanco(p.Hash)
		mayorBanco = max(mayorBanco, b.BankID)
		for _, q := range b.Preguntas {
			preguntas[q.QuestionID] = true
		}
	}
	return preguntas, mayorBanco, err
}

// libre es el primer número sin gastar detrás de los del banco.
func libre(b banco.Banco, gastados map[uint64]bool) uint64 {
	n := uint64(b.BankID) * 1000
	for _, q := range b.Preguntas {
		n = max(n, q.QuestionID)
	}
	for n++; gastados[n]; n++ {
	}
	return n
}

// aJSON lo deja legible, que alguien lo puede abrir para corregirlo a mano; si así no
// cabe en el aparato, apretado. Y con < y & tal cual, no como \u003c.
func aJSON(b banco.Banco) ([]byte, error) {
	var out bytes.Buffer
	for _, sangria := range []string{" ", ""} {
		out.Reset()
		e := json.NewEncoder(&out)
		e.SetEscapeHTML(false)
		e.SetIndent("", sangria)
		if err := e.Encode(b); err != nil {
			return nil, err
		}
		if out.Len() <= banco.MaxBytes {
			break
		}
	}
	return bytes.TrimSpace(out.Bytes()), nil
}

// republicar valida y publica lo que haya quedado, y lleva a `id` si no es cero.
func (c *Consola) republicar(w http.ResponseWriter, r *http.Request, b banco.Banco, cat, atras string, id uint64, bien string) {
	crudo, err := aJSON(b)
	if err != nil {
		c.fallo(w, err)
		return
	}
	if _, errs := bancos.Validar(crudo, cat); errs != nil {
		c.avisar(r, aviso{Texto: "No se ha guardado. " + frase(errs[0]), Malo: true, Borrador: r.FormValue("varias"), De: limpio(r.FormValue("nombre"))})
		c.ir(w, r, atras, "")
		return
	}
	hash, err := c.bancos.Publicar(c.autorBancos(), &b, crudo, cat)
	if err != nil {
		c.fallo(w, err)
		return
	}
	c.avisar(r, aviso{Texto: bien})
	destino := rutaBanco(hash)
	if id != 0 {
		destino = rutaPregunta(hash, id)
	}
	c.ir(w, r, destino, "")
}

// vigente es el banco del formulario, si sigue siendo el de ahora. Si se ha cambiado desde
// otro sitio, guardar encima se llevaría aquello por delante.
func (c *Consola) vigente(w http.ResponseWriter, r *http.Request) (b banco.Banco, cat string, ok bool) {
	hash := r.FormValue("hash")
	cats, err := c.bancos.PorHash()
	if err != nil {
		c.fallo(w, err)
		return b, "", false
	}
	if cat, ok = cats[hash]; ok {
		b, ok = c.leerBanco(hash)
	}
	if !ok {
		c.ir(w, r, "/bancos", "No se ha guardado. El banco se ha modificado o ya no existe.")
	}
	return b, cat, ok
}

// bancoPregunta añade, cambia o quita una.
func (c *Consola) bancoPregunta(w http.ResponseWriter, r *http.Request) {
	b, cat, ok := c.vigente(w, r)
	if !ok {
		return
	}
	atras := rutaBanco(r.FormValue("hash"))
	mazo := cat == bancos.Tarjetas
	p, cosa := deFormulario(r), "Pregunta"
	if mazo {
		p, cosa = deTarjeta(r.FormValue("enunciado"), r.FormValue("reverso")), "Tarjeta"
	}
	p.BankID = b.BankID
	id, _ := strconv.ParseUint(r.FormValue("id"), 10, 64)
	if id == 0 {
		gastados, _, err := c.usados()
		if err != nil {
			c.fallo(w, err)
			return
		}
		p.QuestionID = libre(b, gastados)
		if malo := incompleta(p, mazo); malo != "" {
			c.ir(w, r, atras, malo)
			return
		}
		b.Preguntas = append(b.Preguntas, p)
		c.republicar(w, r, b, cat, atras, p.QuestionID, cosa+" añadida.")
		return
	}
	for i, q := range b.Preguntas {
		if q.QuestionID != id {
			continue
		}
		if r.FormValue("quitar") != "" {
			if len(b.Preguntas) == 1 {
				c.ir(w, r, atras, "Es la única pregunta del banco. Si no la necesitas, retira el banco completo.")
				return
			}
			b.Preguntas = append(b.Preguntas[:i:i], b.Preguntas[i+1:]...)
			c.republicar(w, r, b, cat, atras, 0, cosa+" quitada.")
			return
		}
		p.QuestionID = id
		if malo := incompleta(p, mazo); malo != "" {
			c.ir(w, r, atras, malo)
			return
		}
		b.Preguntas[i] = p
		c.republicar(w, r, b, cat, atras, id, cosa+" guardada.")
		return
	}
	c.ir(w, r, atras, "No se ha guardado. Ese elemento ya no está en el banco.")
}

// incompleta dice qué falta, en palabras de quien rellena un formulario y no de quien
// escribe un JSON.
func incompleta(p banco.Pregunta, mazo bool) string {
	switch {
	case mazo && p.Enunciado == "":
		return "No se ha guardado. Falta el anverso."
	case mazo && len(p.Opciones) == 0:
		return "No se ha guardado. Falta el reverso."
	case mazo:
		return ""
	case p.Enunciado == "":
		return "No se ha guardado. Falta la pregunta."
	case len(p.Opciones) < banco.MinOpciones:
		return fmt.Sprintf("No se ha guardado. Hacen falta al menos %d respuestas.", banco.MinOpciones)
	case p.Correcta == nil:
		return "No se ha guardado. Marca cuál es la correcta."
	}
	return ""
}

// bancoNombre cambia cómo se llama y en qué test sale.
func (c *Consola) bancoNombre(w http.ResponseWriter, r *http.Request) {
	b, cat, ok := c.vigente(w, r)
	if !ok {
		return
	}
	atras := rutaBanco(r.FormValue("hash"))
	nombre, nueva := limpio(r.FormValue("nombre")), r.FormValue("categoria")
	if nombre == "" {
		c.ir(w, r, atras, "No se ha guardado. Escribe un nombre.")
		return
	}
	if _, ok := bancos.Rotulo(nueva); ok && nueva != cat {
		if (nueva == bancos.Tarjetas) != (cat == bancos.Tarjetas) {
			c.ir(w, r, atras, "No se ha guardado. Un banco de test no puede convertirse en un mazo de tarjetas, ni viceversa.")
			return
		}
		cat = nueva
	}
	// Cambiar solo de test no toca las preguntas: ni bytes nuevos ni otra descarga.
	if nombre == b.Nombre {
		if _, err := c.bancos.Mover(c.autorBancos(), r.FormValue("hash"), cat); err != nil {
			c.fallo(w, err)
			return
		}
		c.avisar(r, aviso{Texto: "Guardado."})
		c.ir(w, r, atras, "")
		return
	}
	b.Nombre = nombre
	c.republicar(w, r, b, cat, atras, 0, "Guardado.")
}

// bancoNuevo empieza uno con su primera pregunta: el aparato no admite bancos vacíos.
func (c *Consola) bancoNuevo(w http.ResponseWriter, r *http.Request) {
	cat, p := r.FormValue("categoria"), deFormulario(r)
	nombre := limpio(r.FormValue("nombre"))
	if _, ok := bancos.Rotulo(cat); !ok || nombre == "" || cat == bancos.Tarjetas {
		c.ir(w, r, "/bancos", "No se ha creado. Escribe un nombre y elige el test de destino.")
		return
	}
	if malo := incompleta(p, false); malo != "" {
		c.ir(w, r, "/bancos", malo)
		return
	}
	c.crearBanco(w, r, nombre, cat, []banco.Pregunta{p}, "Banco creado. El dispositivo lo descargará al sincronizar.")
}

func (c *Consola) crearBanco(w http.ResponseWriter, r *http.Request, nombre, cat string, ps []banco.Pregunta, bien string) {
	gastados, mayor, err := c.usados()
	if err != nil {
		c.fallo(w, err)
		return
	}
	b := banco.Banco{BankID: mayor + 1, Nombre: nombre}
	c.republicar(w, r, con(b, ps, gastados), cat, "/bancos", 0, bien)
}

// con le añade preguntas a un banco, cada una con un número sin gastar.
func con(b banco.Banco, ps []banco.Pregunta, gastados map[uint64]bool) banco.Banco {
	for _, p := range ps {
		p.BankID, p.QuestionID = b.BankID, libre(b, gastados)
		b.Preguntas = append(b.Preguntas, p)
	}
	return b
}

// mazoNuevo empieza un mazo con las tarjetas que se peguen.
func (c *Consola) mazoNuevo(w http.ResponseWriter, r *http.Request) {
	nombre, texto := limpio(r.FormValue("nombre")), r.FormValue("varias")
	ps, malo := deVarias(texto)
	if nombre == "" {
		malo = "ponle nombre"
	}
	if malo != "" {
		c.avisar(r, aviso{Texto: "No se ha creado. " + frase(malo), Malo: true, Borrador: texto, De: nombre})
		c.ir(w, r, "/bancos", "")
		return
	}
	c.crearBanco(w, r, nombre, bancos.Tarjetas, ps, "Mazo creado, con "+cuantas(len(ps), true)+". El dispositivo lo descargará al sincronizar.")
}

// mazoVarias añade tarjetas de golpe a un mazo que ya está.
func (c *Consola) mazoVarias(w http.ResponseWriter, r *http.Request) {
	b, cat, ok := c.vigente(w, r)
	if !ok {
		return
	}
	atras, texto := rutaBanco(r.FormValue("hash")), r.FormValue("varias")
	ps, malo := deVarias(texto)
	if cat != bancos.Tarjetas {
		malo = "eso no es un mazo de tarjetas"
	}
	if malo != "" {
		c.avisar(r, aviso{Texto: "No se han añadido. " + frase(malo), Malo: true, Borrador: texto})
		c.ir(w, r, atras, "")
		return
	}
	gastados, _, err := c.usados()
	if err != nil {
		c.fallo(w, err)
		return
	}
	n := len(b.Preguntas)
	b = con(b, ps, gastados)
	bien := cuantas(len(ps), true) + " más."
	c.republicar(w, r, b, cat, atras, b.Preguntas[n].QuestionID, bien)
}
