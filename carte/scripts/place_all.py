"""place_all.py - T8 : placement de toutes les empreintes (77 LED, face arrière, capteur).

    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\place_all.py          (applique)
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\place_all.py --check  (n'écrit rien)

KiCad doit être FERMÉ. Le script REFUSE de tourner si la carte contient des pistes :
une fois le routage commencé, on ne replace plus rien par script.

Toutes les coordonnées de ce fichier sont dans le repère de docs/technique/implantation.md :
origine au coin INFÉRIEUR GAUCHE de la carte, X vers la droite, Y vers le HAUT, vue de
la face AVANT. La conversion vers KiCad (Y vers le bas, coin supérieur gauche en 100 ; 50)
est faite par to_kicad().

- Les 77 LED et U8 sont en face avant, aux cotes de docs/technique/implantation.md.
- ORIENTATION des LED 5050 : IDENTIQUE PAR RAPPORT À L'AXE DU SEGMENT qu'elles éclairent,
  pour que la frange colorée (les puces R, V, B ne sont pas superposées) soit la même
  d'un segment à l'autre. Segments horizontaux (A, D, G), deux-points et jours : ROT_H.
  Segments verticaux (B, C, E, F) : ROT_V = ROT_H + 90. Choix de conception du 2026-11-14.
- ORIENTATION des LED 2020 de la frise : libre, choisie par programmation dynamique pour
  raccourcir le chaînage DOUT -> DIN (elles sortent toutes identiques, sauf la dernière).
- Tout le reste est en face arrière, table BACK ci-dessous.
- Les empreintes JLCImport n'ont pas de contour d'encombrement (courtyard) : le DRC de
  KiCad ne voit pas leurs chevauchements. Le script fait donc son propre contrôle, par
  rectangle englobant, et le signale en fin d'exécution.
"""
import math
import os
import sys

import pcbnew

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PCB = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants", "Horloge-Frise-Reveil-Enfants.kicad_pcb")
ORIGIN_X, ORIGIN_Y, BOARD_W, BOARD_H = 100.0, 50.0, 152.0, 64.0
MARGIN = 0.20          # jeu minimal entre deux rectangles englobants (mm)


def mm(v):
    return pcbnew.FromMM(v)


def to_kicad(x, y):
    return pcbnew.VECTOR2I(mm(ORIGIN_X + x), mm(ORIGIN_Y + BOARD_H - y))


def from_kicad(p):
    return (pcbnew.ToMM(p.x) - ORIGIN_X, ORIGIN_Y + BOARD_H - pcbnew.ToMM(p.y))


# ---------------------------------------------------------------- LED, face avant
LEDS = {}
DIGIT_X = {1: 41.0, 2: 62.0, 3: 90.0, 4: 111.0}
SEG = {"A": (0.0, 11.5), "B": (6.5, 5.75), "C": (6.5, -5.75), "D": (0.0, -11.5),
       "E": (-6.5, -5.75), "F": (-6.5, 5.75), "G": (0.0, 0.0)}
n = 1
for digit in (1, 2):
    for seg in "ABCDEFG":
        LEDS[n] = (DIGIT_X[digit] + SEG[seg][0], 36.0 + SEG[seg][1])
        n += 1
LEDS[15] = (76.0, 41.0)
LEDS[16] = (76.0, 31.0)
n = 17
for digit in (3, 4):
    for seg in "ABCDEFG":
        LEDS[n] = (DIGIT_X[digit] + SEG[seg][0], 36.0 + SEG[seg][1])
        n += 1
for i in range(40):
    LEDS[31 + i] = (9.7 + 3.4 * i, 7.0)
for i, x in enumerate((121.0, 106.0, 91.0, 76.0, 61.0, 46.0, 31.0)):
    LEDS[71 + i] = (x, 58.0)

ROT_H, ROT_V = 270, 0      # rotation des 5050 : segments horizontaux / verticaux
VERTICAL = {base + k for base in (1, 8, 17, 24) for k in (1, 2, 4, 5)}   # segments B, C, E, F


def allowed_rotations(n):
    if 31 <= n <= 70:
        return (0, 90, 180, 270)
    return (ROT_V,) if n in VERTICAL else (ROT_H,)


