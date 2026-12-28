module github.com/aitorTD/nitr0S/servidor

go 1.24

// El servidor puede estar abierto a internet, y su HTTP y su TLS son los de Go: que no se compile
// con una versión sin los últimos arreglos de seguridad. Go se baja solo la que falte.
toolchain go1.27.5

require (
	modernc.org/sqlite v1.34.5
	rsc.io/qr v0.2.0
)

require (
	github.com/dustin/go-humanize v1.0.1 // indirect
	github.com/google/uuid v1.6.0 // indirect
	github.com/mattn/go-isatty v0.0.20 // indirect
	github.com/ncruces/go-strftime v0.1.9 // indirect
	github.com/remyoudompheng/bigfft v0.0.0-20230129092748-24d4a6f8daec // indirect
	golang.org/x/sys v0.22.0 // indirect
	modernc.org/libc v1.55.3 // indirect
	modernc.org/mathutil v1.6.0 // indirect
	modernc.org/memory v1.8.0 // indirect
)
