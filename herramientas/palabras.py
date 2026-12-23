#!/usr/bin/env python3
"""El diccionario del teclado rápido: escribe firmware/nucleo/palabras_datos.c.

Las palabras y lo que se usa cada una salen de wordfreq (pip install wordfreq). hunspell con
hunspell-es solo criba: lo que no conoce se queda fuera, que en esa lista hay inglés, erratas
y tildes que faltan. Lo que conoce con mayúscula es un nombre propio y se guarda con ella.

    python3 herramientas/palabras.py [--medir]

GRUPOS tiene que ser el mismo que el de nucleo/palabras.c. --medir busca el reparto del
abecedario en cuatro trozos que más veces acierta a la primera.
"""
import itertools, os, re, subprocess, sys, unicodedata
from wordfreq import top_n_list, zipf_frequency

GRUPOS = ("abcdef", "ghijkl", "mnñopqr", "stuvwxyz")
MINIMO = 2.9
BLOQUE = 64

# Lo que hunspell no conoce y sí se escribe.
NOMBRES = """Bogotá Díaz Londres Andalucía Chávez Medellín Berlín Juárez Tokio Sofía Jerusalén Felipe Lucas
Marcelo Lara Fidel Marcos Florencia Leonardo Claudio Atenas Viena Lisboa Pekín Hernán Néstor Darío Matías Abel
Rodolfo Moscú Montevideo Sicilia Adriana Humberto Budapest Cancún Nicole Seúl Andalucía Velázquez Daniela
Estambul Magallanes Olivia Rebeca Luciano Hernando Benedicto Octavio Osvaldo Ronaldo Sandoval Nápoles
Venecia Oporto Bruselas Ámsterdam París Milán Florencia Múnich Copenhague Praga Varsovia Ginebra Lyon Marsella
Saúl Aurelio Silvio Leonor Marcela Melisa Fabio Fernanda Maximiliano Vanesa Alejandría Troya Teodoro Zeus
Aníbal Miriam Elías Fran Dani Nico Lucía Inés Rocío Noelia Verónica Silvia Raquel Nuria Yolanda Beatriz Sonia
Esther Marina Clara Irene Carla Julia Claudia Paula Natalia Lorena Mónica Patricia Susana Rosa Pilar Encarna
Paco Pepe Manolo Curro Juanjo Javi Toni Rafa Santi Nacho Quique Alberto Adrián Aitor Iker Unai Jon Ainhoa Leire
Jaén Granada Córdoba Málaga Almería Huelva Cádiz Sevilla Úbeda Baeza Linares Andújar Martos Alcalá Motril Ronda
Jerez Algeciras Marbella Antequera Lucena Montilla Murcia Alicante Valencia Castellón Badajoz Cáceres Huesca
Teruel Lleida Girona Tarragona Pontevedra Coruña Lugo Ourense Vigo Gijón Avilés Logroño Pamplona Vitoria
Donostia Bizkaia Gipuzkoa Araba Segovia Ávila Soria Cuenca Albacete Mallorca Menorca Ibiza Lanzarote
Fuerteventura Tenerife Melilla Ceuta Extremadura Cantabria Mercadona Lidl Aldi Carrefour Ikea Amazon Google
Apple Microsoft Netflix Spotify YouTube WhatsApp Instagram Facebook Twitter Telegram Android Linux Windows
Oracle Excel Word Bluetooth Piaget Vygotski Freud Pávlov Skinner Bandura Erikson Wundt Navidad Nochevieja
Nochebuena UNED TAI DNI IVA IRPF ITV INEM SEPE BOE USB PDF SQL HTML CSS XML JSON HTTP HTTPS TCP IP DNS CPU
RAM ROM SSD LAN WAN VPN PIN GPS TV IA""".split()
COMUNES = """email emails online wifi app apps web webs podcast podcasts link links blog blogs chat chats tablet
tablets router routers firmware software hardware backup backups bug bugs script scripts test tests post posts
ticket tickets gym sushi yoga pilates bizum tupper finde porfa cole profe bici tele peli pelis boli bolis cumple
mates ibuprofeno paracetamol wasap wasaps antivirus servidor servidores enrutador conmutador cortafuegos hash
array arrays kernel shell Raspberry Python Java""".split()
DE_DOS = set("""de la el en no un se es lo su al me si te mi le ya ha yo tu ni va he él sí ir da sé ti tú mí os ve vi
ah di fe eh ay oh dé té km kg cm uy dí oí vs""".split())