DIN = {"XL-5050RGBC-WS2812B": "4", "WS2812B-2020-V6": "3"}
DOUT = {"XL-5050RGBC-WS2812B": "2", "WS2812B-2020-V6": "1"}

# ---------------------------------------------------------------- face arrière : ref -> (x, y, rotation)
BACK = {}


def put(ref, x, y, rot=0):
    BACK[ref] = (x, y, rot)


# ESP32 : antenne vers la gauche, au ras du bord de carte. Position et rotation calculées
# plus bas (U1_Y), pas dans cette table.
U1_Y = 33.0
# autour de l'ESP32 : deux rangées au pas de 3 mm, espacées pour que chaque référence
# tienne en sérigraphie juste à côté de son composant
put("C8", 20.6, 37.6, 90)
put("C9", 23.8, 37.6, 90)
put("R6", 26.8, 37.6, 90)      # diviseur VBUS_SENSE : R6, R11, R7, C12
put("R11", 29.8, 37.6, 90)
put("R7", 32.8, 37.6, 90)
put("C12", 35.8, 37.6, 90)
put("R9", 38.8, 37.6, 90)
put("R3", 20.3, 31.0, 90)
put("C10", 23.3, 31.0, 90)
put("R12", 26.3, 31.0, 90)
put("R13", 29.3, 31.0, 90)
put("R8", 41.8, 37.6, 90)
# buffer LED
put("U4", 26.0, 22.0, 0)
put("C11", 33.5, 23.0, 90)
put("R4", 36.5, 24.0, 0)
put("R5", 36.5, 21.5, 0)
# RTC et pile
put("U6", 13.0, 49.5, 0)
put("C43", 13.0, 45.8, 0)
put("D78", 17.3, 49.5, 0)
put("C47", 13.0, 53.2, 0)
put("R10", 17.5, 53.2, 0)
put("BT1", 31.2, 52.5, 0)
# accéléromètre, centre haut, loin des vis
put("U7", 76.0, 50.0, 0)
put("C44", 79.5, 50.0, 90)
# pastilles de test, pas de 2,54 mm : TP6 (GND) et TP7 (GPIO9) sont voisines
# TP1 à TP6 au pas de 3,0 mm ; TP7 à 2,54 mm de TP6, comme l'exige docs/technique/schema.md.
# À 2,54 mm les deux courtyards se recouvrent de 0,06 mm : c'est voulu (cavalier au pas standard).
for i in range(6):
    put("TP%d" % (i + 1), 50.0 + 3.0 * i, 58.0, 0)
put("TP7", 50.0 + 3.0 * 5 + 2.54, 58.0, 0)
# USB-C, protection, réservoir
put("J1", 125.0, 20.0, 0)
put("R1", 118.2, 18.0, 180)   # CC1 = rangée A de J1 (côté bas) : résistance en bas, pastille 1 tournée vers J1
put("R2", 118.2, 22.0, 180)   # CC2 = rangée B de J1 (côté haut) : résistance en haut
put("U3", 134.0, 20.0, 0)
put("F1", 125.0, 28.5, 0)
put("FB1", 130.8, 28.5, 0)
put("C4", 131.0, 32.0, 0)
put("C1", 136.5, 30.5, 0)
put("C45", 136.5, 33.5, 0)
put("C2", 142.0, 30.5, 0)
put("C3", 142.0, 33.5, 0)
# régulateur, bas droit, loin de U6 et U7
put("U2", 140.0, 11.5, 0)
put("C5", 133.5, 13.0, 90)
put("C6", 146.5, 13.5, 90)
put("C7", 146.5, 18.0, 0)
# capteur de lumière : U8 en face AVANT (table FRONT), son découplage derrière lui
put("C46", 137.0, 53.8, 0)
# réservoirs LED
put("C39", 46.6, 49.8, 0)      # tête de chaîne A, à côté de D1
put("C40", 76.0, 36.0, 0)      # milieu de chaîne A, derrière les deux-points
put("C41", 10.5, 12.0, 0)      # tête de chaîne B, derrière D31
put("C42", 76.0, 11.5, 0)      # milieu de la frise
# découplage chaîne A : un 100 nF au barycentre de chaque groupe de trois LED
for i in range(10):
    grp = [LEDS[1 + 3 * i + k] for k in range(3)]
    put("C%d" % (13 + i), round(sum(p[0] for p in grp) / 3, 2), round(sum(p[1] for p in grp) / 3, 2), 0)
