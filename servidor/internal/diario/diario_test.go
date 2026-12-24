package diario

import (
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
)

func con(mes int, dias, libros string) Diario {
	set := merge.New(merge.MapSchema{Tipo: merge.OwnerDevice})
	id := opfmt.EntityID{CreatorID: store.CreadorAjustes, CreatorSeq: Base + uint64(mes)}
	op := opfmt.Op{Schema: opfmt.SchemaVersion, Kind: opfmt.OpCreate, AuthorID: 7, AuthorKind: opfmt.AuthorDevice, Lamport: 1, EntityType: Tipo, Entity: id}
	set.Apply(op)
	for i, v := range []string{dias, libros} {
		op.Kind, op.Lamport, op.FieldID, op.FieldVersion, op.Value = opfmt.OpSetField, uint64(2+i), uint16(1+i), 1, []byte(v)
		set.Apply(op)
	}
	return Leer(set)
}

func TestLeerUnMes(t *testing.T) {
	dic := horario.FechaDe(time.Date(2026, 12, 1, 0, 0, 0, 0, time.UTC))
	mes := 2026*12 + 11
	if Primero(mes) != dic || Mes(dic+30) != mes || Mes(dic+31) != mes+1 {
		t.Fatal("los meses no cuadran con los del aparato")
	}
	// Dos cuentas por día: la que falte es cero.
	d := con(mes, "\x02\x03\x02\x58\x00\x07\x04\x00\x3c\x00\x01", "\x03\x06Niebla\x04\x04Áaa\x04\x01B")
	if c := d.Dias[dic+2]; c[Lectura] != 600 || c[Paginas] != 7 || c[Compra] != 0 {
		t.Errorf("el día 3 es %v", c)
	}
	if c := d.Entre(dic, dic+30); c[Lectura] != 660 || c[Paginas] != 8 {
		t.Errorf("el mes suma %v", c)
	}
	if d.Racha(Lectura, dic+3) != 2 || d.Racha(Lectura, dic+4) != 2 || d.Racha(Lectura, dic+5) != 0 {
		t.Error("la racha")
	}
	if len(d.Terminados(dic+3, dic+3)) != 2 || d.Libros[0].Titulo != "B" || d.Libros[2].Titulo != "Niebla" {
		t.Errorf("los libros: %v", d.Libros)
	}
	// Con más cuentas de las que se conocen, y cortado por donde sea.
	largo := "\x0b\x01" + "\x00\x01\x00\x01\x00\x01\x00\x01\x00\x01\x00\x01\x00\x01\x00\x01\x00\x01\x00\x01\x00\x09"
	if c := con(mes, largo, "").Dias[dic]; c[Compra] != 1 {
		t.Errorf("con una cuenta de más: %v", c)
	}
	for i := range len(largo) {
		con(mes, largo[:i], "\x03\x06Niebla"[:i%8])
	}
}
