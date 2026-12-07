"""router.py - moteur de routage sur grille pour scripts/route.py.

Principe : la carte est découpée en une grille au pas de 0,1 mm, sur deux couches
(0 = F.Cu, 1 = B.Cu). Pour chaque largeur de piste utilisée, une carte d'occupation dit,
pour chaque noeud, quel net a le droit d'y poser le centre d'une piste :
    0  = libre pour tout le monde
    n  = réservé au net n (on est à moins de « demi-largeur + isolement » de son cuivre)
   -1  = interdit à tous (deux nets différents trop proches, bord de carte, zone interdite)
Une carte de plus (« via ») dit où le centre d'un via traversant est permis.

La recherche de chemin est un A* à 8 directions avec pénalité de virage, virages à 90°
pénalisés, demi-tours interdits.

Repère interne : millimètres, origine au coin supérieur gauche de la carte, Y vers le bas
(x = X_kicad - 100, y = Y_kicad - 50). Attention : ce n'est PAS le repère du dossier
(Y vers le haut) ; conversion y = 64 - Y_dossier.
"""
import collections
import heapq
import math
import numpy as np

G = 0.1                     # pas de grille, mm
W, H = 152.0, 64.0          # carte
NX, NY = int(round(W / G)) + 1, int(round(H / G)) + 1
N = NX * NY

CLR = 0.18                  # isolement utilisé par le routeur (la règle DRC est 0,15)
CLR_PREF = 0.25             # isolement « de confort » : en dessous, le chemin coûte plus cher
EDGE = 0.52                 # cuivre - bord de carte (règle DRC 0,5)
VIA_D, VIA_DRILL = 0.6, 0.3
VIA_R = VIA_D / 2

# (dx, dy) des 8 directions, dans l'ordre trigonométrique : l'écart d'indice donne l'angle
DIRS = [(1, 0), (1, 1), (0, 1), (-1, 1), (-1, 0), (-1, -1), (0, -1), (1, -1)]
STEP = [10, 14, 10, 14, 10, 14, 10, 14]
TURN = [0, 3, 16]           # coût d'un virage de 0°, 45°, 90°
HW = 1.5                    # poids de l'heuristique (> 1 : recherche plus rapide, chemin un peu moins optimal)


def node(x, y):
    return int(round(x / G)), int(round(y / G))


