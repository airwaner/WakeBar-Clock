"""route.py - T9 et T10 : routage complet de la carte et plans d'alimentation.

RELANÇABLE : le script efface toutes les pistes, tous les vias et les zones de cuivre
(pas les zones interdites), puis refait tout. Il ne déplace aucun composant.

Usage (KiCad FERMÉ) :
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts/route.py

Ordre de routage (docs/technique/implantation.md) :
  1. paire USB ESP_DP / ESP_DM, tracée comme une vraie paire couplée sur B.Cu, sans via ;
  2. pavé de masse de U1 ;
  3. nets autour du connecteur J1 (USB_DP, USB_DM, CC1, CC2, VBUS, sortie du fusible) ;
  4. un via vers le plan pour chaque pastille GND et +5V ;
  5. LED_A_DATA, LED_B_DATA ; 6. I²C ; 7. autres signaux ; 8. +3V3 (en pistes) ;
  9. chaînage des LED ;
 10. plans : GND sur In1.Cu (L2), +5V sur In2.Cu (L3).
Moteur : scripts/router.py.
"""
import math, os, sys, time
import pcbnew
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import router as R
from router import G, NX, NY, node

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PCB = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants", "Horloge-Frise-Reveil-Enfants.kicad_pcb")
VERBOSE = "-v" in sys.argv
UNTIL = sys.argv[sys.argv.index("--until") + 1] if "--until" in sys.argv else None
OUT = sys.argv[sys.argv.index("--out") + 1] if "--out" in sys.argv else PCB
LAYER = [pcbnew.F_Cu, pcbnew.B_Cu]
WIDTH = {"t20": 0.2, "t30": 0.3, "t50": 0.5}

# Paire USB : calculateur d'impédance JLCPCB, empilage JLC04161H-7628, 90 ohms différentiel,
# couche externe référencée au plan voisin (préimprégné 7628 de 0,2104 mm) :
# largeur 11,44 mil = 0,29 mm pour un écartement de 8 mil = 0,20 mm. Relevé le 2026-11-15.
USB_W, USB_GAP = 0.29, 0.20

POWER = ("GND", "+5V")                 # nets reliés aux plans internes par des vias
WIDE = ("+3V3", "VBUS", "Net-(F1-Pad2)")   # nets routés en 0,5 mm là où la pastille le permet
JOIN = ("U1", "U7", "U4", "J1", "U6", "U3")  # composants dont les pastilles d'alim peuvent partager un via
TWO_VIAS = ("FB1", "C1", "C45", "C2", "C3", "U2", "C5", "C39", "C40", "C41", "C42")

board = pcbnew.LoadBoard(PCB)
mm = pcbnew.ToMM
t0 = time.time()


def P(x, y):
    return pcbnew.VECTOR2I(pcbnew.FromMM(100 + x), pcbnew.FromMM(50 + y))


def D(x, Y):
    """Coordonnées du dossier (Y vers le haut) -> repère interne (Y vers le bas)."""
    return (x, 64.0 - Y)


# ---- 0. nettoyage ----------------------------------------------------------------------
for t in list(board.GetTracks()):
    board.Delete(t)
for z in list(board.Zones()):
    if not z.GetIsRuleArea():
        board.Delete(z)

# ---- 1. relevé des obstacles -----------------------------------------------------------
grid = R.Grid()
grid.add_kind("usb", USB_W + USB_GAP / 2 + R.CLR + 0.03)   # paire entière, vue comme une piste large
grid.init_via_edges()


class Pad:
    pass


pads = []
byref = {}
for fp in board.GetFootprints():
    ref = fp.GetReference()
    for p in fp.Pads():
        on = [l for l in (0, 1) if p.IsOnLayer(LAYER[l])]
        a = p.GetAttribute()
        q = Pad()
        q.ref, q.num = ref, p.GetNumber()
        q.net, q.netname = p.GetNetCode(), p.GetNetname()
        pos = p.GetPosition()
        q.x, q.y = mm(pos.x) - 100, mm(pos.y) - 50
        bb = p.GetBoundingBox()
        q.rect = (mm(bb.GetLeft()) - 100, mm(bb.GetTop()) - 50, mm(bb.GetRight()) - 100, mm(bb.GetBottom()) - 50)
        q.w, q.h = q.rect[2] - q.rect[0], q.rect[3] - q.rect[1]
        q.layers = on
        q.th = a == pcbnew.PAD_ATTRIB_PTH
        q.npth = a == pcbnew.PAD_ATTRIB_NPTH
        q.drill = mm(p.GetDrillSize().x)
        pads.append(q)
        byref.setdefault((ref, q.num), []).append(q)

