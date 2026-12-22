#!/usr/bin/env python3
"""Hace los .epub inventados de test_epub.c. Van sin comprimir: la descompresión
del aparato vive en la ROM del chip y en el ordenador no está."""
import os, zipfile
os.chdir(os.path.dirname(os.path.abspath(__file__)))
CONT = '<?xml version="1.0"?><container><rootfiles><rootfile full-path="OEBPS/libro.opf" media-type="x"/></rootfiles></container>'
JPG = open("../tapas/pequeno.jpg", "rb").read()
CAP1 = """<?xml version="1.0"?><html><head><title>No sale</title><style>p{color:red}</style><script src="x.js"/></head><body>
<h1>Capítulo uno<br/>El principio</h1>
<p>Dijo <i>nunca</i> más,
 y se&#8239;fue.</p><p>—Extra&shy;ordi\u00adnario&nbsp;—respondió&hellip;</p>
<p>&#160;</p><hr class="x"/><p>Otra <b>escena</b>.</p></body></html>"""
CAP2 = "<html><body><h2>Dos</h2><p>Final &amp; adiós\u200b.</p></body></html>"
def hacer(nom, opf, extra):
    with zipfile.ZipFile(nom, "w", zipfile.ZIP_STORED) as z:
        def pon(n, d): z.writestr(zipfile.ZipInfo(n, (2026, 1, 1, 0, 0, 0)), d)
        pon("mimetype", "application/epub+zip"); pon("META-INF/container.xml", CONT)
        pon("OEBPS/libro.opf", opf)
        for n, d in extra.items(): pon(n, d)
# EPUB 3, con los atributos en renglones distintos y el spine al revés del manifiesto.
hacer("tres.epub", """<package><metadata><dc:title id="t">Un título
  &amp; medio</dc:title><dc:title>Subtítulo</dc:title><dc:creator>Ana Núñez</dc:creator><dc:creator>Otro</dc:creator></metadata><manifest>
<item id="b" href="texto/dos.xhtml"/><item
  id="a"
  href="texto/uno.xhtml"/><item id="im1" href="img/cover-fondo.jpg" media-type="image/jpeg"/>
<item id="im2" href="img/buena.jpg" properties="cover-image"/></manifest><spine><itemref idref="a"/><itemref idref="b"/></spine></package>""",
      {"OEBPS/texto/uno.xhtml": CAP1, "OEBPS/texto/dos.xhtml": CAP2, "OEBPS/img/buena.jpg": JPG, "OEBPS/img/cover-fondo.jpg": b"mala"})
# EPUB 2: <meta name="cover">.
hacer("dos.epub", """<package><metadata><dc:title>Dos</dc:title><meta content="im" name="cover"/></metadata><manifest>
<item id="a" href="a.html"/><item id="im" href="x%20y.jpg"/></manifest><spine><itemref idref="a"/></spine></package>""",
      {"OEBPS/a.html": CAP2, "OEBPS/x y.jpg": JPG})
# No declara nada: la imagen de la primera página, con ../
hacer("nada.epub", """<package><metadata/><manifest>
<item id="a" href="t/a.html"/></manifest><spine><itemref idref="a"/></spine></package>""",
      {"OEBPS/t/a.html": '<html><body><svg><image xlink:href="../i/p.jpg"/></svg></body></html>' , "OEBPS/i/p.jpg": JPG})
