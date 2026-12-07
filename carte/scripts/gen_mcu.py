"""gen_mcu.py - génère la feuille 'mcu' du schéma (blocs 3, 5 et 7 de docs/technique/schema.md).

Lancement, depuis la racine du projet :
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\gen_mcu.py

Le fichier Carte/Horloge-Frise-Reveil-Enfants/mcu.kicad_sch est ÉCRASÉ à chaque lancement :
pour modifier la feuille, modifier ce script et le relancer.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kisch  # noqa: E402
from passifs import LCSC, FP_R, FP_C0603, FP_C0805, FP_TP, PROJECT, ROOT_UUID, SHEETS  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRJ = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants")
JLC = os.path.join(PRJ, "JLCImport.kicad_sym")
DEV = os.path.join(kisch.KICAD_SYM_DIR, "Device.kicad_sym")
CON = os.path.join(kisch.KICAD_SYM_DIR, "Connector.kicad_sym")

SHEET_UUID, FILE_UUID, PAGE = SHEETS["mcu"]
s = kisch.Sheet(PROJECT, ROOT_UUID, SHEET_UUID, FILE_UUID, seed="mcu", pwr_base=200)
s.title = "mcu - ESP32-C3, buffer LED, bus I2C"

P, L = 2.54, 5.08      # longueur des sorties de broche : alimentation / étiquette


def jlc(name, ref, x, y, value=None, **kw):
    return s.add(JLC, "JLCImport", name, ref, value or name, x, y, footprint="JLCImport:" + name, **kw)


def res(ref, value, key, x, y):
    """Résistance verticale : broche 1 en haut, broche 2 en bas."""
    return s.add(DEV, "Device", "R", ref, value, x, y, footprint=FP_R, fields={"LCSC": LCSC[key]},
                 ref_off=(2.54, -1.27), val_off=(2.54, 1.27))


def res_h(ref, value, key, x, y):
    """Résistance horizontale : broche 1 à gauche, broche 2 à droite."""
    return s.add(DEV, "Device", "R", ref, value, x, y, rot=90, footprint=FP_R,
                 fields={"LCSC": LCSC[key]}, ref_off=(-2.54, -2.54), val_off=(-2.54, 3.81))


def cap(ref, value, key, fp, x, y):
    return s.add(DEV, "Device", "C", ref, value, x, y, footprint=fp, fields={"LCSC": LCSC[key]},
                 ref_off=(2.54, -1.27), val_off=(2.54, 1.27))


def decoupling(ref, value, key, fp, x, y, rail):
    """Condensateur de découplage isolé : rail en haut, masse en bas."""
    p = cap(ref, value, key, fp, x, y)
    s.power(rail, *p["1"])
    s.power("GND", *p["2"])


def cap_on_rail(ref, value, key, fp, x, y_rail):
    p = cap(ref, value, key, fp, x, y_rail + 6.35)
    s.wire((x, y_rail), p["1"])
    s.junction(x, y_rail)
    s.power("GND", *p["2"])


# ================================================================ BLOC 3 : ESP32-C3-MINI-1
s.text("BLOC 3 - ESP32-C3-MINI-1", 25.4, 43.18, size=2.54, bold=True)
s.rect(22.86, 45.72, 147.32, 160.02)
u1 = jlc("ESP32-C3-MINI-1-N4", "U1", 104.14, 99.06)

for n in ("1", "2", "11", "14"):
    s.stub(u1[n], -P, "GND")
s.stub(u1["3"], -L, "+3V3")
for n in ("4", "7", "9", "10", "15", "17", "24", "25", "28", "29", "32", "33", "34", "35"):
    s.stub(u1[n], 0, "NC")              # broches NC du module
s.stub(u1["5"], -L, "L", "GPIO2")       # strapping : tirée à +3V3 par R12
s.stub(u1["22"], -L, "L", "GPIO8")      # strapping : tirée à +3V3 par R13
s.stub(u1["6"], -L, "G", "VBUS_SENSE", "input")     # GPIO3, ADC1_CH3
s.stub(u1["8"], -L, "L", "EN")
s.stub(u1["12"], -L, "L", "ACC_INT")                # GPIO0
s.stub(u1["13"], -L, "L", "LED_B_TTL")              # GPIO1
s.stub(u1["16"], -L, "L", "LED_A_TTL")              # GPIO10
s.stub(u1["18"], -L, "L", "GPIO4")
s.stub(u1["19"], -L, "L", "GPIO5")
s.stub(u1["20"], -L, "L", "GPIO6")
s.stub(u1["21"], -L, "L", "GPIO7")
s.stub(u1["23"], -L, "L", "GPIO9")
s.stub(u1["26"], -L, "G", "ESP_DM", "bidirectional")    # GPIO18
s.stub(u1["27"], L, "G", "ESP_DP", "bidirectional")     # GPIO19
s.stub(u1["30"], L, "L", "SDA")                         # GPIO20 (RXD0)
s.stub(u1["31"], L, "L", "SCL")                         # GPIO21 (TXD0)

# masses 36 à 53 (dont le pavé thermique 49) : un bus vertical
gnd = sorted((u1[str(n)] for n in range(36, 54)), key=lambda p: p[1])
xb = gnd[0][0] + L
for x, y in gnd:
    s.wire((x, y), (xb, y))
s.wire(*[(xb, y) for _, y in gnd], (xb, gnd[-1][1] + 2.54))
for _, y in gnd[1:]:
    s.junction(xb, y)
s.power("GND", xb, gnd[-1][1] + 2.54)

# découplage et circuit EN
decoupling("C8", "22µF 25V", "C22u", FP_C0805, 33.02, 63.5, "+3V3")
decoupling("C9", "100nF 50V", "C100n", FP_C0603, 48.26, 63.5, "+3V3")
s.text("C8, C9 : au plus près de la broche 3 (3V3) de U1.", 27.94, 53.34)
# tirages des broches de strapping GPIO2 et GPIO8 (pas de tirage interne dans l'ESP32-C3)
for ref, net, x in (("R12", "GPIO2", 66.04), ("R13", "GPIO8", 76.2)):
    r = res(ref, "4.7k", "R4k7", x, 63.5)
    s.power("+3V3", *r["1"])
    s.wire(r["2"], (x, r["2"][1] + 2.54))
    s.label(net, x, r["2"][1] + 2.54, 270)
r3 = res("R3", "4.7k", "R4k7", 38.1, 88.9)
c10 = cap("C10", "100nF 50V", "C100n", FP_C0603, 38.1, 101.6)
s.power("+3V3", *r3["1"])
YEN = 95.25
s.wire(r3["2"], (38.1, YEN), c10["1"])
s.junction(38.1, YEN)
s.wire((38.1, YEN), (48.26, YEN))
s.label("EN", 48.26, YEN, 0)
s.power("GND", *c10["2"])
s.text("GPIO2 et GPIO8 (strapping) : tirées à +3V3\npar R12 et R13, aucune autre connexion.\n"
       "GPIO9 : forçage BOOT par TP7.",
       27.94, 116.84)

# pastilles de test
TPS = (("TP1", "GPIO4"), ("TP2", "GPIO5"), ("TP3", "GPIO6"), ("TP4", "GPIO7"),
       ("TP5", "+3V3"), ("TP6", "GND"), ("TP7", "GPIO9"))
for i, (ref, net) in enumerate(TPS):
    x, y = 30.48 + 10.16 * i, 139.7
    s.add(CON, "Connector", "TestPoint", ref, "TestPoint", x, y, footprint=FP_TP,
          ref_off=(-2.54, -5.08), hide_value=True, in_bom=False)
    s.wire((x, y), (x, y + 2.54))
    if net == "+3V3":
        s.power("+3V3", x, y + 2.54, 180)
    elif net == "GND":
        s.power("GND", x, y + 2.54)
    else:
        s.label(net, x, y + 2.54, 270)
s.text("Pastilles de test, face arrière.\nTP6 (GND) et TP7 (GPIO9) à 2,54 mm l'une de l'autre :\n"
       "un cavalier force le mode téléchargement.", 27.94, 129.54)

# ================================================================ BLOC 5 : buffer SN74AHCT125
s.text("BLOC 5 - Buffer 3,3 V -> 5 V (SN74AHCT125, le T est obligatoire)", 162.56, 43.18,
       size=2.54, bold=True)
s.rect(160.02, 45.72, 314.96, 104.14)
u4 = jlc("SN74AHCT125DR", "U4", 195.58, 68.58)
s.stub(u4["1"], -P, "GND")                       # 1OE : porte 1 active
s.stub(u4["2"], -L, "L", "LED_A_TTL")
s.stub(u4["3"], -L, "L", "BUF_A_OUT")
s.stub(u4["4"], -P, "GND")                       # 2OE : porte 2 active
s.stub(u4["5"], -L, "L", "LED_B_TTL")
s.stub(u4["6"], -L, "L", "BUF_B_OUT")
s.stub(u4["7"], -P, "GND")
s.stub(u4["8"], 0, "NC")                         # 3Y
s.stub(u4["9"], P, "GND")                        # 3A à la masse
s.stub(u4["10"], L, "+5V")                       # 3OE au +5V : porte désactivée
s.stub(u4["11"], 0, "NC")                        # 4Y
s.stub(u4["12"], P, "GND")                       # 4A à la masse
s.stub(u4["13"], L, "+5V")                       # 4OE au +5V
s.stub(u4["14"], L, "+5V")                       # VCC
decoupling("C11", "100nF 50V", "C100n", FP_C0603, 231.14, 68.58, "+5V")
for ref, net_in, net_out, y in (("R4", "BUF_A_OUT", "LED_A_DATA", 60.96),
                                ("R5", "BUF_B_OUT", "LED_B_DATA", 73.66)):
    r = res_h(ref, "330", "R330", 271.78, y)
    s.wire(r["1"], (261.62, y))
    s.label(net_in, 261.62, y, 180)
    s.wire(r["2"], (281.94, y))
    s.glabel(net_out, 281.94, y, 0, "output")
s.text("Portes 3 et 4 inutilisées : entrées 3A et 4A à la masse, 3OE et 4OE au +5V.\n"
       "R4 et R5 au plus près des sorties du buffer, pas des LED.\n"
       "C11 entre les broches 14 et 7, au plus près.", 165.1, 96.52)

# ================================================================ BLOC 7 : bus I2C
YB = 187.96
s.text("BLOC 7 - Bus I2C : RTC 0x32, accéléromètre 0x18, capteur de lumière 0x10", 25.4, 170.18,
       size=2.54, bold=True)
s.rect(22.86, 172.72, 350.52, 233.68)

# tirages
for ref, net, x in (("R8", "SDA", 33.02), ("R9", "SCL", 45.72)):
    r = res(ref, "4.7k", "R4k7", x, YB)
    s.power("+3V3", *r["1"])
    s.wire(r["2"], (x, r["2"][1] + 2.54))
    s.label(net, x, r["2"][1] + 2.54, 270)

# alimentation du RTC : +3V3 -> D78 -> RTC_VDD ; BT1 -> R10 -> RTC_VBAT
d78 = jlc("BAT54_C2926171", "D78", 96.52, YB, value="BAT54", ref_off=(-2.54, -3.81), val_off=(-2.54, 3.81))
s.stub(d78["1"], L, "+3V3")                      # anode côté +3V3
s.stub(d78["2"], 0, "NC")
YV = d78["3"][1]
s.wire(d78["3"], (78.74, YV), (68.58, YV))       # cathode -> VDD du RTC
s.label("RTC_VDD", 68.58, YV, 180)
cap_on_rail("C43", "100nF 50V", "C100n", FP_C0603, 78.74, YV)
YT = YB + 25.4
bt1 = jlc("CR1220-A1", "BT1", 119.38, YT, ref_off=(-2.54, -3.81), val_off=(-5.08, 3.81))
r10 = res_h("R10", "4.7k", "R4k7", 101.6, YT)
s.wire(r10["2"], bt1["1"])                       # BT1(+) -> R10
s.stub(bt1["2"], P, "GND")
s.wire(r10["1"], (78.74, YT), (68.58, YT))
s.label("RTC_VBAT", 68.58, YT, 180)
cap_on_rail("C47", "100nF 50V", "C100n", FP_C0603, 78.74, YT)
s.text("D78 sur VDD, pas sur VBAT : anode côté +3V3, cathode côté broche 2 du RTC.", 60.96, 180.34)

# U6 : RTC RX8900CE
u6 = jlc("RX8900CE-NF", "U6", 165.1, YB)
s.stub(u6["1"], -P, "GND")                       # FOE à la masse : FOUT désactivée
s.stub(u6["2"], -L, "L", "RTC_VDD")
s.stub(u6["3"], -L, "L", "RTC_VBAT")
s.stub(u6["4"], 0, "NC")                         # FOUT
s.stub(u6["5"], -L, "L", "SCL")
s.stub(u6["6"], 0, "NC")                         # T1 : broche de test usine, rien dessus
s.stub(u6["7"], L, "L", "SDA")
s.stub(u6["8"], 0, "NC")                         # T2 : broche de test usine, rien dessus
s.stub(u6["9"], P, "GND")
s.stub(u6["10"], 0, "NC")                        # /INT
s.text("FOE à la masse.\nT1 et T2 : broches de test usine,\nni piste ni pastille.", 149.86, 208.28)

# U7 : accéléromètre LIS2DH12
u7 = jlc("LIS2DH12TR", "U7", 238.76, YB)
s.stub(u7["1"], -L, "L", "SCL")
s.stub(u7["2"], -L, "+3V3")                      # CS au +3V3 : mode I2C
s.stub(u7["3"], -P, "GND")                       # SA0 à la masse : adresse 0x18
s.stub(u7["4"], -L, "L", "SDA")
s.stub(u7["5"], -P, "GND")                       # RES à la masse (ce n'est PAS un reset)
s.stub(u7["6"], -P, "GND")
s.stub(u7["7"], P, "GND")
s.stub(u7["8"], P, "GND")
s.stub(u7["9"], L, "+3V3")
s.stub(u7["10"], L, "+3V3")
s.stub(u7["11"], 0, "NC")                        # INT2
s.stub(u7["12"], L, "L", "ACC_INT")
decoupling("C44", "100nF 50V", "C100n", FP_C0603, 289.56, YB, "+3V3")
s.text("CS au +3V3 (mode I2C), SA0 à la masse (0x18),\nRES à la masse : ce n'est pas un reset.",
       215.9, 208.28)

# U8 : capteur de lumière VEML7700-TT (vue de dessus)
u8 = jlc("VEML7700-TT", "U8", 322.58, YB)
s.stub(u8["1"], -L, "L", "SCL")
s.stub(u8["2"], -L, "+3V3")
s.stub(u8["3"], -P, "GND")
s.stub(u8["4"], -L, "L", "SDA")
decoupling("C46", "100nF 50V", "C100n", FP_C0603, 340.36, YB, "+3V3")
s.text("U8 en face avant.\nVEML7700-TT, vue de dessus.", 304.8, 208.28)

s.write(os.path.join(PRJ, "mcu.kicad_sch"), page=PAGE)
print("mcu.kicad_sch écrit :", sum(1 for i in s.items if i[0] == "symbol"), "symboles")