for q in pads:
    if q.npth or (q.drill > 0 and not q.layers):
        c = ("circ", q.x, q.y, q.drill / 2)
        grid.block(c, -1, [0, 1], clr=0.27)
        continue
    if not q.layers:
        continue
    net = q.net if q.net > 0 else -1
    shape = ("rect",) + q.rect
    if q.th:
        grid.block(shape, net, [0, 1])
        grid._stamp(grid.via, ("circ", q.x, q.y, q.drill / 2), R.VIA_DRILL / 2 + 0.27, -1)
    else:
        grid.block(shape, net, q.layers, via_extra=R.VIA_R + 0.10)   # pas de via sur une pastille CMS


def rule_areas():
    for z in board.Zones():
        if z.GetIsRuleArea():
            yield z
    for fp in board.GetFootprints():
        for z in fp.Zones():
            if z.GetIsRuleArea():
                yield z


for z in rule_areas():
    bb = z.Outline().BBox()
    x0, y0, x1, y1 = mm(bb.GetLeft()) - 100, mm(bb.GetTop()) - 50, mm(bb.GetRight()) - 100, mm(bb.GetBottom()) - 50
    if z.GetZoneName().startswith("Vis_"):
        shape = ("circ", (x0 + x1) / 2, (y0 + y1) / 2, (x1 - x0) / 2)
    else:
        shape = ("rect", x0, y0, x1, y1)
    ls = z.GetLayerSet()
    on = [l for l in (0, 1) if ls.Contains(LAYER[l])]
    grid.block(shape, -1, on, clr=0.03, via=False)
    grid.block_inner(shape, 0.03)

netcode = {q.netname: q.net for q in pads if q.net > 0}
netname = {v: k for k, v in netcode.items()}
stats = {"tracks": 0, "vias": 0, "fail": []}


# ---- 2. primitives ----------------------------------------------------------------------
def add_track(net, l, x0, y0, x1, y1, w):
    if math.hypot(x1 - x0, y1 - y0) < 1e-6:
        return
    t = pcbnew.PCB_TRACK(board)
    t.SetStart(P(x0, y0)); t.SetEnd(P(x1, y1)); t.SetWidth(pcbnew.FromMM(w))
    t.SetLayer(LAYER[l]); t.SetNetCode(net)
    board.Add(t)
    grid.block(("seg", x0, y0, x1, y1, w / 2), net, [l])
    stats["tracks"] += 1


def add_via(net, x, y):
    v = pcbnew.PCB_VIA(board)
    v.SetPosition(P(x, y))
    v.SetViaType(pcbnew.VIATYPE_THROUGH)
    v.SetLayerPair(pcbnew.F_Cu, pcbnew.B_Cu)
    try:
        v.SetWidth(pcbnew.F_Cu, pcbnew.FromMM(R.VIA_D))
    except TypeError:
        v.SetWidth(pcbnew.FromMM(R.VIA_D))
    v.SetDrill(pcbnew.FromMM(R.VIA_DRILL))
    v.SetNetCode(net)
    board.Add(v)
    grid.block(("circ", x, y, R.VIA_R), net, [0, 1], via_extra=0.5)
    i, j = node(x, y)
    grid.anchors.setdefault(net, set()).update({(0, i, j), (1, i, j)})
    stats["vias"] += 1


def polyline(net, l, pts, w):
    for a, b in zip(pts, pts[1:]):
        add_track(net, l, a[0], a[1], b[0], b[1], w)


