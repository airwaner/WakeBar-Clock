"""silk.py - sérigraphie de la carte. RELANÇABLE À VOLONTÉ, y compris après le routage :
le script ne touche qu'aux textes de sérigraphie, jamais au cuivre ni aux positions.

    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\silk.py          (applique)
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\silk.py --check  (n'écrit rien)

KiCad doit être FERMÉ. À relancer chaque fois qu'un composant a été déplacé.

Ce que fait le script :
  1. supprime les textes de sérigraphie qu'il avait posés lors d'un lancement précédent ;
  2. pose les légendes fixes (titre, version, repères de la frise) : table FIXED ;
  3. pose les légendes attachées à un composant (fonction des pastilles de test, lettres
     des jours, adresses I2C, USB-C, pile) : table ATTACHED ;
  4. pose la référence de CHAQUE composant en sérigraphie, à l'emplacement libre le plus
     proche : dessous, dessus, à droite, à gauche, à l'horizontale puis à la verticale,
     de plus en plus loin. Un texte n'est jamais posé sur une pastille, sur un autre
     composant, sur un autre texte, sur un trou, ni à moins de 0,5 mm du bord ;
  5. signale les références qu'il n'a pas pu poser (elles restent sur la couche Fab).

Taille des textes : hauteur 1,0 mm, largeur 0,8 mm, trait 0,15 mm, lisible et dans les
capacités de JLCPCB (minimum 0,8 mm de haut et 0,15 mm de trait).

Coordonnées de ce fichier : repère de docs/technique/implantation.md (origine coin inférieur
gauche, Y vers le haut, vue de la face avant), comme dans place_all.py.
"""
import os
import sys

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
_argv, sys.argv = sys.argv, [sys.argv[0], "--check"]
import place_all as P  # noqa: E402
sys.argv = _argv

mm = P.mm
TXT_W, TXT_H, TXT_T = 0.8, 1.0, 0.15
GAP = 0.25             # jeu entre un texte et un obstacle (mm)
EDGE = 0.5             # jeu entre un texte et le bord de carte (mm)

