"""setup_board.py - T7 : crée la carte à partir du schéma. À LANCER UNE SEULE FOIS.

    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\setup_board.py

KiCad doit être FERMÉ (il réécrit le .kicad_pro en quittant).

Ce que fait le script :
  1. exporte la netlist du schéma avec kicad-cli ;
  2. règle la carte : 4 couches cuivre, épaisseur 1,6 mm ;
  3. trace le contour 152 x 64 mm sur Edge.Cuts, coin SUPÉRIEUR GAUCHE en (100, 50) mm ;
  4. importe toutes les empreintes, avec leurs nets et leur lien vers le symbole du schéma
     (même résultat que « Mettre à jour le PCB à partir du schéma », F8) ;
  5. pose et verrouille les 4 trous de fixation H1 à H4 ;
  6. range les autres empreintes en grille SOUS la carte, en attente de placement (T8) ;
  7. écrit les classes de nets et les contraintes DRC dans le .kicad_pro.

SÉCURITÉ : le script refuse de tourner si la carte contient déjà des empreintes, pour ne
jamais écraser un placement ou un routage. Pour repartir de zéro, restaurer d'abord le
.kicad_pcb vide avec git.

Repère : docs/technique/implantation.md donne les cotes avec l'origine au coin INFÉRIEUR gauche
et Y vers le haut. KiCad a Y vers le bas : Y_kicad = ORIGIN_Y + (64 - Y_dossier).
"""
import json
import os
import subprocess
import sys
import tempfile

import pcbnew

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kisch  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRJ = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants")
NAME = "Horloge-Frise-Reveil-Enfants"
SCH = os.path.join(PRJ, NAME + ".kicad_sch")
PCB = os.path.join(PRJ, NAME + ".kicad_pcb")
PRO = os.path.join(PRJ, NAME + ".kicad_pro")
KICAD = r"C:\Program Files\KiCad\10.0"
KICAD_CLI = os.path.join(KICAD, "bin", "kicad-cli.exe")
KICAD_FP = os.path.join(KICAD, "share", "kicad", "footprints")

ORIGIN_X, ORIGIN_Y = 100.0, 50.0      # coin supérieur gauche du contour, repère KiCad (mm)
BOARD_W, BOARD_H = 152.0, 64.0
HOLES = {"H1": (4.0, 4.0), "H2": (148.0, 4.0), "H3": (4.0, 60.0), "H4": (148.0, 60.0)}  # repère dossier


def mm(v):
    return pcbnew.FromMM(v)


def to_kicad(x, y):
    return pcbnew.VECTOR2I(mm(ORIGIN_X + x), mm(ORIGIN_Y + (BOARD_H - y)))