# découplage frise : sous chaque groupe de trois, entre la frise et le bord bas
for i in range(13):
    put("C%d" % (23 + i), round(9.7 + 3.4 * (3 * i + 1), 2), 3.2, 0)
put("C36", 121.0, 53.6, 0)     # D70-D72 : derrière D71
put("C37", 76.0, 54.6, 0)      # D73-D75 : derrière D74
put("C38", 46.0, 53.6, 0)      # D76-D77 : derrière D76

FRONT = {"U8": (137.0, 58.0, 0)}


def set_side(fp, back):
    is_back = fp.GetLayer() == pcbnew.B_Cu
    if back != is_back:
        fp.SetLayerAndFlip(pcbnew.B_Cu if back else pcbnew.F_Cu)


def pad_pos(fp, number):
    for p in fp.Pads():
        if p.GetNumber() == number:
            return from_kicad(p.GetPosition())
    raise KeyError(number)


def place_leds(board):
    """Pose les LED et choisit leur rotation par programmation dynamique (Viterbi)."""
    geo = {}
    for n, (x, y) in LEDS.items():
        fp = board.FindFootprintByReference("D%d" % n)
        set_side(fp, False)
        fp.SetPosition(to_kicad(x, y))
        kind = fp.GetFPIDAsString().split(":")[1]
        geo[n] = {}
        for rot in (0, 90, 180, 270):
            fp.SetOrientationDegrees(rot)
            geo[n][rot] = (pad_pos(fp, DIN[kind]), pad_pos(fp, DOUT[kind]))

    def dist(a, b):
        return math.hypot(a[0] - b[0], a[1] - b[1])

    total = 0.0
    for first, last, src in ((1, 30, (36.5, 24.0)), (31, 77, (36.5, 21.5))):
        cost = {r: 0.3 * dist(src, geo[first][r][0]) for r in allowed_rotations(first)}
        back = {}
        for n in range(first + 1, last + 1):
            new = {}
            for r in allowed_rotations(n):
                best = min(cost, key=lambda q: cost[q] + dist(geo[n - 1][q][1], geo[n][r][0]))
                new[r] = cost[best] + dist(geo[n - 1][best][1], geo[n][r][0])
                back[(n, r)] = best
            cost = new
        r = min(cost, key=cost.get)
        total += cost[r]
        for n in range(last, first - 1, -1):
            board.FindFootprintByReference("D%d" % n).SetOrientationDegrees(r)
            if n > first:
                r = back[(n, r)]
    return total


def place_u1(board):
    fp = board.FindFootprintByReference("U1")
    set_side(fp, True)
    fp.SetPosition(to_kicad(20.0, U1_Y))
    for rot in (0, 90, 180, 270):
        fp.SetOrientationDegrees(rot)
        zb = fp.Zones()[0].Outline().BBox()      # (GetBoundingBox de la zone est en cache, donc faux après rotation)
        zx, zy = from_kicad(zb.GetCenter())
        if zx < 20.0 - 5 and abs(zy - U1_Y) < 1:      # antenne à gauche du centre du module
            left = from_kicad(pcbnew.VECTOR2I(zb.GetLeft(), zb.GetTop()))[0]
            fp.SetPosition(to_kicad(20.0 - left, U1_Y))   # bord de l'antenne au ras du bord de carte
            return rot, 20.0 - left
    raise RuntimeError("orientation de U1 introuvable")


def _rect(r):
    x1, y1 = from_kicad(pcbnew.VECTOR2I(r.GetLeft(), r.GetBottom()))
    x2, y2 = from_kicad(pcbnew.VECTOR2I(r.GetRight(), r.GetTop()))
    return (min(x1, x2), min(y1, y2), max(x1, x2), max(y1, y2))


def _union(rects):
    return (min(r[0] for r in rects), min(r[1] for r in rects), max(r[2] for r in rects), max(r[3] for r in rects))


