# Site du projet

Publié sur GitHub Pages depuis la branche `gh-pages`, qui reprend ce dossier (`git subtree split --prefix site`) : https://airwaner.github.io/WakeBar-Clock/

| Dossier | Contenu | Reconstruire |
|---|---|---|
| `simulateur/` | le simulateur en ligne (cœur du firmware en WebAssembly) | `python simulateur/web/construire.py` (Emscripten) |
| `console/` | console série Web Serial (diagnostic, sans redémarrer la carte) | page autonome, rien à construire |
| `flasheur/` | le flasheur ESP Web Tools et les binaires | voir ci-dessous |

Flasheur : compiler `firmware/` (environnement `wakebar`), puis fusionner bootloader, table de partitions et application en un seul fichier, posé à l'adresse 0 :

```
esptool.py --chip esp32c3 merge_bin -o site/flasheur/wakebar-clock-<version>.bin \
  --flash_mode dio --flash_freq 80m --flash_size 4MB \
  0x0 firmware/.pio/build/wakebar/bootloader.bin \
  0x8000 firmware/.pio/build/wakebar/partitions.bin \
  0xe000 ~/.platformio/packages/framework-arduinoespressif32/tools/partitions/boot_app0.bin \
  0x10000 firmware/.pio/build/wakebar/firmware.bin
```

Copier aussi `firmware.bin` en `wakebar-clock-<version>-ota.bin` (mise à jour depuis la page de réglage). **On garde toutes les versions** : ajouter `flasheur/manifest-<version>.json` (copie du précédent, version et nom de fichier changés), recopier ce manifeste en `flasheur/manifest.json` (lien des anciennes pages), et ajouter en tête du tableau `VERSIONS` de `flasheur/index.html` une ligne qui dit en une phrase ce qu'apporte la version (la même idée que `CHANGELOG.md`).
