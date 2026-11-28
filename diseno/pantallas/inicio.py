"""Pantalla 02 — Inicio. Propuesta, sin aplicar.

Se dibuja a 480 × 800 y se umbraliza a un bit, que es lo que hace el e-ink.

Un panel de un bit no tiene paleta, así que lo que ordena la pantalla son los
PESOS DE TINTA, y hay tres, usados siempre igual:

    pelo     1 px        las reglas
    trazo    4 de 64     los iconos, todos el mismo
    macizo   relleno     SOLO el foco de la rejilla

Y dos voces tipográficas, con una regla de cuál:

    Cantata One   lo que es lengua: fecha, recordatorios, nombre de la app,
                  y la temperatura, que es el dato que se lee de lejos
    Michroma      lo que es lectura de máquina: hora, carga, condición y pie

Y DOS COLUMNAS, que es lo que de verdad separa una pantalla cuidada de una
apañada. Todo tiene uno de dos bordes izquierdos, nunca un tercero:

    BORDE   x 20 / 460   lo estructural: las reglas y el ancho de la rejilla
    COL     x 32 / 448   la tinta que se lee: hora, fecha, tiempo, recordatorios,
                         carga, y las tabletas de los extremos de la rejilla

Antes había cuatro bordes distintos —24, 26, 32 y 108— y ninguno a propósito.
Eso no se ve de uno en uno; se ve todo junto, y es justo lo que hace que una
pantalla parezca hecha a ojo.
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)          # para poder ejecutarlo también con python3 -I
import iconos  # noqa: E402
ANCHO, ALTO = 480, 800
MARGEN = 20                       # el borde estructural
COL = 32                          # la columna de la tinta que se lee
COL_D = ANCHO - COL               # su borde derecho: 448
NEGRO, BLANCO = 0, 255

# El marco, en un sitio, porque hay dos cosas que se alinean con él: los
# corchetes y la línea de sincronización, que va a su misma altura.
MARCO_D, MARCO_G, MARCO_BRAZO = 12, 2, 30
MARCO_Y_CABEZA = MARCO_D + MARCO_G / 2            # 13: el filo de arriba
MARCO_Y_PIE = ALTO - MARCO_D - MARCO_G / 2        # 787: el filo de abajo
MARCO_X_I = MARCO_D + MARCO_BRAZO + 8             # 50: justo tras el corchete
MARCO_X_D = ANCHO - MARCO_D - MARCO_BRAZO - 8     # 430: justo antes del otro

fuente = lambda n, px: ImageFont.truetype(os.path.join(AQUI, n), px)
MICHROMA = lambda px: fuente('Michroma.ttf', px)
CANTATA = lambda px: fuente('CantataOne.ttf', px)


def un_bit(im):
    return im.point(lambda v: 0 if v < 128 else 255).convert('1')


def espaciado(d, f, txt, x, cy, tinta, extra):
    """Texto con el espaciado entre letras abierto, centrado por el ojo en
    `cy`. Michroma en versalitas pequeñas se lee mucho mejor así. Se usa solo
    en las lecturas de máquina: la condición del tiempo y el pie."""
    b = f.getbbox(txt)
    y = cy - (b[1] + b[3]) / 2
    for c in txt:
        d.text((x, y), c, font=f, fill=tinta)
        x += f.getlength(c) + extra
    return x - extra


def ancho_espaciado(f, txt, extra):
    return sum(f.getlength(c) for c in txt) + extra * (len(txt) - 1)


def centrado_v(d, f, txt, x, cy, tinta):
    """Texto con su centro óptico en `cy`. Mezclar Cantata y Michroma en una
    misma línea solo sale derecho si se alinea por el ojo, no por la caja."""
    b = f.getbbox(txt)
    d.text((x, cy - (b[1] + b[3]) / 2), txt, font=f, fill=tinta)


def alto_ojo(f, txt):
    b = f.getbbox(txt)
    return b[3] - b[1]


def marco(d):
    """Corchetes en las cuatro esquinas.

    Es el único adorno de la pantalla y hace dos cosas de verdad: dice dónde
    acaba el área útil —en un panel sin bisel visible eso no es evidente— y le
    da al aparato una cara propia que no cuesta ni un gramo de legibilidad.

    Antes llevaba además dos tics a media altura en los costados. Se han
    quitado: con los corchetes el área ya está dicha, y repetirlo en los lados
    era el adorno de más.
    """
    g, brazo, d0 = MARCO_G, MARCO_BRAZO, MARCO_D
    for (ex, ey) in ((d0, d0), (ANCHO - d0, d0), (d0, ALTO - d0), (ANCHO - d0, ALTO - d0)):
        sx = 1 if ex < ANCHO / 2 else -1
        sy = 1 if ey < ALTO / 2 else -1
        d.rectangle([min(ex, ex + sx * brazo), min(ey, ey + sy * g),
                     max(ex, ex + sx * brazo), max(ey, ey + sy * g)], fill=NEGRO)
        d.rectangle([min(ex, ex + sx * g), min(ey, ey + sy * brazo),
                     max(ex, ex + sx * g), max(ey, ey + sy * brazo)], fill=NEGRO)


def hora_24(t):
    """`3:07` -> `03:07`. Lo que llegue ya con dos cifras se queda igual."""
    h, _, m = t.partition(':')
    return f'{int(h):02d}:{m}'


def barra_estado(d, hora, bateria):
    """Hora y carga EN EL FILO DE ARRIBA del marco, a la altura de los
    corchetes: la hora justo después del corchete izquierdo, la carga justo
    antes del derecho.

    Es la misma idea que la línea de sincronización de abajo, y por eso las
    dos van en el mismo sitio relativo: el marco lleva las LECTURAS DE
    MÁQUINA —lo que el aparato sabe de sí mismo— y el área de dentro lleva el
    CONTENIDO. Un dato que no es del día no debería ocupar sitio en el día.

    La hora y el medidor miden LO MISMO: el cuerpo de la cápsula se calcula a
    partir del alto de los guarismos del reloj, no a ojo. Dos lecturas del
    mismo rango en los dos extremos de la misma línea tienen que pesar igual,
    o una de las dos parece más importante sin serlo.

    La hora va siempre en 24 h y con el cero delante: `03:07`, no `3:07`. En
    un aparato sin am/pm, «3:07» obliga a adivinar, y además baila de ancho
    cada vez que el reloj cruza las diez, que en una barra fija se nota.
    """
    f = MICHROMA(16)
    alto = alto_ojo(f, '0369')
    centrado_v(d, f, hora, MARCO_X_I, MARCO_Y_CABEZA, NEGRO)
    bateria_medidor(d, MARCO_X_D, MARCO_Y_CABEZA, bateria, round(alto), f)


def bateria_medidor(d, x_der, cy, pct, ch, f):
    """Un medidor dibujado, no un «%» escrito.

    Dos razones, las dos medidas: el signo de porcentaje de Michroma es un
    glifo de quebrado que mide 28 px a cuerpo 15 —casi el doble que un
    dígito— y a ese tamaño se lee «⁰/o»; y un medidor dice de un vistazo lo
    que un número obliga a leer. El número se queda al lado, porque «queda
    poca» no es lo mismo que «queda un 11».

    La forma es de cápsula y no de caja: antes era un rectángulo de 46 × 22
    con pared de 2, borne de 5 y las esquinas en ángulo recto. Eso es una
    batería de barra de tareas de los noventa.

    Por debajo del 15 % se invierte el CUERPO y la carga se saca en blanco.
    La versión anterior rellenaba el cuerpo de negro, y un cuerpo negro es
    exactamente lo que se ve con la batería llena: el aviso se confundía con
    lo contrario de lo que avisaba. Invertida de verdad —cápsula maciza y una
    raya blanca dentro— no se parece a ningún otro estado del medidor.
    """
    cw, borne, pared = round(ch * 2.2), 3, 2
    x0 = x_der - borne - 2 - cw
    y = cy - ch / 2
    dentro = cw - 2 * pared - 2
    lleno = max(2, round(dentro * max(0, min(100, pct)) / 100))
    r = ch / 3
    d.rounded_rectangle([x0 + cw + 2, cy - ch / 4, x0 + cw + 2 + borne, cy + ch / 4],
                        radius=1, fill=NEGRO)
    if pct <= 15:
        d.rounded_rectangle([x0, y, x0 + cw, y + ch], radius=r, fill=NEGRO)
        d.rounded_rectangle([x0 + pared, y + pared, x0 + pared + lleno, y + ch - pared],
                            radius=r / 2, fill=BLANCO)
    else:
        d.rounded_rectangle([x0, y, x0 + cw, y + ch], radius=r, outline=NEGRO,
                            width=pared)
        d.rounded_rectangle([x0 + pared, y + pared, x0 + pared + lleno, y + ch - pared],
                            radius=r / 2, fill=NEGRO)
    centrado_v(d, f, str(pct), x0 - 9 - f.getlength(str(pct)), cy, NEGRO)


def fecha(d, cy, texto):
    """La fecha, lo primero que se lee del contenido.

    Va por encima del tiempo: lo que orienta al mirar la pantalla es qué día
    es, y el tiempo es una consulta, no una referencia.
    """
    f = CANTATA(28)
    # El cuerpo lo fija el DÍA MÁS LARGO del año, no el de la maqueta:
    # «miércoles 24 de septiembre» mide 401 px de los 416 de la columna. A 31
    # medía 444 y se salía, y la regla dice que nada se recorta en silencio.
    if f.getlength(texto) > COL_D - COL:
        print(f'  AVISO: la fecha "{texto}" mide {f.getlength(texto):.0f} px '
              f'y caben {COL_D - COL}')
    centrado_v(d, f, texto, COL, cy, NEGRO)


def grado(d, x, y_alto, alto):
    """El símbolo de grado, dibujado y no compuesto.

    El ° de Cantata One a cuerpo 64 es un anillo de 20 px colgado por encima
    del ojo mayúsculo: al lado de dos cifras pesa como una tercera, y arrastra
    la vista arriba y a la derecha, que es justo donde no está el dato.
    Dibujado mide 15, lleva el trazo del resto del aparato y cuelga de la
    altura de mayúsculas, que es donde la vista lo espera.
    """
    r = round(alto * 0.17)
    d.ellipse([x, y_alto, x + 2 * r, y_alto + 2 * r], outline=NEGRO, width=3)
    return x + 2 * r


def _base(d, f, txt, x, base, tinta, extra=0.0):
    """Texto apoyado en la línea base `base`, no centrado por el ojo."""
    b = f.getbbox(txt)
    y = base - b[3]
    if extra:
        for c in txt:
            d.text((x, y), c, font=f, fill=tinta)
            x += f.getlength(c) + extra
    else:
        d.text((x, y), txt, font=f, fill=tinta)


def bloque_tiempo(im, d, cy, icono, grados, condicion, antiguedad):
    """El dato a la izquierda, la etiqueta a la derecha, sobre la misma línea
    base.

    Antes era una ele: icono a la izquierda, temperatura arriba a la derecha y
    condición debajo de la temperatura. Esa forma dejaba un agujero bajo el
    icono, metía un cuarto borde izquierdo y dejaba la mitad derecha de la
    pantalla vacía justo donde hay sitio de sobra.

    Ahora la fila va de borde a borde de la columna: **icono y temperatura
    apoyados en COL, condición y antigüedad apoyadas en COL_D**, las tres
    sobre la línea base de la cifra. Es el reparto de un panel de
    instrumentos: la medida a un lado, de qué es al otro.

    La antigüedad baja a SU PROPIA LÍNEA y pierde el punto medio. `LLUVIA ·
    HACE 6 H` en una sola línea no cabía —`NUBLADO · HACE 12 H` se iba 78 px
    fuera de la columna— y además encadenaba dos datos distintos con un
    separador, que es el recurso que usa todo el mundo cuando no ha decidido
    la jerarquía. Aquí está decidida: la condición es lo que pasa, la
    antigüedad es cuánto hay que fiarse.

    `antiguedad` no es opcional por capricho: el tiempo llega de la Pi al
    sincronizar, así que SIEMPRE es una copia de hace un rato. Si tiene más de
    dos horas hay que decirlo; un aparato que enseña 13° sin matizar está
    afirmando algo que no sabe.
    """
    px = 64
    iconos.pintar_izquierda(im, icono, COL, cy, px, NEGRO)

    x = COL + px + 22
    f = CANTATA(60)
    txt = str(grados)
    b = f.getbbox(txt)
    y = cy - (b[1] + b[3]) / 2
    d.text((x, y), txt, font=f, fill=NEGRO)
    base = y + b[3]
    x_fin = grado(d, x + f.getlength(txt) + 6, y + b[1], b[3] - b[1])

    fc, fa = MICHROMA(14), MICHROMA(12)
    cond = condicion.upper()
    w = ancho_espaciado(fc, cond, 1.6)
    _base(d, fc, cond, COL_D - w, base, NEGRO, 1.6)
    if antiguedad:
        ant = antiguedad.upper()
        wa = ancho_espaciado(fa, ant, 1.6)
        _base(d, fa, ant, COL_D - wa, base + 24, NEGRO, 1.6)
        w = max(w, wa)
    if COL_D - w < x_fin + 24:
        print(f'  AVISO: "{cond}" choca con la temperatura: empieza en '
              f'{COL_D - w:.0f} y la cifra acaba en {x_fin:.0f}')


def regla(d, y):
    """Las dos reglas de la pantalla, a pelo y de borde estructural a borde.

    Van más anchas que la columna de texto a propósito: la columna es dónde
    empieza lo que se lee, y la regla es dónde acaba la banda. Si las dos
    cosas midieran lo mismo, la regla dejaría de separar y pasaría a subrayar.
    """
    d.rectangle([MARGEN, y, ANCHO - MARGEN - 1, y], fill=NEGRO)


def recordatorios(d, y, y_suelo, items):
    """Los PENDIENTES, hasta tres, y cuántos quedan fuera.

    Pendientes y no todos: un recordatorio ya hecho le quita el sitio a uno
    que aún hay que hacer, y esta pantalla se mira de pasada para saber qué
    falta, no para repasar lo cumplido.

    Y dos vacíos distintos, porque son dos cosas distintas: «no había nada
    para hoy» y «lo había y está todo hecho». Resolver las dos con el mismo
    texto sería cómodo y sería mentira.

    Los dos vacíos y el «y N más» iban en versalitas espaciadas; ahora van en
    Cantata de caja baja, como el resto de lo que aquí es lengua. Una pantalla
    con cinco cadenas en versalitas espaciadas no parece un aparato, parece
    una plantilla.
    """
    f = CANTATA(25)
    pendientes = [t for t, hecho in items if not hecho]
    if not pendientes:
        # El vacío va en la COLUMNA y en la LÍNEA DEL PRIMER RECORDATORIO, no
        # centrado en la banda. Centrado a lo ancho metía un tercer borde
        # izquierdo en una pantalla que solo tiene dos; centrado a lo alto se
        # quedaba flotando en mitad de un hueco grande, que es exactamente lo
        # que no se quiere. En la primera línea se lee por lo que es: la lista
        # empieza aquí y hoy no tiene nada.
        fv = CANTATA(22)
        t = 'Todo hecho hoy' if items else 'Nada pendiente hoy'
        centrado_v(d, fv, t, COL, y + 13, NEGRO)
        return
    for k, texto in enumerate(pendientes[:3]):
        cy = y + k * 42 + 13
        # La viñeta se centra en el OJO de la línea, no en su caja: una
        # minúscula de Cantata deja aire arriba, y un círculo centrado en la
        # caja se ve siempre un punto alto.
        r, cx = 6, COL + 6
        d.ellipse([cx - r, cy - r, cx + r, cy + r], outline=NEGRO, width=2)
        centrado_v(d, f, texto, cx + r + 13, cy, NEGRO)
    if len(pendientes) > 3:
        fp = CANTATA(20)
        centrado_v(d, fp, f'y {len(pendientes) - 3} más', cx + r + 13,
                   y + 3 * 42 + 11, NEGRO)


def geometria_rejilla(apps, y_pie=716):
    """La rejilla se mide por las TABLETAS, no por celdas abstractas.

    La primera tableta empieza en COL y la última acaba en COL_D, así que la
    fila de iconos ocupa exactamente la misma columna que la fecha y los
    recordatorios. Antes los iconos iban centrados en celdas de 101 px y la
    fila quedaba metida hacia dentro respecto del texto, sin que nada lo
    pidiera.
    """
    n, tab, alto_nombre = len(apps), 78, 36
    paso = (COL_D - COL - tab) / (n - 1) if n > 1 else 0
    # Anclada por ABAJO y creciendo hacia arriba: el pie no se mueve aunque la
    # rejilla pase a dos filas.
    y = y_pie - alto_nombre - tab
    return tab, paso, y, alto_nombre


def rejilla(im, d, apps, foco):
    """Los iconos SIN caja, y una tableta maciza bajo el que tiene el foco.

    Antes los cuatro iban dentro de cuatro cajas iguales de 2 px y el foco se
    resolvía rellenando la suya. Cuatro cajas idénticas es el kit de tarjetas
    de cualquier panel: todo pesa lo mismo, así que nada manda. Ahora las
    cajas desaparecen y la única mancha de tinta maciza de la pantalla es el
    foco. Una cosa manda y el resto calla, que es lo que pide un aparato que
    se mira de pasada.

    El nombre va UNA vez, el del foco, y en Cantata de caja baja —«Listas», no
    «L I S T A S»—. El boceto dibuja cuadrados pelados; al intentar ponerle
    nombre a cada uno salió un conflicto real y medible: la celda de cuatro
    columnas deja 93 px de hueco y «Recordatorios» no cabe. Las salidas eran
    recortarlo —una etiqueta a medias no dice qué app es— o rebautizar la app
    en esta pantalla, que es justo lo que el §13 prohíbe.
    """
    tab, paso, y, alto_nombre = geometria_rejilla(apps)
    px = 60

    for k, (_, icono) in enumerate(apps):
        x = COL + k * paso
        activo = (k == foco)
        if activo:
            d.rounded_rectangle([x, y, x + tab, y + tab], radius=14, fill=NEGRO)
        iconos.pintar_centrado(im, icono, x + tab / 2, y + tab / 2, px,
                               BLANCO if activo else NEGRO)

    nombre = apps[foco][0] if 0 <= foco < len(apps) else ''
    f = CANTATA(22)
    w = f.getlength(nombre)
    if w > COL_D - COL:
        print(f'  AVISO: "{nombre}" mide {w:.0f} px y caben {COL_D - COL}')
    centrado_v(d, f, nombre, (ANCHO - w) / 2, y + tab + alto_nombre / 2 + 2, NEGRO)


def pie(d, texto):
    """La sincronización, al filo de abajo del marco y en voz baja.

    Va a la MISMA altura que los corchetes de las esquinas de abajo, centrada
    entre los dos. Así deja de ser una línea de texto suelta flotando sobre el
    marco y pasa a ser parte del marco: una placa, como la de un instrumento.
    Es además lo último que importa de la pantalla —está para consultarla, no
    para leerla cada vez—, y el sitio donde está dice eso solo.
    """
    f = MICHROMA(11)
    w = ancho_espaciado(f, texto, 1.5)
    espaciado(d, f, texto, (ANCHO - w) / 2, MARCO_Y_PIE, NEGRO, 1.5)


def inicio(hora='12:20', bateria=100,
           tiempo='nube', grados=13, condicion='Nublado', antiguedad=None,
           dia='viernes 12 de diciembre',
           pendientes=(('Medicamento', False), ('Llamar al taller', False)),
           foco=0, sinc='SINCRONIZADO A LAS 12:30'):
    im = Image.new('L', (ANCHO, ALTO), BLANCO)
    d = ImageDraw.Draw(im)
    _, _, y_rejilla, _ = geometria_rejilla(iconos.APPS)
    marco(d)
    barra_estado(d, hora_24(hora), bateria)
    fecha(d, 100, dia)
    bloque_tiempo(im, d, 180, iconos.TIEMPO[tiempo], grados, condicion, antiguedad)
    # Dos reglas, no una. La de arriba separa «hoy» de «pendiente»; la de
    # abajo cierra la banda de los recordatorios por su pie. Con una sola, el
    # aire que sobra cuando hay pocos recordatorios quedaba suelto en mitad de
    # la pantalla y se leía como descuido; encerrado entre las dos, se lee por
    # lo que es: el sitio reservado para los que hoy no hay.
    regla(d, 252)
    recordatorios(d, 278, y_rejilla - 40, list(pendientes))
    regla(d, y_rejilla - 40)
    rejilla(im, d, iconos.APPS, foco)
    pie(d, sinc)
    return un_bit(im)


def generar():
    salida = lambda n: os.path.join(AQUI, n)
    inicio().save(salida('inicio-aparato.png'))
    inicio(foco=1).save(salida('inicio-foco.png'))
    inicio(hora='3:07', bateria=11, tiempo='lluvia', grados=4,
           condicion='Lluvia', antiguedad='hace 6 h', dia='domingo 14 de diciembre',
           pendientes=(), foco=2,
           sinc='SIN SINCRONIZAR DESDE AYER').save(salida('inicio-degradado.png'))
    inicio(pendientes=(('Medicamento', True), ('Llamar al taller', False),
                       ('Recoger el paquete', False), ('Pagar el recibo', False)),
           tiempo='sol', grados=21, condicion='Despejado',
           foco=3).save(salida('inicio-lleno.png'))
    for n in ('inicio-aparato.png', 'inicio-foco.png', 'inicio-degradado.png',
              'inicio-lleno.png'):
        print('   ', n)


if __name__ == '__main__':
    generar()