# (texte, x, y, face, hauteur, angle)
FIXED = [
    ("WAKEBAR CLOCK", 80.0, 20.8, "B", 2.2, 0),
    ("horloge-frise-réveil  -  carte v1.0  -  2026-11  -  Airwaner", 80.0, 17.4, "B", 1.2, 0),
    ("FACE AVANT", 20.0, 61.0, "F", 1.2, 0),
]
# Blocs d'information (ajoutés le 2026-11-15, en vue d'une publication libre).
# (face, X du bord gauche POUR LE LECTEUR, Y du haut, cadre ?, [(texte, hauteur), ...])
# Face arrière : la carte est lue retournée, le bord gauche du lecteur est donc le X le plus GRAND.
# Posés APRÈS les références : ils évitent composants, références et trous de via, et ne déplacent
# rien de ce qui existait. Un bloc qui ne tient pas est signalé « NON POSÉ », jamais posé à moitié.
INFO = [
    ("B", 70.5, 15.8, True, [
        ("ESP32-C3 : BROCHES", 1.2),
        ("IO0 INT ACC   IO1 LED B   IO2 +3V3   IO3 MESURE 5V", 1.0),
        ("IO4 IO5 IO6 IO7 LIBRES   IO8 +3V3   IO9 BOOT", 1.0),
        ("IO10 LED A   IO18 D-   IO19 D+   IO20 SDA   IO21 SCL", 1.0)]),
    ("B", 116.5, 15.8, True, [
        ("LED WS2812B  5V", 1.2),
        ("A = IO10 : D1-D30  4 CHIFFRES + 2 POINTS", 1.0),
        ("B = IO1 : D31-D70 FRISE   D71-D77 JOURS", 1.0),
        ("COURANT LIMITE A 600 mA PAR LE LOGICIEL", 1.0)]),
    ("B", 150.0, 50.1, True, [
        ("ALIM ET FLASH", 1.2),
        ("USB-C 5V  FUSIBLE 1,5A", 1.0),
        ("FLASH PAR USB-C (USB NATIF)", 1.0),
        ("SECOURS : PONT GND-IO9", 1.0),
        ("PUIS BRANCHER L'USB", 1.0),
        ("I2C : IO20 SDA  IO21 SCL", 1.0),
        ("RTC 0x32  ACC 0x18  LUX 0x10", 1.0)]),
    # (Le texte « JLCJLCJLCJLC » a été retiré le 2026-11-15 : à la commande, l'option « Remove Mark »
    #  supprime le numéro de commande JLCPCB, il n'y a donc plus d'emplacement à lui réserver.)
    ("F", 34.5, 19.5, False, [("H x10  D1-D7", 1.0)]),
    ("F", 56.0, 19.5, False, [("H x1  D8-D14", 1.0)]),
    ("F", 82.5, 19.5, False, [("MIN x10  D17-D23", 1.0)]),
    ("F", 104.0, 19.5, False, [("MIN x1  D24-D30", 1.0)]),
    ("F", 70.0, 15.5, False, [("FRISE : D31 (GAUCHE) A D70 (DROITE)", 1.0)]),
]
# QR code du dépôt, face arrière. Le texte est encodé tel quel : NE PAS le changer après fabrication.
# Les modules CLAIRS sont imprimés en blanc (avec leur marge), les modules sombres restent en vernis :
# le code a ainsi la polarité normale. Emplacement : le carré libre (sans composant, texte ni trou de
# via) le plus proche de QR_NEAR.
QR_TEXT = "https://github.com/airwaner/WakeBar-Clock"
QR_CAPTION = "github.com/airwaner/WakeBar-Clock"
QR_LICENSE = "LICENCE CERN-OHL-S v2"     # matériel ; le logiciel sera sous GPL v3 (choix de conception, 2026-11-15)
QR_MODULE = 0.4          # côté d'un module, mm
QR_QUIET = 2             # marge blanche, en modules
QR_NEAR = (80.0, 30.0)
# repères de la frise : numéro de la LED dans la frise, au-dessus de la LED
FRISE_MARKS = {31: "1", 40: "10", 50: "20", 60: "30", 70: "40"}
# (référence du composant, texte, hauteur, positions autorisées) : posé au plus près du composant.
# Positions : "h" horizontal autour du composant, "v" vertical autour, "u" vertical au-dessus
# uniquement (vers le bord haut de la carte), pour aligner les légendes des pastilles de test.
ATTACHED = [
    ("TP1", "IO4", 1.0, "u"), ("TP2", "IO5", 1.0, "u"), ("TP3", "IO6", 1.0, "u"), ("TP4", "IO7", 1.0, "u"),
    ("TP5", "3V3", 1.0, "u"), ("TP6", "GND", 1.0, "u"), ("TP7", "IO9", 1.0, "u"),
    ("TP7", "BOOT = GND+IO9", 1.0, "h"),
    ("J1", "USB-C 5V", 1.2, "h"),
    ("BT1", "CR1220", 1.2, "h"),
    ("U6", "RTC 0x32", 1.0, "hv"), ("U7", "ACC 0x18", 1.0, "hv"), ("U8", "LUX 0x10", 1.0, "hv"),
    ("U1", "ESP32-C3", 1.2, "h"), ("U2", "3V3", 1.0, "hv"),
    ("D77", "L", 1.6, "h"), ("D76", "M", 1.6, "h"), ("D75", "M", 1.6, "h"), ("D74", "J", 1.6, "h"),
    ("D73", "V", 1.6, "h"), ("D72", "S", 1.6, "h"), ("D71", "D", 1.6, "h"),
]
NO_REF = ("H", "TP")       # pas de référence en sérigraphie : trous, pastilles de test (légende de fonction à la place)


def side_of(fp):
    return "B" if fp.GetLayer() == pcbnew.B_Cu else "F"


def kbox(x1, y1, x2, y2):
    """Rectangle KiCad à partir de coins dans le repère du dossier."""
    a, b = P.to_kicad(x1, y2), P.to_kicad(x2, y1)
    return (a.x, a.y, b.x, b.y)


def rect(b):
    return (b.GetLeft(), b.GetTop(), b.GetRight(), b.GetBottom())


