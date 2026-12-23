package main

import (
	"crypto/x509"
	"encoding/pem"
	"net"
	"net/netip"
	"os"
	"strings"
)

// enCasa dice por dónde se llega a esta Pi desde su propia red, para que el aparato no
// salga a internet y vuelva cuando la tiene al lado. Sale del certificado y no de mirar
// las tarjetas de red: solo sirve una dirección que el certificado cubra, porque con otra
// el aparato no se fiaría.
//
// De esas, las privadas que la máquina tenga AHORA. Se pregunta intentando abrirlas,
// porque el servicio corre sin permiso para listar interfaces (RestrictAddressFamilies).
func enCasa(cert, escucha string, mia func(netip.Addr) bool) string {
	_, puerto, err := net.SplitHostPort(escucha)
	if err != nil {
		return ""
	}
	b, err := os.ReadFile(cert)
	if err != nil {
		return ""
	}
	p, _ := pem.Decode(b)
	if p == nil {
		return ""
	}
	c, err := x509.ParseCertificate(p.Bytes)
	if err != nil {
		return ""
	}
	var sale []string
	for _, ip := range c.IPAddresses {
		a, ok := netip.AddrFromSlice(ip)
		a = a.Unmap()
		// Tres como mucho: el aparato lo guarda en un hueco de 72 letras.
		if ok && a.Is4() && a.IsPrivate() && len(sale) < 3 && mia(a) {
			sale = append(sale, net.JoinHostPort(a.String(), puerto))
		}
	}
	return strings.Join(sale, ",")
}

func esMia(a netip.Addr) bool {
	c, err := net.ListenPacket("udp4", net.JoinHostPort(a.String(), "0"))
	if err != nil {
		return false
	}
	_ = c.Close()
	return true
}
