// nitr0sd es el servidor de nitr0S: un binario único con SQLite dentro.
//
// Sirve las tres clases de sincronización de
// diseno/registro-de-operaciones-y-sincronizacion.md. Escucha en claro: el TLS
// lo pone Tailscale Funnel por delante, y por eso el autenticador es el HMAC y
// no el TLS.
package main

import (
	"bufio"
	"context"
	"crypto/rand"
	"encoding/hex"
	"encoding/json"
	"errors"
	"flag"
	"fmt"
	"io"
	"log"
	"net/http"
	"os"
	"os/signal"
	"path/filepath"
	"runtime"
	"strings"
	"syscall"
	"time"

	"github.com/aitorTD/nitr0S/servidor/internal/agente"
	"github.com/aitorTD/nitr0S/servidor/internal/api"
	"github.com/aitorTD/nitr0S/servidor/internal/bancos"
	"github.com/aitorTD/nitr0S/servidor/internal/calendario"
	"github.com/aitorTD/nitr0S/servidor/internal/cambios"
	"github.com/aitorTD/nitr0S/servidor/internal/consola"
	"github.com/aitorTD/nitr0S/servidor/internal/firmware"
	"github.com/aitorTD/nitr0S/servidor/internal/horario"
	"github.com/aitorTD/nitr0S/servidor/internal/merge"
	"github.com/aitorTD/nitr0S/servidor/internal/parte"
	"github.com/aitorTD/nitr0S/servidor/internal/store"
	"github.com/aitorTD/nitr0S/servidor/internal/tiempo"
	"github.com/aitorTD/nitr0S/servidor/internal/versiones"
	"github.com/aitorTD/nitr0S/servidor/internal/wire"
)

// Tipos de entidad de v1 y su propiedad, según la tabla del documento §6.
// Se declara aquí hasta que el registro de esquemas lo ingiera del manifiesto.
var esquemaV1 = merge.MapSchema{
	10: merge.OwnerShared, // ítem de lista: "hecho" quiere autoridad del aparato
	11: merge.OwnerShared, // lista: "se llama así" quiere autoridad de la consola
	12: merge.OwnerShared, // recordatorio: igual que la compra, gana el aparato
	13: merge.OwnerShared, // nota: igual que la compra, gana el aparato
	20: merge.OwnerServer, // banco de preguntas
	30: merge.OwnerShared, // ajustes: el tema y las apps, desde el aparato y desde la consola
	40: merge.OwnerServer, // parte del tiempo: lo baja la Pi, el aparato no opina
	60: merge.OwnerServer, // qué nitr0S hay para ponerse: solo se publica desde la Pi
	70: merge.OwnerServer, // horario: se escribe en la Pi, el aparato lo enseña
	80: merge.OwnerServer, // calendario: igual que el horario
	90: merge.OwnerShared, // libros: el hash de la lista de los que tiene que haber en la tarjeta
	91: merge.OwnerDevice, // la estantería: los libros que hay en la tarjeta y por dónde va cada uno
	92: merge.OwnerDevice, // el diario: lo que se hace cada día, una entidad por mes
	50: merge.OwnerShared, // noticias: la edición la pone la Pi y las leídas el aparato, cada uno su campo
}

// version la estampa despliegue/desplegar.sh con -ldflags, a partir del
// fichero VERSION y del commit. Sin estampar vale lo de abajo, que dice la
// verdad: este binario no salió de un despliegue.
var version = "0.0.0+sin-desplegar"