def body(fp):
    """Encombrement d'une empreinte sur sa face : son courtyard s'il existe, sinon le
    rectangle englobant de ses pastilles (cas des empreintes JLCImport) ; pour les
    empreintes à trous (J1, BT1), le rectangle englobant complet, plus prudent."""
    holes = [_rect(p.GetBoundingBox()) for p in fp.Pads()
             if p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH)]
    cy = fp.GetCourtyard(pcbnew.B_CrtYd if fp.GetLayer() == pcbnew.B_Cu else pcbnew.F_CrtYd)
    if cy.OutlineCount():
        return _rect(cy.BBox()), holes
    if holes:
        return _rect(fp.GetBoundingBox(False)), holes
    return _union([_rect(p.GetBoundingBox()) for p in fp.Pads()]), holes


def _hit(a, b):
    return (a[0] < b[2] + MARGIN and b[0] < a[2] + MARGIN and a[1] < b[3] + MARGIN and b[1] < a[3] + MARGIN)


def check(board):
    """Chevauchements par rectangle, face par face. Les trous traversants (J1, BT1, H1-H4)
    sont aussi comparés aux empreintes de la face opposée."""
    items = []
    for fp in board.GetFootprints():
        box, holes = body(fp)
        items.append((fp.GetReference(), box, "B" if fp.GetLayer() == pcbnew.B_Cu else "F", holes))
    problems = []
    for ref, (x1, y1, x2, y2), side, holes in items:
        if x1 < 0.3 or y1 < 0.3 or x2 > BOARD_W - 0.3 or y2 > BOARD_H - 0.3:
            if ref != "U1":                      # U1 : l'antenne est volontairement au ras du bord
                problems.append("TROP PRÈS DU BORD : %s (%.1f..%.1f ; %.1f..%.1f)" % (ref, x1, x2, y1, y2))
    for i in range(len(items)):
        for j in range(i + 1, len(items)):
            a, b = items[i], items[j]
            if a[2] == b[2]:
                if _hit(a[1], b[1]) and {a[0], b[0]} != {"TP6", "TP7"}:
                    problems.append("CHEVAUCHEMENT : %s / %s (face %s)" % (a[0], b[0], a[2]))
            else:
                for h in a[3]:
                    if _hit(h, b[1]):
                        problems.append("TROU de %s sous %s" % (a[0], b[0]))
                for h in b[3]:
                    if _hit(h, a[1]):
                        problems.append("TROU de %s sous %s" % (b[0], a[0]))
    return problems, items


# Zone d'exclusion d'antenne au niveau de la carte (en plus de celle de l'empreinte U1) :
# bande le long du bord gauche, sur la longueur de l'antenne plus 15 mm de chaque côté
# (recommandation Espressif). Repère du dossier : X 0 à 6, Y 11,4 à 54,6.
KEEPOUT = (0.0, 11.4, 6.0, 54.6)
KEEPOUT_NAME = "Antenne_carte"


def purge_zones(board, match):
    """Supprime les zones dont le nom vérifie match(). board.Delete et non board.Remove :
    avec Remove, l'API Python de KiCad 10 renvoie ensuite des objets inutilisables."""
    doomed = [z for z in board.Zones() if match(z.GetZoneName())]
    for z in doomed:
        board.Delete(z)


def antenna_keepout(board):
    purge_zones(board, lambda name: name == KEEPOUT_NAME)
    z = pcbnew.ZONE(board)
    z.SetZoneName(KEEPOUT_NAME)
    z.SetIsRuleArea(True)
    z.SetDoNotAllowTracks(True)
    z.SetDoNotAllowVias(True)
    z.SetDoNotAllowZoneFills(True)
    z.SetDoNotAllowPads(False)
    z.SetDoNotAllowFootprints(False)
    ls = pcbnew.LSET()
    for layer in (pcbnew.F_Cu, pcbnew.In1_Cu, pcbnew.In2_Cu, pcbnew.B_Cu):
        ls.AddLayer(layer)
    z.SetLayerSet(ls)
    x1, y1, x2, y2 = KEEPOUT
    o = z.Outline()
    o.NewOutline()
    for x, y in ((x1, y1), (x2, y1), (x2, y2), (x1, y2)):
        o.Append(to_kicad(x, y))
    board.Add(z)


SCREW_CLEAR = 5.0          # diamètre gardé libre de cuivre autour de chaque vis (mm)


