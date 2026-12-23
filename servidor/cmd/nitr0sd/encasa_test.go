package main

import (
	"crypto/ecdsa"
	"crypto/elliptic"
	"crypto/rand"
	"crypto/x509"
	"encoding/pem"
	"math/big"
	"net"
	"net/netip"
	"os"
	"path/filepath"
	"testing"
)

func TestEnCasa(t *testing.T) {
	k, err := ecdsa.GenerateKey(elliptic.P256(), rand.Reader)
	if err != nil {
		t.Fatal(err)
	}
	m := &x509.Certificate{SerialNumber: big.NewInt(1), IPAddresses: []net.IP{
		net.ParseIP("127.0.0.1"), net.ParseIP("192.168.0.36"), net.ParseIP("100.102.24.55"),
		net.ParseIP("192.168.0.37"), net.ParseIP("10.0.0.4"), net.ParseIP("8.8.8.8"),
	}}
	der, err := x509.CreateCertificate(rand.Reader, m, m, &k.PublicKey, k)
	if err != nil {
		t.Fatal(err)
	}
	f := filepath.Join(t.TempDir(), "c.pem")
	if err := os.WriteFile(f, pem.EncodeToMemory(&pem.Block{Type: "CERTIFICATE", Bytes: der}), 0o600); err != nil {
		t.Fatal(err)
	}
	// La .37 está en el certificado y ya no es de esta máquina.
	mia := func(a netip.Addr) bool { return a.String() != "192.168.0.37" }
	if s := enCasa(f, "0.0.0.0:9443", mia); s != "192.168.0.36:9443,10.0.0.4:9443" {
		t.Errorf("sale %q", s)
	}
	for _, mal := range []struct{ cert, escucha string }{{f, ""}, {"no-existe", "0.0.0.0:9443"}, {f, "sinpuerto"}} {
		if s := enCasa(mal.cert, mal.escucha, mia); s != "" {
			t.Errorf("%v da %q", mal, s)
		}
	}
	if !esMia(netip.MustParseAddr("127.0.0.1")) || esMia(netip.MustParseAddr("192.0.2.1")) {
		t.Error("esMia no distingue una dirección propia de una ajena")
	}
}
