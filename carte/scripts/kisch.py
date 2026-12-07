"""kisch.py - generateur minimal de feuilles de schema KiCad 10 (.kicad_sch).

Utilise par scripts/gen_power.py (et plus tard gen_mcu.py, gen_chain.py).
Aucune dependance : Python standard uniquement. Fonctionne avec le Python de KiCad :
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\gen_power.py

Principe : on lit les symboles dans les bibliotheques (.kicad_sym), on les recopie
dans (lib_symbols ...) de la feuille, on pose des instances et on calcule la position
reelle de chaque broche pour y accrocher fils, etiquettes et symboles d'alimentation.

Reperes : la bibliotheque a Y vers le HAUT, la feuille a Y vers le BAS.
Rotation KiCad = sens anti-horaire a l'ecran. Pour un point (px, py) du symbole :
    rot   0 : (X + px, Y - py)
    rot  90 : (X - py, Y - px)
    rot 180 : (X - px, Y + py)
    rot 270 : (X + py, Y + px)
Tout est pose sur la grille de 1,27 mm.
"""
import copy
import os
import uuid as _uuid

KICAD_SYM_DIR = r"C:\Program Files\KiCad\10.0\share\kicad\symbols"


class Q(str):
    """Chaine entre guillemets dans la S-expression."""


def parse(text):
    pos = 0
    n = len(text)

    def rd():
        nonlocal pos
        out = []
        while pos < n:
            c = text[pos]
            if c in " \t\r\n":
                pos += 1
            elif c == "(":
                pos += 1
                out.append(rd())
            elif c == ")":
                pos += 1
                return out
            elif c == '"':
                pos += 1
                buf = []
                while text[pos] != '"':
                    if text[pos] == "\\":
                        buf.append(text[pos:pos + 2])
                        pos += 2
                    else:
                        buf.append(text[pos])
                        pos += 1
                pos += 1
                out.append(Q("".join(buf)))
            else:
                s = pos
                while pos < n and text[pos] not in " \t\r\n()":
                    pos += 1
                out.append(text[s:pos])
        return out

    return rd()[0]


def dump(node, ind=0):
    if not isinstance(node, list):
        return '"%s"' % node if isinstance(node, Q) else str(node)
    if all(not isinstance(c, list) for c in node):
        return "(" + " ".join(dump(c) for c in node) + ")"
    tab = "\t" * ind
    head = []
    i = 0
    while i < len(node) and not isinstance(node[i], list):
        head.append(dump(node[i]))
        i += 1
    lines = ["(" + " ".join(head)]
    for c in node[i:]:
        lines.append(tab + "\t" + dump(c, ind + 1))
    lines.append(tab + ")")
    return "\n".join(lines)


def find(node, key):
    return [c for c in node if isinstance(c, list) and c and c[0] == key]


def first(node, key):
    r = find(node, key)
    return r[0] if r else None


def fmt(v):
    s = ("%.4f" % v).rstrip("0").rstrip(".")
    return "0" if s in ("-0", "") else s


_libs = {}


def load_lib(path):
    if path not in _libs:
        with open(path, encoding="utf8") as f:
            root = parse(f.read())
        _libs[path] = {str(s[1]): s for s in find(root, "symbol")}
    return _libs[path]


def lib_symbol(lib_path, lib_name, name):
    """Retourne le symbole pret a mettre dans lib_symbols, nomme 'Lib:Nom'."""
    lib = load_lib(lib_path)
    sym = copy.deepcopy(lib[name])
    ext = first(sym, "extends")
    if ext is not None:
        parent = copy.deepcopy(lib[str(ext[1])])
        pname = str(ext[1])
        props = {str(p[1]): p for p in find(sym, "property")}
        merged = []
        for c in parent:
            if isinstance(c, list) and c[0] == "property" and str(c[1]) in props:
                merged.append(props.pop(str(c[1])))
            elif isinstance(c, list) and c[0] == "symbol":
                c[1] = Q(str(c[1]).replace(pname, name, 1))
                merged.append(c)
            else:
                merged.append(c)
        merged.extend(props.values())
        sym = merged
    sym[1] = Q("%s:%s" % (lib_name, name))
    return sym


def sym_pins(sym):
    """Liste (numero, nom, px, py, unite) des broches d'un symbole de bibliotheque."""
    out = []
    for sub in find(sym, "symbol"):
        unit = int(str(sub[1]).rsplit("_", 2)[1])
        for p in find(sub, "pin"):
            at = first(p, "at")
            out.append((str(first(p, "number")[1]), str(first(p, "name")[1]),
                        float(at[1]), float(at[2]), unit))
    return out


def xf(px, py, rot):
    return {0: (px, -py), 90: (-py, -px), 180: (-px, py), 270: (py, px)}[rot]