def llano(s):
    return "".join(c if c == "ñ" else unicodedata.normalize("NFD", c)[0] for c in s.lower())


def desconocidas(ws):
    r = subprocess.run(["hunspell", "-d", "es_ES", "-i", "utf-8", "-l"], input="\n".join(ws),
                       capture_output=True, text=True, check=True).stdout
    return set(r.split("\n"))


def reunir():
    lista = [w for w in top_n_list("es", 90000) if re.fullmatch("[a-zñáéíóúü]+", w)]
    malas = desconocidas(lista)
    malas_nombre = desconocidas([w.capitalize() for w in lista if w in malas])
    p = {}
    for w in lista:
        z = zipf_frequency(w, "es")
        if z < MINIMO or (len(w) == 1 and w not in "ayoeu") or (len(w) == 2 and w not in DE_DOS):
            continue
        if w not in malas:
            p[w] = z
        elif w.capitalize() not in malas_nombre:
            p[w.capitalize()] = z
    for w in NOMBRES + COMUNES:
        if w not in p and w.lower() not in p and w.capitalize() not in p:
            # Como la escribe quien se deja la tilde, que aquí cuenta igual.
            p[w] = max(3.0, zipf_frequency(w, "es"), zipf_frequency(llano(w), "es"))
    return p


def cifras(w, grupos=GRUPOS):
    de = {c: str(i) for i, g in enumerate(grupos) for c in g}
    return "".join(de[c] for c in llano(w))


def medir(p):
    abc = "abcdefghijklmnñopqrstuvwxyz"
    ws = [(llano(w), 10 ** z) for w, z in sorted(p.items(), key=lambda t: -t[1])[:12000]]
    total, res = sum(f for _, f in ws), []
    for a, b, c in itertools.combinations(range(1, len(abc)), 3):
        g = (abc[:a], abc[a:b], abc[b:c], abc[c:])
        if max(map(len, g)) > 8:
            continue
        t = str.maketrans({ch: str(i) for i, x in enumerate(g) for ch in x})
        mejor = {}
        for w, f in ws:
            k = w.translate(t)
            if k not in mejor:
                mejor[k] = f
        res.append((sum(mejor.values()) / total, g))
    for v, g in sorted(res, reverse=True)[:8]:
        print("%.1f %%  %s" % (100 * v, " ".join(g)))
    print("puesto:", *["%.1f %%" % (100 * v) for v, g in res if g == GRUPOS])


def main():
    p = reunir()
    if "--medir" in sys.argv:
        return medir(p)
    orden = sorted(p.items(), key=lambda t: (cifras(t[0]), -t[1], t[0]))
    nivel = lambda z: chr(ord("0") + max(0, min(16, round((z - 2.5) * 3))))
    aqui = os.path.dirname(os.path.abspath(__file__))
    ruta = os.path.join(aqui, "..", "firmware", "nucleo", "palabras_datos.c")
    bloques = (len(orden) + BLOQUE - 1) // BLOQUE
    with open(ruta, "w", encoding="utf-8") as f:
        f.write("// GENERADO por herramientas/palabras.py. No se edita a mano.\n"
                "//\n"
                "// Las palabras salen de wordfreq (CC BY-SA 4.0): ver TERCEROS.md. Van por las teclas con que\n"
                "// se escriben y, las que comparten teclas, por lo que se usan. Delante de cada una, cuánto,\n"
                "// de '0' a '@'.\n"
                '#include "palabras.h"\n\n'
                "const int n0_palabras_n = %d;\nconst char *const n0_palabras[] = {\n" % bloques)
        for i in range(0, len(orden), BLOQUE):
            tira, lineas = "", []
            for w, z in orden[i:i + BLOQUE]:
                tira += nivel(z) + w
                if len(tira) > 100:
                    lineas.append(tira)
                    tira = ""
            lineas += [tira] if tira else []
            f.write("    " + "\n    ".join('"%s"' % t for t in lineas) + ",\n")
        f.write("};\n")
    print(len(orden), "palabras,", os.path.getsize(ruta) // 1024, "KB de fichero")


if __name__ == "__main__":
    main()
