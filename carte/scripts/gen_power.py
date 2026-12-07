"""gen_power.py - génère la feuille 'power' du schéma (blocs 1, 2 et 4 de docs/technique/schema.md).

Lancement, depuis la racine du projet :
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\gen_power.py

Le fichier Carte/Horloge-Frise-Reveil-Enfants/power.kicad_sch est ÉCRASÉ à chaque lancement :
toute retouche faite à la main dans KiCad sur cette feuille est perdue. Pour modifier la
feuille, modifier ce script et le relancer).
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kisch  # noqa: E402
from passifs import LCSC, FP_R, FP_C0603, FP_C0805, FP_C1206, PROJECT, ROOT_UUID, SHEETS  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRJ = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants")
JLC = os.path.join(PRJ, "JLCImport.kicad_sym")
DEV = os.path.join(kisch.KICAD_SYM_DIR, "Device.kicad_sym")

SHEET_UUID, FILE_UUID, PAGE = SHEETS["power"]

s = kisch.Sheet(PROJECT, ROOT_UUID, SHEET_UUID, FILE_UUID, seed="power")
s.title = "power - USB-C, protection, régulation 3V3, mesure VBUS"


def jlc(name, ref, x, y, **kw):
    return s.add(JLC, "JLCImport", name, ref, name, x, y, footprint="JLCImport:" + name, **kw)


def res(ref, value, key, x, y):
    return s.add(DEV, "Device", "R", ref, value, x, y, footprint=FP_R, fields={"LCSC": LCSC[key]},
                 ref_off=(2.54, -1.27), val_off=(2.54, 1.27))


def cap(ref, value, key, fp, x, y):
    return s.add(DEV, "Device", "C", ref, value, x, y, footprint=fp, fields={"LCSC": LCSC[key]},
                 ref_off=(2.54, -1.27), val_off=(2.54, 1.27))


def cap_on_rail(ref, value, key, fp, x, y_rail):
    """Condensateur vertical pendu sous un rail horizontal, masse en bas."""
    p = cap(ref, value, key, fp, x, y_rail + 6.35)
    s.wire((x, y_rail), p["1"])
    s.junction(x, y_rail)
    s.power("GND", *p["2"])


def stub_left(pt, x_end, kind, name=None):
    """Sort d'une broche vers la gauche : symbole d'alimentation ou étiquette locale."""
    x, y = pt
    s.wire((x, y), (x_end, y))
    if kind == "GND":
        s.power("GND", x_end, y, 270, hide_value=True)
    elif kind == "L":
        s.label(name, x_end, y, 180)
    else:
        s.power(kind, x_end, y, 90)


def stub_right(pt, x_end, kind, name=None):
    x, y = pt
    s.wire((x, y), (x_end, y))
    if kind == "GND":
        s.power("GND", x_end, y, 90, hide_value=True)
    elif kind == "L":
        s.label(name, x_end, y, 0)
    else:
        s.power(kind, x_end, y, 270)


# ================================================================ BLOC 1
s.text("BLOC 1 - Entrée USB-C, protection, réservoir", 25.4, 22.86, size=2.54, bold=True)
s.rect(22.86, 25.4, 177.8, 134.62)
s.text("VBUS et +5V sont deux nets DISTINCTS, séparés par F1 et FB1.\n"
       "FB1 amortit la résonance câble / MLCC au branchement à chaud : ne jamais la ponter.",
       93.98, 33.02)

# ---- VBUS -> F1 -> FB1 -> +5V, réservoir
Y5 = 40.64
f1 = jlc("1812L150_16GR", "F1", 53.34, Y5, ref_off=(-1.27, -3.81), val_off=(-7.62, 3.81))
fb1 = jlc("MPZ2012S601AT000", "FB1", 73.66, Y5, ref_off=(-2.54, -3.81), val_off=(-10.16, 3.81))
s.power("VBUS", 43.18, Y5 - 2.54)
s.wire((43.18, Y5 - 2.54), (43.18, Y5), f1["1"])
s.power("PWR_FLAG", 35.56, Y5)           # 4e PWR_FLAG : le symbole power:VBUS est une entrée d'alimentation
s.wire((35.56, Y5), (43.18, Y5))
s.junction(43.18, Y5)
s.wire(f1["2"], fb1["1"])
CAPS_X = [96.52, 111.76, 127.0, 142.24, 157.48]
s.wire(fb1["2"], (86.36, Y5), *[(x, Y5) for x in CAPS_X], (170.18, Y5))
s.power("PWR_FLAG", 86.36, Y5)
s.junction(86.36, Y5)
cap_on_rail("C1", "100µF 10V", "C100u", FP_C1206, CAPS_X[0], Y5)
cap_on_rail("C45", "100µF 10V", "C100u", FP_C1206, CAPS_X[1], Y5)
cap_on_rail("C2", "22µF 25V", "C22u", FP_C0805, CAPS_X[2], Y5)
cap_on_rail("C3", "22µF 25V", "C22u", FP_C0805, CAPS_X[3], Y5)
cap_on_rail("C4", "100nF 50V", "C100n", FP_C0603, CAPS_X[4], Y5)
s.power("+5V", 170.18, Y5)
s.text("C1 et C45 : réservoir principal (ex « C1a » et « C1b »), au plus près de J1.", 93.98, 60.96)

# ---- connecteur J1
j1 = jlc("USB4120-03-C", "J1", 53.34, 83.82)
XP_L, XL_L = j1["A1"][0] - 2.54, j1["A1"][0] - 5.08     # fin des fils côté gauche : alim / étiquettes
XP_R, XL_R = j1["B1"][0] + 2.54, j1["B1"][0] + 5.08
stub_left(j1["A1"], XP_L, "GND")
stub_left(j1["A4"], XP_L, "VBUS")
stub_left(j1["A5"], XL_L, "L", "CC1")
stub_left(j1["A6"], XL_L, "L", "USB_DP")
stub_left(j1["A7"], XL_L, "L", "USB_DM")
s.nc(*j1["A8"])
stub_left(j1["A9"], XP_L, "VBUS")
stub_left(j1["A12"], XP_L, "GND")
stub_right(j1["B1"], XP_R, "GND")
stub_right(j1["B4"], XP_R, "VBUS")
stub_right(j1["B5"], XL_R, "L", "CC2")
stub_right(j1["B6"], XL_R, "L", "USB_DP")
stub_right(j1["B7"], XL_R, "L", "USB_DM")
s.nc(*j1["B8"])
stub_right(j1["B9"], XP_R, "VBUS")
stub_right(j1["B12"], XP_R, "GND")
sx, sy = j1["0"]                       # blindage, liaison directe à la masse
s.wire((sx, sy), (sx + 12.7, sy), (sx + 12.7, sy + 2.54))
s.power("GND", sx + 12.7, sy + 2.54)
s.text("A6+B6 pontés par l'étiquette USB_DP, A7+B7 par USB_DM\n"
       "(pontage à router au plus près des pastilles).\n"
       "A8 et B8 (SBU) : non connectés.", 25.4, 104.14)

# ---- R1 et R2 : deux résistances DISTINCTES, une par ligne CC
for ref, net, x in (("R1", "CC1", 101.6), ("R2", "CC2", 116.84)):
    r = res(ref, "5.1k", "R5k1", x, 83.82)
    s.wire(r["1"], (x - 7.62, r["1"][1]))
    s.label(net, x - 7.62, r["1"][1], 0)
    s.power("GND", *r["2"])
s.text("R1 et R2 : deux résistances distinctes,\njamais une seule partagée.\n"
       "Sans elles, aucun chargeur USB-C\nne délivre de courant.", 127.0, 87.63)

# ---- protection ESD U3
u3 = jlc("USBLC6-2SC6_C2687116", "U3", 53.34, 119.38)
stub_left(u3["1"], u3["1"][0] - 5.08, "L", "USB_DP")
stub_left(u3["2"], u3["2"][0] - 2.54, "GND")
stub_left(u3["3"], u3["3"][0] - 5.08, "L", "USB_DM")
for pin, name in (("6", "ESP_DP"), ("4", "ESP_DM")):
    x, y = u3[pin]
    s.wire((x, y), (x + 12.7, y))
    s.glabel(name, x + 12.7, y, 0, "bidirectional")
stub_right(u3["5"], u3["5"][0] + 5.08, "+5V")
s.text("Protection ESD : côté connecteur à gauche (broches 1 et 3),\n"
       "côté ESP32 à droite (broches 6 et 4).", 25.4, 132.08)

# ================================================================ BLOC 2 : régulation 3,3 V
s.text("BLOC 2 - Régulation 3,3 V", 187.96, 22.86, size=2.54, bold=True)
s.rect(185.42, 25.4, 289.56, 83.82)
u2 = jlc("AMS1117-3_3", "U2", 226.06, 43.18)
stub_left(u2["1"], u2["1"][0] - 2.54, "GND")
stub_left(u2["2"], u2["2"][0] - 7.62, "+3V3")          # broche 2 = VOUT
x, y = u2["3"]                                          # VIN
XV = x - 2.54
s.wire((x, y), (XV, y), (XV, 55.88))
s.junction(XV, 55.88)
s.wire((XV, 55.88), (XV - 10.16, 55.88))
s.power("+5V", XV - 10.16, 55.88, 90)
c5 = cap("C5", "22µF 25V", "C22u", FP_C0805, XV, 62.23)
s.wire((XV, 55.88), c5["1"])
s.power("GND", *c5["2"])
x, Y3 = u2["4"]                                         # languette (broche 4) = VOUT -> rail +3V3
s.wire((x, Y3), (x + 7.62, Y3), (x + 17.78, Y3), (x + 33.02, Y3), (x + 45.72, Y3))
s.power("PWR_FLAG", x + 7.62, Y3)
s.junction(x + 7.62, Y3)
cap_on_rail("C6", "22µF 25V", "C22u", FP_C0805, x + 17.78, Y3)
cap_on_rail("C7", "100nF 50V", "C100n", FP_C0603, x + 33.02, Y3)
s.power("+3V3", x + 45.72, Y3)
s.text("AMS1117 en SOT-223 : 1 = GND, 2 = VOUT, 3 = VIN,\n"
       "languette (broche 4) = VOUT, PAS la masse.\n"
       "Le cuivre de dissipation est donc relié à +3V3.", 224.79, 76.2)

# ================================================================ BLOC 4 : mesure VBUS
s.text("BLOC 4 - Mesure de la tension d'alimentation", 187.96, 93.98, size=2.54, bold=True)
s.rect(185.42, 96.52, 289.56, 147.32)
XD = 215.9
r6 = res("R6", "5.1k", "R5k1", XD, 110.49)
r11 = res("R11", "5.1k", "R5k1", XD, 120.65)
r7 = res("R7", "4.7k", "R4k7", XD, 133.35)
s.power("+5V", *r6["1"])
s.wire(r6["2"], r11["1"])
YS = 127.0
s.wire(r11["2"], (XD, YS), r7["1"])
s.junction(XD, YS)
s.power("GND", *r7["2"])
c12 = cap("C12", "100nF 50V", "C100n", FP_C0603, XD + 15.24, 133.35)
s.wire((XD, YS), (XD + 15.24, YS), (XD + 30.48, YS))
s.junction(XD + 15.24, YS)
s.wire((XD + 15.24, YS), c12["1"])
s.power("GND", *c12["2"])
s.glabel("VBUS_SENSE", XD + 30.48, YS, 0, "output")
s.text("Rapport 4,7 / 14,9 = 0,3154\n5,00 V -> 1,577 V sur l'ADC", 236.22, 111.76)

# ---- PWR_FLAG sur GND
s.power("PWR_FLAG", 276.86, 134.62)
s.wire((276.86, 134.62), (276.86, 137.16))
s.power("GND", 276.86, 137.16)

# ================================================================ MÉCANIQUE : trous de fixation
# Quatre trous M2,5 non métallisés, sans connexion électrique. Ils sont au schéma pour que
# la synchronisation schéma -> PCB ne les supprime pas. Positions : docs/technique/implantation.md.
s.text("MÉCANIQUE - 4 trous de fixation M2,5 (perçage 2,7 mm)", 25.4, 147.32, size=2.54, bold=True)
s.rect(22.86, 149.86, 177.8, 175.26)
MEC = os.path.join(kisch.KICAD_SYM_DIR, "Mechanical.kicad_sym")
for i, where in enumerate(("bas gauche", "bas droit", "haut gauche", "haut droit")):
    x = 38.1 + 35.56 * i
    s.add(MEC, "Mechanical", "MountingHole", "H%d" % (i + 1), "M2.5", x, 162.56,
          footprint="MountingHole:MountingHole_2.7mm_M2.5", ref_off=(3.81, -1.27),
          val_off=(3.81, 1.27), in_bom=False)
    s.text(where, x - 5.08, 171.45)

s.write(os.path.join(PRJ, "power.kicad_sch"), page=PAGE)
print("power.kicad_sch écrit :", sum(1 for i in s.items if i[0] == "symbol"), "symboles")
