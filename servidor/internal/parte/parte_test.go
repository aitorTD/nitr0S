package parte_test

import (
	"bytes"
	"context"
	"encoding/binary"
	"errors"
	"path/filepath"
	"testing"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/parte"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

type fuenteFalsa struct {
	d   tiempo.Dato
	err error
	n   int // cuántas veces se la ha preguntado
}

func (f *fuenteFalsa) Actual(context.Context) (tiempo.Dato, error) {
	f.n++
	return f.d, f.err
}

var esquema = merge.MapSchema{parte.TipoTiempo: merge.OwnerServer}

func abrir(t *testing.T) *store.DB {
	t.Helper()
	db, err := store.Open(filepath.Join(t.TempDir(), "p.db"))
	if err != nil {
		t.Fatal(err)
	}
	t.Cleanup(func() { db.Close() })
	return db
}

func estado(t *testing.T, db *store.DB) *merge.Set {
	t.Helper()
	ops, err := db.Ops()
	if err != nil {
		t.Fatal(err)
	}
	set := merge.New(esquema)
	set.ApplyAll(ops)
	return set
}

// El parte tiene que acabar en el registro como una entidad más, con sus cuatro
// campos y en el formato que el aparato sabe leer: el cielo en un byte, los
// grados y la humedad en dos con signo y orden de red, y la hora de la MEDIDA
// en ocho. Si alguno de esos tamaños cambia sin cambiar nucleo/almacen.c, el
// aparato descarta el parte entero y la pantalla de inicio se queda sin clima
// sin decir por qué: esta prueba es la que avisa.
func TestElParteSePublicaComoEntidad(t *testing.T) {
	db := abrir(t)
	f := &fuenteFalsa{d: tiempo.Dato{
		Grados: 7, Condicion: "Nublado", Humedad: 81, Icono: tiempo.Nube,
		Ciudad: "Granada", MedidoEn: 1797740000,
	}}
	p := parte.Nuevo(db, f, parte.Config{ServerID: 1, Esquema: esquema})

	if err := p.Publicar(context.Background()); err != nil {
		t.Fatalf("publicar: %v", err)
	}

	var n int
	for _, e := range estado(t, db).Entities() {
		if e.Type != parte.TipoTiempo {
			continue
		}
		n++
		if v, ok := e.Field(parte.CampoCielo); !ok || len(v) != 1 || v[0] != parte.CieloNube {
			t.Errorf("cielo %v, debería ser un byte con el %d", v, parte.CieloNube)
		}
		if v, ok := e.Field(parte.CampoGrados); !ok || len(v) != 2 ||
			int16(binary.BigEndian.Uint16(v)) != 7 {
			t.Errorf("grados %v, deberían ser 7 en dos bytes de red", v)
		}
		if v, ok := e.Field(parte.CampoHumedad); !ok || len(v) != 2 ||
			int16(binary.BigEndian.Uint16(v)) != 81 {
			t.Errorf("humedad %v, debería ser 81 en dos bytes de red", v)
		}
		if v, ok := e.Field(parte.CampoMedido); !ok || len(v) != 8 ||
			int64(binary.BigEndian.Uint64(v)) != 1797740000 {
			t.Errorf("medido %v, debería ser 1797740000 en ocho bytes de red", v)
		}
	}
	if n != 1 {
		t.Fatalf("hay %d partes en el registro y tiene que haber uno", n)
	}
}

// Una temperatura bajo cero tiene que sobrevivir al viaje. Es el caso que un
// entero sin signo se come en silencio: -3 se convertiría en 65533 y el aparato
// pintaría «65533°» tan contento.
func TestBajoCeroViajaConSuSigno(t *testing.T) {
	db := abrir(t)
	f := &fuenteFalsa{d: tiempo.Dato{
		Grados: -3, Icono: tiempo.Sol, Humedad: 40, MedidoEn: 1797740000,
	}}
	p := parte.Nuevo(db, f, parte.Config{ServerID: 1, Esquema: esquema})
	if err := p.Publicar(context.Background()); err != nil {
		t.Fatal(err)
	}
	for _, e := range estado(t, db).Entities() {
		if e.Type != parte.TipoTiempo {
			continue
		}
		v, _ := e.Field(parte.CampoGrados)
		if got := int16(binary.BigEndian.Uint16(v)); got != -3 {
			t.Fatalf("grados %d, deberían ser -3", got)
		}
	}
}

// Publicar dos veces la MISMA medida no puede escribir nada nuevo. Sin esto,
// cada vuelta del bucle metería cuatro operaciones en el registro, el aparato
// se las bajaría todas y la región de entrada se llenaría de partes idénticos.
func TestLaMismaMedidaNoSeRepublica(t *testing.T) {
	db := abrir(t)
	f := &fuenteFalsa{d: tiempo.Dato{
		Grados: 7, Icono: tiempo.Nube, Humedad: 81, MedidoEn: 1797740000,
	}}
	p := parte.Nuevo(db, f, parte.Config{ServerID: 1, Esquema: esquema})
	if err := p.Publicar(context.Background()); err != nil {
		t.Fatal(err)
	}
	ops1, _ := db.Ops()
	for i := 0; i < 3; i++ {
		if err := p.Publicar(context.Background()); err != nil {
			t.Fatal(err)
		}
	}
	ops2, _ := db.Ops()
	if len(ops1) != len(ops2) {
		t.Fatalf("el registro pasó de %d a %d operaciones republicando lo mismo",
			len(ops1), len(ops2))
	}

	// Y una medida NUEVA sí entra, en la MISMA entidad: el registro no puede
	// convertirse en un historial del tiempo.
	f.d.MedidoEn = 1797743600
	f.d.Grados = 9
	if err := p.Publicar(context.Background()); err != nil {
		t.Fatal(err)
	}
	ops3, _ := db.Ops()
	if len(ops3) <= len(ops2) {
		t.Fatal("una medida nueva tiene que escribir en el registro")
	}
	var n int
	for _, e := range estado(t, db).Entities() {
		if e.Type == parte.TipoTiempo {
			n++
			v, _ := e.Field(parte.CampoGrados)
			if got := int16(binary.BigEndian.Uint16(v)); got != 9 {
				t.Errorf("grados %d, deberían ser los nuevos: 9", got)
			}
		}
	}
	if n != 1 {
		t.Fatalf("hay %d partes y tiene que seguir habiendo uno", n)
	}
}

// Sin hora de medida no hay parte: la edad es medio dato y un clima sin edad en
// un aparato que puede pasar días sin red es un número sin fecha.
func TestSinHoraDeMedidaNoSePublica(t *testing.T) {
	db := abrir(t)
	f := &fuenteFalsa{d: tiempo.Dato{Grados: 7, Icono: tiempo.Nube}}
	p := parte.Nuevo(db, f, parte.Config{ServerID: 1, Esquema: esquema})
	if err := p.Publicar(context.Background()); err != nil {
		t.Fatal(err)
	}
	if ops, _ := db.Ops(); len(ops) != 0 {
		t.Fatalf("se escribieron %d operaciones sin hora de medida", len(ops))
	}
}

// Un icono que no es ninguno de los tres sería un cuarto estado que el aparato
// no sabe dibujar. No se manda a medias.
func TestUnCieloDesconocidoNoSePublica(t *testing.T) {
	db := abrir(t)
	f := &fuenteFalsa{d: tiempo.Dato{
		Grados: 7, Icono: "granizo", MedidoEn: 1797740000,
	}}
	p := parte.Nuevo(db, f, parte.Config{ServerID: 1, Esquema: esquema})
	if err := p.Publicar(context.Background()); err != nil {
		t.Fatal(err)
	}
	if ops, _ := db.Ops(); len(ops) != 0 {
		t.Fatalf("se escribieron %d operaciones con un cielo que no existe", len(ops))
	}
}

// Y si nunca se ha podido bajar nada, no se inventa: se devuelve por qué.
func TestSinDatoNoSePublica(t *testing.T) {
	db := abrir(t)
	caida := errors.New("no contesta")
	p := parte.Nuevo(db, &fuenteFalsa{err: caida}, parte.Config{ServerID: 1, Esquema: esquema})
	if err := p.Publicar(context.Background()); err != caida {
		t.Fatalf("devolvió %v", err)
	}
	if ops, _ := db.Ops(); len(ops) != 0 {
		t.Fatalf("se escribieron %d operaciones sin nada que contar", len(ops))
	}
}

// La previsión cambia con las horas. Se manda al cambiar de día o cada tres, no con cada medida, y
// siempre con su detalle.
func TestLaPrevisionNoSeMandaConCadaMedida(t *testing.T) {
	db := abrir(t)
	hora := time.Unix(1797940000, 0)
	dia := time.Date(2026, 12, 22, 0, 0, 0, 0, time.UTC)
	f := &fuenteFalsa{}
	p := parte.Nuevo(db, f, parte.Config{ServerID: 1, Esquema: esquema, Now: func() time.Time { return hora }})
	max, enviadas := int8(0), func() (n int) {
		ops, _ := db.Ops()
		detalles := 0
		for _, op := range ops {
			switch op.FieldID {
			case parte.CampoPrevision:
				n++
			case parte.CampoDetalle:
				detalles++
			}
		}
		if detalles != n {
			t.Errorf("van %d previsiones y %d detalles", n, detalles)
		}
		return n
	}
	publica := func(pasa time.Duration) {
		t.Helper()
		hora = hora.Add(pasa)
		max++
		f.d = tiempo.Dato{Icono: tiempo.Sol, Cielo: tiempo.CieloIntervalos, MedidoEn: hora.Unix(),
			Prevision: &tiempo.Prevision{Primer: dia, Dias: []tiempo.Dia{{Max: max}}, Ciudad: "Granada"}}
		if err := p.Publicar(context.Background()); err != nil {
			t.Fatal(err)
		}
	}
	publica(0)
	publica(30 * time.Minute)
	if n := enviadas(); n != 1 {
		t.Errorf("a la media hora van %d, quería 1", n)
	}
	publica(3 * time.Hour)
	if n := enviadas(); n != 2 {
		t.Errorf("a las tres horas van %d, quería 2", n)
	}
	dia = dia.AddDate(0, 0, 1)
	publica(time.Minute)
	if n := enviadas(); n != 3 {
		t.Errorf("al cambiar de día van %d, quería 3", n)
	}
	for _, e := range estado(t, db).Entities() {
		if v, _ := e.Field(parte.CampoCieloFino); len(v) != 1 || v[0] != tiempo.CieloIntervalos {
			t.Errorf("cielo fino %v", v)
		}
	}
}

// Al cambiar de lugar va todo en el acto, aunque la medida sea de la misma hora y la previsión
// acabe de mandarse.
func TestAlCambiarDeLugarSePublicaYa(t *testing.T) {
	db := abrir(t)
	dia := time.Date(2026, 12, 24, 0, 0, 0, 0, time.UTC)
	dato := func(ciudad string) tiempo.Dato {
		return tiempo.Dato{Icono: tiempo.Sol, MedidoEn: 1797740000, Ciudad: ciudad, Lugar: tiempo.Lugar{Codigo: ciudad},
			Prevision: &tiempo.Prevision{Primer: dia, Dias: []tiempo.Dia{{Max: 9}}, Ciudad: ciudad}}
	}
	f := &fuenteFalsa{d: dato("Granada")}
	cambio := make(chan struct{}, 1)
	p := parte.Nuevo(db, f, parte.Config{Esquema: esquema, Cambio: cambio, Cada: time.Hour})
	if err := p.Publicar(context.Background()); err != nil {
		t.Fatal(err)
	}
	f.d = dato("Jaén")
	ctx, parar := context.WithCancel(context.Background())
	acabado := make(chan struct{})
	go func() { p.Bucle(ctx); close(acabado) }()
	cambio <- struct{}{}
	defer func() { parar(); <-acabado }()
	for limite := time.Now().Add(5 * time.Second); ; time.Sleep(10 * time.Millisecond) {
		for _, e := range estado(t, db).Entities() {
			if v, _ := e.Field(parte.CampoPrevision); bytes.Contains(v, []byte("Jaén")) {
				return
			}
		}
		if time.Now().After(limite) {
			t.Fatal("la previsión sigue siendo la de antes")
		}
	}
}
