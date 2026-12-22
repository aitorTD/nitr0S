#!/usr/bin/env python3
"""Hace las imágenes de test_tapa.c: la misma portada inventada, de ocho maneras."""
import os, math
from PIL import Image, ImageDraw
os.chdir(os.path.dirname(os.path.abspath(__file__)))
W, H = 1200, 1700
im = Image.new("RGB", (W, H))
px = im.load()
for y in range(H):
    for x in range(W):
        v = int(150 - 90 * y / H + 25 * math.sin(x / 90) * math.cos(y / 130))
        px[x, y] = (min(255, v + 40), v, max(0, v - 20))
d = ImageDraw.Draw(im)
d.ellipse((330, 700, 870, 1240), fill=(245, 235, 210))
d.polygon([(0, 1700), (0, 1400), (420, 1150), (760, 1420), (1200, 1200), (1200, 1700)], fill=(25, 30, 45))
d.rectangle((120, 160, 1080, 420), fill=(250, 250, 250))
d.rectangle((180, 220, 1020, 280), fill=(15, 15, 15)); d.rectangle((180, 310, 760, 360), fill=(15, 15, 15))
im.resize((600, 850)).quantize(64).save("grande.png", optimize=True)
j = dict(quality=70, optimize=True)
im.save("normal.jpg", **j)
im.save("progresivo.jpg", progressive=True, **j)
im.save("sin-submuestreo.jpg", subsampling=0, **j)
im.save("reinicios.jpg", restart_marker_blocks=7, quality=70)
im.convert("L").save("gris.jpg", **j)
im.resize((300, 425)).save("pequeno.jpg", **j)
im.resize((300, 425)).save("pequeno-progresivo.jpg", progressive=True, **j)