func main() {
	var (
		db        = flag.String("db", "nitr0s.db", "ruta del fichero SQLite")
		listen    = flag.String("listen", "127.0.0.1:8080", "dirección donde escuchar")
		serverID  = flag.Uint64("server-id", 1, "author_id del lado del servidor")
		datasetID = flag.Uint64("dataset", 2001, "dataset_id que este servidor acepta")
		provision = flag.Uint64("provision", 0, "da de alta un aparato con un secreto nuevo y escribe su provision.json")
		outDir    = flag.String("provision-out", ".", "directorio donde escribir provision.json")
		serverURL = flag.String("provision-url", "", "nombre del servidor que va en provision.json")
		status    = flag.Bool("status", false, "solo informar del estado y salir")
		copia     = flag.String("copia", "", "deja en este fichero una copia de la base, sin secretos, y sale")
		firm      = flag.String("firmware", "", "publica este nitr0s.bin para el aparato («-»: la entrada estándar) y sale")
		addUser   = flag.String("add-user", "", "crea o cambia un usuario de la consola y sale")
		sinPasos  = flag.String("quitar-dos-pasos", "", "desactiva la verificación en dos pasos de ese usuario, cierra sus sesiones y sale")
		baja      = flag.Uint64("baja", 0, "deja de aceptar a ese aparato, por si se pierde, y sale")
		deviceID  = flag.Uint64("device-id", 0, "aparato del que habla la consola; 0, el último que se conectó")
		secureCk  = flag.Bool("secure-cookie", false, "marca la cookie de sesión como Secure (ponlo detrás de Funnel)")
		listenTLS = flag.String("listen-tls", "", "dirección adicional donde escuchar con TLS propio, p.ej. 0.0.0.0:9443")
		tlsCert   = flag.String("tls-cert", "", "certificado para -listen-tls (PEM)")
		tlsKey    = flag.String("tls-key", "", "clave privada para -listen-tls (PEM)")
	)
	flag.Parse()

	o := opciones{
		dbPath: *db, listen: *listen, serverID: *serverID, datasetID: *datasetID,
		provisionDev: *provision, outDir: *outDir, serverURL: *serverURL,
		statusOnly: *status, copia: *copia, firmware: *firm, addUser: *addUser, sinPasos: *sinPasos, baja: *baja, deviceID: *deviceID, secureCookie: *secureCk,
		listenTLS: *listenTLS, tlsCert: *tlsCert, tlsKey: *tlsKey,
	}
	if err := run(o); err != nil {
		fmt.Fprintf(os.Stderr, "nitr0sd: %v\n", err)
		os.Exit(1)
	}
}

type opciones struct {
	dbPath, listen, outDir, serverURL, copia, firmware string
	addUser, sinPasos, listenTLS, tlsCert, tlsKey      string
	serverID, datasetID, provisionDev, deviceID, baja  uint64
	statusOnly, secureCookie                           bool
}

