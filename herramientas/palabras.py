#!/usr/bin/env python3
"""El diccionario de las sugerencias del teclado: escribe firmware/nucleo/palabras_datos.c.

Las palabras y lo que se usa cada una salen de wordfreq (pip install wordfreq). hunspell con
hunspell-es solo criba: lo que no conoce se queda fuera, que en esa lista hay inglés, erratas
y tildes que faltan. Lo que conoce con mayúscula es un nombre propio y se guarda con ella.

    python3 herramientas/palabras.py
"""
import os, re, subprocess, unicodedata
from wordfreq import top_n_list, zipf_frequency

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
    return "".join(unicodedata.normalize("NFD", c)[0] for c in s.lower())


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


def comun(a, b):
    """Los octetos con que empiezan las dos, sin partir ninguna letra. Hasta 15, que es una cifra."""
    n = 0
    for x, y in zip(a, b):
        k = len(x.encode())
        if x != y or n + k > 15:
            break
        n += k
    return n


def main():
    p = reunir()
    orden = sorted(p.items(), key=lambda t: (llano(t[0]), -t[1], t[0]))
    nivel = lambda z: chr(ord("#") + max(0, min(29, round((z - MINIMO) * 6))))
    aqui = os.path.dirname(os.path.abspath(__file__))
    ruta = os.path.join(aqui, "..", "firmware", "nucleo", "palabras_datos.c")
    bloques, octetos = (len(orden) + BLOQUE - 1) // BLOQUE, 0
    with open(ruta, "w", encoding="utf-8") as f:
        f.write("// GENERADO por herramientas/palabras.py. No se edita a mano.\n"
                "//\n"
                "// Las palabras salen de wordfreq (CC BY-SA 4.0): ver TERCEROS.md. Van por orden alfabético,\n"
                "// sin mirar tildes ni mayúsculas. Delante de cada una, lo que se usa, de '#' a '@', y\n"
                "// cuántos octetos son los mismos que en la de antes, desde '0'.\n"
                '#include "palabras.h"\n\n'
                "const int n0_palabras_n = %d;\nconst char *const n0_palabras[] = {\n" % bloques)
        for i in range(0, len(orden), BLOQUE):
            tira, lineas, antes = "", [], ""
            for w, z in orden[i:i + BLOQUE]:
                k = comun(antes, w)
                tira += nivel(z) + chr(ord("0") + k) + w.encode()[k:].decode()
                antes = w
                if len(tira) > 100:
                    lineas.append(tira)
                    tira = ""
            lineas += [tira] if tira else []
            octetos += sum(len(t.encode()) for t in lineas) + 1
            f.write("    " + "\n    ".join('"%s"' % t for t in lineas) + ",\n")
        f.write("};\n")
    print(len(orden), "palabras,", octetos // 1024, "KB")


if __name__ == "__main__":
    main()