class Grid:
    def __init__(self):
        self.kinds = {}      # nom -> rayon (demi-largeur + isolement)
        self.maps = {}       # nom -> [couche0, couche1]
        self.via = np.zeros((NY, NX), np.int32)
        self.add_kind("t20", 0.10 + CLR)
        self.add_kind("t20p", 0.10 + CLR_PREF)
        self.add_kind("t30", 0.15 + CLR)
        self.add_kind("t50", 0.25 + CLR)
        self.anchors = {}    # net -> set((couche, i, j)) : noeuds déjà en cuivre de ce net

    def add_kind(self, name, radius):
        self.kinds[name] = radius
        self.maps[name] = [np.zeros((NY, NX), np.int32) for _ in range(2)]
        for a in self.maps[name]:
            m = radius - CLR + EDGE          # demi-largeur + garde au bord
            k = int(math.ceil(m / G - 1e-9))
            a[:k, :] = -1; a[-k:, :] = -1; a[:, :k] = -1; a[:, -k:] = -1

    def init_via_edges(self):
        k = int(math.ceil((VIA_R + EDGE) / G - 1e-9))
        a = self.via
        a[:k, :] = -1; a[-k:, :] = -1; a[:, :k] = -1; a[:, -k:] = -1

    # ---- géométrie -------------------------------------------------------------------
    @staticmethod
    def _window(bbox, R):
        x0, y0, x1, y1 = bbox
        i0 = max(0, int(math.ceil((x0 - R) / G - 1e-9))); i1 = min(NX - 1, int(math.floor((x1 + R) / G + 1e-9)))
        j0 = max(0, int(math.ceil((y0 - R) / G - 1e-9))); j1 = min(NY - 1, int(math.floor((y1 + R) / G + 1e-9)))
        if i1 < i0 or j1 < j0:
            return None
        X, Y = np.meshgrid(np.arange(i0, i1 + 1) * G, np.arange(j0, j1 + 1) * G)
        return i0, i1, j0, j1, X, Y

    @staticmethod
    def _dist(shape, X, Y):
        t = shape[0]
        if t == "rect":
            _, x0, y0, x1, y1 = shape
            dx = np.maximum(np.maximum(x0 - X, X - x1), 0)
            dy = np.maximum(np.maximum(y0 - Y, Y - y1), 0)
            return np.hypot(dx, dy)
        if t == "circ":
            _, cx, cy, r = shape
            return np.hypot(X - cx, Y - cy) - r
        _, x0, y0, x1, y1, hw = shape          # "seg"
        vx, vy = x1 - x0, y1 - y0
        L2 = vx * vx + vy * vy
        if L2 < 1e-12:
            return np.hypot(X - x0, Y - y0) - hw
        t_ = np.clip(((X - x0) * vx + (Y - y0) * vy) / L2, 0, 1)
        return np.hypot(X - (x0 + t_ * vx), Y - (y0 + t_ * vy)) - hw

    @staticmethod
    def _bbox(shape):
        t = shape[0]
        if t == "rect":
            return shape[1:5]
        if t == "circ":
            return shape[1] - shape[3], shape[2] - shape[3], shape[1] + shape[3], shape[2] + shape[3]
        hw = shape[5]
        return (min(shape[1], shape[3]) - hw, min(shape[2], shape[4]) - hw,
                max(shape[1], shape[3]) + hw, max(shape[2], shape[4]) + hw)

    def _stamp(self, arr, shape, R, net):
        w = self._window(self._bbox(shape), R)
        if w is None:
            return
        i0, i1, j0, j1, X, Y = w
        m = self._dist(shape, X, Y) < R - 1e-9
        a = arr[j0:j1 + 1, i0:i1 + 1]
        if net < 0:
            a[m] = -1
        else:
            a[m & (a == 0)] = net
            a[m & (a != net)] = -1

    def block(self, shape, net, layers, clr=None, via=True, via_extra=None):
        """Déclare un cuivre (ou un interdit si net = -1) sur les couches données (0 et/ou 1).
        clr : isolement à appliquer (défaut CLR ; 0.03 pour une zone interdite sans isolement).
        via_extra : si donné, interdit en plus tout via (même du même net) à moins de cette distance."""
        for name, R in self.kinds.items():
            r = R if clr is None else R - (CLR_PREF if name == "t20p" else CLR) + clr
            for l in layers:
                self._stamp(self.maps[name][l], shape, r, net)
        if via:
            self._stamp(self.via, shape, VIA_R + (CLR if clr is None else clr), net)
            if via_extra is not None:
                self._stamp(self.via, shape, via_extra, -1)

    def block_inner(self, shape, clr):
        """Interdit de via seulement (obstacle des couches internes)."""
        self._stamp(self.via, shape, VIA_R + clr, -1)

    # ---- recherche --------------------------------------------------------------------
    def passable(self, kind, l, net):
        a = self.maps[kind][l]
        return ((a == 0) | (a == net)).astype(np.uint8).tobytes()

    def search(self, net, kind, sources, targets=(), layers=(0, 1), lcost=(0, 0), via_cost=60,
               allow_via=True, via_goal=None, bbox=None, turn=TURN, tight=True, max_cost=None, hpoint=None):
        """A*. sources : [(l, i, j)] ; targets : ensemble de (l, i, j).
        via_goal : si non None, poser un via est aussi une arrivée, au coût via_goal.
        Retourne (chemin [(l, i, j)...], fin_par_via) ou None."""
        pas = [self.passable(kind, l, net) for l in (0, 1)]
        tg = [self.passable("t20p", l, net) for l in (0, 1)] if tight else None
        va = self.via
        viap = ((va == 0) | (va == net)).astype(np.uint8).tobytes()
        tset = {l * N + j * NX + i for l, i, j in targets}
        single = False
        if hpoint is not None:
            tx, ty = hpoint; single = True
        elif len(tset) == 1:
            (_, tx, ty), = targets; single = True
        if bbox is None:
            bi0, bj0, bi1, bj1 = 0, 0, NX - 1, NY - 1
        else:
            bi0, bj0, bi1, bj1 = bbox

        def h(i, j):
            if not single:
                return 0
            dx = abs(i - tx); dy = abs(j - ty)
            return int(HW * (10 * max(dx, dy) + 4 * min(dx, dy)))

        # Test rapide : si la cible est enfermée (on ne peut pas en sortir), inutile de chercher.
        if tset and len(tset) <= 8:
            srcset = {l * N + j * NX + i for l, i, j in sources}
            seen = set(tset); queue = collections.deque(tset); closed = True
            while queue:
                idx = queue.popleft()
                if idx in srcset or len(seen) > 8000:
                    closed = False
                    break
                l, c = divmod(idx, N)
                j, i = divmod(c, NX)
                for dx, dy in DIRS:
                    ni = i + dx; nj = j + dy
                    if ni < 0 or ni >= NX or nj < 0 or nj >= NY:
                        continue
                    nidx = l * N + nj * NX + ni
                    if nidx not in seen and (pas[l][nj * NX + ni] or nidx in srcset):
                        seen.add(nidx); queue.append(nidx)
                if allow_via and viap[c] and (1 - l) in layers and pas[1 - l][c]:
                    nidx = (1 - l) * N + c
                    if nidx not in seen:
                        seen.add(nidx); queue.append(nidx)
            if closed:
                return None

        g = {}
        par = {}
        heap = []
        for l, i, j in sources:
            if l not in layers:
                continue
            s = (l * N + j * NX + i) * 9 + 8
            g[s] = 0
            heapq.heappush(heap, (h(i, j), 0, s))
        goal = None
        end_via = False
        VIAGOAL = -1
        while heap:
            f, gc, s = heapq.heappop(heap)
            if s == VIAGOAL:
                goal = par[VIAGOAL]; end_via = True
                break
            if g.get(s, 1 << 60) < gc:
                continue
            if max_cost is not None and gc > max_cost:
                break
            idx, d = divmod(s, 9)
            if idx in tset and gc > 0:
                goal = s
                break
            l, c = divmod(idx, N)
            j, i = divmod(c, NX)
            if via_goal is not None and gc > 0 and viap[c]:
                ng = gc + via_goal
                if ng < g.get(VIAGOAL, 1 << 60):
                    g[VIAGOAL] = ng; par[VIAGOAL] = s
                    heapq.heappush(heap, (ng, ng, VIAGOAL))
            p = pas[l]
            lc = lcost[l]
            for k in range(8):
                if d < 8:
                    t = (k - d) % 8
                    if t > 4:
                        t = 8 - t
                    if t > 2:
                        continue
                    tc = turn[t]
                else:
                    tc = 0
                dx, dy = DIRS[k]
                ni = i + dx; nj = j + dy
                if ni < bi0 or ni > bi1 or nj < bj0 or nj > bj1:
                    continue
                nc = nj * NX + ni
                nidx = l * N + nc
                if not p[nc] and nidx not in tset:
                    continue
                ng = gc + STEP[k] + tc + lc
                if tg is not None and not tg[l][nc]:
                    ng += 6
                ns = nidx * 9 + k
                if ng < g.get(ns, 1 << 60):
                    g[ns] = ng; par[ns] = s
                    heapq.heappush(heap, (ng + h(ni, nj), ng, ns))
            if allow_via and viap[c]:
                ol = 1 - l
                if ol in layers and pas[ol][c]:
                    ng = gc + via_cost
                    ns = (ol * N + c) * 9 + 8
                    if ng < g.get(ns, 1 << 60):
                        g[ns] = ng; par[ns] = s
                        heapq.heappush(heap, (ng + h(i, j), ng, ns))
        if goal is None:
            return None
        path = []
        s = goal
        while True:
            idx = s // 9
            l, c = divmod(idx, N)
            j, i = divmod(c, NX)
            if not path or path[-1] != (l, i, j):
                path.append((l, i, j))
            if s not in par:
                break
            s = par[s]
        path.reverse()
        return path, end_via


