package agente

import (
	"encoding/json"
	"io"
	"net/http"

	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

// --- Bancos de preguntas: la clase C1 -----------------------------------------
//
// Un banco no es una lista de la compra, y por eso no va por las mismas rutas.
// El documento de sincronización lo fija: «versionado, direccionado por hash,
// se reemplaza entero, SIN FUSIÓN». Fusionar dos versiones campo a campo daría
// un banco que nadie escribió, con la pregunta 3 de una y la 7 de otra.
//
// Así que se parte en dos:
//
//   · Los BYTES van al almacén de contenido, identificados por su hash. Dos
//     publicaciones del mismo contenido son el mismo objeto.
//   · El PUNTERO va al registro de operaciones: una entidad de tipo banco que
//     dice «el banco 1001 está ahora en el hash H». Eso sí se fusiona bien,
//     porque es un solo campo y gana el último.
//
// Y antes de nada, el validador. La regla del manifiesto §6.4 vale igual para
// un agente que para la consola: NUNCA ACEPTAR DATOS QUE EL APARATO
// RECHAZARÍA. Como el banco es del servidor, un dato que aquí pasara y allí no
// se quedaría publicado y roto, que es peor que no publicarlo.

const (
	TipoBanco = bancos.Tipo
	CampoHash = bancos.CampoHash
)

const ayudaCategoria = "POST /v1/agente/bancos?categoria=tai, ?categoria=psicologia o ?categoria=tarjetas"

func (s *Servidor) rutasBancos(mux Enrutador) {
	mux.HandleFunc("GET /v1/agente/bancos", s.con(store.AmbitoLeer, s.listarBancos))
	mux.HandleFunc("POST /v1/agente/bancos", s.con(store.AmbitoEscribir, s.publicarBanco))
}

func (s *Servidor) listarBancos(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	pub, err := s.db.Publicados("banco")
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	cats, err := s.bancos.PorHash()
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}
	out := []map[string]any{}
	for _, c := range pub {
		cat, vigente := cats[c.Hash]
		out = append(out, map[string]any{
			"hash": c.Hash, "nombre": c.Nombre, "bytes": c.Tamano,
			"categoria": cat, "vigente": vigente,
			"publicado": c.CreadoEn.UTC().Format("2006-01-02T15:04:05Z"),
			"mio":       c.Autor == a.AuthorID,
			"url":       "/v1/content/" + c.Hash,
		})
	}
	escribirJSON(w, http.StatusOK, map[string]any{"bancos": out, "total": len(out)})
}

// publicarBanco recibe el JSON del banco TAL CUAL, lo valida y lo publica.
//
// El cuerpo no se envuelve en otro objeto a propósito: es el mismo fichero que
// se pega en la consola, así que lo que valga en un sitio vale en el otro y no
// hay dos formatos que mantener de acuerdo.
func (s *Servidor) publicarBanco(w http.ResponseWriter, r *http.Request, a ctxAgente) {
	crudo, err := io.ReadAll(http.MaxBytesReader(nil, r.Body, 4<<20))
	if err != nil {
		s.fallo(w, http.StatusBadRequest, "CUERPO", "no se pudo leer el banco: "+err.Error())
		return
	}
	// La categoría va en la dirección y no en el JSON, que es el del banco y nada más.
	// Un banco que ya la tiene la conserva; a uno nuevo se le exige, porque sin ella no
	// sale en el aparato y nadie se entera. Se mira antes de validar: un mazo de tarjetas
	// no lleva lo mismo que un test.
	cat := r.URL.Query().Get("categoria")
	if cat == "" {
		var quien struct {
			BankID uint32 `json:"bank_id"`
		}
		_ = json.Unmarshal(crudo, &quien) // si no se entiende, ya lo dirá el validador
		if cat, err = s.bancos.Categoria(quien.BankID); err != nil {
			s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
			return
		}
	}
	b, errs := bancos.Validar(crudo, cat)
	rotulo, conCategoria := bancos.Rotulo(cat)
	if errs != nil {
		if !conCategoria {
			errs = append(errs, "además falta la categoría: "+ayudaCategoria)
		}
		// Se devuelven TODOS los errores, no el primero: quien tiene que
		// arreglar un banco de doscientas preguntas no puede hacerlo de uno
		// en uno.
		escribirJSON(w, http.StatusUnprocessableEntity, map[string]any{
			"error": errorJSON{Codigo: "BANCO-NO-VALIDO",
				Mensaje: "el banco no pasa la validación, así que no se publica",
				Ayuda:   "el aparato lo rechazaría, y publicarlo roto es peor que no publicarlo"},
			"errores": errs,
		})
		return
	}

	if !conCategoria {
		escribirJSON(w, http.StatusUnprocessableEntity, map[string]any{"error": errorJSON{
			Codigo: "CATEGORIA", Mensaje: "falta decir de qué son estas preguntas",
			Ayuda: ayudaCategoria}})
		return
	}
	hash, err := s.bancos.Publicar(bancos.Autor{ID: a.AuthorID, Tipo: opfmt.AuthorAgent}, b, crudo, cat)
	if err != nil {
		s.fallo(w, http.StatusInternalServerError, "ALMACEN", err.Error())
		return
	}

	escribirJSON(w, http.StatusCreated, map[string]any{
		"banco": b.BankID, "nombre": b.Nombre, "preguntas": len(b.Preguntas), "categoria": rotulo,
		"hash": hash, "url": "/v1/content/" + hash,
		"nota": "publicado; el aparato se lo baja por el hash en su próxima sincronización",
	})
}
