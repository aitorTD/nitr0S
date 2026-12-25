// Package parte publica el parte del tiempo EN EL REGISTRO, como una entidad
// más del conjunto de datos.
//
// POR QUÉ ASÍ Y NO UN EXTREMO PROPIO PARA EL APARATO. El Xteink solo habla con
// la Pi, y habla por un único sitio: el sobre firmado de la sincronización.
// Darle un segundo interlocutor —aunque fuera la misma Pi en otra ruta— sería
// darle otra petición que puede fallar, otra respuesta que parsear y otro sitio
// donde guardar lo que baje. El paquete `tiempo` ya lo dejó escrito en su
// cabecera: «el clima lo baja el servidor y baja al aparato como contenido,
// igual que todo lo demás». Esto es ese «como contenido».
//
// LO QUE SE GANA de regalo al hacerlo así:
//
//	· se guarda solo. Cae en el registro de entrada del aparato con la compra y
//	  los recordatorios, y sobrevive al apagón sin una línea extra.
//	· se sincroniza solo, con su reloj de Lamport y su idempotencia.
//	· lo ve también la consola, sin un segundo camino.
//
// LO QUE CUESTA, dicho claro: cada parte nuevo son operaciones nuevas en el
// registro, y el registro solo crece. A un parte por hora son unas pocas
// decenas de bytes cada vez; el estado no crece —se reescriben los mismos
// campos de la misma entidad— pero el log sí. Mientras no exista la
// compactación del registro, esto es deuda que se acumula despacio.
//
// UNA SOLA ENTIDAD, reutilizada. No se crea un parte por medida: eso haría del
// registro un historial del tiempo, que no es lo que nadie pidió, y llenaría la
// región de entrada del aparato en días.
package parte

import (
	"bytes"
	"context"
	"encoding/binary"
	"log"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/opfmt"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
)

// Tipo y campos del parte. Los mismos números que el aparato tiene en
// nucleo/almacen.c, porque son los mismos datos vistos desde el otro lado de la
// sincronización: cambiar uno aquí sin cambiar el otro no da un error, da una
// pantalla de inicio sin clima y ninguna pista de por qué.
const (
	TipoTiempo   uint16 = 40
	CampoCielo   uint16 = 1 // 1 byte: 0 sol, 1 nube, 2 lluvia
	CampoGrados  uint16 = 2 // 2 bytes con signo, orden de red
	CampoHumedad uint16 = 3 // 2 bytes con signo, orden de red, %
	CampoMedido  uint16 = 4 // 8 bytes, orden de red, unix UTC de la MEDIDA
	// La semana, entera en un campo: ver tiempo.Prevision.Bytes.
	CampoPrevision uint16 = 5
	// 1 byte: el cielo de ahora en la tabla fina (tiempo.CieloDespejado…). Va aparte
	// del campo 1 para que un aparato sin actualizar siga entendiendo aquel.
	CampoCieloFino uint16 = 6
	// Lo que no cabe en la 5: ver tiempo.Prevision.Detalle.
	CampoDetalle uint16 = 7
)

// El cielo, reducido a tres (el campo fino es CampoCieloFino). La
// reducción de los códigos de AEMET ya la hizo `tiempo`; aquí solo se
// traduce su nombre al número que viaja.
const (
	CieloSol    byte = 0
	CieloNube   byte = 1
	CieloLluvia byte = 2
)

func cieloDe(icono string) (byte, bool) {
	switch icono {
	case tiempo.Sol:
		return CieloSol, true
	case tiempo.Nube:
		return CieloNube, true
	case tiempo.Lluvia:
		return CieloLluvia, true
	}
	return 0, false
}

// Fuente es de donde sale el parte. Es una interfaz y no *tiempo.Servicio
// directamente para que la prueba pueda dar partes a mano: con el servicio de
// verdad, probar esto exigiría salir a internet, y una prueba que depende de
// AEMET no prueba este fichero, prueba la wifi de quien la corre.
type Fuente interface {
	Actual(ctx context.Context) (tiempo.Dato, error)
}

// CadaPrevision es cada cuánto se manda una previsión que ha cambiado. La de hoy cambia
// según pasan las horas, y son 200 bytes que el aparato guarda en su registro.
const CadaPrevision = 3 * time.Hour

