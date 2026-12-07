"""netlist_dump.py - affiche la netlist du schéma, un net par ligne, pour la comparer à docs/technique/schema.md.

Usage, depuis la racine du projet :
    "C:\\Program Files\\KiCad\\10.0\\bin\\kicad-cli.exe" sch export netlist -o net.net ^
        Carte\\Horloge-Frise-Reveil-Enfants\\Horloge-Frise-Reveil-Enfants.kicad_sch
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts\\netlist_dump.py net.net [filtre]

Le filtre optionnel ne garde que les nets dont le nom contient ce texte.
Ne pas committer net.net : c'est un fichier temporaire.
"""
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import kisch  # noqa: E402

r = kisch.parse(open(sys.argv[1], encoding="utf8").read())
flt = sys.argv[2] if len(sys.argv) > 2 else ""
comps = kisch.find(kisch.first(r, "components"), "comp")
print(len(comps), "composants :", " ".join(sorted(str(kisch.first(c, "ref")[1]) for c in comps)))
for c in comps:
    if not str(kisch.first(c, "footprint")[1]):
        print("SANS EMPREINTE :", kisch.first(c, "ref")[1])
for n in kisch.find(kisch.first(r, "nets"), "net"):
    name = str(kisch.first(n, "name")[1])
    if flt in name:
        nodes = sorted("%s.%s" % (kisch.first(x, "ref")[1], kisch.first(x, "pin")[1])
                       for x in kisch.find(n, "node"))
        print(name.ljust(30), " ".join(nodes))
