"""Pantalla 02 — Inicio. Propuesta, sin aplicar.

Se dibuja a 480 × 800 y se umbraliza a un bit, que es lo que hace el e-ink.
"""
import os
import sys

from PIL import Image, ImageDraw, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, AQUI)          # para poder ejecutarlo también con python3 -I
import iconos  # noqa: E402
ANCHO, ALTO = 480, 800
MARGEN = 20
NEGRO, BLANCO = 0, 255

fuente = lambda n, px: ImageFont.truetype(os.path.join(AQUI, n), px)
MICHROMA = lambda px: fuente('Michroma.ttf', px)
CANTATA = lambda px: fuente('CantataOne.ttf', px)


def un_bit(im):
    return im.point(lambda v: 0 if v < 128 else 255).convert('1')


def espaciado(d, f, txt, x, y, tinta, extra):
    """Texto con el espaciado entre letras abierto. Michroma en versalitas
    pequeñas se lee mucho mejor así, y es el recurso que da el aire de panel
    de instrumentos sin añadir ni un adorno."""
    for c in txt:
        d.text((x, y), c, font=f, fill=tinta)
        x += f.getlength(c) + extra
    return x - extra


def ancho_espaciado(f, txt, extra):
    return sum(f.getlength(c) for c in txt) + extra * (len(txt) - 1)


def marco(d, y_tic):
    """Corchetes en las cuatro esquinas y dos tics a media altura.

    Es el único adorno de la pantalla y hace dos cosas de verdad: dice dónde
    acaba el área útil —en un panel sin bisel visible eso no es evidente— y le
    da al aparato una cara propia que no cuesta ni un gramo de legibilidad.
    """
    g, brazo, d0 = 3, 34, 12
    for (ex, ey) in ((d0, d0), (ANCHO - d0, d0), (d0, ALTO - d0), (ANCHO - d0, ALTO - d0)):
        sx = 1 if ex < ANCHO / 2 else -1
        sy = 1 if ey < ALTO / 2 else -1
        d.rectangle([min(ex, ex + sx * brazo), min(ey, ey + sy * g),
                     max(ex, ex + sx * brazo), max(ey, ey + sy * g)], fill=NEGRO)
        d.rectangle([min(ex, ex + sx * g), min(ey, ey + sy * brazo),
                     max(ex, ex + sx * g), max(ey, ey + sy * brazo)], fill=NEGRO)
    # Los tics de los lados se alinean con el centro del bloque de apps, no
    # con la mitad de la pantalla: así enmarcan algo en vez de caer donde sea,
    # y dejan de chocar con el final de la lista de recordatorios.
    for x in (d0, ANCHO - d0 - g + 1):
        d.rectangle([x, y_tic - 24, x + g - 1, y_tic + 24], fill=NEGRO)


def barra_estado(d, hora, bateria, reloj_dudoso):
    """La hora, grande y a la izquierda; la batería, discreta y a la derecha.

    Cuando el reloj no es de fiar NO se esconde la hora: se marca. Esconderla
    sería peor —el aparato sabe algo y no lo dice— y ponerla como si tal cosa
    sería mentir. El asterisco y su leyenda son la forma más barata de decir
    la verdad en un sitio donde no cabe una frase.
    """
    f = MICHROMA(30)
    d.text((MARGEN + 6, 44), hora, font=f, fill=NEGRO)
    if reloj_dudoso:
        x = MARGEN + 6 + f.getlength(hora) + 6
        d.text((x, 40), '*', font=MICHROMA(22), fill=NEGRO)
        fp = MICHROMA(13)
        espaciado(d, fp, 'SIN AJUSTAR', MARGEN + 8, 82, NEGRO, 1.6)
    bateria_medidor(d, ANCHO - MARGEN - 6, 52, bateria)


