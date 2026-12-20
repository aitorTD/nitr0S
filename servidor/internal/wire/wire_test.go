package wire

import (
	"testing"

	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
)

// Lo que estas pruebas fijan es por qué existe el tope, no cómo está hecho.
//
// El sobre de nitr0S NO lleva campo de longitud: el HMAC son los últimos 32
// bytes de lo que haya llegado. Así que una respuesta que no quepa en el buffer
// del aparato no llega cortada y reconocible, llega cortada y PARECIDA a un
// sobre firmado con otro secreto. El 19-12-2026 eso costó un rato de buscar en
// el sitio equivocado: el aparato decía «el sobre es bueno pero el secreto no
// es el mismo» con 4096 bytes clavados, que es su tope.

func opDe(lam uint64, valor string) opfmt.Op {
	return opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: opfmt.OpSetField,
		AuthorID: 7, AuthorKind: opfmt.AuthorConsole, Lamport: lam,
		EntityType: 1,
		Entity:     opfmt.EntityID{CreatorID: 7, CreatorSeq: lam},
		FieldID:    1, FieldVersion: 1, Value: []byte(valor),
	}
}

func sobreDe(n int) Envelope {
	return Envelope{ProtoVersion: ProtoVersion, DatasetID: 2001, SenderID: 1,
		SenderKind: opfmt.AuthorConsole, EnvelopeSeq: uint64(n)}
}

func TestMarshalUpToRespetaElTope(t *testing.T) {
	var ops []opfmt.Op
	for i := 1; i <= 200; i++ {
		ops = append(ops, opDe(uint64(i), "una cadena de relleno para que ocupe algo"))
	}
	secreto := []byte("0123456789abcdef0123456789abcdef")

	out, metidas, err := MarshalUpTo(sobreDe(1), ops, secreto, MaxOpsPorRespuesta)
	if err != nil {
		t.Fatal(err)
	}
	if metidas == 0 || metidas >= len(ops) {
		t.Fatalf("el tope no recortó nada: %d de %d operaciones", metidas, len(ops))
	}
	cuerpo := len(out) - headerLen - hmacLen
	if cuerpo > MaxOpsPorRespuesta {
		t.Fatalf("el cuerpo son %d bytes y el tope es %d", cuerpo, MaxOpsPorRespuesta)
	}

	// Y lo recortado TIENE que seguir siendo un sobre válido: cortar por una
	// operación a la mitad daría exactamente el fallo que esto evita.
	env, leidas, err := Unmarshal(out, [][]byte{secreto})
	if err != nil {
		t.Fatalf("el sobre recortado no se puede abrir: %v", err)
	}
	if len(leidas) != metidas {
		t.Fatalf("dice que metió %d y se leen %d", metidas, len(leidas))
	}
	if env.OpCount != uint32(metidas) {
		t.Fatalf("la cabecera dice %d operaciones y se metieron %d", env.OpCount, metidas)
	}
}

// Sin tope se mandan todas, que es lo que hace Marshal de toda la vida.
func TestMarshalSinTopeLasMandaTodas(t *testing.T) {
	var ops []opfmt.Op
	for i := 1; i <= 200; i++ {
		ops = append(ops, opDe(uint64(i), "relleno"))
	}
	secreto := []byte("0123456789abcdef0123456789abcdef")

	out, err := Marshal(sobreDe(2), ops, secreto)
	if err != nil {
		t.Fatal(err)
	}
	_, leidas, err := Unmarshal(out, [][]byte{secreto})
	if err != nil {
		t.Fatal(err)
	}
	if len(leidas) != len(ops) {
		t.Fatalf("sin tope deberían ir las %d y van %d", len(ops), len(leidas))
	}
}

// UNA SOLA OPERACIÓN MÁS GRANDE QUE EL TOPE SE MANDA IGUAL.
//
// Dejarla fuera mandaría un sobre vacío mientras hay cosas pendientes, y eso
// es decirle al que recibe que no hay nada: se quedaría esperando para siempre,
// que es justo el fallo que el tope existe para evitar. Mejor mandarla y que el
// aparato diga que no le cabe, porque eso sí se ve.
func TestUnaOperacionGigantesaleIgual(t *testing.T) {
	grande := make([]byte, 64)
	for i := range grande {
		grande[i] = 'x'
	}
	ops := []opfmt.Op{opDe(1, string(grande)), opDe(2, "la siguiente")}
	secreto := []byte("0123456789abcdef0123456789abcdef")

	_, metidas, err := MarshalUpTo(sobreDe(3), ops, secreto, 8) // tope absurdo
	if err != nil {
		t.Fatal(err)
	}
	if metidas != 1 {
		t.Fatalf("con un tope imposible debería ir exactamente una, fueron %d", metidas)
	}
}