func run(o opciones) error {
	h, err := store.Open(o.dbPath)
	if err != nil {
		return fmt.Errorf("no se pudo abrir el almacén %q: %w", o.dbPath, err)
	}
	defer h.Close()

	// Si al abrir hubo que poner la base al día, se dice. Un almacén que cambia
	// de forma solo es justo lo que tiene que quedar escrito en el registro: la
	// vez que no se dijo, el fallo apareció tres despliegues después en una
	// página que nadie relacionaba con un cambio de esquema.
	for _, c := range h.CambiosDeEsquema() {
		fmt.Printf("ESQUEMA: %s\n", c)
	}

	if o.copia != "" {
		return h.Copia(o.copia)
	}
	if o.firmware != "" {
		return publicarFirmware(h, o.serverID, o.firmware)
	}
	if o.addUser != "" {
		return crearUsuario(h, o.addUser)
	}
	if o.sinPasos != "" {
		return quitarDosPasos(h, o.sinPasos)
	}
	if o.baja != 0 {
		return darDeBaja(h, o.baja)
	}
	if o.provisionDev != 0 {
		return provisionar(h, o.provisionDev, o.outDir, o.serverURL)
	}
	if o.statusOnly {
		return informar(h, o.dbPath)
	}
	if err := h.PurgeSessions(); err != nil {
		return err
	}
	if n, err := h.CountUsers(); err == nil && n == 0 {
		fmt.Println("AVISO: no hay ningún usuario de consola. Crea uno con -add-user <nombre>")
	}

	// Un fallo aquí no deja a nadie sin servidor: los bancos se quedan como estaban.
	bs := bancos.Nuevo(h, esquemaV1, o.serverID, nil)
	if err := bs.Reparar(); err != nil {
		log.Printf("bancos: no se han podido reparar: %v", err)
	}
	if cats, err := bs.PorHash(); err == nil {
		sin := 0
		for _, c := range cats {
			if c == "" {
				sin++
			}
		}
		log.Printf("bancos: %d publicados, %d sin categoría (no salen en el aparato)", len(cats), sin)
	}

	mux := api.New(h, api.Config{
		ServerID: o.serverID, DatasetID: o.datasetID, Schema: esquemaV1,
		Version: version,
		EnCasa:  func() string { return enCasa(o.tlsCert, o.listenTLS, esMia) },
	}).Routes()
	clima, aviso := tiempo.Nuevo(h), cambios.Nuevo()
	cons, err := consola.New(h, consola.Config{
		Version: version, DBPath: o.dbPath,
		ServerID: o.serverID, Schema: esquemaV1, DeviceID: o.deviceID,
		SecureCookie: o.secureCookie, Tiempo: clima, Cambios: aviso,
	})
	if err != nil {
		return err
	}
	cons.Rutas(mux)
	// La puerta de los escritores de fuera: Instinct, hoy. Va aparte del
	// protocolo del aparato a propósito —token en vez de HMAC— y no es una
	// dependencia de nada: si no se monta, todo lo demás sigue igual.
	agente.New(h, agente.Config{Schema: esquemaV1, ServerID: o.serverID, Clima: clima}).Rutas(mux)

	srv := &http.Server{
		Addr:    o.listen,
		Handler: aviso.Vigila(mux),
		// Una Pi 3 detrás de Funnel: sin plazos, una conexión colgada se queda
		// para siempre y el servidor se acaba quedando sin descriptores.
		ReadHeaderTimeout: 10 * time.Second,
		ReadTimeout:       60 * time.Second,
		WriteTimeout:      60 * time.Second,
		IdleTimeout:       120 * time.Second,
		// Lo que cualquiera puede hacer que se guarde antes de saber quién es. De fábrica, 1 MB.
		MaxHeaderBytes: 16 << 10,
	}

	ctx, stop := signal.NotifyContext(context.Background(), syscall.SIGINT, syscall.SIGTERM)
	defer stop()

	// EL PARTE DEL TIEMPO, AL REGISTRO. El Xteink no puede bajarse el clima:
	// solo habla con la Pi y no tiene dónde guardar la clave de una API ajena.
	// Así que lo baja esto y lo escribe como una entidad más, y al aparato le
	// llega por donde le llega todo, sin una petición extra.
	//
	// Va en su propia hebra y no para nada si falla: el clima es adorno del
	// tablero, y un aparato sin clima funciona entero.
	go parte.Nuevo(h, clima, parte.Config{
		ServerID: o.serverID, Esquema: esquemaV1, Cada: 10 * time.Minute, Cambio: clima.Cambio(),
	}).Bucle(ctx)

	// El horario y el calendario se publican al escribirlos; esto es para que los días vayan
	// entrando y saliendo de la ventana que ve el aparato aunque nadie toque nada.
	go horario.Nuevo(h, esquemaV1, o.serverID, nil).Bucle(ctx)
	go calendario.Nuevo(h, esquemaV1, o.serverID, nil).Bucle(ctx)

	// EL SEGUNDO OÍDO, EL DE LA RED DE CASA.
	//
	// El de arriba escucha en loopback y lo expone Tailscale, que le pone el
	// TLS por delante. Eso vale para la consola; no vale para el APARATO, que no puede estar en
	// ningún tailnet: ni resuelve el nombre ni llegaría al puerto. Para él no
	// había ninguna puerta, y por eso la sincronización daba HTTP 0 desde que
	// existe.
	//
	// Así que se abre una segunda, en la red local y con TLS propio. No es el
	// mismo TLS: el certificado lo firma una CA que vive en la Pi y que va
	// clavada en el firmware, porque una CA pública no firma —ni debe firmar—
	// un certificado para 192.168.1.50. Que sea nuestra no lo hace más débil:
	// lo hace más estrecho. Solo ese certificado vale, y no los cientos que
	// trae el paquete público.
	//
	// Es un servidor aparte y no el mismo escuchando en dos sitios porque
	// http.Server es de un solo Addr. Comparten el mux, o sea que sirven
	// exactamente lo mismo.
	var srvTLS *http.Server
	if o.listenTLS != "" {
		if o.tlsCert == "" || o.tlsKey == "" {
			return fmt.Errorf("-listen-tls necesita -tls-cert y -tls-key")
		}
		srvTLS = &http.Server{
			Addr:              o.listenTLS,
			Handler:           srv.Handler,
			ReadHeaderTimeout: srv.ReadHeaderTimeout,
			ReadTimeout:       srv.ReadTimeout,
			WriteTimeout:      srv.WriteTimeout,
			IdleTimeout:       srv.IdleTimeout,
			MaxHeaderBytes:    srv.MaxHeaderBytes,
		}
	}

	errc := make(chan error, 2)
	go func() {
		fmt.Printf("nitr0sd %s — %s/%s, go %s\n",
			version, runtime.GOOS, runtime.GOARCH, runtime.Version())
		fmt.Printf("protocolo v%d (se aceptan %v), dataset %d, autor del servidor %d\n",
			wire.ProtoVersion, wire.SupportedVersions(), o.datasetID, o.serverID)
		fmt.Printf("escuchando en http://%s (el TLS lo pone Funnel por delante)\n", o.listen)
		errc <- srv.ListenAndServe()
	}()
	if srvTLS != nil {
		go func() {
			fmt.Printf("escuchando en https://%s con certificado propio (%s)\n",
				srvTLS.Addr, o.tlsCert)
			errc <- srvTLS.ListenAndServeTLS(o.tlsCert, o.tlsKey)
		}()
	}

	select {
	case err := <-errc:
		if errors.Is(err, http.ErrServerClosed) {
			return nil
		}
		return err
	case <-ctx.Done():
		fmt.Println("\nparando; se termina lo que haya en vuelo")
		aviso.Cerrar() // las páginas abiertas no son nada que terminar
		cctx, cancel := context.WithTimeout(context.Background(), 10*time.Second)
		defer cancel()
		if srvTLS != nil {
			_ = srvTLS.Shutdown(cctx)
		}
		return srv.Shutdown(cctx)
	}
}

