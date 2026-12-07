#!/usr/bin/env python3
"""
Placement automatique des 77 LED du reveil-frise.

Projet : Horloge-Frise-Reveil-Enfants
Source des coordonnees : docs/technique/implantation.md
PCB : 152 x 64 mm, 4 couches

UTILISATION
-----------
1. Ouvrir le PCB dans KiCad, avec les 77 empreintes deja importees
   depuis le schema (references D1 a D77).
2. Tracer le contour de carte sur Edge.Cuts : 152 x 64 mm.
3. Relever la position du coin SUPERIEUR GAUCHE du contour dans le
   repere KiCad, et la reporter dans ORIGIN_X_MM / ORIGIN_Y_MM.
4. Lancer d'abord avec DRY_RUN = True pour verifier la liste.
5. Outils > Console de script Python.
6. exec(open('<chemin>/scripts/place_leds.py').read())

CONVERSION D'AXE
----------------
Le dossier de conception utilise Y vers le HAUT (convention schema).
KiCad utilise Y vers le BAS dans l'editeur de PCB.

Le script fait la conversion. CONTROLE OBLIGATOIRE apres execution :
les JOURS doivent etre en HAUT et la FRISE en BAS. Si c'est inverse,
l'origine est mal reglee.

COMPATIBILITE
-------------
Teste sur l'API pcbnew de KiCad 7 / 8 / 9 / 10 (VECTOR2I).
Pour KiCad 6, remplacer pcbnew.VECTOR2I par pcbnew.wxPoint.
"""

import pcbnew

# ----------------------------------------------------------------------
# CONFIGURATION - a adapter avant la premiere execution
# ----------------------------------------------------------------------

# Coin SUPERIEUR GAUCHE du contour de carte, en mm, repere KiCad
ORIGIN_X_MM = 100.0
ORIGIN_Y_MM = 50.0

BOARD_HEIGHT_MM = 64.0     # hauteur du PCB
BOARD_WIDTH_MM = 152.0     # largeur du PCB (verification seulement)

FRONT_LAYER = pcbnew.F_Cu  # les 77 LED vont toutes en face avant

DRY_RUN = True             # True = affiche sans rien deplacer

# ----------------------------------------------------------------------
# DONNEES - coordonnees du dossier, Y vers le HAUT
# ----------------------------------------------------------------------

# --- Chaine A : digits, 30 x 5050 -------------------------------------
DIGIT_X = {1: 41.0, 2: 62.0, 3: 90.0, 4: 111.0}
DIGIT_CY = 36.0
SEG_OFFSET = {              # (dX, dY) par rapport au centre du digit
    'A': (0.0, +11.5),      # haut
    'B': (+6.5, +5.75),     # haut droit
    'C': (+6.5, -5.75),     # bas droit
    'D': (0.0, -11.5),      # bas
    'E': (-6.5, -5.75),     # bas gauche
    'F': (-6.5, +5.75),     # haut gauche
    'G': (0.0, 0.0),        # milieu
}
SEG_ORDER = ['A', 'B', 'C', 'D', 'E', 'F', 'G']

leds = {}   # reference -> (x, y, commentaire)

ref = 1
for digit in (1, 2):
    for seg in SEG_ORDER:
        dx, dy = SEG_OFFSET[seg]
        leds['D%d' % ref] = (DIGIT_X[digit] + dx, DIGIT_CY + dy,
                             'digit %d segment %s' % (digit, seg))
        ref += 1

# Deux-points : D15 haut, D16 bas
leds['D15'] = (76.0, 41.0, 'deux-points haut')
leds['D16'] = (76.0, 31.0, 'deux-points bas')

ref = 17
for digit in (3, 4):
    for seg in SEG_ORDER:
        dx, dy = SEG_OFFSET[seg]
        leds['D%d' % ref] = (DIGIT_X[digit] + dx, DIGIT_CY + dy,
                             'digit %d segment %s' % (digit, seg))
        ref += 1