def pad_node(q, kind, l):
    """Noeud de grille où accrocher une piste sur la pastille : le plus proche du centre,
    à l'intérieur du cuivre, et praticable pour cette largeur."""
    m = 0.25 * min(q.w, q.h)
    x0, y0, x1, y1 = q.rect[0] + m, q.rect[1] + m, q.rect[2] - m, q.rect[3] - m
    arr = grid.maps[kind][l]
    best = None
    for i in range(int(math.ceil(x0 / G - 1e-9)), int(math.floor(x1 / G + 1e-9)) + 1):
        for j in range(int(math.ceil(y0 / G - 1e-9)), int(math.floor(y1 / G + 1e-9)) + 1):
            if arr[j, i] not in (0, q.net):
                continue
            d = math.hypot(i * G - q.x, j * G - q.y)
            if best is None or d < best[0]:
                best = (d, i, j)
    if best is None:
        return None
    return best[1], best[2]


def jog(q, l, n, w):
    """Petit raccord entre le noeud de grille et le centre exact de la pastille, s'il est proche."""
    x, y = n[0] * G, n[1] * G
    d = math.hypot(x - q.x, y - q.y)
    if 1e-6 < d <= 0.08:
        add_track(q.net, l, q.x, q.y, x, y, w)


def commit(net, path, end_via, kind):
    w = WIDTH[kind]
    runs, vias = R.simplify(path)
    for l, pts in runs:
        polyline(net, l, [(i * G, j * G) for i, j in pts], w)
    for i, j in vias:
        add_via(net, i * G, j * G)
    if end_via:
        add_via(net, path[-1][1] * G, path[-1][2] * G)
    grid.anchors.setdefault(net, set()).update(path)


def box(points, margin):
    xs = [p[0] for p in points]; ys = [p[1] for p in points]
    return (max(0, min(xs) - margin), max(0, min(ys) - margin), min(NX - 1, max(xs) + margin), min(NY - 1, max(ys) + margin))


def pad_kind(q, wide):
    return "t50" if wide and min(q.w, q.h) >= 0.6 else "t20"


