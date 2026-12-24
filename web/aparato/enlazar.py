#!/usr/bin/env python3
"""Enlaza objetos wasm32 de clang en un solo módulo.

    enlazar.py salida.wasm uno.o otro.o …

El clang de macOS sabe generar WebAssembly pero no trae enlazador, y para esto no hace falta
instalar uno: se juntan las secciones, se tira lo que nadie usa y se rellenan los huecos que
clang deja anotados en `reloc.*`. Formato: github.com/WebAssembly/tool-conventions/Linking.md
"""
import struct
import sys

PILA = 256 * 1024


def leb(n):
    s = b""
    while True:
        b, n = n & 127, n >> 7
        s += bytes([b | (128 if n else 0)])
        if not n:
            return s


def sleb(n):
    s = b""
    while True:
        b, n = n & 127, n >> 7
        fin = (n == 0 and not b & 64) or (n == -1 and b & 64)
        s += bytes([b | (0 if fin else 128)])
        if fin:
            return s


class Lector:
    def __init__(self, b, i=0):
        self.b, self.i = b, i

    def u8(self):
        self.i += 1
        return self.b[self.i - 1]

    def u(self):
        r = k = 0
        while True:
            c = self.u8()
            r |= (c & 127) << k
            k += 7
            if not c & 128:
                return r

    def s(self):
        r = k = 0
        while True:
            c = self.u8()
            r |= (c & 127) << k
            k += 7
            if not c & 128:
                return r - (1 << k) if c & 64 else r

    def n(self, n):
        self.i += n
        return self.b[self.i - n:self.i]

    def nombre(self):
        return self.n(self.u()).decode()

    def limites(self):
        return (self.u(), self.u()) if self.u8() & 1 else (self.u(), None)


class Objeto:
    def __init__(self, ruta):
        self.ruta = ruta
        self.tipos, self.imp_f, self.func_tipo = [], [], []
        self.codigo, self.datos, self.simbolos, self.exporta = [], [], [], {}
        secciones, relocs = [], {}
        r = Lector(open(ruta, "rb").read(), 8)
        while r.i < len(r.b):
            cual, largo = r.u8(), r.u()
            c = Lector(r.b[:r.i + largo], r.i)
            r.i += largo
            nombre = c.nombre() if cual == 0 else ""
            secciones.append((cual, nombre))
            base = c.i
            if cual == 1:
                for _ in range(c.u()):
                    i = c.i
                    c.u8()
                    c.n(c.u())
                    c.n(c.u())
                    self.tipos.append(bytes(c.b[i:c.i]))
            elif cual == 2:
                for _ in range(c.u()):
                    m, n, k = c.nombre(), c.nombre(), c.u8()
                    if k == 0:
                        self.imp_f.append((m, n, c.u()))
                    elif k == 1:
                        c.u8(), c.limites()
                    elif k == 2:
                        c.limites()
                    else:
                        c.u8(), c.u8()
            elif cual == 3:
                self.func_tipo = [c.u() for _ in range(c.u())]
            elif cual == 10:
                for _ in range(c.u()):
                    n = c.u()
                    self.codigo.append([c.i - base, c.n(n), []])
            elif cual == 11:
                for _ in range(c.u()):
                    assert c.u() == 0 and c.u8() == 0x41
                    c.s()
                    assert c.u8() == 0x0B
                    n = c.u()
                    self.datos.append([c.i - base, bytearray(c.n(n)), []])
            elif nombre.startswith("reloc."):
                s, l = c.u(), []
                for _ in range(c.u()):
                    t, o, i = c.u8(), c.u(), c.u()
                    l.append((t, o, i, c.s() if t in (3, 4, 5, 8, 9) else 0))
                relocs[secciones[s][0]] = l
            elif nombre == "linking":
                assert c.u() == 2
                while c.i < len(c.b):
                    k, n = c.u8(), c.u()
                    fin = c.i + n
                    if k == 5:
                        self.segs = [(c.nombre(), c.u(), c.u()) for _ in range(c.u())]
                    elif k == 8:
                        for _ in range(c.u()):
                            self.simbolos.append(self.simbolo(c))
                    c.i = fin
        for trozos, l in ((self.codigo, relocs.get(10, [])), (self.datos, relocs.get(11, []))):
            for t, o, i, a in l:
                x = next(x for x in trozos if x[0] <= o < x[0] + len(x[1]))
                x[2].append((o - x[0], t, i, a))

    def simbolo(self, c):
        k, f = c.u8(), c.u()
        if k == 1:
            n = c.nombre()
            return (k, f, n, c.u(), c.u(), c.u()) if not f & 16 else (k, f, n, None, 0, 0)
        if k == 3:
            return (k, f, "", c.u())
        i = c.u()
        return (k, f, c.nombre() if not f & 16 or f & 64 else None, i)


