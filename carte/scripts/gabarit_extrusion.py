#!/usr/bin/env python3
"""
Gabarit EPURE de la facade : uniquement les contours a extruder dans Fusion 360.

Produit dans meca/ :
  - gabarit-facade-extrusion.dxf : contours fermes seulement
  - gabarit-facade-extrusion.svg : apercu (noir = matiere, blanc = lumiere)

Le gabarit complet (LED, axes, reperes, face arriere) reste produit par
scripts/gabarit_facade.py dans meca/gabarit-facade.dxf : ce script-ci n'y
touche pas. Il lui emprunte seulement les cotes du PCB.

Contenu, et rien d'autre :
  calque CARTE     contour 152 x 64                                    (1 contour)
  calque TROUS     4 percages de 2,7 mm                                (4 cercles)
  calque FENETRES  28 segments hexagonaux, 2 points, bandeau de frise,
                   7 lettres de jour decoupees, fenetre du capteur

Tout est ferme, sans doublon, sans texte ni croix. Repere du dossier :
origine au coin INFERIEUR GAUCHE de la carte, Y vers le haut, vue de face,
unite : mm. Aucune rotation.

    python scripts/gabarit_extrusion.py
"""

import math
import os

import gabarit_facade as g      # cotes du PCB (n'ecrit rien a l'import)

# ----------------------------------------------------------------------
# PARAMETRES LIBRES (CAO du boîtier) - a ajuster ici puis relancer
# ----------------------------------------------------------------------
LARG_SEGMENT = 4.0          # largeur d'un segment hexagonal
COTE_DEUX_POINTS = 5.0      # cote de chaque point carre du deux-points
FRISE_HAUT = 4.0            # hauteur du bandeau de frise
HAUT_LETTRE = 7.0           # hauteur des lettres de jour
TRAIT_LETTRE = 1.4          # epaisseur de trait des lettres
CAPTEUR_L, CAPTEUR_H = 4.0, 2.6   # fenetre du capteur, centree sur la lentille

# ----------------------------------------------------------------------
# Modele : contours fermes = liste de sommets (x, y, bulge) ; cercles
# bulge = tan(angle/4) de l'arc qui va du sommet au suivant (0 = droite)
# ----------------------------------------------------------------------
contours = []    # (calque, [(x, y, bulge), ...], groupe)
cercles = []     # (calque, cx, cy, rayon)
_groupe = [0]    # les contours d'un meme groupe forment une seule fenetre


def contour(calque, sommets, meme_groupe=False):
    if not meme_groupe:
        _groupe[0] += 1
    contours.append((calque, [(s[0], s[1], s[2] if len(s) > 2 else 0.0)
                              for s in sommets], _groupe[0]))


def rect_c(calque, cx, cy, l, h):
    contour(calque, [(cx - l / 2, cy - h / 2), (cx + l / 2, cy - h / 2),
                     (cx + l / 2, cy + h / 2), (cx - l / 2, cy + h / 2)])


def hexagone(cx, cy, sens, longueur, largeur):
    a, b = longueur / 2.0, largeur / 2.0
    pts = [(-a, 0), (-a + b, b), (a - b, b), (a, 0), (a - b, -b), (-a + b, -b)]
    if sens == 'v':
        pts = [(y, x) for x, y in pts]
    contour('FENETRES', [(cx + x, cy + y) for x, y in pts])


def arc(cx, cy, r, a0, a1):
    """Sommets d'un arc de a0 a a1 (degres, sens du signe de a1 - a0),
    decoupe en morceaux de 120 degres au plus. Le point final n'est PAS
    emis : c'est le sommet suivant du contour qui le fournit."""
    n = int(math.ceil(abs(a1 - a0) / 120.0))
    pas = (a1 - a0) / n
    bulge = math.tan(math.radians(pas) / 4.0)
    return [(cx + r * math.cos(math.radians(a0 + i * pas)),
             cy + r * math.sin(math.radians(a0 + i * pas)), bulge)
            for i in range(n)]


def point(cx, cy, r, a):
    return (cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a)), 0.0)


