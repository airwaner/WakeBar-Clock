"""plot.py - image PNG d'une fenêtre de la carte (cuivre des faces avant et arrière), pour contrôle.

Usage : python scripts/plot.py sortie.png [x0 Y0 x1 Y1] [px_par_mm] [F|B|FB]
Coordonnées du dossier (origine coin inférieur gauche, Y vers le haut). Vue de dessus (face avant),
la face arrière est donc vue « par transparence ».
Couleurs : rouge = F.Cu, bleu = B.Cu, pastilles plus claires, vias en jaune, interdits en gris.
"""
import os, struct, sys, zlib
import numpy as np
import pcbnew

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PCB = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants", "Horloge-Frise-Reveil-Enfants.kicad_pcb")
out = sys.argv[1]
a = sys.argv[2:]
x0, Y0, x1, Y1 = (float(v) for v in a[:4]) if len(a) >= 4 else (0, 0, 152, 64)
S = float(a[4]) if len(a) >= 5 else 10
show = a[5] if len(a) >= 6 else "FB"
y0, y1 = 64 - Y1, 64 - Y0
Wp, Hp = int((x1 - x0) * S), int((y1 - y0) * S)
img = np.zeros((Hp, Wp, 3), np.float32) + 0.06
mm = pcbnew.ToMM
board = pcbnew.LoadBoard(PCB)


def window(bx0, by0, bx1, by1):
    i0 = max(0, int((bx0 - x0) * S) - 1); i1 = min(Wp, int((bx1 - x0) * S) + 2)
    j0 = max(0, int((by0 - y0) * S) - 1); j1 = min(Hp, int((by1 - y0) * S) + 2)
    if i1 <= i0 or j1 <= j0:
        return None
    X, Y = np.meshgrid(x0 + (np.arange(i0, i1) + 0.5) / S, y0 + (np.arange(j0, j1) + 0.5) / S)
    return i0, i1, j0, j1, X, Y


def paint(w, mask, col, alpha=1.0):
    i0, i1, j0, j1, X, Y = w
    sub = img[j0:j1, i0:i1]
    sub[mask] = sub[mask] * (1 - alpha) + np.array(col, np.float32) * alpha


def seg(ax, ay, bx, by, hw, col, alpha=0.85):
    w = window(min(ax, bx) - hw, min(ay, by) - hw, max(ax, bx) + hw, max(ay, by) + hw)
    if w is None:
        return
    X, Y = w[4], w[5]
    vx, vy = bx - ax, by - ay
    L2 = vx * vx + vy * vy
    t = np.clip(((X - ax) * vx + (Y - ay) * vy) / L2, 0, 1) if L2 > 1e-12 else 0
    paint(w, np.hypot(X - (ax + t * vx), Y - (ay + t * vy)) <= hw, col, alpha)


COL = {pcbnew.F_Cu: (0.9, 0.15, 0.15), pcbnew.B_Cu: (0.2, 0.4, 1.0)}
PADCOL = {pcbnew.F_Cu: (1.0, 0.55, 0.5), pcbnew.B_Cu: (0.55, 0.75, 1.0)}
want = [l for l, k in ((pcbnew.B_Cu, "B"), (pcbnew.F_Cu, "F")) if k in show]
for z in list(board.Zones()) + [z for fp in board.GetFootprints() for z in fp.Zones()]:
    if z.GetIsRuleArea():
        bb = z.Outline().BBox()
        w = window(mm(bb.GetLeft()) - 100, mm(bb.GetTop()) - 50, mm(bb.GetRight()) - 100, mm(bb.GetBottom()) - 50)
        if w:
            paint(w, np.ones(w[4].shape, bool), (0.3, 0.3, 0.3), 0.6)
for layer in want:
    for fp in board.GetFootprints():
        for p in fp.Pads():
            if not p.IsOnLayer(layer):
                continue
            bb = p.GetBoundingBox()
            w = window(mm(bb.GetLeft()) - 100, mm(bb.GetTop()) - 50, mm(bb.GetRight()) - 100, mm(bb.GetBottom()) - 50)
            if w:
                X, Y = w[4], w[5]
                m = (X >= mm(bb.GetLeft()) - 100) & (X <= mm(bb.GetRight()) - 100) & (Y >= mm(bb.GetTop()) - 50) & (Y <= mm(bb.GetBottom()) - 50)
                paint(w, m, PADCOL[layer], 0.8)
    for t in board.GetTracks():
        if t.GetClass() == "PCB_VIA" or t.GetLayer() != layer:
            continue
        s, e = t.GetStart(), t.GetEnd()
        seg(mm(s.x) - 100, mm(s.y) - 50, mm(e.x) - 100, mm(e.y) - 50, mm(t.GetWidth()) / 2, COL[layer])
for t in board.GetTracks():
    if t.GetClass() == "PCB_VIA":
        p = t.GetPosition()
        seg(mm(p.x) - 100, mm(p.y) - 50, mm(p.x) - 100, mm(p.y) - 50, 0.3, (1.0, 0.9, 0.1), 1.0)
        seg(mm(p.x) - 100, mm(p.y) - 50, mm(p.x) - 100, mm(p.y) - 50, 0.15, (0.0, 0.0, 0.0), 1.0)

raw = (np.clip(img, 0, 1) * 255).astype(np.uint8)
data = b"".join(b"\x00" + raw[j].tobytes() for j in range(Hp))


def chunk(tag, d):
    return struct.pack(">I", len(d)) + tag + d + struct.pack(">I", zlib.crc32(tag + d) & 0xffffffff)


open(out, "wb").write(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", Wp, Hp, 8, 2, 0, 0, 0))
                      + chunk(b"IDAT", zlib.compress(data, 6)) + chunk(b"IEND", b""))
print(out, Wp, Hp)
