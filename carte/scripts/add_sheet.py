"""add_sheet.py - ajoute une sous-feuille à la feuille racine du schéma, si elle n'y est pas déjà.

Usage, depuis la racine du projet :
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\add_sheet.py mcu 139.7 102.87

Le nom (mcu, chain_a, chain_b) doit exister dans SHEETS de scripts/passifs.py.
Le symbole de feuille est recopié sur celui de 'power', à la position donnée (mm).
"""
import io
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from passifs import SHEETS  # noqa: E402

name, x, y = sys.argv[1], float(sys.argv[2]), float(sys.argv[3])
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
path = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants", "Horloge-Frise-Reveil-Enfants.kicad_sch")
s = io.open(path, encoding="utf8").read()
uuid, _, page = SHEETS[name]
if uuid in s:
    print("déjà présente :", name)
    sys.exit(0)
a = s.index("\t(sheet\n")
b = s.index("\n\t)\n", a) + 4
blk = s[a:b]
p_uuid = SHEETS["power"][0]
assert p_uuid in blk and '"Sheetname" "power"' in blk
x0, y0, h = 34.29, 102.87, 76.2
blk = blk.replace(p_uuid, uuid)
blk = blk.replace('"Sheetname" "power"', '"Sheetname" "%s"' % name)
blk = blk.replace('"Sheetfile" "power.kicad_sch"', '"Sheetfile" "%s.kicad_sch"' % name)
blk = blk.replace("(at %s %s)" % (x0, y0), "(at %s %s)" % (x, y))
blk = blk.replace("(at %s 102.1584 0)" % x0, "(at %s %s 0)" % (x, round(y - 0.7116, 4)))
blk = blk.replace("(at %s 179.6546 0)" % x0, "(at %s %s 0)" % (x, round(y + h + 0.5846, 4)))
blk = blk.replace('(page "2")', '(page "%s")' % page)
s = s[:b] + blk + s[b:]
io.open(path, "w", encoding="utf8", newline="\n").write(s)
print("ajoutée :", name)