# ----------------------------------------------------------------------
# Lettres : contours traces dans une boite (0..l) x (0..H), puis centres
# ----------------------------------------------------------------------
def lettre(nom, H, t):
    """Retourne (largeur, [contours]) ; le 1er contour est l'exterieur."""
    if nom == 'L':
        l = 0.60 * H
        return l, [[(0, 0), (l, 0), (l, t), (t, t), (t, H), (0, H)]]
    if nom == 'M':
        l = 1.00 * H
        a = 1.15 * t                 # largeur du meplat en haut de chaque jambe
        m = 0.50 * H                 # hauteur de la pointe superieure du V central
        dx, dy = l / 2 - a, H - m
        k = 0.9 * t * math.hypot(dx, dy) / dx    # decalage vertical du bord inferieur
        yi = (m - k) + (l / 2 - t) * dy / dx     # ou il rejoint l'interieur de la jambe
        return l, [[(0, 0), (t, 0), (t, yi), (l / 2, m - k), (l - t, yi), (l - t, 0),
                    (l, 0), (l, H), (l - a, H), (l / 2, m), (a, H), (0, H)]]
    if nom == 'V':
        l = 0.90 * H
        tw = 1.2 * t                 # largeur horizontale de chaque branche
        b = 0.5 * t                  # demi-largeur du pied
        yb = H - (l / 2 - tw) * H / (l / 2 - b)
        return l, [[(l / 2 - b, 0), (l / 2 + b, 0), (l, H), (l - tw, H),
                    (l / 2, yb), (tw, H), (0, H)]]
    if nom == 'J':
        l = 0.55 * H
        r = l / 2
        return l, [arc(r, r, r, 0, -180) + [(0, r, 0.0)]
                   + arc(r, r, r - t, 180, 360)
                   + [(l - t, r, 0.0), (l - t, H, 0.0), (l, H, 0.0)]]
    if nom == 'D':
        l = 0.80 * H
        r = H / 2
        ext = [(0, 0, 0.0)] + arc(l - r, r, r, -90, 90) + [(l - r, H, 0.0), (0, H, 0.0)]
        ile = ([(t, t, 0.0)] + arc(l - r, r, r - t, -90, 90)
               + [(l - r, H - t, 0.0), (t, H - t, 0.0)])
        return l, [ext, ile]
    if nom == 'S':
        rc = (H - t) / 4.0           # rayon de la fibre moyenne des deux boucles
        ro, ri = rc + t / 2, rc - t / 2
        l = 2 * ro
        cx, yh, yb = l / 2, H - ro, ro          # centres : boucle haute, boucle basse
        return l, [arc(cx, yh, ro, 30, 270) + arc(cx, yb, ri, 90, -150)
                   + [point(cx, yb, ri, -150)]
                   + arc(cx, yb, ro, -150, 90) + arc(cx, yh, ri, 270, 30)
                   + [point(cx, yh, ri, 30)]]
    raise ValueError(nom)


# ----------------------------------------------------------------------
# Construction
# ----------------------------------------------------------------------
contour('CARTE', [(0, 0), (g.CARTE_L, 0), (g.CARTE_L, g.CARTE_H), (0, g.CARTE_H)])
for x, y in g.TROUS:
    cercles.append(('TROUS', x, y, g.D_PERCAGE / 2.0))

for cx in g.DIGIT_X:
    for nom in 'ABCDEFG':
        dx, dy, sens, lg = g.SEGMENTS[nom]
        hexagone(cx + dx, g.DIGIT_CY + dy, sens, lg, LARG_SEGMENT)
for x, y in g.DEUX_POINTS:
    rect_c('FENETRES', x, y, COTE_DEUX_POINTS, COTE_DEUX_POINTS)

frise_x1 = g.FRISE_X0 + (g.FRISE_NB - 1) * g.FRISE_PAS
contour('FENETRES', [(g.FRISE_X0 - g.FRISE_PAS / 2, g.FRISE_Y - FRISE_HAUT / 2),
                     (frise_x1 + g.FRISE_PAS / 2, g.FRISE_Y - FRISE_HAUT / 2),
                     (frise_x1 + g.FRISE_PAS / 2, g.FRISE_Y + FRISE_HAUT / 2),
                     (g.FRISE_X0 - g.FRISE_PAS / 2, g.FRISE_Y + FRISE_HAUT / 2)])

for x, nom in g.JOURS:
    larg, formes = lettre(nom, HAUT_LETTRE, TRAIT_LETTRE)
    ox, oy = x - larg / 2.0, g.JOURS_Y - HAUT_LETTRE / 2.0
    for i, forme in enumerate(formes):
        contour('FENETRES', [(ox + s[0], oy + s[1], s[2] if len(s) > 2 else 0.0)
                             for s in forme], meme_groupe=(i > 0))

rect_c('FENETRES', g.U8_LENTILLE[0], g.U8_LENTILLE[1], CAPTEUR_L, CAPTEUR_H)


# ----------------------------------------------------------------------
# Arc d'un sommet au suivant -> points (pour le SVG et les controles)
# ----------------------------------------------------------------------
def developper(sommets, pas_deg=6.0):
    pts = []
    n = len(sommets)
    for i in range(n):
        x0, y0, b = sommets[i]
        x1, y1, _ = sommets[(i + 1) % n]
        pts.append((x0, y0))
        if abs(b) < 1e-12:
            continue
        ang = 4.0 * math.atan(b)
        d = math.hypot(x1 - x0, y1 - y0)
        h = (d / 2.0) / math.tan(ang / 2.0)
        cx = (x0 + x1) / 2.0 - h * (y1 - y0) / d
        cy = (y0 + y1) / 2.0 + h * (x1 - x0) / d
        r = math.hypot(x0 - cx, y0 - cy)
        a0 = math.atan2(y0 - cy, x0 - cx)
        k = max(2, int(abs(math.degrees(ang)) / pas_deg))
        for j in range(1, k):
            a = a0 + ang * j / k
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts


# ----------------------------------------------------------------------
# Sortie DXF (R12 ASCII : LINE absent, uniquement POLYLINE fermees et CIRCLE)
# ----------------------------------------------------------------------
CALQUES = [('CARTE', 7), ('TROUS', 1), ('FENETRES', 5)]


def ecrire_dxf(chemin):
    o = []

    def w(code, val):
        o.append('%d\n%s\n' % (code, val))

    def f(v):
        s = ('%.6f' % v).rstrip('0').rstrip('.')
        return '0' if s in ('-0', '') else s

    w(0, 'SECTION'); w(2, 'HEADER')
    w(9, '$ACADVER'); w(1, 'AC1009')
    w(9, '$INSUNITS'); w(70, 4)                 # 4 = millimetres
    w(9, '$EXTMIN'); w(10, 0); w(20, 0)
    w(9, '$EXTMAX'); w(10, f(g.CARTE_L)); w(20, f(g.CARTE_H))
    w(0, 'ENDSEC')
    w(0, 'SECTION'); w(2, 'TABLES')
    w(0, 'TABLE'); w(2, 'LAYER'); w(70, len(CALQUES))
    for nom, couleur in CALQUES:
        w(0, 'LAYER'); w(2, nom); w(70, 0); w(62, couleur); w(6, 'CONTINUOUS')
    w(0, 'ENDTAB'); w(0, 'ENDSEC')
    w(0, 'SECTION'); w(2, 'ENTITIES')
    for calque, sommets, _ in contours:
        w(0, 'POLYLINE'); w(8, calque); w(66, 1); w(70, 1)     # 70 = 1 : fermee
        for x, y, b in sommets:
            w(0, 'VERTEX'); w(8, calque); w(10, f(x)); w(20, f(y))
            if abs(b) > 1e-12:
                w(42, f(b))
        w(0, 'SEQEND'); w(8, calque)
    for calque, cx, cy, r in cercles:
        w(0, 'CIRCLE'); w(8, calque); w(10, f(cx)); w(20, f(cy)); w(40, f(r))
    w(0, 'ENDSEC'); w(0, 'EOF')
    with open(chemin, 'w', encoding='ascii', newline='\r\n') as fic:
        fic.write(''.join(o))


# ----------------------------------------------------------------------
# Sortie SVG : noir = matiere opaque, blanc = passage de lumiere
# ----------------------------------------------------------------------
MARGE = 4.0


def ecrire_svg(chemin):
    l, h = g.CARTE_L + 2 * MARGE, g.CARTE_H + 2 * MARGE

    def chemin_svg(sommets):
        pts = developper(sommets)
        return 'M' + ' L'.join('%.3f,%.3f' % (x + MARGE, g.CARTE_H - y + MARGE)
                               for x, y in pts) + ' Z'

    o = ['<?xml version="1.0" encoding="UTF-8"?>\n',
         '<svg xmlns="http://www.w3.org/2000/svg" width="%gmm" height="%gmm" '
         'viewBox="0 0 %g %g">\n' % (l, h, l, h),
         '<rect width="100%" height="100%" fill="#ffffff"/>\n']
    groupes = {}
    for calque, sommets, grp in contours:
        groupes.setdefault((calque, grp), []).append(chemin_svg(sommets))
    for (calque, grp), ch in sorted(groupes.items(), key=lambda kv: kv[0][1]):
        fond = '#202020' if calque == 'CARTE' else '#ffffff'
        o.append('<path d="%s" fill="%s" fill-rule="evenodd" stroke="none"/>\n'
                 % (' '.join(ch), fond))
    for calque, cx, cy, r in cercles:
        o.append('<circle cx="%.3f" cy="%.3f" r="%.3f" fill="#d00000"/>\n'
                 % (cx + MARGE, g.CARTE_H - cy + MARGE, r))
    o.append('</svg>\n')
    with open(chemin, 'w', encoding='utf-8') as fic:
        fic.write(''.join(o))


if __name__ == '__main__':
    racine = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
    meca = os.path.join(racine, 'meca')
    ecrire_dxf(os.path.join(meca, 'gabarit-facade-extrusion.dxf'))
    ecrire_svg(os.path.join(meca, 'gabarit-facade-extrusion.svg'))
    print('%d contours fermes, %d cercles' % (len(contours), len(cercles)))
    # controle : emprise de chaque lettre
    for x, nom in g.JOURS:
        larg, formes = lettre(nom, HAUT_LETTRE, TRAIT_LETTRE)
        pts = developper([(s[0], s[1], s[2] if len(s) > 2 else 0.0) for s in formes[0]])
        print('  lettre %s : %.2f x %.2f mm (attendu %.2f x %.2f)'
              % (nom, max(p[0] for p in pts) - min(p[0] for p in pts),
                 max(p[1] for p in pts) - min(p[1] for p in pts), larg, HAUT_LETTRE))
    print('ecrit : meca/gabarit-facade-extrusion.dxf et .svg')