def bateria_medidor(d, x_der, y, pct):
    """Un medidor dibujado, no un «%» escrito.

    Dos razones, las dos medidas: el signo de porcentaje de Michroma es un
    glifo de quebrado que mide 28 px a cuerpo 15 —casi el doble que un
    dígito— y a ese tamaño se lee «⁰/o»; y un medidor dice de un vistazo lo
    que un número obliga a leer. El número se queda al lado, porque el boceto
    lo pide y porque «queda poca» no es lo mismo que «queda un 11».

    Por debajo del 15 % el cuerpo se invierte. Una batería baja que se ve
    igual que una llena es un aviso que no avisa.
    """
    cw, ch, borne = 46, 22, 5
    x0 = x_der - cw
    bajo = pct <= 15
    d.rectangle([x0, y, x0 + cw, y + ch], outline=NEGRO, width=2)
    d.rectangle([x0 + cw + 2, y + 7, x0 + cw + 2 + borne, y + ch - 7], fill=NEGRO)
    dentro = cw - 8
    lleno = max(2, round(dentro * max(0, min(100, pct)) / 100))
    if bajo:
        d.rectangle([x0 + 2, y + 2, x0 + cw - 2, y + ch - 2], fill=NEGRO)
    else:
        d.rectangle([x0 + 4, y + 4, x0 + 4 + lleno, y + ch - 4], fill=NEGRO)
    f = MICHROMA(16)
    t = str(pct)
    d.text((x0 - 10 - f.getlength(t), y + 1), t, font=f, fill=NEGRO)


def bloque_tiempo(d, y, icono, grados, condicion, antiguedad):
    """Icono, temperatura y condición.

    La temperatura va en Cantata One porque es el dato, y un número grande con
    gracias se lee de lejos mejor que uno geométrico. La condición va en
    Michroma espaciada, que es el papel que le toca: etiqueta, no dato.

    `antiguedad` no es opcional por capricho: el tiempo llega de la Pi al
    sincronizar, así que SIEMPRE es una copia de hace un rato. Si tiene más de
    dos horas hay que decirlo; un aparato que enseña 13° sin matizar está
    afirmando algo que no sabe.
    """
    iconos.pintar(d, icono, MARGEN + 4, y, 4, NEGRO)
    x = MARGEN + 4 + 64 + 22
    ft = CANTATA(62)
    d.text((x, y - 16), f'{grados}°', font=ft, fill=NEGRO)
    fc = MICHROMA(17)
    etiqueta = condicion if not antiguedad else f'{condicion} · {antiguedad}'
    espaciado(d, fc, etiqueta.upper(), x + 3, y + 54, NEGRO, 1.8)


def fecha(d, y, texto):
    d.text((MARGEN + 6, y), texto, font=CANTATA(27), fill=NEGRO)


def regla(d, y):
    d.rectangle([MARGEN, y, ANCHO - MARGEN - 1, y], fill=NEGRO)


def recordatorios(d, y, items):
    """Los PENDIENTES, hasta tres, y cuántos quedan fuera.

    Pendientes y no todos: un recordatorio ya hecho le quita el sitio a uno
    que aún hay que hacer, y esta pantalla se mira de pasada para saber qué
    falta, no para repasar lo cumplido.

    Y dos vacíos distintos, porque son dos cosas distintas: «no había nada
    para hoy» y «lo había y está todo hecho». Resolver las dos con el mismo
    texto sería cómodo y sería mentira.
    """
    f = CANTATA(25)
    pendientes = [t for t, hecho in items if not hecho]
    if not pendientes:
        fv = MICHROMA(15)
        t = 'TODO HECHO HOY' if items else 'NADA PENDIENTE HOY'
        espaciado(d, fv, t, (ANCHO - ancho_espaciado(fv, t, 2)) / 2, y + 6, NEGRO, 2)
        return
    for k, texto in enumerate(pendientes[:3]):
        cy = y + k * 42
        r, cx = 7, MARGEN + 12
        d.ellipse([cx - r, cy + 9 - r, cx + r, cy + 9 + r], outline=NEGRO, width=2)
        d.text((cx + r + 12, cy - 4), texto, font=f, fill=NEGRO)
    if len(pendientes) > 3:
        fp = MICHROMA(14)
        t = f'Y {len(pendientes) - 3} MÁS'
        espaciado(d, fp, t, MARGEN + 31, y + 3 * 42 - 2, NEGRO, 2)


