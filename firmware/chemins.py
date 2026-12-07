# Script PlatformIO : retire le dossier personnel de l'utilisateur des chemins de fichiers
# que les assertions (__FILE__) inscrivent dans le binaire. Le firmware publié ne contient
# ainsi aucun chemin de la machine qui l'a compilé.
Import("env")
import os

maison = os.path.expanduser("~")
cartes = set()
for m in (maison, maison.replace("\\", "/"), "/" + maison.replace("\\", "/")):
    cartes.add("-ffile-prefix-map=%s=~" % m)
for e in (env, DefaultEnvironment()):
    e.Append(CCFLAGS=sorted(cartes))
