"""gen_chain.py - génère les feuilles 'chain_a' (D1 à D30) et 'chain_b' (D31 à D77).

Lancement, depuis la racine du projet :
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\gen_chain.py

Les fichiers chain_a.kicad_sch et chain_b.kicad_sch sont ÉCRASÉS à chaque lancement.

L'ORDRE DES RÉFÉRENCES EST IMPÉRATIF (docs/technique/schema.md) : scripts/place_leds.py et le
firmware en dépendent. Les références sont écrites en dur ici, jamais annotées par KiCad.
    D1-D7   digit 1 (dizaines d'heures), segments A B C D E F G
    D8-D14  digit 2 (unités d'heures)
    D15     deux-points, point haut        D16  deux-points, point bas
    D17-D23 digit 3 (dizaines de minutes)  D24-D30 digit 4 (unités de minutes)
    D31-D70 frise, de gauche à droite (boîtier 2020)
    D71 dimanche, D72 samedi, D73 vendredi, D74 jeudi, D75 mercredi, D76 mardi, D77 lundi
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kisch  # noqa: E402
from passifs import LCSC, FP_C0603, FP_C1206, PROJECT, ROOT_UUID, SHEETS  # noqa: E402

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRJ = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants")
JLC = os.path.join(PRJ, "JLCImport.kicad_sym")
DEV = os.path.join(kisch.KICAD_SYM_DIR, "Device.kicad_sym")

LED5050 = "XL-5050RGBC-WS2812B"     # broches : 1 VDD, 2 DOUT, 3 GND, 4 DIN
LED2020 = "WS2812B-2020-V6"         # broches : 1 DO,  2 GND,  3 DI,  4 VDD
PINS = {LED5050: {"VDD": "1", "DOUT": "2", "GND": "3", "DIN": "4"},
        LED2020: {"DOUT": "1", "GND": "2", "DIN": "3", "VDD": "4"}}
ROT = {LED5050: 180, LED2020: 0}    # orientation qui met DIN à gauche et DOUT à droite

PITCH_X, PITCH_Y, X0, PER_ROW = 35.56, 35.56, 45.72, 10


def roles_a():
    r = {}
    digits = ((1, 1, "dizaines h"), (8, 2, "unités h"), (17, 3, "dizaines min"), (24, 4, "unités min"))
    for first, num, what in digits:
        for i, seg in enumerate("ABCDEFG"):
            r[first + i] = "Digit %d (%s)\nsegment %s" % (num, what, seg)
    r[15] = "Deux-points\npoint haut"
    r[16] = "Deux-points\npoint bas"
    return r


def roles_b():
    r = {}
    for i in range(40):
        r[31 + i] = "Frise %d/40" % (i + 1) + ("\n(extrême gauche)" if i == 0 else
                                               "\n(extrême droite)" if i == 39 else "")
    for i, day in enumerate(("dimanche", "samedi", "vendredi", "jeudi", "mercredi", "mardi", "lundi")):
        r[71 + i] = "Jour : %s" % day
    return r


def build(name, short, title, first, last, kind_of, roles, data_net, link_prefix, pwr_base,
          decoup_first, bulk):
    sheet_uuid, file_uuid, page = SHEETS[name]
    s = kisch.Sheet(PROJECT, ROOT_UUID, sheet_uuid, file_uuid, seed=name, pwr_base=pwr_base)
    s.title = name + " - " + short
    s.text(title, 25.4, 25.4, size=2.54, bold=True)
    s.text("Toutes les LED : VDD au +5V, GND à la masse (noms des symboles d'alimentation masqués "
           "pour la lisibilité).\nChaînage DOUT -> DIN de gauche à droite, rangées de dix. "
           "Les références sont imposées : ne jamais réannoter cette feuille.", 25.4, 33.02)
    refs = list(range(first, last + 1))
    y_first = 53.34
    prev_out = None
    for idx, n in enumerate(refs):
        kind = kind_of(n)
        row, col = divmod(idx, PER_ROW)
        x, y = X0 + PITCH_X * col, y_first + PITCH_Y * row
        p = s.add(JLC, "JLCImport", kind, "D%d" % n, kind, x, y, rot=ROT[kind],
                  footprint="JLCImport:" + kind, ref_off=(-3.81, -5.08), hide_value=True)
        pin = {k: p[v] for k, v in PINS[kind].items()}
        s.text(roles[n], x - 8.89, y + 10.16)
        # alimentation
        for net in ("VDD", "GND"):
            px, py = pin[net]
            left = px < x
            xe = px - 2.54 if left else px + 2.54
            s.wire((px, py), (xe, py))
            if net == "GND":
                s.power("GND", xe, py, 270 if left else 90, hide_value=True)
            else:
                s.power("+5V", xe, py, 90 if left else 270, hide_value=True)
        # entrée de données
        dx, dy = pin["DIN"]
        if idx == 0:
            s.wire((dx, dy), (dx - 7.62, dy))
            s.glabel(data_net, dx - 7.62, dy, 180, "input")
        elif col == 0:                       # début de rangée : reprise par étiquette locale
            s.wire((dx, dy), (dx - 7.62, dy))
            s.label("%s_%02d" % (link_prefix, n - 1), dx - 7.62, dy, 180)
        else:                                # liaison directe depuis la LED précédente
            ox, oy = prev_out
            xm = ox + (7.62 if PINS_VDD_RIGHT[kind_of(n - 1)] else 6.35)
            s.wire((ox, oy), (xm, oy), (xm, dy), (dx, dy))
        # sortie de données
        ox, oy = pin["DOUT"]
        if n == last:
            s.nc(ox, oy)                     # dernière LED : DOUT en l'air, volontairement
        elif col == PER_ROW - 1:             # fin de rangée : étiquette locale
            s.wire((ox, oy), (ox + 5.08, oy))
            s.label("%s_%02d" % (link_prefix, n), ox + 5.08, oy, 0)
        prev_out = (ox, oy)

    # découplage : un 100 nF pour trois LED, plus les deux réservoirs de 100 µF
    rows = (len(refs) + PER_ROW - 1) // PER_ROW
    yc = y_first + PITCH_Y * rows + 7.62
    s.text("Découplage : un 100 nF pour trois LED, à placer au plus près du groupe indiqué. "
           "Réservoirs de 100 µF en tête et au milieu de la chaîne.", 25.4, yc - 15.24)
    groups = [refs[i:i + 3] for i in range(0, len(refs), 3)]
    items = [("C%d" % (decoup_first + i), "100nF 50V", "C100n", FP_C0603,
              "D%d-D%d" % (g[0], g[-1])) for i, g in enumerate(groups)]
    items += [(ref, "100µF 10V", "C100u", FP_C1206, where) for ref, where in bulk]
    for i, (ref, value, key, fp, note) in enumerate(items):
        x = 30.48 + 20.32 * i
        c = s.add(DEV, "Device", "C", ref, value, x, yc, footprint=fp, fields={"LCSC": LCSC[key]},
                  ref_off=(2.54, -1.27), val_off=(2.54, 1.27))
        s.power("+5V", *c["1"], hide_value=True)
        s.power("GND", *c["2"], hide_value=True)
        s.text(note, x - 3.81, yc + 11.43)
    s.write(os.path.join(PRJ, name + ".kicad_sch"), page=page)
    print("%s.kicad_sch écrit : %d LED, %d condensateurs" % (name, len(refs), len(items)))


# côté de la broche VDD une fois la LED orientée DIN à gauche : à droite pour la 5050, à gauche pour la 2020
PINS_VDD_RIGHT = {LED5050: True, LED2020: False}

build("chain_a", "digits, 30 LED", "chain_a - chaîne A : digits et deux-points, 30 LED 5050 (D1 à D30)",
      1, 30, lambda n: LED5050, roles_a(), "LED_A_DATA", "CHAIN_A", 400,
      decoup_first=13, bulk=(("C39", "tête de chaîne A"), ("C40", "milieu de chaîne A")))
build("chain_b", "frise et jours, 47 LED", "chain_b - chaîne B : frise (D31 à D70, 2020) et jours (D71 à D77, 5050)",
      31, 77, lambda n: LED2020 if n <= 70 else LED5050, roles_b(), "LED_B_DATA", "CHAIN_B", 600,
      decoup_first=23, bulk=(("C41", "tête de chaîne B"), ("C42", "milieu de la frise")))