def simplify(path):
    """Chemin de noeuds -> liste de tronçons (couche, [(i, j), ...sommets]) et de vias [(i, j)]."""
    runs, vias = [], []
    cur = [path[0]]
    for a, b in zip(path, path[1:]):
        if a[0] != b[0]:
            vias.append((a[1], a[2]))
            runs.append(cur); cur = [b]
        else:
            cur.append(b)
    runs.append(cur)
    out = []
    for r in runs:
        if len(r) < 2:
            continue
        pts = [(r[0][1], r[0][2])]
        for k in range(1, len(r) - 1):
            a, b, c = r[k - 1], r[k], r[k + 1]
            if (b[1] - a[1], b[2] - a[2]) != (c[1] - b[1], c[2] - b[2]):
                pts.append((b[1], b[2]))
        pts.append((r[-1][1], r[-1][2]))
        out.append((r[0][0], pts))
    return out, vias


def offset_polyline(pts, d):
    """Décale une ligne brisée de d (à gauche du sens de parcours si d > 0, repère Y vers le bas
    donc « gauche » à l'écran = droite mathématique ; seul compte que +d et -d soient opposés)."""
    n = len(pts)
    segs = []
    for (x0, y0), (x1, y1) in zip(pts, pts[1:]):
        L = math.hypot(x1 - x0, y1 - y0)
        nx, ny = -(y1 - y0) / L, (x1 - x0) / L
        segs.append(((x0 + nx * d, y0 + ny * d), (x1 + nx * d, y1 + ny * d)))
    out = [segs[0][0]]
    for (a0, a1), (b0, b1) in zip(segs, segs[1:]):
        ax, ay = a1[0] - a0[0], a1[1] - a0[1]
        bx, by = b1[0] - b0[0], b1[1] - b0[1]
        den = ax * by - ay * bx
        if abs(den) < 1e-9:
            out.append(a1)
        else:
            t = ((b0[0] - a0[0]) * by - (b0[1] - a0[1]) * bx) / den
            out.append((a0[0] + t * ax, a0[1] + t * ay))
    out.append(segs[-1][1])
    return out