type Config struct {
	ServerID uint64
	Esquema  merge.Schema
	Now      func() time.Time
	// Cada cuánto se mira si hay parte nuevo. El servicio de `tiempo` ya tiene
	// su propia frescura, así que mirar más a menudo no pide más a internet:
	// solo comprueba si lo que hay ya se publicó.
	Cada time.Duration
	// Cambio avisa de que se ha elegido otro lugar, y entonces se publica sin esperar.
	Cambio <-chan struct{}
}

type Publicador struct {
	db  *store.DB
	srv Fuente
	cfg Config
	ent opfmt.EntityID
	hay bool  // ya se sabe cuál es la entidad del parte
	ult int64 // la medida que se publicó la última vez

	prev    []byte    // la última previsión publicada, con su detalle
	prevDia time.Time // su primer día
	prevEn  time.Time // y cuándo

	lugar string // y de dónde: el código
}

func Nuevo(db *store.DB, srv Fuente, cfg Config) *Publicador {
	if cfg.Now == nil {
		cfg.Now = time.Now
	}
	if cfg.ServerID == 0 {
		cfg.ServerID = 1
	}
	if cfg.Cada <= 0 {
		cfg.Cada = 10 * time.Minute
	}
	return &Publicador{db: db, srv: srv, cfg: cfg}
}

// Bucle publica cada `Cada` hasta que el contexto se cancele. Publica una vez
// nada más empezar: si el servidor acaba de arrancar y el aparato sincroniza en
// el minuto siguiente, esperar diez minutos sería mandarle un tablero sin clima
// por nada.
func (p *Publicador) Bucle(ctx context.Context) {
	t := time.NewTicker(p.cfg.Cada)
	defer t.Stop()
	for {
		if err := p.Publicar(ctx); err != nil && ctx.Err() == nil {
			// Un fallo aquí NO para nada: el clima es adorno del tablero y el
			// aparato funciona entero sin él. Se dice y se sigue.
			log.Printf("parte del tiempo: %v", err)
		}
		select {
		case <-ctx.Done():
			return
		case <-t.C:
		case <-p.cfg.Cambio:
		}
	}
}

// Publicar escribe el parte actual si hay alguno y si no es el que ya está
// publicado.
func (p *Publicador) Publicar(ctx context.Context) error {
	d, err := p.srv.Actual(ctx)
	if err != nil {
		return err
	}
	cielo, ok := cieloDe(d.Icono)
	if !ok {
		// Un icono que no es ninguno de los tres sería un cuarto estado que el
		// aparato no sabe dibujar. Antes de mandarlo a medias, no se manda.
		return nil
	}
	if d.MedidoEn == 0 {
		return nil // sin hora de medida no se puede decir la edad, que es medio dato
	}

	// LA MISMA MEDIDA NO SE REPUBLICA. Sin esto, cada vuelta del bucle metería
	// cuatro operaciones idénticas en el registro y el aparato se bajaría otra
	// vez lo que ya tiene. La comparación es por la hora de la MEDIDA, que es
	// lo que de verdad identifica un parte: dos lecturas del mismo instante son
	// el mismo parte aunque se hayan pedido con horas de diferencia. Salvo que sean
	// de dos sitios.
	if p.lugar != d.Lugar.Codigo {
		p.lugar, p.ult, p.prev, p.prevDia = d.Lugar.Codigo, 0, nil, time.Time{}
	}
	if p.hay && d.MedidoEn == p.ult {
		return nil
	}

	if !p.hay {
		e, err := p.buscarOCrear()
		if err != nil {
			return err
		}
		p.ent, p.hay = e, true
	}

	grados := make([]byte, 2)
	binary.BigEndian.PutUint16(grados, uint16(int16(d.Grados)))
	humedad := make([]byte, 2)
	binary.BigEndian.PutUint16(humedad, uint16(int16(d.Humedad)))
	medido := make([]byte, 8)
	binary.BigEndian.PutUint64(medido, uint64(d.MedidoEn))

	// EL ORDEN IMPORTA: el cielo va el ÚLTIMO. El aparato exige el cielo para
	// dar el parte por bueno, así que si la corriente se va a mitad de esta
	// tanda, lo que queda escrito son grados y hora sin cielo, y eso el aparato
	// lo descarta entero. Al revés —cielo primero— dejaría un parte con el
	// cielo de ahora y los grados de antes, que es un dato falso con buena
	// pinta.
	type par struct {
		campo uint16
		valor []byte
	}
	campos := []par{
		{CampoGrados, grados},
		{CampoHumedad, humedad},
		{CampoMedido, medido},
		{CampoCieloFino, []byte{d.Cielo}},
	}
	if w := d.Prevision; w != nil {
		b, detalle, ahora := w.Bytes(), w.Detalle(), p.cfg.Now()
		// Al cambiar de día va sin esperar.
		if todo := append(b[:len(b):len(b)], detalle...); !bytes.Equal(todo, p.prev) &&
			(!w.Primer.Equal(p.prevDia) || ahora.Sub(p.prevEn) >= CadaPrevision) {
			campos = append(campos, par{CampoDetalle, detalle}, par{CampoPrevision, b})
			p.prev, p.prevDia, p.prevEn = todo, w.Primer, ahora
		}
	}
	campos = append(campos, par{CampoCielo, []byte{cielo}})
	for _, c := range campos {
		if err := p.emitir(opfmt.OpSetField, c.campo, c.valor); err != nil {
			return err
		}
	}
	p.ult = d.MedidoEn
	log.Printf("parte del tiempo publicado: %d°, %s, humedad %d%%, medido %s",
		d.Grados, d.Condicion, d.Humedad, time.Unix(d.MedidoEn, 0).UTC().Format(time.RFC3339))
	return nil
}

