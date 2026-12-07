"""Construit le simulateur en ligne (dossier site/simulateur/) avec Emscripten.

Le cœur du firmware (firmware/lib/logique) et simulateur/simu.cpp sont compilés en
WebAssembly. Les deux pages HTML sont extraites telles quelles des en-têtes du firmware
(simulateur/page_simu.h et firmware/src/page_web.h) : le simulateur en ligne montre donc
exactement la page de réglage du réveil.

Prérequis : Emscripten (https://emscripten.org), em++ accessible ou chemin donné par la
variable d'environnement EMXX.

Lancement, depuis la racine du dépôt :
    python simulateur/web/construire.py
"""
import os
import re
import shutil
import subprocess
import sys

RACINE = os.path.abspath(os.path.join(os.path.dirname(__file__), "..", ".."))
FW = os.path.join(RACINE, "firmware")
SIMU = os.path.join(RACINE, "simulateur")
SORTIE = os.path.join(RACINE, "site", "simulateur")


def lire(chemin):
    with open(chemin, encoding="utf-8") as f:
        return f.read()


def ecrire(chemin, texte):
    with open(chemin, "w", encoding="utf-8", newline="\n") as f:
        f.write(texte)


def chaine_brute(source, nom):
    """Contenu d'une chaîne C++ brute : static const char NOM[] ... = R"DELIM(...)DELIM";"""
    m = re.search(r"static const char " + nom + r"\[\][^=]*=\s*R\"(\w*)\((.*?)\)\1\"", source, re.S)
    if not m:
        sys.exit("Chaîne %s introuvable" % nom)
    return m.group(2)


def octets(source, nom):
    m = re.search(r"static const uint8_t " + nom + r"\[\][^{]*\{(.*?)\};", source, re.S)
    return bytes(int(x, 16) for x in re.findall(r"0x([0-9a-fA-F]{2})", m.group(1)))


def compiler():
    emcc = os.environ.get("EMXX") or shutil.which("em++") or shutil.which("em++.bat")
    if not emcc:
        sys.exit("em++ introuvable : installer Emscripten ou définir EMXX")
    logique = os.path.join(FW, "lib", "logique")
    sources = [os.path.join(SIMU, "simu.cpp")] + [
        os.path.join(logique, f) for f in sorted(os.listdir(logique)) if f.endswith(".cpp")
    ]
    cmd = [emcc, "-O2", "-std=gnu++11", "-Wall",
           "-I" + os.path.join(FW, "src"), "-I" + logique, "-I" + os.path.join(SIMU, "shim"),
           "-sMODULARIZE=1", "-sEXPORT_NAME=WakeBarSimu", "-sENVIRONMENT=web",
           "-sSINGLE_FILE=1", "-sALLOW_MEMORY_GROWTH=1",
           "-sEXPORTED_FUNCTIONS=_main,_sim_requete", "-sEXPORTED_RUNTIME_METHODS=cwrap",
           "-o", os.path.join(SORTIE, "simu.js")] + sources
    print(" ".join(cmd))
    subprocess.run(cmd, check=True)


def pages():
    pont = '<script src="pont.js"></script>'
    simu = chaine_brute(lire(os.path.join(SIMU, "page_simu.h")), "PAGE_SIMU")
    simu = simu.replace('<iframe src="/page"', '<iframe src="page.html"')
    simu = simu.replace("Le vrai cœur du firmware tourne sur ce PC.",
                        "Le vrai cœur du firmware tourne dans ce navigateur (WebAssembly).")
    simu = simu.replace("simulateur arrêté", "simulateur en cours de chargement…")
    simu = simu.replace("<head>", "<head>" + pont, 1)
    ecrire(os.path.join(SORTIE, "index.html"), simu)

    entete = lire(os.path.join(FW, "src", "page_web.h"))
    page = chaine_brute(entete, "PAGE_WEB")
    page = re.sub(r'<link rel="manifest"[^>]*>', "", page)
    page = page.replace('href="/icone.png"', 'href="icone.png"')
    page = page.replace("<head>", "<head>" + pont, 1)
    ecrire(os.path.join(SORTIE, "page.html"), page)

    with open(os.path.join(SORTIE, "icone.png"), "wb") as f:
        f.write(octets(lire(os.path.join(FW, "src", "icone.h")), "ICONE_PNG"))
    shutil.copy(os.path.join(SIMU, "web", "pont.js"), SORTIE)


if __name__ == "__main__":
    os.makedirs(SORTIE, exist_ok=True)
    compiler()
    pages()
    print("Simulateur en ligne construit dans", SORTIE)
