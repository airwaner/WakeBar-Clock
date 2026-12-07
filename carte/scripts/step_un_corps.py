"""
Version ALLEGEE du STEP de la carte : UN SEUL corps, pour travailler vite dans Fusion 360.

Entree  : meca/Horloge-Frise-Reveil-Enfants.step           (export KiCad : 294 solides, 24 800 faces)
Sortie  : meca/Horloge-Frise-Reveil-Enfants-1corps.step    (1 solide)

Le fichier d'entree n'est pas modifie. A lancer avec FreeCAD (pas avec Python seul) :

  "C:\Program Files\FreeCAD 1.1\bin\freecadcmd.exe" scripts/step_un_corps.py

METHODE
-------
Une simple union booleenne des pieces ne suffit pas : essayee le 2026-11-15, elle
laisse 150 solides (les modeles 3D des composants flottent a quelques centiemes
au-dessus de la carte) et 24 000 faces. Donc :
  - la carte (le plus gros solide) est gardee telle quelle, avec ses 4 trous ;
  - chaque autre solide est remplace par sa BOITE ENGLOBANTE, prolongee jusque
    dans la carte pour que tout fusionne ;
  - le tout est uni en un seul solide.
Les composants sont donc des paves : les hauteurs et les emprises sont exactes,
les formes de detail (ovale de l'USB-C, lentilles) sont perdues. Pour un detail,
revenir au STEP complet.

REPERE DE SORTIE
----------------
Deplace pour coincider avec les fichiers du boîtier (boitier/) et les gabarits DXF :
origine au coin inferieur gauche de la carte, X vers la droite, Y vers le haut.
Z = 0 : face ARRIERE de la carte ; cote LED vers +Z. Le substrat modelise par
KiCad fait 1,51 mm (sans cuivre ni vernis) : sa face avant est a Z = 1,51 et les
composants sont poses a Z = 1,6 environ. Face arriere : composants vers -Z.
"""
import os
import sys
import time

import FreeCAD
import Part

racine = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
entree = os.path.join(racine, 'meca', 'Horloge-Frise-Reveil-Enfants.step')
sortie = os.path.join(racine, 'meca', 'Horloge-Frise-Reveil-Enfants-1corps.step')

RECOUVREMENT = 0.2      # mm : penetration des paves dans la carte, pour garantir la fusion

t0 = time.time()
forme = Part.Shape()
forme.read(entree)
solides = sorted(forme.Solids, key=lambda s: -s.Volume)
carte = solides[0]
bc = carte.BoundBox
print('lu : %d solides, %d faces' % (len(solides), len(forme.Faces)))
print('carte : %.2f x %.2f x %.2f mm, %d faces' % (bc.XLength, bc.YLength, bc.ZLength, len(carte.Faces)))

paves = []
for s in solides[1:]:
    b = s.BoundBox
    zmin, zmax = b.ZMin, b.ZMax
    if (zmin + zmax) / 2.0 >= (bc.ZMin + bc.ZMax) / 2.0:      # face avant
        zmin = min(zmin, bc.ZMax - RECOUVREMENT)
    else:                                                      # face arriere
        zmax = max(zmax, bc.ZMin + RECOUVREMENT)
    if b.XLength < 1e-6 or b.YLength < 1e-6 or zmax - zmin < 1e-6:
        continue
    paves.append(Part.makeBox(b.XLength, b.YLength, zmax - zmin,
                              FreeCAD.Vector(b.XMin, b.YMin, zmin)))

union = carte.multiFuse(paves)
try:
    union = union.removeSplitter()
except Exception as e:
    print('removeSplitter impossible : %s' % e)
union.translate(FreeCAD.Vector(-bc.XMin, -bc.YMin, -bc.ZMin))

bb, bo = union.BoundBox, forme.BoundBox
print('resultat : %d solide(s), %d faces, valide = %s' % (len(union.Solids), len(union.Faces), union.isValid()))
print('emprise  : X %.2f..%.2f  Y %.2f..%.2f  Z %.2f..%.2f' % (bb.XMin, bb.XMax, bb.YMin, bb.YMax, bb.ZMin, bb.ZMax))
print('complet  : X %.2f..%.2f  Y %.2f..%.2f  Z %.2f..%.2f (meme repere)' % (
    bo.XMin - bc.XMin, bo.XMax - bc.XMin, bo.YMin - bc.YMin, bo.YMax - bc.YMin,
    bo.ZMin - bc.ZMin, bo.ZMax - bc.ZMin))
sys.stdout.flush()
union.exportStep(sortie)
print('ecrit : %s (%.1f Mo), %.0f s' % (sortie, os.path.getsize(sortie) / 1e6, time.time() - t0))