def hit(a, b, gap):
    g = mm(gap)
    return a[0] < b[2] + g and b[0] < a[2] + g and a[1] < b[3] + g and b[1] < a[3] + g


def union(rs):
    return (min(r[0] for r in rs), min(r[1] for r in rs), max(r[2] for r in rs), max(r[3] for r in rs))


def footprint_box(fp):
    """Tout ce qu'un texte ne doit pas recouvrir sur la face du composant : pastilles,
    courtyard, et dessins de sérigraphie de l'empreinte."""
    silk = pcbnew.B_SilkS if side_of(fp) == "B" else pcbnew.F_SilkS
    rs = [rect(p.GetBoundingBox()) for p in fp.Pads()]
    cy = fp.GetCourtyard(pcbnew.B_CrtYd if side_of(fp) == "B" else pcbnew.F_CrtYd)
    if cy.OutlineCount():
        rs.append(rect(cy.BBox()))
    for g in fp.GraphicalItems():
        if g.GetLayer() == silk and g.GetClass() != "PCB_TEXT":
            rs.append(rect(g.GetBoundingBox()))
    return union(rs)


class Silk:
    def __init__(self, board):
        self.board = board
        self.obst = {"F": [], "B": []}
        o = P.to_kicad(0, P.BOARD_H)
        e = P.to_kicad(P.BOARD_W, 0)
        self.inside = (o.x + mm(EDGE), o.y + mm(EDGE), e.x - mm(EDGE), e.y - mm(EDGE))
        self.boxes = {}
        for fp in board.GetFootprints():
            box = footprint_box(fp)
            self.boxes[fp.GetReference()] = box
            self.obst[side_of(fp)].append(box)
            for p in fp.Pads():            # trous traversants : obstacle sur les deux faces
                if p.GetAttribute() in (pcbnew.PAD_ATTRIB_PTH, pcbnew.PAD_ATTRIB_NPTH):
                    r = rect(p.GetBoundingBox())
                    if fp.GetReference().startswith("H"):
                        c = fp.GetPosition()
                        h = mm(P.SCREW_CLEAR / 2)
                        r = (c.x - h, c.y - h, c.x + h, c.y + h)
                    self.obst["F"].append(r)
                    self.obst["B"].append(r)
        # Trous des vias : les RÉFÉRENCES les évitent (l'encre serait coupée par le trou). Les légendes
        # à position imposée (titre, repères de frise, pastilles de test) sont posées avant et les ignorent.
        self.via_rects = []
        for t in board.GetTracks():
            if t.GetClass() == "PCB_VIA":
                c = t.GetPosition()
                h = t.GetDrill() // 2
                self.via_rects.append((c.x - h, c.y - h, c.x + h, c.y + h))

    def free(self, r, side):
        if r[0] < self.inside[0] or r[1] < self.inside[1] or r[2] > self.inside[2] or r[3] > self.inside[3]:
            return False
        if getattr(self, "ignore_vias", False):
            vias = set(self.via_rects)
            return not any(hit(r, o, GAP) for o in self.obst[side] if o not in vias)
        return not any(hit(r, o, GAP) for o in self.obst[side])

    def why(self, r, side):
        """Pour le diagnostic : où se trouve l'obstacle qui empêche de poser le rectangle r."""
        if r[0] < self.inside[0] or r[1] < self.inside[1] or r[2] > self.inside[2] or r[3] > self.inside[3]:
            return "(sort de la carte)"
        for o in self.obst[side]:
            if hit(r, o, GAP):
                return "(gêné vers X %.1f Y %.1f, obstacle de %.1f x %.1f mm)" % (
                    pcbnew.ToMM((o[0] + o[2]) // 2) - 100, 114 - pcbnew.ToMM((o[1] + o[3]) // 2),
                    pcbnew.ToMM(o[2] - o[0]), pcbnew.ToMM(o[3] - o[1]))
        return ""

    def style(self, t, side, height):
        t.SetLayer(pcbnew.B_SilkS if side == "B" else pcbnew.F_SilkS)
        t.SetTextSize(pcbnew.VECTOR2I(mm(height * TXT_W / TXT_H), mm(height)))
        t.SetTextThickness(mm(max(0.15, height * 0.15)))
        t.SetHorizJustify(pcbnew.GR_TEXT_H_ALIGN_CENTER)
        t.SetVertJustify(pcbnew.GR_TEXT_V_ALIGN_CENTER)
        t.SetMirrored(side == "B")
        t.SetKeepUpright(False)
        t.SetVisible(True)

    def try_at(self, t, side, cx, cy, angle):
        t.SetTextAngleDegrees(angle)
        t.SetPosition(pcbnew.VECTOR2I(int(cx), int(cy)))
        r = rect(t.GetBoundingBox())
        # recentrer : le rectangle englobant réel n'est pas toujours centré sur l'ancre
        dx, dy = cx - (r[0] + r[2]) / 2, cy - (r[1] + r[3]) / 2
        t.SetPosition(pcbnew.VECTOR2I(int(cx + dx), int(cy + dy)))
        r = rect(t.GetBoundingBox())
        return r if self.free(r, side) else None

    def place_near(self, t, side, anchor, modes="hv"):
        """Pose le texte t au plus près du rectangle anchor. Retourne True si posé."""
        t.SetTextAngleDegrees(0)
        r0 = rect(t.GetBoundingBox())
        w, h = r0[2] - r0[0], r0[3] - r0[1]
        ax, ay = (anchor[0] + anchor[2]) / 2, (anchor[1] + anchor[3]) / 2
        aw, ah = (anchor[2] - anchor[0]) / 2, (anchor[3] - anchor[1]) / 2
        g = mm(GAP + 0.05)
        for extra in (0, 0.6, 1.2, 2.0, 3.0, 4.5):
            e = mm(extra)
            cands = []
            if "h" in modes:
                cands += [(ax, anchor[3] + g + h / 2 + e, 0), (ax, anchor[1] - g - h / 2 - e, 0),
                          (anchor[2] + g + w / 2 + e, ay, 0), (anchor[0] - g - w / 2 - e, ay, 0)]
            if "u" in modes:
                cands += [(ax, anchor[1] - g - w / 2 - e, 90)]
            if "v" in modes:
                cands += [(anchor[2] + g + h / 2 + e, ay, 90), (anchor[0] - g - h / 2 - e, ay, 90),
                          (ax, anchor[1] - g - w / 2 - e, 90), (ax, anchor[3] + g + w / 2 + e, 90)]
            if "h" in modes and extra:
                for sx in (-1, 1):
                    for sy in (-1, 1):
                        cands.append((ax + sx * (aw + w / 2 + e / 2), ay + sy * (ah + h / 2 + g + e / 2), 0))
            for cx, cy, ang in cands:
                r = self.try_at(t, side, cx, cy, ang)
                if r:
                    self.obst[side].append(r)
                    return True
        return False

    def new_text(self, text, side, height):
        t = pcbnew.PCB_TEXT(self.board)
        t.SetText(text)
        self.style(t, side, height)
        return t


def main():
    board = pcbnew.LoadBoard(P.PCB)
    # 1. nettoyage des textes posés par un lancement précédent
    for d in list(board.GetDrawings()):
        if d.GetClass() in ("PCB_TEXT", "PCB_SHAPE") and d.GetLayer() in (pcbnew.F_SilkS, pcbnew.B_SilkS):
            board.Delete(d)
    s = Silk(board)
    failed = []

    # 2. légendes fixes
    for text, x, y, side, height, angle in FIXED:
        t = s.new_text(text, side, height)
        c = P.to_kicad(x, y)
        r = s.try_at(t, side, c.x, c.y, angle)
        if r:
            s.obst[side].append(r)
            board.Add(t)
        else:
            failed.append("légende fixe « %s »" % text)

    # 3. légendes attachées
    for ref, text, height, modes in ATTACHED:
        fp = board.FindFootprintByReference(ref)
        t = s.new_text(text, side_of(fp), height)
        if s.place_near(t, side_of(fp), s.boxes[ref], modes):
            board.Add(t)
        else:
            failed.append("légende « %s » de %s" % (text, ref))
    for n, text in FRISE_MARKS.items():
        fp = board.FindFootprintByReference("D%d" % n)
        t = s.new_text(text, "F", 1.0)
        b = s.boxes["D%d" % n]
        r = s.try_at(t, "F", (b[0] + b[2]) / 2, b[1] - mm(GAP + 0.85), 0)    # au-dessus de la LED
        if r:
            s.obst["F"].append(r)
            board.Add(t)
        else:
            failed.append("repère de frise « %s »" % text)

    # 4. références : les plus gros composants d'abord, puis les LED, puis les passifs
    s.obst["F"] += s.via_rects
    s.obst["B"] += s.via_rects

    def order(fp):
        ref = fp.GetReference()
        b = s.boxes[ref]
        big = (b[2] - b[0]) * (b[3] - b[1])
        return (0 if ref[0] in "UJB" else 1 if ref[0] == "D" else 2, -big, ref)

    placed = 0
    for fp in sorted(board.GetFootprints(), key=order):
        ref = fp.GetReference()
        f = fp.Reference()
        side = side_of(fp)
        if ref.startswith(NO_REF):
            f.SetLayer(pcbnew.B_Fab if side == "B" else pcbnew.F_Fab)
            f.SetVisible(not ref.startswith("H"))
            continue
        s.style(f, side, TXT_H)
        # LED de la frise : sous la LED uniquement, pour un alignement régulier
        frise = ref[0] == "D" and 31 <= int(ref[1:]) <= 70
        modes = "hv"
        ok = False
        if frise:
            b = s.boxes[ref]
            s.ignore_vias = True      # alignement régulier de la frise : on accepte un trou de via sous le texte
            r = s.try_at(f, side, (b[0] + b[2]) / 2, b[3] + mm(GAP + 0.75), 90)
            s.ignore_vias = False
            if r:
                s.obst[side].append(r)
                ok = True
        if not ok:
            ok = s.place_near(f, side, s.boxes[ref], modes)
        if ok:
            placed += 1
        else:
            f.SetLayer(pcbnew.B_Fab if side == "B" else pcbnew.F_Fab)
            f.SetPosition(fp.GetPosition())
            failed.append("référence " + ref)

    # 5. blocs d'information
    for side, x0, ytop, frame, lines in INFO:
        sgn = -1 if side == "B" else 1
        texts, rects, y = [], [], ytop
        for text, height in lines:
            t = s.new_text(text, side, height)
            r0 = rect(t.GetBoundingBox())
            w = r0[2] - r0[0]
            y -= height * 0.5 + 0.28
            c = P.to_kicad(x0, y)
            r = s.try_at(t, side, c.x + sgn * w / 2, c.y, 0)
            y -= height * 0.5 + 0.28
            if not r:
                texts = None
                why = text + " " + s.why(rect(t.GetBoundingBox()), side)
                break
            texts.append(t); rects.append(r)
        if texts is None:
            failed.append("bloc « %s » : ligne « %s »" % (lines[0][0], why))
            continue
        box = union(rects)
        m = mm(0.5)
        box = (box[0] - m, box[1] - m, box[2] + m, box[3] + m)
        if frame:
            # Tableau : cadre complet s'il a la place, et dans tous les cas un filet sous le titre.
            layer = pcbnew.B_SilkS if side == "B" else pcbnew.F_SilkS
            th = mm(0.1)
            sides = [(box[0] - th, box[1] - th, box[2] + th, box[1] + th), (box[0] - th, box[3] - th, box[2] + th, box[3] + th),
                     (box[0] - th, box[1] - th, box[0] + th, box[3] + th), (box[2] - th, box[1] - th, box[2] + th, box[3] + th)]
            vias = set(s.via_rects)                  # un trait peut passer sur un trou de via
            hard = [o for o in s.obst[side] if o not in vias]
            if all(not any(hit(q, o, GAP) for o in hard) for q in sides):
                g = pcbnew.PCB_SHAPE(board)
                g.SetShape(pcbnew.SHAPE_T_RECT)
                g.SetStart(pcbnew.VECTOR2I(int(box[0]), int(box[1]))); g.SetEnd(pcbnew.VECTOR2I(int(box[2]), int(box[3])))
                g.SetLayer(layer); g.SetWidth(mm(0.15))
                board.Add(g)
            else:
                print("bloc « %s » : pas la place pour le cadre, filet seul" % lines[0][0])
            h = (rects[0][3] + rects[1][1]) // 2      # filet entre le titre et la première ligne
            u = pcbnew.PCB_SHAPE(board)
            u.SetShape(pcbnew.SHAPE_T_SEGMENT)
            u.SetStart(pcbnew.VECTOR2I(int(box[0] + m), int(h))); u.SetEnd(pcbnew.VECTOR2I(int(box[2] - m), int(h)))
            u.SetLayer(layer); u.SetWidth(mm(0.15))
            board.Add(u)
        for t in texts:
            board.Add(t)
        s.obst[side].append(box)

    # 6. QR code
    sys.path.insert(0, os.path.join(os.path.dirname(pcbnew.__file__), "..", "..", "..", "share", "kicad", "scripting", "plugins"))
    sys.path.insert(0, r"C:\Program Files\KiCad.0\share\kicad\scripting\plugins")
    import kicad_qrcode as qrc
    qr = qrc.QRCode.getMinimumQRCode(QR_TEXT, qrc.ErrorCorrectLevel.M)
    n = qr.getModuleCount()
    size = mm((n + 2 * QR_QUIET) * QR_MODULE)
    best = None
    for xi in range(1, int(P.BOARD_W) - 1):
        for yi in range(1, int(P.BOARD_H) - 1):
            c = P.to_kicad(xi, yi)
            r = (c.x - size // 2, c.y - size // 2, c.x + size // 2, c.y + size // 2)
            if s.free(r, "B"):
                d = (xi - QR_NEAR[0]) ** 2 + (yi - QR_NEAR[1]) ** 2
                if best is None or d < best[0]:
                    best = (d, r, xi, yi)
    if best is None:
        failed.append("QR code (aucun carré libre de %.1f mm)" % pcbnew.ToMM(size))
    else:
        _, r, xi, yi = best
        m = mm(QR_MODULE)

        def white(c0, c1, row):          # colonnes c0..c1 (marge comprise), lues depuis la face arrière
            g = pcbnew.PCB_SHAPE(board)
            g.SetShape(pcbnew.SHAPE_T_RECT)
            g.SetStart(pcbnew.VECTOR2I(int(r[2] - (c1 + 1) * m), int(r[1] + row * m)))
            g.SetEnd(pcbnew.VECTOR2I(int(r[2] - c0 * m), int(r[1] + (row + 1) * m)))
            g.SetLayer(pcbnew.B_SilkS); g.SetWidth(0); g.SetFilled(True)
            board.Add(g)

        tot = n + 2 * QR_QUIET
        for row in range(tot):
            light = [not (QR_QUIET <= row < QR_QUIET + n and QR_QUIET <= c < QR_QUIET + n
                          and qr.isDark(row - QR_QUIET, c - QR_QUIET)) for c in range(tot)]
            c = 0
            while c < tot:
                if light[c]:
                    c0 = c
                    while c + 1 < tot and light[c + 1]:
                        c += 1
                    white(c0, c, row)
                c += 1
        s.obst["B"].append(r)
        t = s.new_text(QR_CAPTION, "B", 1.0)
        if s.place_near(t, "B", r, "h"):
            board.Add(t)
        else:
            failed.append("légende du QR code")
        t = s.new_text(QR_LICENSE, "B", 1.0)
        if s.place_near(t, "B", r, "h"):
            board.Add(t)
        else:
            failed.append("mention de licence")
        print("QR code : %d x %d modules, %.1f mm de côté, centre X %d Y %d" % (n, n, pcbnew.ToMM(size), xi, yi))

    print("%d références posées en sérigraphie" % placed)
    for x in failed:
        print("NON POSÉ :", x)
    print("%d texte(s) non posé(s)" % len(failed))
    if "--check" not in sys.argv:
        out = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else P.PCB
        pcbnew.SaveBoard(out, board)
        print("carte enregistrée")


if __name__ == "__main__":
    main()
