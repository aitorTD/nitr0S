// Package firmware publica una versión de nitr0S para que el aparato se la baje sin
// cable.
//
// Los bytes van al almacén de contenido, que se sirve sin firmar porque el hash los
// responde, y el ANUNCIO —qué hash, qué versión y de cuándo— es una entidad del registro,
// que viaja en el sobre firmado con el secreto del aparato. Quien no tenga ese secreto no
// puede hacer que el aparato se ponga nada. Los agentes tampoco: solo escriben en sus
// tipos, y este es del servidor.
//
// Se publica con `nitr0sd -firmware`, o sea entrando en la Pi. No hay puerta por HTTP.
package firmware

import (
	"bytes"
	"crypto/sha256"
	"encoding/binary"
	"encoding/hex"
	"errors"
	"fmt"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/versiones"
)

// Los mismos números que firmware/nucleo/almacen.c.
const (
	Tipo         uint16 = 60
	CampoHash    uint16 = 1 // 64 cifras hexadecimales
	CampoVersion uint16 = 2 // texto
	CampoFecha   uint16 = 3 // la del commit, unix, 8 bytes
	CampoTamano  uint16 = 4 // bytes, 4 bytes
	CampoNotas   uint16 = 5 // lo que trae, un cambio por renglón; vacío si no se sabe
)

const (
	clase = "firmware" // el tipo dentro del almacén de contenido

	// MaxImagen es lo que cabe en cada hueco del aparato (RELEVO_HUECO, en relevo.h).
	MaxImagen = 0x280000

	enCabecera = 24 // esp_image_header_t
	enDesc     = 32 // detrás, la cabecera del primer segmento y esp_app_desc_t
	enMarca    = enDesc + 256
	chipS3     = 9
)

// Imagen es lo que dice de sí mismo un nitr0s.bin.
type Imagen struct {
	Hash    string
	Version string
	Fecha   time.Time
	Tamano  int
}

// Leer comprueba que es un nitr0S entero para este aparato. El aparato lo vuelve a
// comprobar antes de ponérselo; esto es para que el error salga aquí, al publicar.
func Leer(b []byte) (Imagen, error) {
	switch {
	case len(b) < enMarca+8+sha256.Size:
		return Imagen{}, errors.New("eso no es un nitr0s.bin: es demasiado corto")
	case len(b) > MaxImagen:
		return Imagen{}, fmt.Errorf("mide %d bytes y en el aparato caben %d", len(b), MaxImagen)
	case b[0] != 0xE9 || binary.LittleEndian.Uint32(b[enDesc:]) != 0xABCD5432:
		return Imagen{}, errors.New("eso no es una aplicación de ESP-IDF")
	case binary.LittleEndian.Uint16(b[12:]) != chipS3:
		return Imagen{}, errors.New("no es para un ESP32-S3")
	case b[enCabecera-1] != 1:
		return Imagen{}, errors.New("no lleva su resumen al final")
	case texto(b[enDesc+48:enDesc+80]) != "nitr0s":
		return Imagen{}, fmt.Errorf("es otro proyecto: %q", texto(b[enDesc+48:enDesc+80]))
	case binary.LittleEndian.Uint32(b[enMarca:]) != 0x3053726E:
		return Imagen{}, errors.New("es de antes de que hubiera actualizaciones: no lleva la marca")
	}
	fin := len(b) - sha256.Size
	if s := sha256.Sum256(b[:fin]); !bytes.Equal(s[:], b[fin:]) {
		return Imagen{}, errors.New("no está entero: el resumen no cuadra")
	}
	s := sha256.Sum256(b)
	im := Imagen{
		Hash: hex.EncodeToString(s[:]), Version: texto(b[enDesc+16 : enDesc+48]), Tamano: len(b),
		Fecha: time.Unix(int64(binary.LittleEndian.Uint32(b[enMarca+4:])), 0),
	}
	if im.Version == "" || im.Fecha.Unix() == 0 {
		return Imagen{}, errors.New("no dice qué versión es o de cuándo")
	}
	return im, nil
}

func texto(b []byte) string {
	if i := bytes.IndexByte(b, 0); i >= 0 {
		b = b[:i]
	}
	return string(b)
}

// Publicar la deja anunciada. Solo se guarda una: la anterior la conserva el aparato.
// Volver a publicar la misma no hace nada.
func Publicar(db *store.DB, esquema merge.Schema, serverID uint64, b []byte) (Imagen, error) {
	im, err := Leer(b)
	if err != nil {
		return im, err
	}
	ops, err := db.Ops()
	if err != nil {
		return im, err
	}
	set := merge.New(esquema)
	set.ApplyAll(ops)
	id := opfmt.EntityID{CreatorID: serverID}
	for _, e := range set.Entities() {
		if e.Type != Tipo || e.Deleted() {
			continue
		}
		id = e.ID
		if v, ok := e.Field(CampoHash); ok && string(v) == im.Hash {
			return im, nil
		}
		// El aparato no se la ofrecería a nadie: solo mira las más nuevas que la suya.
		if v, ok := e.Field(CampoFecha); ok && len(v) == 8 {
			if hay := time.Unix(int64(binary.BigEndian.Uint64(v)), 0); im.Fecha.Before(hay) {
				return im, fmt.Errorf("ya hay publicada una más nueva, del %s", hay.Format("2/1/2006 15:04"))
			}
		}
	}
	if _, err := db.Publicar(clase, "nitr0S "+im.Version, b, serverID); err != nil {
		return im, err
	}
	fecha := binary.BigEndian.AppendUint64(nil, uint64(im.Fecha.Unix()))
	tam := binary.BigEndian.AppendUint32(nil, uint32(im.Tamano))
	var out []opfmt.Op
	pon := func(kind opfmt.OpKind, campo uint16, valor []byte) error {
		lam, err := db.NextLamport(serverID)
		if err != nil {
			return err
		}
		op := opfmt.Op{
			Schema: opfmt.SchemaVersion, Kind: kind, AuthorID: serverID, AuthorKind: opfmt.AuthorConsole,
			Lamport: lam, WallClock: time.Now().Unix(), EntityType: Tipo, Entity: id, FieldID: campo, Value: valor,
		}
		if kind == opfmt.OpSetField {
			if op.FieldVersion, err = db.NextFieldVersion(id, campo); err != nil {
				return err
			}
		}
		out = append(out, op)
		return nil
	}
	if id.CreatorSeq == 0 {
		if id.CreatorSeq, err = db.NextCreatorSeq(serverID); err != nil {
			return im, err
		}
		if err := pon(opfmt.OpCreate, 0, nil); err != nil {
			return im, err
		}
	}
	// El hash, el último: hasta que no llega, el aparato no ve ninguna versión nueva.
	for _, c := range []struct {
		campo uint16
		valor []byte
	}{{CampoVersion, []byte(im.Version)}, {CampoFecha, fecha}, {CampoTamano, tam},
		{CampoNotas, []byte(versiones.Notas(im.Version))}, {CampoHash, []byte(im.Hash)}} {
		if err := pon(opfmt.OpSetField, c.campo, c.valor); err != nil {
			return im, err
		}
	}
	if _, err := db.PutOps(out); err != nil {
		return im, err
	}
	return im, db.PodarContenido(clase, im.Hash, time.Now().Add(time.Hour))
}
