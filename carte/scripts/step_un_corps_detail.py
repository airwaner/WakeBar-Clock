"""
STEP de la carte en UN SEUL corps, avec les FORMES REELLES des composants.

Entree  : meca/Horloge-Frise-Reveil-Enfants.step                  (export KiCad, 294 solides)
Sortie  : meca/Horloge-Frise-Reveil-Enfants-1corps-detail.step    (1 solide, faces d'origine)

Ni le fichier d'entree ni la version en paves (scripts/step_un_corps.py ->
...-1corps.step, gardee comme ebauche) ne sont modifies.
A lancer avec FreeCAD (pas avec Python seul), compter 2 minutes :

  "C:\\Program Files\\FreeCAD 1.1\\bin\\freecadcmd.exe" scripts/step_un_corps_detail.py

METHODE
-------
1. Union booleenne de tous les solides. Elle soude les pieces de chaque composant
   entre elles, mais les composants restent separes de la carte : KiCad modelise
   un substrat de 1,51 mm, et les composants sont poses a 1,6 mm (cuivre + vernis),
   soit un jour d'environ 0,05 mm.
2. Sous chaque composant reste flottant, ajout d'une CALE : une plaque a l'emprise
   du composant, qui comble ce jour (elle entre de 0,2 mm dans la carte et de
   0,05 mm dans le composant). C'est la seule geometrie ajoutee.
3. Nouvelle union : un seul solide, dont les faces exterieures sont celles des
   modeles 3D d'origine.
4. Suppression des cavites internes (air enferme) : seule l'enveloppe exterieure
   est gardee.

REPERE DE SORTIE (le meme que la version en paves et que les gabarits DXF)
--------------------------------------------------------------------------
Origine au coin inferieur gauche de la carte, X vers la droite, Y vers le haut.
Z = 0 : face ARRIERE de la carte ; cote LED vers +Z ; face avant du substrat a
Z = 1,51, composants avant poses a Z = 1,6 environ.
"""
import os
import sys
import time

import FreeCAD
import Part

racine = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
entree = os.path.join(racine, 'meca', 'Horloge-Frise-Reveil-Enfants.step')
sortie = os.path.join(racine, 'meca', 'Horloge-Frise-Reveil-Enfants-1corps-detail.step')

DANS_CARTE = 0.2        # mm : penetration de la cale dans la carte
DANS_COMPOSANT = 0.05   # mm : penetration de la cale dans le composant
JOUR_MAX = 0.5          # mm : au-dela, le composant est signale (cale inhabituelle)
TOL_SUSPECTE = 0.005    # mm : tolerance au-dela de laquelle un modele 3D est repare
TOL_REPAREE = 1e-4      # mm : tolerance imposee au modele repare

t0 = time.time()


def dire(texte):
    print('%4.0f s  %s' % (time.time() - t0, texte))
    sys.stdout.flush()


forme = Part.Shape()
forme.read(entree)
solides = sorted(forme.Solids, key=lambda s: -s.Volume)
carte = solides[0]
bc = carte.BoundBox
zmilieu = (bc.ZMin + bc.ZMax) / 2.0
dire('lu : %d solides, %d faces' % (len(solides), len(forme.Faces)))

# 0. reparation des modeles a tolerance aberrante. Le modele 3D du support de pile
#    BT1 (CR1220-A1) contient deux sommets declares avec 0,9 et 0,4 mm de tolerance
#    alors que sa geometrie est exacte. Sans correction, cette tolerance se propage a
#    l'union : FreeCAD la juge valide, mais Fusion 360 n'arrive pas a la coudre et
#    l'importe comme une peau ouverte (constate le 2026-11-16).
def tol_max(forme_):
    return max([v.Tolerance for v in forme_.Vertexes] + [e.Tolerance for e in forme_.Edges])


for i, sol in enumerate(solides):
    t = tol_max(sol)
    if t > TOL_SUSPECTE:
        rep = sol.copy()
        rep.fixTolerance(TOL_REPAREE)
        b = sol.BoundBox
        dire('tolerance %.3f mm reparee (valide = %s) : piece centree X %.1f Y %.1f'
             % (t, rep.isValid(), b.Center.x - bc.XMin, b.Center.y - bc.YMin))
        if rep.isValid():
            solides[i] = rep