class Net:
    """Un net à relier. Chaque pastille démarre seule dans son groupe ; on fusionne les groupes
    en reliant à chaque fois les deux pastilles les plus proches qui ne sont pas encore reliées."""

    def __init__(self, name, lcost=(0, 0), via_cost=60, wide=False):
        self.name, self.lcost, self.via_cost, self.wide = name, lcost, via_cost, wide
        self.net = netcode[name]
        self.groups = []
        for q in pads:
            if q.net != self.net or not q.layers:
                continue
            anc = set()
            for l in q.layers:
                for kind in ("t20", "t50"):
                    n = pad_node(q, kind, l)
                    if n:
                        anc.add((l,) + tuple(n))
                if not anc:
                    anc.add((l,) + node(q.x, q.y))
            anc |= set(EXTRA.get(name, {}).get((q.ref, q.num), []))
            self.groups.append({"pads": [q], "anc": anc})
        for linked in PRELINKED.get(name, []):       # pastilles déjà reliées à la main
            keep = [g for g in self.groups if (g["pads"][0].ref, g["pads"][0].num) not in linked]
            gone = [g for g in self.groups if (g["pads"][0].ref, g["pads"][0].num) in linked]
            if gone:
                keep.append({"pads": [q for g in gone for q in g["pads"]], "anc": set().union(*[g["anc"] for g in gone])})
            self.groups = keep
        self.skip = set()

    def big(self, q):
        return min(q.w, q.h) >= 0.6

    def step(self, maxdist):
        best = None
        for a in range(len(self.groups)):
            for b in range(a + 1, len(self.groups)):
                for qa in self.groups[a]["pads"]:
                    for qb in self.groups[b]["pads"]:
                        if (id(qa), id(qb)) in self.skip:
                            continue
                        d = math.hypot(qa.x - qb.x, qa.y - qb.y)
                        if d <= maxdist and (best is None or d < best[0]):
                            best = (d, a, b, qa, qb)
        if best is None:
            return False
        _, a, b, qa, qb = best
        ga, gb = self.groups[a], self.groups[b]
        kinds = ("t50", "t20") if self.wide and self.big(qa) and self.big(qb) else ("t20",)
        for kind in kinds:
            ok = lambda n: grid.maps[kind][n[0]][n[2], n[1]] in (0, self.net)
            src = [n for n in ga["anc"] if ok(n)]
            tgt = {n for n in gb["anc"] if ok(n)}
            if not src or not tgt:
                continue
            hp = min(tgt, key=lambda n: math.hypot(n[1] * G - qa.x, n[2] * G - qa.y))[1:]
            kw = dict(lcost=self.lcost, via_cost=self.via_cost, hpoint=hp)
            bb = box([node(qa.x, qa.y), node(qb.x, qb.y)], 150)
            d0 = math.hypot(qa.x - qb.x, qa.y - qb.y) / G
            tq = time.time()
            if VERBOSE:
                print("    %s %s.%s-%s.%s %s d=%.1f src=%d tgt=%d" % (self.name, qa.ref, qa.num, qb.ref, qb.num, kind, d0 * G, len(src), len(tgt)), flush=True)
            res = (grid.search(self.net, kind, src, tgt, bbox=bb, max_cost=25 * d0 + 1000, **kw)
                   or grid.search(self.net, kind, src, tgt, max_cost=40 * d0 + 2000, **kw))
            if time.time() - tq > 5:
                print("    lent : %s %s.%s-%s.%s %s %.0f s" % (self.name, qa.ref, qa.num, qb.ref, qb.num, kind, time.time() - tq), flush=True)
            if res is None:
                continue
            path = res[0]
            commit(self.net, path, False, kind)
            for end in (path[0], path[-1]):          # raccord au centre exact de la pastille
                for q in ga["pads"] + gb["pads"]:
                    if end[0] in q.layers:
                        jog(q, end[0], (end[1], end[2]), WIDTH[kind])
            ga["pads"] += gb["pads"]
            ga["anc"] |= gb["anc"] | set(path)
            for l, i, j in path:                      # un via appartient aux deux couches
                pass
            runs, vias = R.simplify(path)
            for i, j in vias:
                ga["anc"] |= {(0, i, j), (1, i, j)}
            del self.groups[b]
            return True
        self.skip.add((id(qa), id(qb))); self.skip.add((id(qb), id(qa)))
        return True

    def run(self, maxdist=1e9):
        while len(self.groups) > 1 and self.step(maxdist):
            pass
        return self

    def report(self):
        if len(self.groups) > 1:
            main = max(self.groups, key=lambda g: len(g["pads"]))
            for g in self.groups:
                if g is not main:
                    msg = "%s : %s non relié" % (self.name, ", ".join("%s.%s" % (q.ref, q.num) for q in g["pads"]))
                    stats["fail"].append(msg); print("  ECHEC", msg, flush=True)


NETS = {}


FROZEN = False


def route_net(name, maxdist=1e9, **kw):
    if FROZEN:
        return
    if name not in NETS:
        NETS[name] = Net(name, **kw)
    NETS[name].run(maxdist)


def power_pad(q, own_via):
    """Relie une pastille GND ou +5V au plan : un via au plus près, ou (own_via faux) un
    raccord au cuivre du même net déjà relié au plan si c'est plus court."""
    net = q.net
    l = q.layers[0]
    anc = grid.anchors.setdefault(net, set())
    for kind in dict.fromkeys((pad_kind(q, True), "t20")):
        n = pad_node(q, kind, l)
        if n is None:
            continue
        src = [(l,) + tuple(n)]
        if src[0] in anc and not own_via:
            return True
        attempts = [((), 0, 120)] if own_via else []
        attempts.append(({a for a in anc if a[0] == l}, 45, 400))
        for targets, vg, mc in attempts:
            res = grid.search(net, kind, src, targets, layers=(l,), allow_via=False, via_goal=vg,
                              max_cost=mc, tight=False)
            if res:
                path, end_via = res
                commit(net, path, end_via, kind)
                jog(q, l, n, WIDTH[kind])
                return True
    stats["fail"].append("%s : %s.%s sans via" % (q.netname, q.ref, q.num))
    print("  ECHEC alim", q.netname, q.ref, q.num)
    return False


def checkpoint(name):
    """Pour la mise au point : --until NOM arrête le script après l'étape NOM et enregistre."""
    global FROZEN
    if UNTIL == "fanout" and name == "j1":     # essai d'un autre routeur : on s'arrête aux tracés
        FROZEN = True                           # manuels et aux vias d'alimentation, mais on garde les plans
        return
    if UNTIL == name:
        board.Save(OUT)
        sys.exit("arrêt demandé après « %s »" % name)


