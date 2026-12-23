"""Monta flashes de 16 MB, las arranca en qemu y mira qué sale por la consola."""
import concurrent.futures as cf, glob, os, subprocess, sys, tempfile, time

APP0, APP1, HUECO, SECTOR, BLOQUE = 0x10000, 0x7F0000, 0x280000, 0x1000, 0x10000
QEMU = (glob.glob(os.path.expanduser("~/.espressif/tools/qemu-xtensa/*/qemu/bin/qemu-system-xtensa")) or
        ["qemu-system-xtensa"])[0]
bin_ = {l: open(f"build/{l}/ensayo.bin", "rb").read() for l in "ABF"}


def flash(en_app1, espera=None):
    f = bytearray(b"\xff" * (16 << 20))
    def pon(d, b): f[d:d + len(b)] = b
    pon(0, open("build/A/bootloader/bootloader.bin", "rb").read())
    pon(0x8000, open("build/A/partition_table/partition-table.bin", "rb").read())
    pon(0xE000, subprocess.run([sys.executable, "../../../herramientas/otadata.py", "1"],
                               capture_output=True, check=True).stdout)
    pon(APP0, bin_["F"])
    pon(APP1, en_app1)
    if espera is not None: pon(APP1 + HUECO, espera)
    return f


caidas = 0


def arrancar(ruta, segundos, hasta=(), propina=0):
    """El emulador se cae él solo (SIGSEGV en su código traducido, no en el nuestro) una vez
    de cada cinco. Eso no es un resultado: se repite desde la misma flash y se cuenta."""
    global caidas
    antes = open(ruta, "rb").read()
    for _ in range(8):
        t = una_vez(ruta, segundos, hasta, propina)
        if t is not None: return t
        caidas += 1
        open(ruta, "wb").write(antes)
    raise RuntimeError("el emulador no se tiene en pie")


def una_vez(ruta, segundos, hasta, propina):
    p = subprocess.Popen([QEMU, "-nographic", "-machine", "esp32s3", "-drive",
                          f"file={ruta},if=mtd,format=raw", "-serial", "mon:stdio", "-global",
                          "driver=timer.esp32s3.timg,property=wdt_disable,value=true"],
                         stdin=subprocess.DEVNULL, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    os.set_blocking(p.stdout.fileno(), False)
    out, fin = b"", time.time() + segundos
    while time.time() < fin and p.poll() is None:
        out += p.stdout.read() or b""
        if any(h.encode() in out for h in hasta):
            time.sleep(propina); break
        time.sleep(0.005)
    if p.poll() is not None: return None
    p.kill(); p.wait()
    return (out + (p.stdout.read() or b"")).decode("utf-8", "replace")


def dichos(t): return [l.strip()[7:] for l in t.splitlines() if l.startswith("ENSAYO ")]


def con(f, segundos, hasta, tmp, propina=0):
    r = tempfile.mktemp(dir=tmp); open(r, "wb").write(f)
    return arrancar(r, segundos, hasta, propina), r


def entero(tmp):
    """A pone B y B vuelve a poner A. Cada relevo acaba en un reinicio, y ahí se para el
    emulador y se enciende otro con la misma flash: qemu se queda con el código ya traducido
    de la versión de antes (hw/misc/esp32s3_cache.c lee la flash sin invalidarlo)."""
    r = tempfile.mktemp(dir=tmp); open(r, "wb").write(flash(bin_["A"], bin_["B"]))
    t = "".join(arrancar(r, 60, ("rst:0x3 ", "ENSAYO fin", "no ha querido")) + "\n" for _ in range(3))
    d = open(r, "rb").read(); os.remove(r)
    bien = (dichos(t) == ["soy A, relleno bien", "guardada 1", "fuera de sitio 0", "en espera 1 B",
                          "soy B, relleno bien", "en espera 1 A", "soy A, relleno bien", "fin"] and
            d[APP1:APP1 + len(bin_["A"])] == bin_["A"] and d[:APP1] == flash(b"")[:0x9000] + d[0x9000:0xE000] +
            flash(b"")[0xE000:APP1])
    return ("ida y vuelta, y lo de antes de app1 intacto", bien, t)


def en_caliente(tmp):
    t, r = con(flash(bin_["A"], bin_["A"]), 60, ("ENSAYO fin", "no ha querido"), tmp); os.remove(r)
    return ("dos relevos seguidos sin apagar", dichos(t).count("soy A, relleno bien") == 3, t)


def rota(tmp):
    b = bytearray(bin_["B"]); b[len(b) // 2] ^= 1
    t, r = con(flash(bin_["A"], b), 60, ("no ha querido",), tmp); os.remove(r)
    return ("con la de espera rota no toca nada", dichos(t)[-2:] == ["en espera 0 -", "no ha querido"], t)


def a_medias(hechos, tmp):
    """El estado de la flash con `hechos` pasos dados, en el orden de pisar()."""
    f = flash(bin_["A"], bin_["B"]); b = bin_["B"]
    f[APP1:APP1 + len(bin_["A"])] = bin_["A"]
    bloques = range(0, len(b), BLOQUE); sectores = list(range(SECTOR, len(b), SECTOR)) + [0]
    pasos = [("b", o) for o in bloques] + [("e", o) for o in sectores]
    hechos = hechos % len(pasos)
    for que, o in pasos[:hechos]:
        if que == "b": f[APP1 + o:APP1 + o + BLOQUE] = b"\xff" * BLOQUE
        else: s = b[o:o + SECTOR]; f[APP1 + o:APP1 + o + len(s)] = s
    t, r = con(f, 40, ("relleno",), tmp); os.remove(r)
    quien = "A" if hechos == 0 else "F"
    return (f"cortado en el paso {hechos} de {len(pasos)}: arranca {quien}",
            dichos(t)[:1] == [f"soy {quien}, relleno bien"], t)


def tiron(n, tmp):
    """Matar el emulador de verdad en mitad de la copia y volver a encender."""
    _, r = con(flash(bin_["A"], bin_["B"]), 60, ("pongo la B",), tmp, 0.1 + n * 0.15)
    t = arrancar(r, 40, ("relleno",)); os.remove(r)
    return (f"tirón {n}: arranca {(dichos(t) or ['nada'])[0]}", bool(dichos(t)) and dichos(t)[0].endswith("relleno bien"), t)


if __name__ == "__main__":
    ultimo = len(range(0, len(bin_["B"]), BLOQUE)) + len(range(SECTOR, len(bin_["B"]), SECTOR))
    with tempfile.TemporaryDirectory() as tmp, cf.ThreadPoolExecutor(max(2, (os.cpu_count() or 2) - 1)) as ex:
        ts = [ex.submit(entero, tmp), ex.submit(en_caliente, tmp), ex.submit(rota, tmp)]
        ts += [ex.submit(a_medias, k, tmp) for k in (0, 1, 2, 5, 12, 40, 100, ultimo - 1, ultimo)]
        ts += [ex.submit(tiron, k, tmp) for k in range(8)]
        mal = 0
        for t in ts:
            nombre, bien, salida = t.result()
            print("  ok  " if bien else "  MAL ", nombre)
            if not bien: mal += 1; print(salida[-3000:])
    if caidas: print(f"  (el emulador se ha caído {caidas} veces y se ha repetido)")
    sys.exit(1 if mal else 0)
