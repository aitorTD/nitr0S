package store

import (
	"path/filepath"
	"testing"
)

func TestApuntes(t *testing.T) {
	ruta := filepath.Join(t.TempDir(), "a.db")
	d, err := Open(ruta)
	if err != nil {
		t.Fatal(err)
	}
	if v, err := d.Apunte("x"); v != "" || err != nil {
		t.Errorf("sin apuntar: %q %v", v, err)
	}
	for _, v := range []string{"uno", "dos"} {
		if err := d.Apuntar("x", v); err != nil {
			t.Fatal(err)
		}
	}
	d.Close()
	if d, err = Open(ruta); err != nil {
		t.Fatal(err)
	}
	defer d.Close()
	if v, _ := d.Apunte("x"); v != "dos" {
		t.Errorf("queda %q", v)
	}
}