class Sheet:
    def __init__(self, project, root_uuid, sheet_uuid, sheet_file_uuid, seed, paper="A3", pwr_base=0):
        self.project = project
        self.path = "/%s/%s" % (root_uuid, sheet_uuid)
        self.file_uuid = sheet_file_uuid
        self.seed = seed
        self.n = 0
        self.libsyms = {}
        self.items = []
        self.pwr = pwr_base
        self.paper = paper
        self.title = None

    def uid(self):
        self.n += 1
        return Q(str(_uuid.uuid5(_uuid.NAMESPACE_URL, "%s/%d" % (self.seed, self.n))))

    def _lib(self, lib_path, lib_name, name):
        key = "%s:%s" % (lib_name, name)
        if key not in self.libsyms:
            self.libsyms[key] = lib_symbol(lib_path, lib_name, name)
        return self.libsyms[key]

    def _prop(self, name, value, x, y, hide=False, justify=None, rot=0):
        eff = ["effects", ["font", ["size", "1.27", "1.27"]]]
        if justify:
            eff.append(["justify"] + justify.split())
        p = ["property", Q(name), Q(value), ["at", fmt(x), fmt(y), str(rot)]]
        if hide:
            p.append(["hide", "yes"])
        p.append(eff)
        return p

    def add(self, lib_path, lib_name, name, ref, value, x, y, rot=0, footprint="",
            fields=None, ref_off=None, val_off=None, unit=1, hide_value=False, in_bom=True):
        """Pose un symbole. Retourne {numero de broche: (x, y)} ; les broches de meme
        numero (pastilles multiples) sont rendues dans une liste sous la cle 'all'."""
        ls = self._lib(lib_path, lib_name, name)
        lp = {str(p[1]): p for p in find(ls, "property")}

        def off(pname, given, default):
            if given is not None:
                return given
            if pname in lp:
                a = first(lp[pname], "at")
                dx, dy = xf(float(a[1]), float(a[2]), 0)
                return (dx, dy)
            return default

        ro = off("Reference", ref_off, (2.54, -2.54))
        vo = off("Value", val_off, (2.54, 2.54))
        power = ref.startswith("#")
        # KiCad applique la rotation du symbole au texte : un champ d'angle 90 sur un
        # symbole tourne de 90 ou 270 s'affiche a l'horizontale.
        frot = 90 if rot in (90, 270) else 0
        node =["symbol", ["lib_id", Q("%s:%s" % (lib_name, name))],
                ["at", fmt(x), fmt(y), str(rot)], ["unit", str(unit)],
                ["exclude_from_sim", "no"], ["in_bom", "yes" if in_bom else "no"],
                ["on_board", "yes"], ["dnp", "no"], ["uuid", self.uid()],
                self._prop("Reference", ref, x + ro[0], y + ro[1], hide=power, justify="left", rot=frot),
                self._prop("Value", value, x + vo[0], y + vo[1], hide=hide_value,
                           justify=None if power else "left", rot=frot),
                self._prop("Footprint", footprint, x, y, hide=True),
                self._prop("Datasheet", str(lp["Datasheet"][2]) if "Datasheet" in lp else "", x, y, hide=True),
                self._prop("Description", str(lp["Description"][2]) if "Description" in lp else "", x, y, hide=True)]
        std = ("Reference", "Value", "Footprint", "Datasheet", "Description")
        extra = {k: str(v[2]) for k, v in lp.items() if k not in std and not k.startswith("ki_")}
        extra.update(fields or {})
        for k, v in extra.items():
            node.append(self._prop(k, v, x, y, hide=True))
        pins = {}
        allp = []
        seen = set()
        for num, pname, px, py, u in sym_pins(ls):
            if u not in (0, unit):
                continue
            dx, dy = xf(px, py, rot)
            pt = (round(x + dx, 4), round(y + dy, 4))
            pins.setdefault(num, pt)
            allp.append((num, pname, pt))
            if num not in seen:
                seen.add(num)
                node.append(["pin", Q(num), ["uuid", self.uid()]])
        node.append(["instances", ["project", Q(self.project),
                     ["path", Q(self.path), ["reference", Q(ref)], ["unit", str(unit)]]]])
        self.items.append(node)
        pins["all"] = allp
        return pins

    def power(self, name, x, y, rot=0, hide_value=False):
        """Symbole d'alimentation. rot 0 : GND vers le bas, +5V/VBUS vers le haut.
        Corps a gauche : GND rot 270, +5V/+3V3/VBUS rot 90. Corps a droite : l'inverse."""
        self.pwr += 1
        down = name == "GND"
        side = 6.35
        val_off = {0: (0, 3.81) if down else (0, -3.81),
                   180: (0, -3.81) if down else (0, 3.81),
                   90: (side, 0) if down else (-side, 0),
                   270: (-side, 0) if down else (side, 0)}[rot]
        if name == "PWR_FLAG":
            val_off = (0, -5.08) if rot == 0 else (0, 5.08)
        return self.add(os.path.join(KICAD_SYM_DIR, "power.kicad_sym"), "power", name,
                        "#PWR%03d" % self.pwr if name != "PWR_FLAG" else "#FLG%03d" % self.pwr,
                        name, x, y, rot, ref_off=(0, 0), val_off=val_off, in_bom=False,
                        hide_value=hide_value)

    def stub(self, pt, dx, kind, name=None, shape="passive"):
        """Sort d'une broche à l'horizontale sur une longueur dx (négatif = vers la gauche).
        kind : 'NC' croix de non-connexion · 'GND' · '+5V' / '+3V3' / 'VBUS' symbole
        d'alimentation · 'L' étiquette locale · 'G' étiquette globale."""
        x, y = pt
        if kind == "NC":
            self.nc(x, y)
            return
        xe = round(x + dx, 4)
        left = dx < 0
        self.wire((x, y), (xe, y))
        if kind == "GND":
            self.power("GND", xe, y, 270 if left else 90, hide_value=True)
        elif kind == "L":
            self.label(name, xe, y, 180 if left else 0)
        elif kind == "G":
            self.glabel(name, xe, y, 180 if left else 0, shape)
        else:
            self.power(kind, xe, y, 90 if left else 270)

    def wire(self, *pts):
        for a, b in zip(pts, pts[1:]):
            if a == b:
                continue
            self.items.append(["wire", ["pts", ["xy", fmt(a[0]), fmt(a[1])], ["xy", fmt(b[0]), fmt(b[1])]],
                               ["stroke", ["width", "0"], ["type", "default"]], ["uuid", self.uid()]])

    def junction(self, x, y):
        self.items.append(["junction", ["at", fmt(x), fmt(y)], ["diameter", "0"],
                           ["color", "0", "0", "0", "0"], ["uuid", self.uid()]])

    def nc(self, x, y):
        self.items.append(["no_connect", ["at", fmt(x), fmt(y)], ["uuid", self.uid()]])

    def label(self, name, x, y, rot=0):
        just = {0: "left bottom", 180: "right bottom", 90: "left bottom", 270: "right bottom"}[rot]
        self.items.append(["label", Q(name), ["at", fmt(x), fmt(y), str(rot)],
                           ["effects", ["font", ["size", "1.27", "1.27"]], ["justify"] + just.split()],
                           ["uuid", self.uid()]])

    def glabel(self, name, x, y, rot=0, shape="passive"):
        just = "left" if rot in (0, 90) else "right"
        self.items.append(["global_label", Q(name), ["shape", shape], ["at", fmt(x), fmt(y), str(rot)],
                           ["effects", ["font", ["size", "1.27", "1.27"]], ["justify", just]],
                           ["uuid", self.uid()],
                           ["property", Q("Intersheetrefs"), Q("${INTERSHEET_REFS}"), ["at", "0", "0", "0"],
                            ["hide", "yes"], ["effects", ["font", ["size", "1.27", "1.27"]]]]])

    def text(self, s, x, y, size=1.27, bold=False):
        font = ["font", ["size", fmt(size), fmt(size)]]
        if bold:
            font.append(["bold", "yes"])
        self.items.append(["text", Q(s.replace("\n", "\\n")), ["exclude_from_sim", "no"],
                           ["at", fmt(x), fmt(y), "0"],
                           ["effects", font, ["justify", "left", "bottom"]], ["uuid", self.uid()]])

    def rect(self, x1, y1, x2, y2):
        self.items.append(["rectangle", ["start", fmt(x1), fmt(y1)], ["end", fmt(x2), fmt(y2)],
                           ["stroke", ["width", "0"], ["type", "dash"]], ["fill", ["type", "none"]],
                           ["uuid", self.uid()]])

    def write(self, path, page="2"):
        root = ["kicad_sch", ["version", "20260306"], ["generator", Q("eeschema")],
                ["generator_version", Q("10.0")], ["uuid", Q(self.file_uuid)], ["paper", Q(self.paper)]]
        if self.title:
            root.append(["title_block", ["title", Q(self.title)]])
        root.append(["lib_symbols"] + [self.libsyms[k] for k in sorted(self.libsyms)])
        order = {"junction": 0, "no_connect": 1, "wire": 2, "rectangle": 3, "text": 4,
                 "label": 5, "global_label": 6, "symbol": 7}
        root.extend(sorted(self.items, key=lambda i: order[i[0]]))
        root.append(["sheet_instances", ["path", Q("/"), ["page", Q(page)]]])
        root.append(["embedded_fonts", "no"])
        with open(path, "w", encoding="utf8", newline="\n") as f:
            f.write(dump(root) + "\n")
