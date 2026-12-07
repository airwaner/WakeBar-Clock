# Simulateur

Le **vrai cœur du firmware** (`firmware/lib/logique`) affiché dans un navigateur : la façade aux 77 LED, un panneau pour régler l'heure, la lumière, l'alimentation et les tapotements, et la **vraie page de réglage** du réveil.

- **En ligne, sans rien installer** : https://airwaner.github.io/WakeBar-Clock/simulateur/ (construit par `web/construire.py` avec Emscripten, dans `site/simulateur/`).
- **Sur PC (Windows)** : depuis `firmware/`, `pio run -e simu`, puis lancer `.pio/build/simu/program.exe 8765` et ouvrir http://localhost:8765.

Ce qui est fidèle : tout le comportement (horaires, frise, fondus, jour/nuit, grasse matinée, sieste, tutoriel, courant) et la page de réglage. Ce qui ne l'est pas : le rendu optique derrière le diffuseur (approximation), le Wi-Fi, le RTC, les vacances scolaires, la mise à jour du logiciel. Les réglages ne sont pas conservés.

| Fichier | Rôle |
|---|---|
| `simu.cpp` | le cœur et la même API que le firmware ; serveur HTTP local (PC) ou fonction `sim_requete()` (WebAssembly) |
| `page_simu.h` | la façade et le panneau de commande |
| `shim/Arduino.h` | faux `Arduino.h`, pour inclure la page du firmware telle quelle |
| `web/pont.js` | remplace `fetch()` vers l'API par un appel au cœur WebAssembly |
| `web/construire.py` | construit le simulateur en ligne |
