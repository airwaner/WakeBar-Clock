"""sync_fields.py - recopie Valeur et champs (LCSC, Manufacturer...) du schéma vers le PCB.

Équivalent limité de « Mettre à jour le PCB à partir du schéma » (F8), sans interface :
ne touche NI aux positions, NI aux nets, NI aux empreintes. Sert quand une valeur ou une
référence LCSC change dans scripts/passifs.py après la création de la carte.

Usage (KiCad fermé) :
    "C:\\Program Files\\KiCad\\10.0\\bin\\python.exe" scripts/sync_fields.py
"""
import os, subprocess, sys, tempfile
import xml.etree.ElementTree as ET
import pcbnew

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
PRJ = os.path.join(ROOT, "Carte", "Horloge-Frise-Reveil-Enfants", "Horloge-Frise-Reveil-Enfants")
CLI = r"C:\Program Files\KiCad\10.0\bin\kicad-cli.exe"
SKIP = {"Footprint", "Datasheet", "Reference", "Value"}

xml = os.path.join(tempfile.gettempdir(), "hfre_netlist.xml")
subprocess.run([CLI, "sch", "export", "netlist", "--format", "kicadxml", "-o", xml, PRJ + ".kicad_sch"],
               check=True, stdout=subprocess.DEVNULL)
comps = {}
for c in ET.parse(xml).getroot().iter("comp"):
    f = {x.get("name"): (x.text or "") for x in c.iter("field")}
    comps[c.get("ref")] = (c.findtext("value") or "", f)

board = pcbnew.LoadBoard(PRJ + ".kicad_pcb")
n = 0
for fp in board.GetFootprints():
    ref = fp.GetReference()
    if ref not in comps:
        continue
    val, fields = comps[ref]
    if fp.GetValue() != val:
        print("%s : valeur %r -> %r" % (ref, fp.GetValue(), val)); fp.SetValue(val); n += 1
    for k, v in fields.items():
        if k in SKIP:
            continue
        cur = fp.GetFieldText(k) if fp.HasField(k) else None
        if cur != v:
            print("%s : %s %r -> %r" % (ref, k, cur, v))
            fp.SetField(k, v)
            fld = fp.GetField(k)
            fld.SetVisible(False)
            n += 1
if n:
    board.Save(PRJ + ".kicad_pcb")
print("%d champ(s) modifié(s)" % n)