func publicarFirmware(h *store.DB, serverID uint64, ruta string) error {
	var f io.Reader = os.Stdin
	if ruta != "-" {
		d, err := os.Open(ruta)
		if err != nil {
			return err
		}
		defer d.Close()
		f = d
	}
	b, err := io.ReadAll(io.LimitReader(f, firmware.MaxImagen+1))
	if err != nil {
		return err
	}
	im, err := firmware.Publicar(h, esquemaV1, serverID, b)
	if err != nil {
		return err
	}
	fmt.Printf("publicado nitr0S %s, del %s: %d bytes, %s\n",
		im.Version, im.Fecha.Format("2/1/2006 15:04"), im.Tamano, im.Hash)
	if versiones.Notas(im.Version) == "" {
		fmt.Println("sin notas del parche: despliega antes el panel de esa versión")
	}
	return nil
}

// crearUsuario pide la contraseña por la entrada estándar para que no quede en
// el historial del shell ni en la lista de procesos.
func crearUsuario(h *store.DB, nombre string) error {
	fmt.Printf("contraseña para %q (se lee de la entrada estándar): ", nombre)
	r := bufio.NewReader(os.Stdin)
	clave, err := r.ReadString('\n')
	if err != nil {
		return err
	}
	clave = strings.TrimRight(clave, "\r\n")
	if err := store.ClaveVale(nombre, clave); err != nil {
		return err
	}
	if err := h.AddUser(nombre, clave); err != nil {
		return err
	}
	fmt.Printf("usuario %q listo\n", nombre)
	if s, err := h.DosPasos(nombre); err == nil && s != nil {
		fmt.Println("sigue con la verificación en dos pasos; se quita con -quitar-dos-pasos")
	}
	return nil
}

