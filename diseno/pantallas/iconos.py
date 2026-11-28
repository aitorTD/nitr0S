"""Iconos del aparato, dibujados en una retícula de 16 × 16.

Dieciséis por dieciséis y pintados a ×4 (64 px en el panel) por una razón que
no es nostalgia: el logo es Geist Pixel, que es matricial, y un icono vectorial
suavizado al lado cantaría. Todo el aparato habla el mismo idioma de puntos.

A 217 PPI, un punto de la retícula mide 0,47 mm y el icono entero 7,5 mm: se
distingue de un vistazo y de lejos, que es como se mira un aparato que llevas
en el bolsillo.

Formato: 16 cadenas de 16 caracteres. `#` es tinta, cualquier otra cosa es
papel. Se escriben así para que se puedan cambiar sin herramientas.
"""

LISTAS = (
    '................',
    '.###...########.',
    '.###...########.',
    '.###...########.',
    '................',
    '.###...########.',
    '.###...########.',
    '.###...########.',
    '................',
    '.###...########.',
    '.###...########.',
    '.###...########.',
    '................',
    '................',
    '................',
    '................',
)

TESTS = (
    '................',
    '....########....',
    '...##########...',
    '..###......###..',
    '..###......###..',
    '...........###..',
    '.........####...',
    '........####....',
    '.......####.....',
    '.......###......',
    '.......###......',
    '................',
    '.......###......',
    '.......###......',
    '................',
    '................',
)

ESTADO = (
    '................',
    '................',
    '................',
    '.############...',
    '.#..........#...',
    '.#.########.#.##',
    '.#.########.#.##',
    '.#.########.#.##',
    '.#.########.#.##',
    '.#..........#...',
    '.############...',
    '................',
    '................',
    '................',
    '................',
    '................',
)

RECORDATORIOS = (
    '................',
    '.......##.......',
    '......####......',
    '.....######.....',
    '.....######.....',
    '....########....',
    '....########....',
    '...##########...',
    '...##########...',
    '..############..',
    '.##############.',
    '.##############.',
    '................',
    '......####......',
    '.......##.......',
    '................',
)

# --- Tiempo ------------------------------------------------------------------

SOL = (
    '................',
    '.......##.......',
    '...#...##...#...',
    '....#..##..#....',
    '.....######.....',
    '....########....',
    '..#.########.#..',
    '###.########.###',
    '..#.########.#..',
    '....########....',
    '.....######.....',
    '....#..##..#....',
    '...#...##...#...',
    '.......##.......',
    '................',
    '................',
)

NUBE = (
    '................',
    '................',
    '................',
    '......######....',
    '....##########..',
    '...############.',
    '..##############',
    '.###############',
    '.###############',
    '.###############',
    '..#############.',
    '...###########..',
    '................',
    '................',
    '................',
    '................',
)

LLUVIA = (
    '................',
    '................',
    '........####....',
    '......########..',
    '.....##########.',
    '...###..########',
    '..#############.',
    '.##############.',
    '..############..',
    '................',
    '...##....##.....',
    '..##....##......',
    '..##....##......',
    '.##....##.......',
    '................',
    '................',
)

# El nombre de cada app y su icono. El nombre es el DE LA APP, el mismo que
# usa la consola: el §13 del brief prohíbe llamar a lo mismo de dos maneras
# según la pantalla. Que «Recordatorios» no quepa en una celda de cuatro
# columnas es un problema de la rejilla, no una invitación a rebautizar la app.
APPS = (
    ('Listas', LISTAS),
    ('Tests', TESTS),
    ('Recordatorios', RECORDATORIOS),
    ('Estado', ESTADO),
)

TIEMPO = {'sol': SOL, 'nube': NUBE, 'lluvia': LLUVIA}


def pintar(d, icono, x, y, escala, tinta):
    """Dibuja la retícula a `escala` píxeles por punto, con la esquina en x, y."""
    for fy, fila in enumerate(icono):
        xi = None
        for fx in range(len(fila) + 1):
            lleno = fx < len(fila) and fila[fx] == '#'
            if lleno and xi is None:
                xi = fx
            elif not lleno and xi is not None:
                # Se pintan tramos enteros, no punto a punto: el resultado es
                # el mismo y los bordes salen sin costuras.
                d.rectangle([x + xi * escala, y + fy * escala,
                             x + fx * escala - 1, y + (fy + 1) * escala - 1], fill=tinta)
                xi = None