def geometria_rejilla(apps, y_tope=392, y_suelo=716):
    cols, hueco = 4, 12
    celda = (ANCHO - 2 * MARGEN - (cols - 1) * hueco) // cols
    filas = (len(apps) + cols - 1) // cols
    alto = filas * celda + (filas - 1) * hueco + 34
    # El bloque se centra en el espacio libre, no se pega abajo: pegado dejaba
    # un agujero en mitad de la pantalla y la partía en dos. Centrado, el aire
    # queda repartido y se lee como silencio, no como falta.
    y = y_tope + max(0, (y_suelo - y_tope - alto)) // 2
    return cols, hueco, celda, filas, y, alto


def rejilla(d, apps, foco):
    """Cuatro columnas de iconos, SIN nombre en cada celda, y debajo el nombre
    completo del que tiene el foco.

    El boceto dibuja cuadrados pelados, y al intentar ponerle nombre a cada uno
    salió un conflicto real: la celda de cuatro columnas deja 93 px de hueco y
    «RECORDATORIOS» mide 167 px al cuerpo más pequeño que todavía se lee. Las
    salidas eran recortarlo —una etiqueta a medias no dice qué app es— o
    rebautizar la app en esta pantalla, que es justo lo que el §13 prohíbe:
    llamar a lo mismo de dos maneras según dónde se mire.

    Así que el nombre se saca de la celda y se pone UNA vez, el del foco, a
    cuerpo legible. La rejilla queda como la dibujaste, no hay recortes, no hay
    dos vocabularios, y encima se gana lo que una cuadrícula de iconos nunca
    da sola: saber con certeza qué es el que estás mirando.

    El bloque se alinea por ABAJO, así que crecer de una fila a dos no mueve
    el pie ni descoloca la pantalla.
    """
    cols, hueco, celda, filas, y, _ = geometria_rejilla(apps)
    util = ANCHO - 2 * MARGEN
    f = MICHROMA(18)

    for k, (nombre, icono) in enumerate(apps):
        cx = MARGEN + (k % cols) * (celda + hueco)
        cy = y + (k // cols) * (celda + hueco)
        activo = (k == foco)
        caja = [cx, cy, cx + celda - 1, cy + celda - 1]
        if activo:
            d.rectangle(caja, fill=NEGRO)
        else:
            d.rectangle(caja, outline=NEGRO, width=2)
        iconos.pintar(d, icono, cx + (celda - 64) // 2, cy + (celda - 64) // 2,
                      4, BLANCO if activo else NEGRO)

    nombre = apps[foco][0].upper() if 0 <= foco < len(apps) else ''
    w = ancho_espaciado(f, nombre, 2)
    if w > util:
        print(f'  AVISO: "{nombre}" mide {w:.0f} px y caben {util}')
    espaciado(d, f, nombre, (ANCHO - w) / 2,
              y + filas * celda + (filas - 1) * hueco + 8, NEGRO, 2)


def pie(d, texto):
    f = MICHROMA(15)
    w = ancho_espaciado(f, texto, 2)
    espaciado(d, f, texto, (ANCHO - w) / 2, 742, NEGRO, 2)


def inicio(hora='12:20', bateria=100, reloj_dudoso=False,
           tiempo='nube', grados=13, condicion='Nublado', antiguedad=None,
           dia='viernes 12 de diciembre',
           pendientes=(('Medicamento', False), ('Llamar al taller', False)),
           foco=0, sinc='SINCRONIZADO A LAS 12:30'):
    im = Image.new('L', (ANCHO, ALTO), BLANCO)
    d = ImageDraw.Draw(im)
    _, _, celda_g, filas_g, y_g, alto_g = geometria_rejilla(iconos.APPS)
    marco(d, y_g + (alto_g - 34) // 2)
    barra_estado(d, hora, bateria, reloj_dudoso)
    bloque_tiempo(d, 112, iconos.TIEMPO[tiempo], grados, condicion, antiguedad)
    fecha(d, 212, dia)
    regla(d, 262)
    recordatorios(d, 284, list(pendientes))
    rejilla(d, iconos.APPS, foco)
    pie(d, sinc)
    return un_bit(im)


def generar():
    salida = lambda n: os.path.join(AQUI, n)
    inicio().save(salida('inicio-aparato.png'))
    inicio(foco=1).save(salida('inicio-foco.png'))
    inicio(hora='3:07', bateria=11, reloj_dudoso=True, tiempo='lluvia', grados=4,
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
