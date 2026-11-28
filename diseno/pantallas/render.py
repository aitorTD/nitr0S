#!/usr/bin/env python3
"""Genera las imágenes de las propuestas de pantalla.

Dibuja con las tipografías DE VERDAD y a la resolución DE VERDAD del panel, y
umbraliza a un bit, que es lo que hace el e-ink. Una propuesta mirada así se
parece a lo que se verá; una maqueta en gris, no.

Antes de ejecutarlo, en esta misma carpeta:

    curl -sL -o GeistPixel.ttf  "$(curl -s -A Mozilla \\
      'https://fonts.googleapis.com/css2?family=Geist+Pixel' \\
      | grep -o 'https://fonts.gstatic.com[^)]*')"

y lo mismo para `Cantata+One` -> CantataOne.ttf y `Michroma` -> Michroma.ttf.
Las tres son OFL. No se versionan: son 960 KB y se bajan en un segundo.
"""
import os
from PIL import Image, ImageDraw, ImageFont

AQUI = os.path.dirname(os.path.abspath(__file__))
ANCHO, ALTO = 480, 800          # el panel real, de firmware/nucleo/panel.h
LOGO_PX = 112                   # medido: 336 px de ancho, el 70 % del panel
LOGO_Y = 0.46                   # centro óptico, no el geométrico
AVISO_PX, AVISO_BASE = 20, 742

fuente = lambda n, px: ImageFont.truetype(os.path.join(AQUI, n), px)
salida = lambda n: os.path.join(AQUI, n)


def un_bit(im):
    """Lo que hace el panel: cada píxel acaba en negro o en blanco."""
    return im.point(lambda v: 0 if v < 128 else 255).convert('1')


def centrado(d, f, txt, ancho, cy, tinta):
    w = f.getlength(txt)
    b = f.getbbox(txt)
    d.text(((ancho - w) / 2, cy - (b[1] + b[3]) / 2), txt, font=f, fill=tinta)
    return w


def arranque(aviso=None, regla=False):
    im = Image.new('L', (ANCHO, ALTO), 0)       # pantalla entera en negro
    d = ImageDraw.Draw(im)
    cy = ALTO * LOGO_Y
    w = centrado(d, fuente('GeistPixel.ttf', LOGO_PX), 'nitr0S', ANCHO, cy, 255)
    if regla:
        d.rectangle([(ANCHO - w) / 2, cy + 58, (ANCHO + w) / 2 - 1, cy + 59], fill=255)
    if aviso:
        f = fuente('Michroma.ttf', AVISO_PX)
        d.text(((ANCHO - f.getlength(aviso)) / 2, AVISO_BASE), aviso, font=f, fill=255)
    return un_bit(im)


def tamanos():
    """Los tres candidatos de logo, uno al lado de otro y a tamaño real."""
    im = Image.new('L', (ANCHO * 3 + 40, 320), 255)
    d = ImageDraw.Draw(im)
    for k, px in enumerate((96, 112, 128)):
        x0 = k * (ANCHO + 20)
        d.rectangle([x0, 30, x0 + ANCHO - 1, 290], fill=0)
        f = fuente('GeistPixel.ttf', px)
        w = f.getlength('nitr0S')
        b = f.getbbox('nitr0S')
        d.text((x0 + (ANCHO - w) / 2, 160 - (b[1] + b[3]) / 2), 'nitr0S', font=f, fill=255)
        d.text((x0 + 6, 6), f'{px} px  ({w:.0f} de ancho)',
               font=ImageFont.load_default(), fill=0)
    return un_bit(im)


def movil(escala=2):
    """La misma pantalla en el móvil, con la tipografía suavizada que sí tiene."""
    W, H = 390 * escala, 844 * escala
    im = Image.new('L', (W, H), 0)
    d = ImageDraw.Draw(im)
    px = round(LOGO_PX * (390 / ANCHO)) * escala   # el mismo peso relativo
    centrado(d, fuente('GeistPixel.ttf', px), 'nitr0S', W, H * LOGO_Y, 255)
    return im


def nombre():
    """`nitr0S` contra `NitrOS`: en Geist Pixel el cero va barrado."""
    im = Image.new('L', (ANCHO, 520), 0)
    d = ImageDraw.Draw(im)
    f, fl = fuente('GeistPixel.ttf', 96), ImageFont.load_default()
    for k, (txt, pie) in enumerate((('nitr0S', 'con cero, como en todo el proyecto'),
                                    ('NitrOS', 'como en el boceto, con O'))):
        y = 60 + k * 230
        centrado(d, f, txt, ANCHO, y + 60, 255)
        d.text(((ANCHO - fl.getlength(pie)) / 2, y + 140), pie, font=fl, fill=255)
    return un_bit(im)


if __name__ == '__main__':
    for nombre_fichero, imagen in (
        ('arranque-aparato.png', arranque()),
        ('arranque-aparato-aviso.png', arranque(aviso='LEYENDO LA TARJETA')),
        ('arranque-aparato-regla.png', arranque(regla=True)),
        ('arranque-tamanos.png', tamanos()),
        ('arranque-movil.png', movil()),
        ('arranque-nombre.png', nombre()),
    ):
        imagen.save(salida(nombre_fichero))
        print(nombre_fichero)
