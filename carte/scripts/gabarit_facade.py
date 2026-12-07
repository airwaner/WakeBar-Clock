#!/usr/bin/env python3
"""
Gabarit 2D de la facade, a l'echelle 1, pour la CAO du boitier (Fusion 360).

Produit deux fichiers dans meca/ :
  - gabarit-facade.dxf : a inserer dans une esquisse Fusion 360 (unite : mm)
  - gabarit-facade.svg : meme dessin, pour le regarder ou l'ouvrir dans Inkscape

Repere : celui du dossier (les fichiers du boîtier (boitier/)), origine au coin INFERIEUR
GAUCHE de la carte, Y vers le HAUT, carte vue de FACE (cote LED).

Sources des cotes : docs/technique/implantation.md et les fichiers du boîtier (boitier/)
(memes valeurs que scripts/place_leds.py).

Ce script ne lit ni n'ecrit rien dans le projet KiCad. Python 3 standard,
aucune dependance.

    python scripts/gabarit_facade.py

CALQUES
-------
  CARTE          contour 152 x 64                              (cote reelle)
  TROUS          4 percages 2,7 mm + zone sans cuivre 5 mm     (cote reelle)
  LED_CORPS      corps des LED : 5050 = 5 x 5, 2020 = 2 x 2    (cote reelle)
  LED_CENTRES    croix au centre de chaque LED                 (cote reelle)
  AXES           axe de chaque segment (12 mm ou 10 mm, pointe a pointe),
                 axe de la frise                               (cote reelle)
  CAPTEUR        emprise de U8 et sa lentille 2,2 x 1,4        (cote reelle)
  ARRIERE        composants de la face arriere, vus par transparence
  PROPOSITION    fenetres lumineuses PROPOSEES : ce n'est qu'un point de
                 depart, les largeurs ci-dessous sont libres (CAO du boîtier)
  TEXTE          reperes
"""

import os

# ----------------------------------------------------------------------
# COTES REELLES (ne pas modifier : elles viennent du PCB)
# ----------------------------------------------------------------------
CARTE_L, CARTE_H = 152.0, 64.0
TROUS = [(4.0, 4.0), (148.0, 4.0), (4.0, 60.0), (148.0, 60.0)]
D_PERCAGE, D_SANS_CUIVRE = 2.7, 5.0

DIGIT_X = [41.0, 62.0, 90.0, 111.0]
DIGIT_CY = 36.0
# segment : (dX, dY, 'h' ou 'v', longueur pointe a pointe)
SEGMENTS = {
    'A': (0.0, +11.5, 'h', 12.0),
    'B': (+6.5, +5.75, 'v', 10.0),
    'C': (+6.5, -5.75, 'v', 10.0),
    'D': (0.0, -11.5, 'h', 12.0),
    'E': (-6.5, -5.75, 'v', 10.0),
    'F': (-6.5, +5.75, 'v', 10.0),
    'G': (0.0, 0.0, 'h', 12.0),
}
DEUX_POINTS = [(76.0, 41.0), (76.0, 31.0)]

FRISE_X0, FRISE_PAS, FRISE_Y, FRISE_NB = 9.7, 3.4, 7.0, 40

JOURS_Y = 58.0
JOURS = [(31.0, 'L'), (46.0, 'M'), (61.0, 'M'), (76.0, 'J'),
         (91.0, 'V'), (106.0, 'S'), (121.0, 'D')]

U8_EMPRISE = (133.6, 57.4, 140.4, 60.4)      # x0, y0, x1, y1
U8_LENTILLE = (137.0, 59.7, 2.2, 1.4)        # cx, cy, largeur, hauteur

ESP32 = (0.0, 26.4, 16.6, 39.6)              # face arriere
J1 = (125.0, 20.0)                           # centre USB-C, face arriere
BT1 = (31.2, 52.5)                           # centre support de pile, arriere