# ---- 3. paire USB côté ESP32 ------------------------------------------------------------
print("USB…")
DP, DM = netcode["ESP_DP"], netcode["ESP_DM"]
off = (USB_W + USB_GAP) / 2
# Axe de la paire, en coordonnées du dossier. Tracé imposé : sortie de U3 vers l'ouest, descente
# en diagonale pour passer AU SUD de J1 (au nord, la paire couperait l'arrivée VBUS vers le fusible),
# traversée de la carte à Y = 16 dans le couloir libre entre la frise (Y = 7) et les digits,
# remontée en diagonale puis à la verticale jusqu'aux pastilles 26 et 27 de U1.
USB_AXIS = [(132.6, 19.4), (131.9, 19.4), (131.4, 19.4), (128.0, 16.0), (22.0, 16.0), (13.8, 24.2), (13.8, 25.9)]
center = [D(x, y) for x, y in USB_AXIS]
for (x0, y0), (x1, y1) in zip(center[1:], center[2:]):      # l'axe doit être libre sur toute sa longueur
    n = int(math.hypot(x1 - x0, y1 - y0) / 0.05) + 1
    for k in range(n + 1):
        i, j = node(x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n)
        if grid.maps["usb"][1][j, i] not in (0, DP, DM):
            sys.exit("paire USB : axe occupé en X = %.1f, Y = %.1f (dossier)" % (i * G, 64 - j * G))
left, right = R.offset_polyline(center, off), R.offset_polyline(center, -off)
# au départ, DM est côté nord (Y dossier le plus grand = y interne le plus petit)
tr_dm, tr_dp = (left, right) if left[0][1] < right[0][1] else (right, left)
tr_dm, tr_dp = tr_dm[1:], tr_dp[1:]      # le premier point n'a servi qu'à orienter
dm_fan = [D(134.95, 18.85), D(134.95, 19.7), D(134.65, 20.0), D(tr_dm[0][0] + (20.0 - (64 - tr_dm[0][1])), 20.0)]
# D- fait un détour par l'intérieur du boîtier de U3 : D+ reçoit une petite boucle sous U3 pour
# compenser, et les deux pistes restent appariées à mieux que 2 mm (consigne de docs/technique/implantation.md).
dp_fan = [D(133.05, 18.85), D(133.05, 18.1), D(132.75, 17.8), D(132.5, 17.8), D(132.2, 18.1),
          D(132.2, (64 - tr_dp[0][1]) - (132.2 - tr_dp[0][0]))]
polyline(DM, 1, dm_fan + tr_dm + [D(14.2, 26.055), D(14.2, 27.1)], USB_W)
polyline(DP, 1, dp_fan + tr_dp + [D(13.4, 26.055), D(13.4, 27.1)], USB_W)


def plen(pts):
    return sum(math.hypot(b[0] - a[0], b[1] - a[1]) for a, b in zip(pts, pts[1:]))


usb_len = (plen(dp_fan + tr_dp + [D(13.4, 26.055), D(13.4, 27.1)]), plen(dm_fan + tr_dm + [D(14.2, 26.055), D(14.2, 27.1)]))
print("  ESP_DP %.2f mm, ESP_DM %.2f mm, écart %.2f mm" % (usb_len[0], usb_len[1], abs(usb_len[0] - usb_len[1])))

# ---- 4. pavé de masse de U1 : 9 pastilles reliées en grille, 4 vias vers le plan ---------
GND = netcode["GND"]
ep = byref[("U1", "49")]
xs = sorted({round(q.x, 3) for q in ep}); ys = sorted({round(q.y, 3) for q in ep})
for y in ys:
    add_track(GND, 1, xs[0], y, xs[-1], y, 0.5)
for x in xs:
    add_track(GND, 1, x, ys[0], x, ys[-1], 0.5)
for x, y in (((xs[0] + xs[1]) / 2, ys[1]), ((xs[1] + xs[2]) / 2, ys[1]), (xs[1], (ys[0] + ys[1]) / 2), (xs[1], (ys[1] + ys[2]) / 2)):
    add_via(GND, x, y)