// buscarOCrear encuentra la entidad del parte en el registro o acuña una.
//
// Se busca en vez de guardar el identificador en una tabla aparte porque el
// registro YA ES la verdad: un identificador apuntado en otro sitio puede
// quedarse huérfano si alguien restaura una copia del registro sin esa tabla, y
// entonces el servidor acuñaría un segundo parte y el aparato tendría dos.
func (p *Publicador) buscarOCrear() (opfmt.EntityID, error) {
	ops, err := p.db.Ops()
	if err != nil {
		return opfmt.EntityID{}, err
	}
	set := merge.New(p.cfg.Esquema)
	set.ApplyAll(ops)
	for _, e := range set.Entities() {
		if e.Type == TipoTiempo && !e.Deleted() {
			return e.ID, nil
		}
	}
	seq, err := p.db.NextCreatorSeq(p.cfg.ServerID)
	if err != nil {
		return opfmt.EntityID{}, err
	}
	e := opfmt.EntityID{CreatorID: p.cfg.ServerID, CreatorSeq: seq}
	if err := p.emitirEn(e, opfmt.OpCreate, 0, nil); err != nil {
		return opfmt.EntityID{}, err
	}
	return e, nil
}

func (p *Publicador) emitir(kind opfmt.OpKind, campo uint16, valor []byte) error {
	return p.emitirEn(p.ent, kind, campo, valor)
}

// emitirEn es el mismo camino de escritura que la consola: no toca el estado,
// añade al registro. El autor es el servidor porque el parte ES del servidor:
// lo baja él, y el aparato no tiene nada que decir sobre el tiempo que hace.
func (p *Publicador) emitirEn(e opfmt.EntityID, kind opfmt.OpKind, campo uint16, valor []byte) error {
	lam, err := p.db.NextLamport(p.cfg.ServerID)
	if err != nil {
		return err
	}
	op := opfmt.Op{
		Schema: opfmt.SchemaVersion, Kind: kind,
		AuthorID: p.cfg.ServerID, AuthorKind: opfmt.AuthorConsole,
		Lamport: lam, WallClock: p.cfg.Now().Unix(),
		EntityType: TipoTiempo, Entity: e, FieldID: campo, Value: valor,
	}
	if kind != opfmt.OpCreate {
		ver, err := p.db.NextFieldVersion(e, campo)
		if err != nil {
			return err
		}
		op.FieldVersion = ver
	}
	_, err = p.db.PutOps([]opfmt.Op{op})
	return err
}