# ----------------------------------------------------------------------
# PROPOSITION DE FENETRES (libre : a ajuster dans Fusion ou ici)
# ----------------------------------------------------------------------
LARG_SEGMENT = 4.0        # largeur d'un segment hexagonal
D_DEUX_POINTS = 4.0       # diametre de chaque point
FRISE_HAUT = 4.0          # hauteur du bandeau de frise
JOUR_L, JOUR_H = 10.0, 10.0   # fenetre d'une lettre de jour
D_FENETRE_CAPTEUR = 4.0   # fenetre du capteur de lumiere

# ----------------------------------------------------------------------
# Modele : liste de primitives (calque, type, donnees)
# ----------------------------------------------------------------------
prims = []


def ligne(calque, x1, y1, x2, y2):
    prims.append((calque, 'L', (x1, y1, x2, y2)))


def cercle(calque, cx, cy, d):
    prims.append((calque, 'C', (cx, cy, d / 2.0)))


def polygone(calque, pts):
    prims.append((calque, 'P', pts))


def rect(calque, x0, y0, x1, y1):
    polygone(calque, [(x0, y0), (x1, y0), (x1, y1), (x0, y1)])


def rect_c(calque, cx, cy, l, h):
    rect(calque, cx - l / 2.0, cy - h / 2.0, cx + l / 2.0, cy + h / 2.0)


def croix(calque, cx, cy, r=0.6):
    ligne(calque, cx - r, cy, cx + r, cy)
    ligne(calque, cx, cy - r, cx, cy + r)


def texte(x, y, h, s):
    prims.append(('TEXTE', 'T', (x, y, h, s)))


def hexagone(calque, cx, cy, sens, longueur, largeur):
    """Segment a pointes a 45 degres, longueur mesuree pointe a pointe."""
    a, b = longueur / 2.0, largeur / 2.0
    pts = [(-a, 0), (-a + b, b), (a - b, b), (a, 0), (a - b, -b), (-a + b, -b)]
    if sens == 'v':
        pts = [(y, x) for x, y in pts]
    polygone(calque, [(cx + x, cy + y) for x, y in pts])


def led(cx, cy, cote):
    rect_c('LED_CORPS', cx, cy, cote, cote)
    croix('LED_CENTRES', cx, cy)


# --- carte et trous ---------------------------------------------------
rect('CARTE', 0, 0, CARTE_L, CARTE_H)
for x, y in TROUS:
    cercle('TROUS', x, y, D_PERCAGE)
    cercle('TROUS', x, y, D_SANS_CUIVRE)
    croix('TROUS', x, y, 1.0)

# --- digits -----------------------------------------------------------
for cx in DIGIT_X:
    for nom in 'ABCDEFG':
        dx, dy, sens, lg = SEGMENTS[nom]
        x, y = cx + dx, DIGIT_CY + dy
        led(x, y, 5.0)
        if sens == 'h':
            ligne('AXES', x - lg / 2, y, x + lg / 2, y)
        else:
            ligne('AXES', x, y - lg / 2, x, y + lg / 2)
        hexagone('PROPOSITION', x, y, sens, lg, LARG_SEGMENT)
for x, y in DEUX_POINTS:
    led(x, y, 5.0)
    cercle('PROPOSITION', x, y, D_DEUX_POINTS)

# --- frise ------------------------------------------------------------
frise_x1 = FRISE_X0 + (FRISE_NB - 1) * FRISE_PAS
for i in range(FRISE_NB):
    led(FRISE_X0 + i * FRISE_PAS, FRISE_Y, 2.0)
ligne('AXES', FRISE_X0, FRISE_Y, frise_x1, FRISE_Y)
# une cellule de 3,4 mm par LED : le bandeau deborde d'un demi-pas a chaque bout
rect('PROPOSITION', FRISE_X0 - FRISE_PAS / 2, FRISE_Y - FRISE_HAUT / 2,
     frise_x1 + FRISE_PAS / 2, FRISE_Y + FRISE_HAUT / 2)