for q in ep:
    i, j = node(q.x, q.y)
    grid.anchors[GND].add((1, i, j))
for q in pads:                            # pattes traversantes de J1 : déjà dans le plan
    if q.th and q.netname in POWER:
        i, j = node(q.x, q.y)
        grid.anchors.setdefault(q.net, set()).update({(0, i, j), (1, i, j)})

# ---- 4 bis. U7 (LIS2DH12, pastilles de 0,28 mm au pas de 0,5 mm) : sortie dessinée à la main ----
# Laissé au routeur, ce boîtier s'enferme lui-même (une piste d'alimentation fait le tour des
# pastilles de signal). Ici : +3V3 (2, 9, 10) et GND (3, 5, 6, 7, 8) reliés par l'intérieur du
# boîtier, puis menés à C44, dont les deux pastilles sont à 3 mm. Le via de masse est celui de C44.
def pp(ref, num):
    q = byref[(ref, num)][0]
    return (q.x, q.y)


V33 = netcode["+3V3"]
polyline(V33, 1, [pp("U7", "2"), pp("U7", "9")], 0.2)
polyline(V33, 1, [pp("U7", "10"), pp("U7", "9"), D(75.75, 48.3), D(78.6, 48.3), D(79.5, 49.2), pp("C44", "1")], 0.2)
polyline(GND, 1, [pp("U7", "3"), pp("U7", "8"), pp("U7", "7")], 0.2)
x8 = pp("U7", "8")[0]
polyline(GND, 1, [(x8, pp("U7", "6")[1]), pp("U7", "6")], 0.2)
polyline(GND, 1, [(x8, pp("U7", "5")[1]), pp("U7", "5"), D(77.6, 50.25), D(78.13, 50.78), pp("C44", "2")], 0.2)
def mcheck(net, l, x, y, kind):
    i, j = node(x, y)
    if grid.maps[kind][l][j, i] not in (0, net):
        print("  ATTENTION tracé manuel : %s gêné en X = %.2f, Y = %.2f (dossier)" % (netname[net], x, 64 - y))
        return False
    return True


def mpoly(net, pts, w, l=1):
    """Tracé manuel, points en coordonnées du dossier (ou tuples ('i', x, y) déjà internes)."""
    q = [(p[1], p[2]) if p[0] == "i" else D(p[0], p[1]) for p in pts]
    kind = "t20" if w <= 0.2 else ("t30" if w <= 0.3 else "t50")
    for (x0, y0), (x1, y1) in zip(q, q[1:]):
        n = int(math.hypot(x1 - x0, y1 - y0) / 0.1) + 1
        for k in range(n + 1):
            if not mcheck(net, l, x0 + (x1 - x0) * k / n, y0 + (y1 - y0) * k / n, kind):
                break
    polyline(net, l, q, w)


def mvia(net, x, Y):
    x, y = D(x, Y)
    i, j = node(x, y)
    if grid.via[j, i] not in (0, net):
        print("  ATTENTION via manuel : %s gêné en X = %.2f, Y = %.2f (dossier)" % (netname[net], x, Y))
    add_via(net, i * G, j * G)
    return [(0, i, j), (1, i, j)]


def ip(ref, num):
    q = byref[(ref, num)][0]
    return ("i", q.x, q.y)


def J(num):
    q = byref[("J1", num)][0]
    return (q.x, 64 - q.y)


# Accès de SCL et SDA à U7 : un bout de piste vers le nord-ouest et un vers le nord-est, pour
# qu'aucun des deux ne puisse enfermer l'autre.
SCL, SDA = netcode["/mcu/SCL"], netcode["/mcu/SDA"]
mpoly(SCL, [ip("U7", "1"), (75.25, 51.5), (74.4, 52.3)], 0.2)
mpoly(SDA, [ip("U7", "4"), (76.75, 51.5), (77.6, 52.3)], 0.2)