// darDeBaja es para un aparato perdido: lo que lleva dentro deja de servir para entrar aquí.
func darDeBaja(h *store.DB, aparato uint64) error {
	n, err := h.RetirarSecretos(aparato, nil)
	if err != nil {
		return err
	}
	if n == 0 {
		return fmt.Errorf("el aparato %d no está dado de alta", aparato)
	}
	fmt.Printf("el aparato %d ya no puede sincronizar. Vuelve a poder si se da de alta otra vez\n", aparato)
	return nil
}

// quitarDosPasos es la salida para quien ha perdido el teléfono y los códigos de recuperación.
// Quien puede ejecutar esto en la Pi ya tiene la base de datos entera delante.
func quitarDosPasos(h *store.DB, nombre string) error {
	habia, err := h.QuitarDosPasos(nombre)
	if err != nil {
		return err
	}
	if !habia {
		return fmt.Errorf("%q no tiene la verificación en dos pasos", nombre)
	}
	if err := h.CerrarOtras(nombre, nil); err != nil {
		return err
	}
	fmt.Printf("%q entra solo con la contraseña. Actívala otra vez en Ajustes › Seguridad\n", nombre)
	return nil
}

func informar(h *store.DB, dbPath string) error {
	ops, err := h.Ops()
	if err != nil {
		return err
	}
	conf, _ := h.CountConflicts()
	ev, _ := h.CountEvents()
	fmt.Printf("almacén %q (esquema v%d): %d operaciones, %d conflictos, %d eventos\n",
		dbPath, store.SchemaVersion, len(ops), conf, ev)
	return nil
}

// provisionar da de alta un aparato y escribe el fichero que va a la microSD.
//
// La tarjeta es el único canal de entrada que no es un botón, y tener la
// tarjeta en la mano es tener acceso total: por eso el fichero se escribe con
// permisos 0600 y el secreto NO se imprime en pantalla.
func provisionar(h *store.DB, deviceID uint64, outDir, serverURL string) error {
	secret := make([]byte, 32)
	if _, err := rand.Read(secret); err != nil {
		return err
	}
	if err := h.AddSecret(deviceID, secret); err != nil {
		return err
	}
	if serverURL == "" {
		serverURL = "https://CAMBIAME.ts.net"
	}
	doc := map[string]any{
		"device_id":  deviceID,
		"secret_hex": hex.EncodeToString(secret),
		"server_url": serverURL,
		"wifi":       map[string]string{"ssid": "CAMBIAME", "psk": "CAMBIAME"},
		"nota": "Al importarlo, el aparato lo copia a NVS y BORRA o RENOMBRA este fichero. " +
			"Tener la tarjeta en la mano es tener acceso total.",
	}
	b, err := json.MarshalIndent(doc, "", "  ")
	if err != nil {
		return err
	}
	path := filepath.Join(outDir, "provision.json")
	if err := os.WriteFile(path, append(b, '\n'), 0o600); err != nil {
		return err
	}
	fmt.Printf("aparato %d dado de alta; secreto guardado en el almacén\n", deviceID)
	fmt.Printf("escrito %s con permisos 0600\n", path)
	fmt.Println("rellena ssid, psk y server_url, cópialo a la raíz de la microSD y no lo subas a git")
	return nil
}