# --- jours ------------------------------------------------------------
for x, lettre in JOURS:
    led(x, JOURS_Y, 5.0)
    rect_c('PROPOSITION', x, JOURS_Y, JOUR_L, JOUR_H)
    texte(x - 0.7, JOURS_Y - 4.6, 1.4, lettre)

# --- capteur de lumiere ----------------------------------------------
rect('CAPTEUR', *U8_EMPRISE)
rect_c('CAPTEUR', *U8_LENTILLE)
croix('CAPTEUR', U8_LENTILLE[0], U8_LENTILLE[1], 1.2)
cercle('PROPOSITION', U8_LENTILLE[0], U8_LENTILLE[1], D_FENETRE_CAPTEUR)
texte(129.5, 55.2, 1.2, 'U8 lentille 137,0 / 59,7')

# --- face arriere, par transparence ----------------------------------
rect('ARRIERE', *ESP32)
texte(1.0, 32.4, 1.2, 'ESP32 (arriere)')
croix('ARRIERE', J1[0], J1[1], 2.5)
texte(J1[0] + 3.0, J1[1] - 0.6, 1.2, 'J1 USB-C (arriere)')
croix('ARRIERE', BT1[0], BT1[1], 2.5)
texte(BT1[0] - 12.0, BT1[1] - 4.3, 1.2, 'BT1 pile (arriere)')

# --- reperes ----------------------------------------------------------
texte(0.0, -3.0, 1.6, 'Carte 152 x 64 mm, vue de face, origine en bas a gauche, echelle 1')
texte(0.0, -5.5, 1.2, 'Calque PROPOSITION = fenetres indicatives, le reste = cotes du PCB')

# ----------------------------------------------------------------------
# Controle : paroi la plus mince entre deux fenetres proposees d'un digit
# ----------------------------------------------------------------------
def paroi_min_digit():
    # les faces a 45 degres se font face entre un segment horizontal et un
    # vertical voisins : distance = (|dx| + |dy|) / racine(2) entre pointes
    ax = SEGMENTS['A'][3] / 2.0                       # pointe droite de A
    bx, by = SEGMENTS['B'][0], SEGMENTS['B'][1] + SEGMENTS['B'][3] / 2.0
    return (abs(bx - ax) + abs(SEGMENTS['A'][1] - by)) / 2 ** 0.5


# ----------------------------------------------------------------------
# Sortie DXF (R12 ASCII, lisible partout)
# ----------------------------------------------------------------------
CALQUES = [('CARTE', 7), ('TROUS', 1), ('LED_CORPS', 3), ('LED_CENTRES', 2),
           ('AXES', 4), ('CAPTEUR', 5), ('ARRIERE', 8), ('PROPOSITION', 6),
           ('TEXTE', 9)]


def ecrire_dxf(chemin):
    o = []

    def g(code, val):
        o.append('%d\n%s\n' % (code, val))

    def f(v):
        return ('%.4f' % v).rstrip('0').rstrip('.')

    g(0, 'SECTION'); g(2, 'HEADER')
    g(9, '$ACADVER'); g(1, 'AC1009')
    g(9, '$INSUNITS'); g(70, 4)                 # 4 = millimetres
    g(0, 'ENDSEC')
    g(0, 'SECTION'); g(2, 'TABLES')
    g(0, 'TABLE'); g(2, 'LAYER'); g(70, len(CALQUES))
    for nom, couleur in CALQUES:
        g(0, 'LAYER'); g(2, nom); g(70, 0); g(62, couleur); g(6, 'CONTINUOUS')
    g(0, 'ENDTAB'); g(0, 'ENDSEC')
    g(0, 'SECTION'); g(2, 'ENTITIES')
    for calque, typ, d in prims:
        if typ == 'L':
            g(0, 'LINE'); g(8, calque)
            g(10, f(d[0])); g(20, f(d[1])); g(11, f(d[2])); g(21, f(d[3]))
        elif typ == 'C':
            g(0, 'CIRCLE'); g(8, calque)
            g(10, f(d[0])); g(20, f(d[1])); g(40, f(d[2]))
        elif typ == 'P':
            g(0, 'POLYLINE'); g(8, calque); g(66, 1); g(70, 1)
            for x, y in d:
                g(0, 'VERTEX'); g(8, calque); g(10, f(x)); g(20, f(y))
            g(0, 'SEQEND'); g(8, calque)
        elif typ == 'T':
            g(0, 'TEXT'); g(8, calque)
            g(10, f(d[0])); g(20, f(d[1])); g(40, f(d[2])); g(1, d[3])
    g(0, 'ENDSEC'); g(0, 'EOF')
    with open(chemin, 'w', encoding='ascii', newline='\r\n') as fic:
        fic.write(''.join(o))