# ---- 4 ter. J1 (USB-C, pastilles de 0,3 mm au pas de 0,5 mm) et U3 : éventail dessiné à la main --
# Rangée A de J1 côté bas (Y = 19,2), rangée B côté haut (Y = 20,8). Principes :
#  - VBUS : A4-B9 et A9-B4 reliés entre les deux rangées, puis les DEUX colonnes montent vers le
#    fusible F1 en face arrière, en piste de 0,5 mm dès la sortie des pastilles. Aucun via sur VBUS.
#  - D- : A7-B7 reliés en diagonale entre les rangées. D+ : A6 et B6 ont chacun un via, la liaison
#    passe en face avant (inévitable : les deux paires se croisent dans un connecteur USB-C).
#  - CC1 (A5) part vers R1, côté bas, sans via. CC2 (B5) est enfermé par VBUS : un via, puis face avant.
#  - Les liaisons face avant entre vias sont laissées au routeur.
VBUS, CC1, CC2 = netcode["VBUS"], netcode["/power/CC1"], netcode["/power/CC2"]
JDP, JDM, P5 = netcode["/power/USB_DP"], netcode["/power/USB_DM"], netcode["+5V"]
mpoly(VBUS, [J("A4"), J("B9")], 0.25)
mpoly(VBUS, [J("A9"), J("B4")], 0.25)
mpoly(VBUS, [J("B9"), (J("B9")[0], 21.9)], 0.25)
mpoly(VBUS, [(J("B9")[0], 21.9), (J("B9")[0], 27.3)], 0.5)
mpoly(VBUS, [J("B4"), (J("B4")[0], 23.3)], 0.25)
mpoly(VBUS, [(J("B4")[0], 23.3), (J("B9")[0], 23.3)], 0.5)
mpoly(CC1, [J("A5"), (124.25, 18.6), (123.75, 18.1), (123.75, 17.3), (123.35, 16.9), (120.2, 16.9), (119.1, 18.0),
            ip("R1", "1")], 0.2)
mpoly(JDM, [J("A7"), (125.25, 19.75), (124.75, 20.25), J("B7")], 0.2)
mpoly(JDM, [J("A7"), (125.25, 18.5), (125.6, 18.15), (125.6, 17.9)], 0.2)
mpoly(JDP, [J("A6"), (124.75, 18.5), (124.8, 17.9)], 0.2)
mpoly(JDP, [J("B6"), (125.25, 21.3), (124.9, 21.65), (124.7, 21.9)], 0.2)
mpoly(CC2, [J("B5"), (125.75, 21.4), (125.5, 21.65), (125.5, 21.9)], 0.2)
mpoly(CC2, [(120.0, 22.0), ip("R2", "1")], 0.2)
mpoly(JDP, [ip("U3", "1"), (133.05, 21.9), (133.0, 22.4)], 0.2)
mpoly(JDM, [ip("U3", "3"), (134.95, 21.9), (135.0, 22.4)], 0.2)
mpoly(GND, [ip("U3", "2"), (134.0, 22.4)], 0.3)
mpoly(P5, [ip("U3", "5"), (134.0, 17.6)], 0.3)
EXTRA = {
    "/power/USB_DP": {("J1", "A6"): mvia(JDP, 124.8, 17.9), ("J1", "B6"): mvia(JDP, 124.7, 21.9),
                      ("U3", "1"): mvia(JDP, 133.0, 22.4)},
    "/power/USB_DM": {("J1", "A7"): mvia(JDM, 125.6, 17.9), ("U3", "3"): mvia(JDM, 135.0, 22.4)},
    "/power/CC2": {("J1", "B5"): mvia(CC2, 125.5, 21.9), ("R2", "1"): mvia(CC2, 120.0, 22.0)},
    "/mcu/SCL": {("U7", "1"): [(1,) + node(*D(74.4, 52.3))]},
    "/mcu/SDA": {("U7", "4"): [(1,) + node(*D(77.6, 52.3))]},
}
mvia(GND, 134.0, 22.4)
mvia(P5, 134.0, 17.6)
PRELINKED = {
    "+3V3": [{("U7", "2"), ("U7", "9"), ("U7", "10"), ("C44", "1")}],
    "VBUS": [{("J1", "A4"), ("J1", "B9"), ("J1", "A9"), ("J1", "B4"), ("F1", "1")}],
    "/power/CC1": [{("J1", "A5"), ("R1", "1")}],
    "/power/USB_DM": [{("J1", "A7"), ("J1", "B7")}],
}
HANDLED = ("U7", "U3")       # pastilles d'alimentation déjà traitées ci-dessus