# --- Chaine B : frise, 40 x 2020 --------------------------------------
FRISE_X0 = 9.7
FRISE_PITCH = 3.4
FRISE_Y = 7.0

for i in range(40):
    leds['D%d' % (31 + i)] = (FRISE_X0 + i * FRISE_PITCH, FRISE_Y,
                              'frise %d/40' % (i + 1))

# --- Chaine B : jours, 7 x 5050 ---------------------------------------
# Ordre PHYSIQUE gauche->droite : L M M J V S D
# Ordre CHAINE droite->gauche   : D71=dimanche ... D77=lundi
JOURS_Y = 58.0
JOURS = [
    ('D71', 121.0, 'dimanche'),
    ('D72', 106.0, 'samedi'),
    ('D73', 91.0, 'vendredi'),
    ('D74', 76.0, 'jeudi'),
    ('D75', 61.0, 'mercredi'),
    ('D76', 46.0, 'mardi'),
    ('D77', 31.0, 'lundi'),
]
for r, x, nom in JOURS:
    leds[r] = (x, JOURS_Y, 'jour %s' % nom)

# ----------------------------------------------------------------------
# PLACEMENT
# ----------------------------------------------------------------------

def to_kicad(x_mm, y_mm):
    """Dossier (Y vers le haut) -> KiCad (Y vers le bas)."""
    kx = ORIGIN_X_MM + x_mm
    ky = ORIGIN_Y_MM + (BOARD_HEIGHT_MM - y_mm)
    return pcbnew.VECTOR2I(pcbnew.FromMM(kx), pcbnew.FromMM(ky))


def main():
    board = pcbnew.GetBoard()

    places = 0
    manquants = []
    hors_carte = []

    for reference in sorted(leds, key=lambda r: int(r[1:])):
        x, y, commentaire = leds[reference]

        if not (0 <= x <= BOARD_WIDTH_MM and 0 <= y <= BOARD_HEIGHT_MM):
            hors_carte.append((reference, x, y))

        fp = board.FindFootprintByReference(reference)
        if fp is None:
            manquants.append(reference)
            continue

        if DRY_RUN:
            print('  %-5s -> %7.2f , %6.2f   (%s)'
                  % (reference, x, y, commentaire))
            continue

        # Basculer en face avant si l'empreinte est du mauvais cote
        if fp.GetLayer() != FRONT_LAYER:
            try:
                fp.Flip(fp.GetPosition(), False)
            except TypeError:
                fp.Flip(fp.GetPosition())

        fp.SetPosition(to_kicad(x, y))
        fp.SetOrientationDegrees(0)
        places += 1

    print('')
    print('=' * 60)
    if DRY_RUN:
        print('DRY RUN - aucune empreinte deplacee')
        print('Mettre DRY_RUN = False pour appliquer.')
    else:
        print('%d empreintes placees sur %d attendues' % (places, len(leds)))

    if manquants:
        print('')
        print('INTROUVABLES (%d) : %s' % (len(manquants), ', '.join(manquants)))
        print('  -> verifier que le schema a bien ete synchronise (F8)')
        print('  -> verifier que l annotation n a pas redistribue les refs')

    if hors_carte:
        print('')
        print('HORS CONTOUR (%d) :' % len(hors_carte))
        for r, x, y in hors_carte:
            print('  %s a (%.2f, %.2f)' % (r, x, y))

    print('=' * 60)
    print('')
    print('CONTROLE IMMEDIAT :')
    print('  - les JOURS (D71-D77) doivent etre en HAUT de la carte')
    print('  - la FRISE (D31-D70) doit etre en BAS')
    print('  - si c est inverse : ORIGIN_Y_MM est mal regle')
    print('')
    print('A FAIRE ENSUITE :')
    print('  - controler l orientation des empreintes LED (broche 1)')
    print('  - placer les composants de la face arriere (voir docs/technique/implantation.md)')
    print('  - verifier le keep-out d antenne de U1')
    print('')

    pcbnew.Refresh()


main()