def main():
    salida, objetos = sys.argv[1], [Objeto(a) for a in sys.argv[2:]]
    publicos = {}
    for o in objetos:
        for s in o.simbolos:
            if s[0] < 2 and not s[1] & 16 and not s[1] & 2:
                if s[2] in publicos and not s[1] & 1:
                    sys.exit(f"{s[2]} está dos veces: {o.ruta} y {publicos[s[2]][0].ruta}")
                publicos.setdefault(s[2], (o, s))

    def resolver(o, i):
        """De un símbolo, dónde está: ('f', objeto, n), ('i', módulo, nombre, tipo) o ('d', …)."""
        s = o.simbolos[i]
        if s[1] & 16:
            if s[0] == 0:
                m, n, t = o.imp_f[s[3]]
                if n in publicos and m == "env":
                    o, s = publicos[n]
                else:
                    return ("i", m, n, o.tipos[t])
            elif s[2] in publicos:
                o, s = publicos[s[2]]
            else:
                sys.exit(f"falta {s[2]}, que pide {o.ruta}")
        return ("f", o, s[3] - len(o.imp_f)) if s[0] == 0 else ("d", o, s[3], s[4])

    # Lo que se alcanza desde lo que se exporta.
    funcs, imports, segs, vistos, tipos, tabla = [], [], [], set(), [], {}
    exporta = []
    por_ver = []

    def usar(x):
        clave = x[:3] if x[0] != "i" else x
        if clave not in vistos:
            vistos.add(clave)
            {"f": funcs, "i": imports, "d": segs}[x[0]].append(clave)
            if x[0] != "i":
                por_ver.append(clave)

    # El nombre con el que se exporta lo guarda clang en la sección «export_name» de cada función.
    for o in objetos:
        for i, s in enumerate(o.simbolos):
            if s[0] == 0 and s[1] & 32 and not s[1] & 16:
                exporta.append((s[2], ("f", o, s[3] - len(o.imp_f))))
                usar(exporta[-1][1])
    while por_ver:
        k, o, n = por_ver.pop()
        for _, t, i, _ in (o.codigo if k == "f" else o.datos)[n][2]:
            if t in (0, 1, 2, 3, 4, 5):
                x = resolver(o, i)
                usar(x)
                if t in (1, 2):
                    tabla.setdefault(x[:3] if x[0] == "f" else x, len(tabla) + 1)

    indice = {x: i for i, x in enumerate(imports + funcs)}
    sitio, fin = {}, 1024
    for x in segs:
        al = 1 << x[1].segs[x[2]][1]
        fin = (fin + al - 1) & -al
        sitio[x] = fin
        fin += len(x[1].datos[x[2]][1])
    pila = (fin + 15 & -16) + PILA

    def tipo(t):
        if t not in tipos:
            tipos.append(t)
        return tipos.index(t)

    def valor(o, t, i, a):
        if t == 6:
            return tipo(o.tipos[i])
        if t == 7:
            return 0  # el único global es __stack_pointer
        x = resolver(o, i)
        if t == 0:
            return indice[x[:3] if x[0] == "f" else x]
        if t in (1, 2):
            return tabla[x[:3] if x[0] == "f" else x]
        return sitio[x[:3]] + x[3] + a

    cuerpos = []
    for _, o, n in funcs:
        _, b, l = o.codigo[n]
        s, i = b"", 0
        for d, t, k, a in sorted(l, key=lambda r: r[0]):
            v = valor(o, t, k, a)
            s += b[i:d] + (sleb(v) if t in (1, 4) else leb(v))
            i = d + 5
        s += b[i:]
        cuerpos.append(leb(len(s)) + s)
    datos = []
    for x in segs:
        _, b, l = x[1].datos[x[2]]
        for d, t, k, a in l:
            struct.pack_into("<I", b, d, valor(x[1], t, k, a))
        if any(b):
            datos.append(b"\0\x41" + sleb(sitio[x]) + b"\x0b" + leb(len(b)) + bytes(b))

    def vector(l):
        return leb(len(l)) + b"".join(l)

    def nombre(s):
        return leb(len(s.encode())) + s.encode()

    paginas = (pila + 65535) // 65536
    imp = [nombre(m) + nombre(n) + b"\0" + leb(tipo(t)) for _, m, n, t in imports]
    fun = [leb(tipo(o.tipos[o.func_tipo[n]])) for _, o, n in funcs]
    elem = [leb(indice[x]) for x in tabla]
    ex = [nombre("memory") + b"\x02\0"] + [nombre(n) + b"\0" + leb(indice[x]) for n, x in exporta]
    n = leb(len(tabla) + 1)
    secciones = [
        (1, vector(tipos)), (2, vector(imp)), (3, vector(fun)), (4, b"\x01\x70\x01" + n + n),
        (5, b"\x01\0" + leb(paginas)), (6, b"\x01\x7f\x01\x41" + sleb(pila) + b"\x0b"),
        (7, vector(ex)), (9, b"\x01\0\x41\x01\x0b" + vector(elem)), (10, vector(cuerpos)), (11, vector(datos))]
    m = b"\0asm\x01\0\0\0" + b"".join(bytes([k]) + leb(len(b)) + b for k, b in secciones)
    open(salida, "wb").write(m)
    print(f"{salida}: {len(m)} bytes, {len(funcs)} funciones, {paginas * 64} KiB de memoria; "
          f"pide {', '.join(x[2] for x in imports)}")


main()