# ---- 5. alimentation ---------------------------------------------------------------------
print("alimentation…")
BACK = (4, 0)      # signaux de la face arrière : la face avant coûte plus cher
pw = [q for q in pads if q.netname in POWER and not q.th and q.layers and not (q.ref == "U1" and q.num == "49")
      and q.ref not in HANDLED]
own = [q for q in pw if q.ref not in JOIN]
join = [q for q in pw if q.ref in JOIN]
for q in sorted(join, key=lambda q: (q.ref, q.x, q.y)):             # circuits intégrés d'abord
    power_pad(q, False)
for q in sorted(own, key=lambda q: (min(q.w, q.h), q.x, q.y)):      # puis les petites pastilles
    power_pad(q, True)
    if q.ref in TWO_VIAS:
        power_pad(q, True)
print("  %d vias, %.0f s" % (stats["vias"], time.time() - t0))

checkpoint("alim")

# ---- 6. liaisons locales, puis J1 ---------------------------------------------------------
print("liaisons locales, J1…")
route_net("+3V3", maxdist=8, lcost=BACK, via_cost=150, wide=True)
route_net("VBUS", lcost=BACK, wide=True)
route_net("Net-(F1-Pad2)", lcost=BACK, wide=True)
for n in ("/power/USB_DP", "/power/USB_DM", "/power/CC1", "/power/CC2"):
    route_net(n, lcost=(0, 4), via_cost=300)    # entre les vias posés à la main : par la face avant

checkpoint("j1")

# ---- 7. signaux ---------------------------------------------------------------------------
print("signaux… %.0f s" % (time.time() - t0), flush=True)
for n in ("LED_A_DATA", "LED_B_DATA"):
    route_net(n)
for n in ("/mcu/SCL", "/mcu/SDA"):
    route_net(n, lcost=BACK, via_cost=150)
chain = sorted(n for n in netcode if "/chain_" in n or n.startswith("Net-(D"))


def span(n):
    ps = [q for q in pads if q.net == netcode[n]]
    return max(math.hypot(a.x - b.x, a.y - b.y) for a in ps for b in ps) if len(ps) > 1 else 0


others = [n for n in netcode if n not in NETS and n not in chain and n not in POWER
          and n not in ("ESP_DP", "ESP_DM") and not n.startswith("unconnected")]
for n in sorted(others, key=span):
    route_net(n, lcost=BACK, via_cost=150)
print("  +3V3… %.0f s" % (time.time() - t0), flush=True)
route_net("+3V3")
print("  chaînage… %.0f s" % (time.time() - t0), flush=True)
for n in sorted(chain, key=span):
    route_net(n, lcost=(0, 3))
for n in NETS.values():
    n.report()

# ---- 8. plans ---------------------------------------------------------------------------
def plane(name, layer, net):
    z = pcbnew.ZONE(board)
    z.SetLayer(layer)
    z.SetNetCode(netcode[net])
    z.SetZoneName(name)
    ol = z.Outline()
    ol.NewOutline()
    for x, y in ((0, 0), (152, 0), (152, 64), (0, 64)):
        ol.Append(pcbnew.FromMM(100 + x), pcbnew.FromMM(50 + y))
    z.SetLocalClearance(pcbnew.FromMM(0.2))
    z.SetMinThickness(pcbnew.FromMM(0.2))
    z.SetPadConnection(pcbnew.ZONE_CONNECTION_FULL)
    board.Add(z)
    return z


plane("Plan_GND", pcbnew.In1_Cu, "GND")
plane("Plan_5V", pcbnew.In2_Cu, "+5V")
try:
    pcbnew.ZONE_FILLER(board).Fill(board.Zones())
    print("zones remplies")
except Exception as ex:                    # sinon : kicad-cli pcb drc --refill-zones --save-board
    print("remplissage des zones à faire par kicad-cli :", ex)

board.Save(OUT)
print("%d pistes, %d vias, %d échec(s), %.0f s" % (stats["tracks"], stats["vias"], len(stats["fail"]), time.time() - t0))
for f in stats["fail"]:
    print("  -", f)