# ----------------------------------------------------------------------
# Sortie SVG (1 unite = 1 mm, Y retourne)
# ----------------------------------------------------------------------
COULEURS = {'CARTE': '#111111', 'TROUS': '#d00000', 'LED_CORPS': '#1a9a1a',
            'LED_CENTRES': '#b08a00', 'AXES': '#0090b0', 'CAPTEUR': '#1040d0',
            'ARRIERE': '#909090', 'PROPOSITION': '#c000c0', 'TEXTE': '#555555'}
MARGE_SVG = 8.0


def ecrire_svg(chemin):
    l, h = CARTE_L + 2 * MARGE_SVG, CARTE_H + 2 * MARGE_SVG

    def X(x):
        return '%.3f' % (x + MARGE_SVG)

    def Y(y):
        return '%.3f' % (CARTE_H - y + MARGE_SVG)

    o = ['<?xml version="1.0" encoding="UTF-8"?>\n',
         '<svg xmlns="http://www.w3.org/2000/svg" width="%gmm" height="%gmm" '
         'viewBox="0 0 %g %g">\n' % (l, h, l, h),
         '<rect width="100%" height="100%" fill="#ffffff"/>\n']
    for nom, _ in CALQUES:
        o.append('<g id="%s" fill="none" stroke="%s" stroke-width="0.12">\n'
                 % (nom, COULEURS[nom]))
        for calque, typ, d in prims:
            if calque != nom:
                continue
            if typ == 'L':
                o.append('<line x1="%s" y1="%s" x2="%s" y2="%s"/>\n'
                         % (X(d[0]), Y(d[1]), X(d[2]), Y(d[3])))
            elif typ == 'C':
                o.append('<circle cx="%s" cy="%s" r="%.3f"/>\n'
                         % (X(d[0]), Y(d[1]), d[2]))
            elif typ == 'P':
                o.append('<polygon points="%s"/>\n'
                         % ' '.join('%s,%s' % (X(x), Y(y)) for x, y in d))
            elif typ == 'T':
                o.append('<text x="%s" y="%s" font-family="sans-serif" '
                         'font-size="%.2f" fill="%s" stroke="none">%s</text>\n'
                         % (X(d[0]), Y(d[1]), d[2] * 1.3, COULEURS[nom], d[3]))
        o.append('</g>\n')
    o.append('</svg>\n')
    with open(chemin, 'w', encoding='utf-8') as fic:
        fic.write(''.join(o))


if __name__ == '__main__':
    racine = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    meca = os.path.join(racine, 'meca')
    if not os.path.isdir(meca):
        os.makedirs(meca)
    ecrire_dxf(os.path.join(meca, 'gabarit-facade.dxf'))
    ecrire_svg(os.path.join(meca, 'gabarit-facade.svg'))
    nb_led = sum(1 for c, t, _ in prims if c == 'LED_CORPS')
    print('%d primitives, %d LED' % (len(prims), nb_led))
    print('paroi entre segments voisins (faces a 45 deg) : %.2f mm'
          % paroi_min_digit())
    print('bandeau de frise propose : X %.1f -> %.1f'
          % (FRISE_X0 - FRISE_PAS / 2, frise_x1 + FRISE_PAS / 2))
    print('ecrit : meca/gabarit-facade.dxf et meca/gabarit-facade.svg')