def screw_keepouts(board):
    """Autour de chaque trou H1-H4 : ni piste, ni via, ni plan sur les faces avant et
    arrière dans un disque de 5 mm, quelle que soit la tête de vis finalement choisie."""
    purge_zones(board, lambda name: name.startswith("Vis_"))
    for ref in ("H1", "H2", "H3", "H4"):
        c = board.FindFootprintByReference(ref).GetPosition()
        z = pcbnew.ZONE(board)
        z.SetZoneName("Vis_" + ref)
        z.SetIsRuleArea(True)
        z.SetDoNotAllowTracks(True)
        z.SetDoNotAllowVias(True)
        z.SetDoNotAllowZoneFills(True)
        z.SetDoNotAllowPads(False)
        z.SetDoNotAllowFootprints(False)
        ls = pcbnew.LSET()
        ls.AddLayer(pcbnew.F_Cu)
        ls.AddLayer(pcbnew.B_Cu)
        z.SetLayerSet(ls)
        o = z.Outline()
        o.NewOutline()
        for k in range(32):
            a = 2 * math.pi * k / 32
            o.Append(pcbnew.VECTOR2I(c.x + mm(SCREW_CLEAR / 2 * math.cos(a)), c.y + mm(SCREW_CLEAR / 2 * math.sin(a))))
        board.Add(z)


SILK_REFS = ("U", "J", "BT", "TP", "F", "FB")   # préfixes dont la référence reste en sérigraphie


def tidy_texts(board):
    """Sérigraphie : seules les références des circuits, connecteurs et pastilles de test
    restent visibles. Les références des 77 LED et des passifs passent sur la couche Fab
    (elles se chevaucheraient toutes, la carte est trop dense), la valeur aussi, et les
    champs LCSC / Manufacturer / Description sont masqués."""
    for fp in board.GetFootprints():
        back = fp.GetLayer() == pcbnew.B_Cu
        fab = pcbnew.B_Fab if back else pcbnew.F_Fab
        silk = pcbnew.B_SilkS if back else pcbnew.F_SilkS
        ref = fp.GetReference()
        prefix = ref.rstrip("0123456789")
        for f in fp.GetFields():
            if f.IsReference():
                f.SetLayer(silk if prefix in SILK_REFS else fab)
                f.SetVisible(not ref.startswith("H"))
                if ref.startswith("TP"):         # TP1-TP6 : texte au-dessus ; TP7 : en dessous (2,54 mm de TP6)
                    pos = fp.GetPosition()
                    f.SetPosition(pcbnew.VECTOR2I(pos.x, pos.y + mm(1.9 if ref == "TP7" else -1.9)))
            elif f.IsValue():
                f.SetLayer(fab)
            else:
                f.SetVisible(False)


def main():
    board = pcbnew.LoadBoard(PCB)
    if len(board.GetTracks()) > 0:
        sys.exit("REFUS : la carte contient des pistes. Rien n'a été modifié.")
    length = place_leds(board)
    rot, u1x = place_u1(board)
    for table, back in ((BACK, True), (FRONT, False)):
        for ref, (x, y, r) in table.items():
            fp = board.FindFootprintByReference(ref)
            if fp is None:
                sys.exit("Référence absente de la carte : " + ref)
            set_side(fp, back)
            fp.SetOrientationDegrees(r)
            fp.SetPosition(to_kicad(x, y))
    placed = set(BACK) | set(FRONT) | {"D%d" % n for n in LEDS} | {"U1", "H1", "H2", "H3", "H4"}
    missing = sorted(fp.GetReference() for fp in board.GetFootprints() if fp.GetReference() not in placed)
    tidy_texts(board)
    antenna_keepout(board)
    screw_keepouts(board)
    problems, items = check(board)
    print("U1 : rotation %d, origine en X = %.2f (antenne au ras du bord gauche)" % (rot, u1x))
    print("longueur totale du chaînage DOUT -> DIN (à vol d'oiseau) : %.0f mm" % length)
    print("non placés :", missing or "aucun")
    for p in problems:
        print(p)
    print("%d problème(s) de placement" % len(problems))
    if "--bbox" in sys.argv:
        for ref, b, side, th in sorted(items):
            print("%-5s %s %6.1f..%6.1f  %5.1f..%5.1f" % (ref, side, b[0], b[2], b[1], b[3]))
    if "--check" not in sys.argv:
        pcbnew.SaveBoard(PCB, board)
        print("carte enregistrée")


if __name__ == "__main__":
    main()