def main():
    board = pcbnew.LoadBoard(PCB)
    if len(board.GetFootprints()) > 0:
        sys.exit("REFUS : la carte contient déjà des empreintes. Rien n'a été modifié.")

    net_path = os.path.join(tempfile.gettempdir(), "horloge_setup.net")
    subprocess.run([KICAD_CLI, "sch", "export", "netlist", "-o", net_path, SCH], check=True,
                   stdout=subprocess.DEVNULL)
    nl = kisch.parse(open(net_path, encoding="utf8").read())

    # ---- réglages de carte
    board.SetCopperLayerCount(4)
    board.GetDesignSettings().SetBoardThickness(mm(1.6))

    # ---- contour
    rect = pcbnew.PCB_SHAPE(board)
    rect.SetShape(pcbnew.SHAPE_T_RECT)
    rect.SetStart(pcbnew.VECTOR2I(mm(ORIGIN_X), mm(ORIGIN_Y)))
    rect.SetEnd(pcbnew.VECTOR2I(mm(ORIGIN_X + BOARD_W), mm(ORIGIN_Y + BOARD_H)))
    rect.SetLayer(pcbnew.Edge_Cuts)
    rect.SetWidth(mm(0.1))
    board.Add(rect)

    # ---- nets
    pad_net = {}
    for n in kisch.find(kisch.first(nl, "nets"), "net"):
        name = str(kisch.first(n, "name")[1])
        ni = pcbnew.NETINFO_ITEM(board, name)
        board.Add(ni)
        for node in kisch.find(n, "node"):
            pad_net[(str(kisch.first(node, "ref")[1]), str(kisch.first(node, "pin")[1]))] = ni

    # ---- empreintes
    comps = kisch.find(kisch.first(nl, "components"), "comp")

    def key(c):
        ref = str(kisch.first(c, "ref")[1])
        sheet = str(kisch.first(kisch.first(c, "sheetpath"), "names")[1])
        prefix = ref.rstrip("0123456789")
        return (sheet, prefix, int(ref[len(prefix):]))

    slot = 0
    for c in sorted(comps, key=key):
        ref = str(kisch.first(c, "ref")[1])
        value = str(kisch.first(c, "value")[1])
        lib, fpname = str(kisch.first(c, "footprint")[1]).split(":")
        libdir = os.path.join(PRJ, lib + ".pretty") if lib == "JLCImport" else os.path.join(KICAD_FP, lib + ".pretty")
        fp = pcbnew.FootprintLoad(libdir, fpname)
        if fp is None:
            sys.exit("Empreinte introuvable : %s:%s (%s)" % (lib, fpname, ref))
        fp.SetParent(board)
        fp.SetFPID(pcbnew.LIB_ID(lib, fpname))
        fp.SetReference(ref)
        fp.SetValue(value)
        sp = kisch.first(c, "sheetpath")
        fp.SetPath(pcbnew.KIID_PATH(str(kisch.first(sp, "tstamps")[1]) + str(kisch.first(c, "tstamps")[1])))
        props = {}
        for p in kisch.find(c, "property"):
            v = kisch.first(p, "value")
            props[str(kisch.first(p, "name")[1])] = str(v[1]) if v and len(v) > 1 else ""
        fp.SetSheetname(str(kisch.first(sp, "names")[1]))
        fp.SetSheetfile(props.get("Sheetfile", ""))
        # champs du symbole recopiés dans l'empreinte (LCSC, Manufacturer, Description...),
        # y compris les champs vides, pour que le contrôle de parité schéma/PCB soit propre
        for f in kisch.find(kisch.first(c, "fields") or [], "field"):
            fname = str(kisch.first(f, "name")[1])
            if fname not in ("Footprint", "Reference", "Value"):
                fp.SetField(fname, str(f[2]) if len(f) > 2 else "")
        if ref.startswith(("TP", "H")):
            fp.SetExcludedFromBOM(True)
            fp.SetExcludedFromPosFiles(True)
        for pad in fp.Pads():
            ni = pad_net.get((ref, pad.GetNumber()))
            if ni is not None:
                pad.SetNet(ni)
        if ref in HOLES:
            fp.SetPosition(to_kicad(*HOLES[ref]))
            fp.SetLocked(True)
            fp.Reference().SetVisible(False)   # sinon la sérigraphie « H3 » déborde du bord de carte
        else:                                  # grille d'attente sous la carte
            fp.SetPosition(pcbnew.VECTOR2I(mm(ORIGIN_X + 6 + 14 * (slot % 11)),
                                           mm(ORIGIN_Y + BOARD_H + 16 + 20 * (slot // 11))))
            slot += 1
        board.Add(fp)

    pcbnew.SaveBoard(PCB, board)
    print("carte écrite : %d empreintes, %d nets" % (len(board.GetFootprints()), board.GetNetCount()))


def project_settings():
    """Classes de nets et contraintes DRC de docs/technique/implantation.md, dans le .kicad_pro."""
    d = json.load(open(PRO, encoding="utf8"))
    base = dict(d["net_settings"]["classes"][0])
    base.update(clearance=0.2, track_width=0.2, via_diameter=0.6, via_drill=0.3)
    power = dict(base, name="Power", track_width=0.8, via_diameter=0.7, via_drill=0.4, priority=0)
    # USB : largeur et écartement À CALCULER à T9 avec le calculateur d'impédance JLCPCB (90 ohms diff.)
    usb = dict(base, name="USB", priority=1)
    d["net_settings"]["classes"] = [base, power, usb]
    d["net_settings"]["netclass_patterns"] = (
        [{"netclass": "Power", "pattern": p} for p in ("+5V", "+3V3", "GND", "VBUS")] +
        [{"netclass": "USB", "pattern": p} for p in ("ESP_DP", "ESP_DM", "/power/USB_DP", "/power/USB_DM")])
    rules = d["board"]["design_settings"]["rules"]
    rules.update(min_clearance=0.2, min_track_width=0.2, min_via_diameter=0.6,
                 min_through_hole_diameter=0.3, min_via_annular_width=0.15,
                 min_copper_edge_clearance=0.5)
    json.dump(d, open(PRO, "w", encoding="utf8", newline="\n"), indent=2, ensure_ascii=False)
    print("projet : classes Default / Power / USB et contraintes DRC écrites")


if __name__ == "__main__":
    main()
    project_settings()
