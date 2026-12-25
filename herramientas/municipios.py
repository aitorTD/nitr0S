#!/usr/bin/env python3
"""Los municipios de España, para elegir de dónde es el tiempo: AEMET los conoce por su código del INE.
Escribe servidor/internal/tiempo/municipios.tsv.

Sale de tres paquetes, que se desempaquetan en una carpeta cada uno con su nombre:

    npm pack spain-postal-codes    los códigos y los nombres oficiales, del INE
    npm pack aemet-client          dónde está cada pueblo y cómo se llama en castellano
    pip download geonamescache     los habitantes, y lo que al anterior le falta (GeoNames)

    python3 herramientas/municipios.py <carpeta>
"""
import json, math, os, re, sys, unicodedata

RAIZ = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SALIDA = os.path.join(RAIZ, "servidor/internal/tiempo/municipios.tsv")

# Los que en aemet-client no están o caen a más de dos kilómetros de su término: GeoNames.
SITIO = {"08114": (41.474, 1.931), "48090": (43.2, -3.2), "06092": (38.586, -6.749), "39099": (43.367, -3.863),
         "37249": (41.004, -6.334), "22052": (41.693, 0.178), "39009": (43.422, -3.51), "37377": (40.959, -6.489),
         "44164": (41.135, -1.067)}
# «Noáin (Valle de Elorz)» pierde el paréntesis por el camino.
NOMBRE = {"31088": "Noáin/Noain"}
OTROS = {"31088": ["Valle de Elorz", "Elortzibar"], "24036": ["Candín"], "43027": ["La Bisbal de Falset"],
         "43136": ["Sant Carles de la Ràpita"], "46257": ["Villanueva de Castellón"],
         "08298": ["Vich"], "48020": ["Bilbo"]}
# Nombres que son de otro sitio.
NO_ES = {"08302", "23090", "41023", "46257"}
# Los que se han separado hace poco y de los que AEMET no da previsión: al buscarlos sale el municipio
# del que eran. Su lista está en el buscador de https://www.aemet.es/es/eltiempo/prediccion/municipios
ERAN_DE = {"11903": "11021", "14901": "14030", "14902": "14060", "18077": "18020", "18916": "18140",
           "21902": "21017", "41904": "41095", "48916": "48036"}


def llano(s):
    s = "".join(c for c in unicodedata.normalize("NFD", s.lower()) if unicodedata.category(c) != "Mn")
    return " ".join(re.sub("[^a-z0-9]+", " ", s).split())


def km(a, b, c, d):
    r = math.pi / 180
    h = math.sin((c - a) * r / 2) ** 2 + math.cos(a * r) * math.cos(c * r) * math.sin((d - b) * r / 2) ** 2
    return 12742 * math.asin(math.sqrt(h))


def buscar(carpeta, nombre):
    for d, _, fs in os.walk(carpeta):
        if nombre in fs:
            return os.path.join(d, nombre)
    sys.exit(f"falta {nombre} en {carpeta}")


def leer(carpeta):
    js = open(buscar(os.path.join(carpeta, "spain-postal-codes"), "data.js"), encoding="utf-8").read()
    oficiales = {c: NOMBRE.get(c, n) for c, n, _ in
                 json.JSONDecoder().raw_decode(js, js.index("[", js.index("MUNICIPIOS")))[0]}
    mapa = json.load(open(buscar(os.path.join(carpeta, "aemet-client"), "data.js.map"), encoding="utf-8"))
    pueblos = {x["ineCode"]: x for f, t in zip(mapa["sources"], mapa["sourcesContent"]) if f.endswith(".json")
               for x in json.loads(t)}
    lugares = json.load(open(buscar(os.path.join(carpeta, "geonamescache"), "cities500.json"), encoding="utf-8"))
    return oficiales, pueblos, [g for g in lugares.values() if g["countrycode"] == "ES" and g["population"]]


def main(carpeta):
    oficiales, pueblos, lugares = leer(carpeta)
    m = {}
    for c, oficial in oficiales.items():
        lados, p = oficial.split("/"), pueblos.get(c)
        castellano = " ".join(p["name"].split()) if p and c not in NO_ES else ""
        # De los dos nombres de «Alacant/Alicante» se enseña el castellano, que es la lengua del panel.
        nombre = next((x for x in lados if llano(x) == llano(castellano)), lados[0])
        otros = []
        for x in lados + [castellano] + OTROS.get(c, []):
            if x and llano(x) not in map(llano, [nombre] + otros):
                otros.append(x)
        lat, lon = SITIO.get(c) or (p["lat"], p["lon"])
        m[c] = [nombre, lat, lon, 0, otros]

    for c, de in ERAN_DE.items():
        nombre, _, _, _, otros = m.pop(c)
        m[de][4] += [nombre] + otros

    # Los habitantes, del lugar de GeoNames que es el pueblo: el que se llama igual o, si no hay, el de
    # al lado. Al lado sin más no vale: junto a Sant Adrià de Besòs hay un distrito de Barcelona.
    casillas, al_lado = {}, {}
    for c, x in m.items():
        casillas.setdefault((int(x[1] * 5), int(x[2] * 5)), []).append(c)
    for g in lugares:
        lat, lon = g["latitude"], g["longitude"]
        cerca = [(km(lat, lon, m[c][1], m[c][2]), c) for i in (-1, 0, 1) for j in (-1, 0, 1)
                 for c in casillas.get((int(lat * 5) + i, int(lon * 5) + j), [])]
        suyos = {llano(x) for x in [g["name"]] + g["alternatenames"]}
        iguales = [x for x in cerca if x[0] < 8 and suyos & {llano(n) for n in [m[x[1]][0]] + m[x[1]][4]}]
        d, c = min(iguales or cerca or [(99, "")])
        if iguales:
            m[c][3] = max(m[c][3], g["population"])
        elif d < 2.5:
            al_lado[c] = max(al_lado.get(c, 0), g["population"])
    for c, n in al_lado.items():
        m[c][3] = m[c][3] or n

    with open(SALIDA, "w", encoding="utf-8") as f:
        f.write("# Lo escribe herramientas/municipios.py. Código del INE, nombre, latitud, longitud, "
                "cuánto se extiende en\n# cientos de metros (0,06 por la raíz de sus habitantes) y los demás nombres.\n")
        for c in sorted(m):
            nombre, lat, lon, hab, otros = m[c]
            f.write("\t".join([c, nombre, f"{lat:.3f}", f"{lon:.3f}", str(max(1, round(0.06 * math.sqrt(hab)))),
                               "|".join(otros)]).rstrip("\t") + "\n")
    print(f"{len(m)} municipios, {sum(x[3] > 0 for x in m.values())} con habitantes, {os.path.getsize(SALIDA) >> 10} KB")


if __name__ == "__main__":
    if len(sys.argv) != 2:
        sys.exit(__doc__)
    main(sys.argv[1])