carte = solides[0]

# 1. premiere union : soude les pieces de chaque composant
union = carte.multiFuse(solides[1:])
morceaux = sorted(union.Solids, key=lambda s: -s.Volume)
dire('premiere union : %d solides' % len(morceaux))

# 2. une cale sous chaque morceau flottant
base = morceaux[0]                       # la carte (et ce qui la touche deja)
bb0 = base.BoundBox
cales = []
loin = 0
for m in morceaux[1:]:
    b = m.BoundBox
    if (b.ZMin + b.ZMax) / 2.0 >= zmilieu:          # composant de la face avant
        jour = b.ZMin - bc.ZMax
        z0, z1 = bc.ZMax - DANS_CARTE, b.ZMin + DANS_COMPOSANT
    else:                                           # composant de la face arriere
        jour = bc.ZMin - b.ZMax
        z0, z1 = b.ZMax - DANS_COMPOSANT, bc.ZMin + DANS_CARTE
    if jour > JOUR_MAX:
        loin += 1
        print('      attention : morceau a %.2f mm de la carte, centre X %.1f Y %.1f'
              % (jour, b.Center.x - bc.XMin, b.Center.y - bc.YMin))
    if z1 - z0 < 1e-6:
        # le morceau traverse deja le plan de la carte sans la toucher (pions de J1
        # dans leurs trous, avec du jeu) : cale a cheval sur la face de la carte
        if (b.ZMin + b.ZMax) / 2.0 >= zmilieu:
            z0, z1 = bc.ZMax - DANS_CARTE, bc.ZMax + DANS_COMPOSANT
        else:
            z0, z1 = bc.ZMin - DANS_COMPOSANT, bc.ZMin + DANS_CARTE
    cales.append(Part.makeBox(b.XLength, b.YLength, z1 - z0,
                              FreeCAD.Vector(b.XMin, b.YMin, z0)))
dire('%d cales ajoutees, %d morceaux eloignes de la carte' % (len(cales), loin))

# 3. union finale
final = base.multiFuse(morceaux[1:] + cales)
dire('union finale : %d solide(s), %d faces' % (len(final.Solids), len(final.Faces)))
# (removeSplitter n'est pas applique : essaye, 5 minutes de calcul pour 2 faces de moins)

# 4. suppression des cavites internes (air enferme sous les composants) : on ne
#    garde que l'enveloppe exterieure de chaque solide, la seule utile au boitier
nettoyes = []
for sol in final.Solids:
    if len(sol.Shells) > 1:
        sol = Part.Solid(sol.OuterShell)
    nettoyes.append(sol)
final = nettoyes[0] if len(nettoyes) == 1 else Part.makeCompound(nettoyes)
dire('cavites internes supprimees : %d faces' % len(final.Faces))
final.translate(FreeCAD.Vector(-bc.XMin, -bc.YMin, -bc.ZMin))

bb = final.BoundBox
dire('resultat : %d solide(s), %d faces, valide = %s'
     % (len(final.Solids), len(final.Faces), final.isValid()))
tf = tol_max(final)
print('      tolerance maximale : %.5f mm %s'
      % (tf, '(OK)' if tf <= TOL_SUSPECTE else '(TROP GRANDE : Fusion 360 risque de ne pas coudre le solide)'))
print('      coque fermee : %s' % all(sh.isClosed() for sh in final.Shells))
print('      emprise : X %.2f..%.2f  Y %.2f..%.2f  Z %.2f..%.2f'
      % (bb.XMin, bb.XMax, bb.YMin, bb.YMax, bb.ZMin, bb.ZMax))
print('      volume : %.1f mm3 (pieces d\'origine : %.1f)'
      % (final.Volume, sum(s.Volume for s in solides)))
sys.stdout.flush()
final.exportStep(sortie)
dire('ecrit : %s (%.1f Mo)' % (sortie, os.path.getsize(sortie) / 1e6))
