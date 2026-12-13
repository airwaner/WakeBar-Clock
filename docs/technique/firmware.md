# Firmware

**Version 0.10.0.** Ce document décrit ce qui est codé et comment s'en servir : outils, simulateur, organisation du code, rendu, frise, réseau, sécurité, console. La logique pure est couverte par 51 tests unitaires qui passent sur PC. Historique des versions : `CHANGELOG.md` à la racine du dépôt.

---

## Outils et commandes

Projet PlatformIO dans le dossier `firmware/` du dépôt (`firmware/platformio.ini`) : ouvrir ce dossier dans VSCode avec l'extension PlatformIO. Socle : **Arduino-ESP32 2.0.11** (plateforme `espressif32@6.4.0`), carte `esp32-c3-devkitm-1`. `Serial` est le port USB natif de l'ESP32-C3 (USB-Serial-JTAG, 115200 bauds). Partition `min_spiffs.csv` : deux emplacements d'application de 1,9 Mo (mise à jour OTA), pas de système de fichiers. Taille actuelle : 1,18 Mo, soit 60 %.

| Environnement | Rôle |
|---|---|
| `wakebar` | Carte v1.0, LED pilotées par SPI double ligne + DMA. **Par défaut.** |
| `wakebar_rmt` | Même firmware, LED pilotées par le périphérique RMT. **Repli** si le pilote SPI ne donne rien sur la carte réelle. |
| `native` | Tests unitaires de `lib/logique` sur PC. |
| `simu` | Simulateur PC : aperçu web du firmware. Voir « Aperçu web ». |

Dans VSCode : boutons PlatformIO habituels (Build, Upload, Monitor). En ligne de commande, depuis `firmware/` :

```
pio run -e wakebar                 compiler
pio run -e wakebar -t upload       flasher par l'USB-C (secours : pont GND-IO9 puis brancher)
pio device monitor                 console série
pio test -e native                 tests unitaires sur PC
```

Les tests et le simulateur PC ont besoin d'un compilateur `gcc` pour le PC (sous Windows : `pio pkg install -g --tool platformio/toolchain-gccmingw32`, puis ajouter `~/.platformio/packages/toolchain-gccmingw32/bin` au PATH).

---

## Aperçu web — le simulateur

**En ligne, sans rien installer** : le même simulateur, compilé en WebAssembly, tourne dans le navigateur (lien dans le `README.md`). Il se reconstruit avec `python simulateur/web/construire.py` (Emscripten nécessaire) ; le résultat va dans `site/simulateur/`. Les pages sont extraites telles quelles de `simulateur/page_simu.h` et `firmware/src/page_web.h`, et `simulateur/web/pont.js` remplace `fetch()` pour les chemins de l'API.

**Sur PC (Windows)** :

**Pour développer sans carte.** Le programme `simulateur/simu.cpp` fait tourner sur le PC le vrai cœur du firmware (`lib/logique/coeur.h`, le même fichier que celui compilé pour l'ESP32) et l'affiche dans un navigateur.

```
pio run -e simu                       construire  →  .pio/build/simu/program.exe
.pio/build/simu/program.exe 8765      lancer, puis ouvrir http://localhost:8765
```

La page montre :

- **La façade** : les 77 LED dessinées aux cotes de `implantation.md` (digits, deux-points, frise, lettres des jours), avec les couleurs calculées par le firmware après écrêtage.
- **Heure simulée** : heure et date au choix, sauts de ±10 min et ±1 h, vitesse × 1 à × 900, pause, cases « heure connue » et « validée ».
- **Capteurs** : lumière ambiante (0,1 à 1 000 lux), présence du capteur, tension USB (4,4 à 5,2 V), boutons « double tapotement » et « triple tapotement ».
- **État** : phase, nuit, profil, ambiance, plafond et courant estimé, écrêtage.
- **Exposition de l'aperçu** : éclaircit le dessin pour examiner les niveaux de nuit, sans agir sur le firmware.
- **La vraie page de réglage** du firmware (`src/page_web.h`), dans un cadre en bas : ses réglages agissent sur la façade simulée.

Ce qui est fidèle : tout `lib/logique` (planning, frise, fondus, gamma, ambiance jour/nuit avec sa temporisation de 3 s, grasse matinée, plafond et écrêtage de courant) et la page de réglage.

Ce qui ne l'est pas :

- **Le rendu optique.** Les couleurs à l'écran sont une approximation : ni diffuseur, ni cavités, et le dithering n'est pas montré (le dessin utilise la consigne moyenne). Les LED 2020 de la frise sont dessinées trois fois moins lumineuses que les 5050.
- **Le matériel** : pilote des LED, I²C, Wi-Fi, RTC, NTP, OTA ne sont pas simulés. Le calendrier scolaire non plus (profil « vacances » jamais appliqué).
- **L'API** : `simu.cpp` réécrit les réponses JSON de `src/reseau.cpp`. ⚠️ Si un champ change dans `reseau.cpp`, le reporter dans `simu.cpp`.
- Les réglages ne sont pas conservés à l'arrêt du simulateur.

---

## Organisation du code

```
firmware/platformio.ini
lib/logique/          LOGIQUE PURE, sans Arduino, testée sur PC
  calendrier.h          dates civiles, jour de la semaine
  planning.h/.cpp       profils, nuit du matin, phases
  frise.h/.cpp          échelle non linéaire, zones, curseur sous-pixel
  courant.h/.cpp        plafond selon VBUS, écrêtage, dithering
  taps.h                comptage double / triple tapotement
  disposition.h         index des 77 LED, table 7 segments
  scene.h/.cpp          composition de l'image, fondus, gamma
  coeur.h/.cpp          LE CŒUR : tout le comportement, partagé avec le simulateur
src/                  COUCHE MATÉRIELLE
  config.h              broches et constantes de la carte v1.0
  main.cpp              setup(), loop() : relie le matériel au cœur
  appli.h               état et actions partagés (page web, console)
  reglages.h/.cpp       réglages utilisateur en NVS
  leds.h/.cpp           pilote des deux chaînes, tâche 400 Hz
  capteurs.h/.cpp       RX8900, LIS2DH12, VEML7700, VBUS
  horloge.h/.cpp        NTP, RTC, sauvegarde NVS, heure simulée
  vacances.h/.cpp       calendrier scolaire (API Éducation nationale)
  reseau.h/.cpp         Wi-Fi, point d'accès, mDNS, serveur web, OTA
  mqtt.h/.cpp           Home Assistant par MQTT (option, client esp-mqtt)
  page_web.h            la page de réglage (HTML embarqué)
  console.h/.cpp        console série et banc de test
test/test_logique/    51 tests unitaires
../simulateur/        SIMULATEUR (PC et navigateur)
  simu.cpp              le cœur + la même API que le firmware (serveur local, ou WebAssembly)
  web/                  construction du simulateur en ligne (construire.py, pont.js)
  page_simu.h           façade dessinée et panneau de commande
  shim/Arduino.h        faux Arduino.h, pour inclure src/page_web.h
  lien.py               édition de liens statique
```

Règle : tout ce qui est un calcul ou un comportement (horaires, positions, couleurs, courant, ambiance, tapotements) va dans `lib/logique`, donc tourne aussi dans le simulateur. `src/` ne contient que la colle avec le matériel.

Deux tâches en plus de la boucle principale : `leds` (priorité 10, une trame toutes les 2,5 ms) et `vacances` (à usage unique, le temps d'une requête HTTPS). Tout le bus I²C est utilisé depuis la boucle principale seulement.

Cadences de la boucle principale : tapotements toutes les 5 ms, lumière toutes les 500 ms, alimentation et horloge chaque seconde, rendu toutes les 20 ms (50 Hz).

---

## Les deux points qui conditionnent le matériel

### Écrêtage de courant — obligatoire

Sans écrêtage, 77 LED en blanc plein demandent près de 2 A (et plus de 4 A selon les fiches) : l'appareil redémarrerait en boucle. Le dimensionnement de C1, de F1 et des pistes part de 600 mA.

Codé dans `ecreter()` (`lib/logique/courant.cpp`), appelé par `leds_ecrire()` (`src/leds.cpp`) : c'est **le seul point d'entrée vers les LED**, donc rien ne contourne l'écrêtage, pas même le banc de test. À chaque image, les 231 consignes sont sommées, converties en mA, et si le total dépasse le budget, toutes sont multipliées par le même facteur.

Hypothèses de `lib/logique/courant.h` (`ParamCourant`), **à mesurer sur la carte réelle** :

| Paramètre | Valeur | Sens |
|---|---|---|
| `mA5050` | 12 mA | par canal à pleine échelle (36 mA en blanc) |
| `mA2020` | 5 mA | par canal à pleine échelle (15 mA en blanc) |
| `fixe_mA` | 180 mA | ESP32 en Wi-Fi (~120 mA) + courant de repos des 77 LED (~60 mA) |
| `min_mA` | 30 mA | budget lumière plancher |

Budget lumière = plafond total − `fixe_mA`.

### Plafond adaptatif sur VBUS_SENSE

`VBUS_SENSE` (GPIO3, ADC1_CH3) est lu chaque seconde, moyenne de 8 mesures, `VBUS = V_adc / 0,3154`.

| Tension VBUS | Plafond de courant total |
|---|---|
| > 4,90 V | 800 mA |
| 4,75 à 4,90 V | 600 mA |
| 4,60 à 4,75 V | 400 mA |
| < 4,60 V | 250 mA |

Descente immédiate d'un cran ; remontée seulement si la tension dépasse le seuil de 50 mV. Le plafond appliqué suit la cible en douceur : −200 mA par seconde en descente, +25 mA par seconde en montée. Il démarre à 400 mA.

**Essai sur alimentation faible (carte n° 2, 2026-12-02, alim 5 V 400 mA et câble de 1 m).** En v0.7.9, `tout 100` a laissé la carte **figée** (LED allumées très pâles, chiffres vert-bleuté, frise rosée ; ping OK mais plus de réponse HTTP) : boucle principale bloquée, cause inconnue, et rien pour la relancer. Défaut de l'essai mis en évidence au passage : il bloquait la boucle, donc le plafond restait figé à 800 mA pendant 5 s. En v0.7.10, avec le plafond qui tourne : descente 800 → 650 → 450 → 400 mA en 2 s, VBUS au plus bas 4,63 V (mesure toutes les 500 ms), puis oscillation lente 400 à 475 mA (remontée de 25 mA/s quand VBUS repasse 4,80 V, redescente ensuite) ; aucun blocage. Le plafond figé (`fige=1`) n'a pas reproduit le blocage sur cette alim-là (VBUS au plus bas 4,54 V). **Cause trouvée ensuite avec une seconde alim 400 mA (5,20 V à vide) et le journal UDP : un verrou électrique, pas un blocage logiciel** (voir « Protection des alimentations faibles »).

---

## Pilote des LED

**SPI2 en mode « dual output » + DMA** (`src/leds.cpp`). À chaque coup d'horloge le SPI sort 2 bits, un par ligne de données : ligne D0 = GPIO10 = chaîne A, ligne D1 = GPIO1 = chaîne B. Un seul transfert DMA pilote donc les deux chaînes en parallèle, sans interruption pendant la trame (le Wi-Fi et les écritures en flash ne peuvent pas la perturber). Horloge 3,2 MHz, 4 coups par bit WS2812 : bit 0 = `1000` (haut 312 ns), bit 1 = `1100` (haut 625 ns). L'horloge ne sort sur aucune broche. Tirage interne à la masse sur les deux lignes pour garantir le niveau bas entre trames.

Trame : 47 LED × 24 bits × 1,25 µs = 1,41 ms, toutes les 2,5 ms (**400 Hz**). Ordre des couleurs sur le fil : vert, rouge, bleu.

**Si rien ne s'allume à la réception** : flasher l'environnement `wakebar_rmt` (pilote RMT classique). Si lui fonctionne, le défaut est dans le pilote SPI ; à regarder à l'oscilloscope sur R4 et R5 : ordre des lignes D0/D1 et niveau de repos.

---

## Rendu visuel

Chaîne de calcul, 50 fois par seconde (`lib/logique/scene.cpp`) : couleurs « perçues » de 0 à 1 par LED → fondus → gamma → consignes linéaires → écrêtage → dithering (400 Hz).

### Gamma et dithering

`linéaire = perçu ^ 2,2`, table de 1024 entrées. Les consignes linéaires sont en **unités de 1/8 de pas PWM** (pleine échelle 2040) : les 3 bits supplémentaires sont rendus par dithering temporel (delta-sigma, `pasDither()` de `courant.h`), dont le motif se répète en 8 trames au plus, soit 20 ms. Les phases sont décalées d'un canal à l'autre.

Limite connue : en dessous d'environ 3 % de luminosité perçue, la consigne tombe à zéro. À 15 % (réglage de nuit par défaut), le rouge d'un digit vaut 34 unités (4 pas PWM) et son vert 2 unités : l'ambre tire vers le rouge. **À 10 %, le simulateur a montré que la zone jaune de la frise devenait rouge pur**, d'où les valeurs par défaut actuelles. À juger derrière le diffuseur réel ; `BITS_DITHER` peut passer à 4 si la résolution manque.

### Fondus

Rien ne change brutalement. Niveau général : constante de temps 0,8 s (environ 2,5 s pour redescendre après un tapotement), 0,25 s en montée. Apparition et disparition des digits et de la frise : 0,5 s et 0,8 s. Teinte : 3 s. Chaque LED a en plus son propre fondu de 0,12 s (changement de minute, déplacement du curseur). Constantes `TAU_*` en tête de `scene.cpp`.

### Digits, deux-points, jour

Format 24 h, pas de zéro de tête sur les heures, deux-points fixes. Une seule lettre de jour allumée.

**Couleur des chiffres et des deux-points (v0.5.0, choix de conception)** : tant que la **frise est allumée** (du coucher à la fin du vert), ils prennent **la couleur de la zone en cours** — rouge `(1 ; 0,10 ; 0)`, jaune `(1 ; 0,80 ; 0)`, vert `(0 ; 1 ; 0,12)`, les couleurs de la frise —, **quelle que soit la lumière de la pièce** (l'enfant qui allume la lumière voit toujours où en est sa nuit). Passage d'une zone à l'autre et allumage / extinction de la frise en fondu d'environ 2,5 s (`TAU_ZONE` 0,8 s). Le reste du temps : la couleur de jour (blanc chaud `(1 ; 0,85 ; 0,62)` ou couleur / dégradé choisis), **même dans le noir**, assombrie par la luminosité « Nuit ». La lettre du jour garde son glissement ambre `(1 ; 0,30 ; 0)` dans le noir → blanc chaud à partir de 300 lux (logarithmique entre le seuil jour/nuit et 300 lux), ou ses couleurs de type de journée jour / nuit. Couleurs en tête de `scene.cpp`, **à ajuster derrière le diffuseur** (le jaune à faible luminosité peut tirer vers l'orange).

Heure non validée : digits et jour en pulsation lente (période 4 s). Heure inconnue : quatre tirets.

### Frise (deux décomptes depuis la v0.7.0)

Choix de conception du 2026-11-29, après un essai réel : vers 7 h, un enfant a dit « on n'est qu'à moitié » en voyant le curseur au milieu de la frise, alors que l'ancienne échelle (12 LED pour la nuit jusqu'à H − 90 min, 26 LED pour les 90 dernières minutes) l'avait fait avancer très lentement. Une moitié de barre doit vouloir dire une moitié du temps. D'où **deux décomptes, chacun linéaire** :

| Moment | LED 1 à 35 | LED 36 à 38 | LED 39 et 40 | Curseur |
|---|---|---|---|---|
| Décompte 1 : coucher → « peut se réveiller » | rouge | jaune (annonce) | vert | traverse le rouge à vitesse constante (nuit 20 h → 6 h 45 : 18 min 26 s par LED) |
| Bascule, à « peut se réveiller » | le rouge sort par la gauche, le jaune s'étire (3 s) | | vert | glisse de la LED 35 à la LED 1 |
| Décompte 2 : « peut se réveiller » → « peut se lever » | jaune | jaune | vert | traverse le jaune (30 min : 47 s par LED), la fin « avance plus vite » |
| À « peut se lever » | vert pendant `dureeVertMin` (60 min), puis frise de jour jusqu'au coucher (v0.8.0 ; éteinte si l'option est décochée) | | | |

Code : `lib/logique/frise.h/.cpp`. `ParamFrise` : `nbLeds` 40, `nbVert` 2, `nbJaune` 3. Le temps est d'abord placé dans une « échelle de nuit » (`positionNuit` : 0 au coucher, 35 à « peut se réveiller », 38 au lever) ; la vue affichée en est une fenêtre [g ; 38] étirée sur 38 LED, avec g = 35 × zoom (`positionCurseur`, `zoneDeLed`). Le zoom est animé par la scène (`Scene::zoom_`) : rampe linéaire de 3 s (`DUREE_BASCULE`) adoucie par une courbe en S, vers 1 en phase « peut se réveiller » (et « peut se lever »), vers 0 en phase « dodo ». Si l'heure de réveil recule (grasse matinée activée pendant le jaune), la bascule se fait à l'envers. Cas limites : nuit sans jaune (réveil = lever) → 38 LED de rouge ; nuit sans rouge → jaune d'emblée.

- **Fond** : zones à 40 % de l'intensité du curseur (`FOND_FRISE`).
- **Respiration du curseur** (v0.7.1, choix de conception) : l'intensité du curseur va de 100 % au début de chaque seconde à 40 % (`RESPIRATION_MIN`) à la demi-seconde, en cosinus, calée sur la vraie seconde comme les deux-points mais **indépendante** de leur option. **Activée par défaut** (choix de conception), décochable : case « Le point blanc respire doucement à la seconde » (section Frise des options), clé `frise_resp`, `ParamScene::curseurRespire`. Le fondu propre à chaque LED (0,12 s) adoucit un peu l'amplitude.
- **Clignotement franc ou doux, un choix par élément** (v0.7.2, choix de conception). Doux par défaut (comportement d'avant). Deux-points : case « Clignotement franc » (`pts_franc`, `ParamScene::pointsFrancs`) : allumés / éteints net, sans le fondu de 0,12 s. Curseur : case « Respiration franche » (`frise_franc`, `ParamScene::curseurFranc`) : créneau 100 % pendant la première demi-seconde, 40 % pendant la seconde (jamais éteint), sans fondu sur les LED de la frise.
- **Curseur** : blanc chaud par défaut, couleur réglable depuis la v0.8.0, une pour la frise de jour (`cur_jour`, `ParamScene::curseurJour`) et une pour la frise de nuit (`cur_nuit`, `curseurNuit`). Largeur au choix depuis la v0.8.0 (`cur_precis`, `ParamScene::curseurPrecis`) : **diffus** (défaut, rendu d'avant) = position flottante, intensité répartie entre les deux LED qui l'encadrent ; **précis** = une seule LED, celle qui contient la position, qui saute de LED en LED (`poidsCurseur(x, n, true)`).
- **À l'heure du lever** : toute la frise passe au vert pendant `dureeVertMin` (60 min par défaut), puis frise de jour (section suivante), ou extinction jusqu'au coucher si l'option est décochée.

### Frise de jour et sieste (v0.8.0)

Retour d'usage d'un enfant : « il manque la barre quand il fait jour ». Choix de conception du 2026-12-07.

- **Deux frises seulement** : celle de la nuit (inchangée) et celle de la journée. La journée va de la fin du vert du matin (`lever + dureeVertMin`) au coucher suivant (`Coeur::journeePour(jourMatin)`, structure `Journee`). Une journée de moins de 10 min est ignorée.
- **Vue de jour** : vert sur les 38 LED mobiles, curseur linéaire du début à la fin de la journée (11 h sur 38 LED : 17 min 22 s par LED) ; les 2 LED de droite montrent le **début de la frise de nuit** à venir, donc du rouge : le dodo au bout. `positionJour()` (`frise.h`).
- **Bascule du coucher** : au coucher, la vue glisse de 38 LED vers la gauche en 3 s (`DUREE_BASCULE`, courbe en S, `Scene::coucher_`) : le vert sort par la gauche, la frise de nuit entre par la droite (rouge, puis jaune et vert au bout). Le curseur glisse avec la vue : il arrive au coucher sur la LED 39, il est à la LED 1 quand la bascule est finie. Axe « virtuel » : la LED i montre le point i + s, [0 ; 38[ = la journée, [38 ; 78[ = la frise de nuit ; s = 0 de jour, 38 de nuit. Sans frise de jour, la nuit s'affiche directement, comme avant.
- **Option « frise de jour »** : ACTIVÉE par défaut, désactivable (`frise_jour`, `ConfigCoeur::friseJour`, page : onglet Affichage, ligne « Le jour : la frise, jusqu'au coucher »).
- **Sieste** (option, aucune par défaut) : activée **par type de journée** (`sieste`, masque : bit 0 école, bit 1 sans école, bit 2 vacances, d'après la **date** de la journée et le calendrier scolaire), un seul horaire (`sieste_debut`, défaut 13:30 ; `sieste_duree`, défaut 90 min, 10 à 300). Affichée sur la frise de jour comme un **bloc d'une seule couleur** à sa place et à sa taille (au moins une LED), le curseur le traverse ; pas de rouge / jaune / vert pendant la sieste (choix de conception : ne pas la confondre avec la nuit, laisser de l'autonomie à l'enfant). Couleur au sélecteur, **orange par défaut** (`c_sieste`, `ParamScene::sieste`). Une sieste qui déborde de la journée est rognée ; hors journée, elle n'existe pas.
- **Pendant la sieste**, les chiffres et les deux-points prennent la couleur de la sieste, comme ils prennent la couleur de la zone la nuit (v0.5.0). Hors sieste, la journée garde les couleurs de jour choisies par le parent.
- **Options indépendantes** : sieste sans frise de jour → la frise s'allume le temps de la sieste seulement (vue de jour), puis s'éteint.
- **API** : `/api/etat` donne `"sieste":bool` ; la page affiche une pastille « sieste ». Démonstration « Journée 1 min » (`POST /api/action`, `nom=demo`, `vitesse=600`, `jour=1`) : la journée de demain, de 10 min avant sa frise à 10 min après le coucher.
- **Tests** : `test_frise_jour_position`, `test_journee_sieste`, `test_scene_frise_jour`, `test_scene_bascule_coucher`.

### Messages sur les chiffres (v0.7.3)

Choix de conception, validée le 2026-11-29. Code : `Coeur::message()` (`coeur.cpp`), champs `message` et `masquesMessage` d'`EntreeScene`, lettres dans `disposition.h` (pas de W ni de M en 7 segments). Deux-points éteints pendant un message. Priorité : annonce de grasse matinée et tutoriel passent avant ; le message passe avant l'heure.
- **« HELLO »** au démarrage : défile une fois de droite à gauche, un cran toutes les 300 ms (2,7 s), puis l'heure (ou les tirets si elle est inconnue). `Coeur::helloAuDemarrage`, vrai.
- **« ConF »** (C o n F) quand le réveil attend sa configuration : 2 s toutes les 5 s, l'affichage habituel le reste du temps. **Depuis la v0.8.0** : « ConF » 2 s, puis le **code du point d'accès** (4 chiffres) 2 s, puis l'heure 2 s, en boucle. Point d'accès de secours ouvert sans attente de configuration (box en panne, heure sûre) : la même boucle seulement pendant l'affichage réveillé par un double tapotement (10 s).
- **« PASS »** (mot de passe et code effacés) ou **« rSEt »** (retour usine) 4 s à la place de « HELLO », après des débranchements rapides (v0.8.0, `Coeur::messageDemarrage`). Condition calculée dans `main.cpp` : point d'accès de configuration ouvert **et** (aucun Wi-Fi mémorisé **ou** heure non confirmée). Un réveil configuré dont la box est seulement en panne, avec une heure sûre, n'affiche donc rien.

### Jour / nuit

Piloté par le VEML7700, pas par l'heure. Sombre sous le seuil (5 lux), clair au-dessus du seuil + hystérésis (7 lux), bascule confirmée pendant 3 s (`TEMPO_LUX_MS`, 30 s jusqu'à la v0.7.5), dans les deux sens. Sans capteur, repli sur l'heure (sombre du coucher au lever).

Trois luminosités : jour (100 %), nuit (15 %), tapotement (30 %). **Le niveau de jour est multiplié par `PLAFOND_JOUR` = 0,50** (`scene.h`) : le curseur « Jour » à 100 % donne 50 % de luminosité perçue (choix de conception, chiffres trop éclatants et baveux au-delà, derrière le pochoir). La clé NVS est devenue `lum_jour2` ; au premier démarrage en v0.2.0, une ancienne valeur `lum_jour` est doublée (bornée à 100) pour garder le même rendu. Le double tapotement monte au niveau « tapotement » pendant 10 s puis redescend en fondu. Deux options de veille de nuit : `nuitDigits` et `nuitFrise` (cochées par défaut ; décochées, noir complet hors tapotement). Gains par zone, par rapport aux digits : jours 70 %, **frise 165 %** (les LED 2020 sortent environ trois fois moins de lumière que les 5050 ; 3 ^ (1/2,2) = 1,65 en luminosité perçue ; réglable de 10 à 200 %).

---

## Options d'affichage (v0.2.0)

Choix de conception du 2026-11-27 : **le comportement d'origine reste le défaut, chaque option est indépendante des autres.** Toutes sont décochées par défaut. Section « Options d'affichage » de la page de réglage.

| Option | Clés de l'API (`/api/reglages`) | Effet |
|---|---|---|
| Couleur des heures, minutes, deux-points | `c0h`, `c0m`, `c0p` (0/1), `c0hj`, `c0mj`, `c0pj` (`#RRGGBB`) | **Hors frise seulement** (v0.5.0) : pendant la frise, couleur de zone imposée. Une seule couleur, de jour comme dans le noir. Les clés `…n` (anciennes couleurs de nuit) restent stockées mais ne servent plus. Non coché : blanc chaud. |
| Couleur de la lettre du jour (v0.3.2) | `c0l` (0/1) ; `c<k>lj` (jour) et `c<k>ln` (nuit), k = 0 école, 1 sans école, 2 vacances | **Une couleur par type de journée, et pour chacun une couleur de jour et une de nuit** (tableau 3 × 2 sur la page). « Sans école » = jours non cochés dans « Jours d'école » ; « Vacances » = calendrier de la zone scolaire (lu dès que `c0l` est coché). Non coché : couleur d'origine tous les jours. |
| Dégradé sur les chiffres (v0.3.0) | `degrade` (0 aucun, 1 gauche → droite, 2 haut → bas, 3 diagonale ↘, 4 diagonale ↗, 5 circulaire depuis le centre), `deg_debut`, `deg_fin` (`#RRGGBB`) | Remplace la couleur des heures, des minutes et des deux-points **hors frise**. Position de chaque LED tirée de ses coordonnées sur la carte (`posChiffre()`, `disposition.h`). Couleurs interpolées dans l'espace **OKLab** (transitions régulières à l'œil). Le circulaire est **elliptique** (v0.3.1) : distances rapportées aux demi-dimensions de l'afficheur (41,5 × 11,5 mm). Le dégradé de nuit des v0.3.2 à v0.4.0 (`degrade_n`, `deg_debut_n`, `deg_fin_n`) est supprimé en v0.5.0 : clés encore stockées, inutilisées. |
| Deux-points clignotants | `clign_jour`, `clign_nuit` | Allumés la première moitié de chaque seconde, choix séparé pièce claire / pièce sombre. Jamais pendant les tirets ni pendant l'annonce de la grasse matinée. |
| ~~Frise progressive~~ | ~~`frise_prog`~~ | **Supprimée en v0.7.0** avec l'échelle à deux vitesses qu'elle adoucissait (remplacée par les deux décomptes linéaires, section « Frise »). La clé NVS est ignorée. |

Heures, minutes et deux-points ont **un seul jeu de couleurs**, le même tous les jours. Le type de journée ne change que la lettre du jour ; c'est celui de la **date du jour** (le soir, la couleur reste celle du jour en cours ; les vacances priment sur « sans école »).

**Jours d'école** (v0.2.1, `jours_ecole`, masque de 7 bits, bit 0 = lundi ; défaut 0x1B = lundi, mardi, jeudi, vendredi) : section « Horaires » de la page, une case par jour. Les jours non cochés suivent les horaires « Sans école » (ex-colonne « Week-end ») **et** comptent comme jours sans école pour les couleurs. Règle inchangée : le profil d'une nuit est celui de son matin, donc la nuit du mardi au mercredi suit « Sans école », coucher du mardi compris.

Aperçu : en réglant une couleur, la page appelle `POST /api/apercu` avec `mode=jour|nuit` et, pour la lettre, `jeu=0|1|2` (type de journée montré) : l'appareil montre pendant 15 s le jeu et la teinte en cours de réglage.

Stockage NVS : `c0h`, `c0hj`, `c0hn` … `c2l`, `c2lj`, `c2ln` (seuls `c0*`, `c1l*`, `c2l*` servent), `jours_ecole`, `degrade`, `deg_debut`, `deg_fin`, `degrade_n`, `deg_debut_n`, `deg_fin_n`, `clign_jour`, `clign_nuit`, `frise_prog`.

## Tutoriel parent / enfant (v0.4.0)

Déroulé validé le 2026-11-27. Le parent explique le réveil à l'enfant en le lui **montrant en vrai** ; le téléphone sert de **télécommande et de souffleur** au parent (l'enfant regarde le réveil, pas le téléphone).

**Page web** : bouton « Tutoriel » → panneau plein écran. Pour chaque étape : titre, phrase à dire (modèle, le parent l'adapte), « ce que montre le réveil », gros boutons **◀ Précédent / Suivant ▶**, **Rejouer** (relance l'étape au début) et **Quitter**. Prénom de l'enfant facultatif, gardé dans le navigateur (`localStorage`), inséré dans les phrases. À la dernière étape : **Revoir** et **Terminer**.

**Règles** :
- Nuit montrée : **la vraie prochaine nuit** (nuit en cours si on est la nuit), avec son vrai profil, **sans l'annoncer**. Choix de conception : l'enfant n'a pas à savoir si le lendemain est école ou non, il ne choisit pas.
- **Pas d'étape grasse matinée** (choix de conception, même raison : ce n'est pas à l'enfant de décider).
- Rien n'est modifié : pendant le tutoriel, le triple tapotement ne bascule **pas** la grasse matinée (il réveille seulement l'affichage) ; la date et les réglages ne bougent pas.
- Affichage forcé visible au niveau « après un double tapotement » (comme un tapotement continu), sauf à l'étape 8 où l'appareil est montré tel qu'il est vraiment la nuit, jusqu'au double tapotement de l'enfant.
- Les deux-points gardent la cadence de la vraie seconde (pas de clignotement frénétique pendant l'accéléré).
- Le tutoriel s'arrête seul **15 min** après la dernière commande (parent parti). Il ne démarre pas si l'heure est inconnue. Il arrête une démonstration en cours.

**Étapes** (numéro = valeur de `etape` dans l'API) :

| # | Étape | Ce que fait le réveil |
|---|---|---|
| 1 | Bonjour | Noir 1 s, puis l'affichage normal (heure réelle) apparaît en fondu sur 3 s. |
| 2 | Les jours, ensemble | **Les 7 lettres allumées**, seules, chacune avec la couleur de son type de journée si la lettre du jour est personnalisée (école / sans école d'après les jours cochés, vacances d'après le calendrier, pour les dates de la semaine en cours). Le parent les parcourt avec l'enfant. |
| 3 | Les jours, le réveil le fait | Les lettres s'allument **une par une de L à D** (1 s chacune, une seule à la fois), 1 s de noir, en boucle. |
| 4 | Le jour d'aujourd'hui | Seule la vraie lettre du jour reste allumée, stable. |
| 5 | Ta nuit | La frise seule, sans curseur : rouge seul 3 s, jaune seul 3 s, vert seul 3 s, puis les trois 4 s ; en boucle. |
| 6 | Le coucher | Heure du coucher sur les chiffres, frise de début de nuit, curseur tout à gauche qui pulse (période 1,5 s). |
| 7 | La nuit avance | Défilement du coucher à « peut se réveiller − 5 min » en 20 s (décompte 1, le curseur traverse le rouge), maintien 3 s, en boucle. |
| 8 | Si tu te réveilles la nuit | Heure figée à 03:00 (ou au milieu du rouge si 03:00 n'est pas dans le rouge à ±30 min près), affichage de nuit réel. Double tapotement de l'enfant : l'affichage s'éclaire ; la page affiche « Bravo ». |
| 9 | Le jaune | Défilement de « peut se réveiller − 5 min » à « + 15 min » en 12 s, maintien 4 s, en boucle : arrivée au jaune, bascule (le rouge sort, le jaune s'étire), puis le curseur traverse le jaune. |
| 10 | Le vert | Défilement de « peut se lever − 15 min » à « + 2 min » en 10 s, maintien 5 s, en boucle. |
| 11 | La journée (v0.8.0) | La journée qui suit la prochaine nuit, de 2 min avant sa frise à 5 min après le coucher, en 24 s, maintien 4 s, en boucle : frise verte, sieste dans sa couleur si elle est prévue ce jour-là, curseur qui avance, puis la bascule du coucher. Montrée même si l'option « frise de jour » est décochée. |
| 12 | On récapitule | La nuit entière, du coucher à « peut se lever + 3 min », en 45 s, puis maintien sur le vert. |

**API** : `POST /api/tuto` avec `etape=1…12` (démarre ou relance l'étape) ou `etape=0` (quitter) → `{"ok":bool,"etape":n}`. `GET /api/etat` donne `"tuto":{"etape":n,"gestes":k}`, `gestes` = doubles tapotements reçus depuis le début de l'étape.

**Code** : `Coeur::tutoriel()` et la fin de `Coeur::rendre()` (`lib/logique/coeur.cpp`) remplacent l'heure, la phase et le contenu affiché ; champs « tutoriel » d'`EntreeScene` (`scene.h`). Même code dans le simulateur.

## Mapping des LED

Figé par le PCB. Index unifié du firmware (`disposition.h`) : 0 à 29 = chaîne A, 30 à 76 = chaîne B.

### Chaîne A (GPIO10) — 30 LED

| Index | Réf | Contenu |
|---|---|---|
| 0–6 | D1–D7 | Digit 1 (dizaines d'heures), segments A B C D E F G |
| 7–13 | D8–D14 | Digit 2 (unités d'heures) |
| 14, 15 | D15, D16 | Deux-points, haut puis bas |
| 16–22 | D17–D23 | Digit 3 (dizaines de minutes) |
| 23–29 | D24–D30 | Digit 4 (unités de minutes) |

### Chaîne B (GPIO1) — 47 LED

| Index unifié | Réf | Contenu |
|---|---|---|
| 30–69 | D31–D70 | Frise, de gauche à droite |
| 70 | D71 | Dimanche |
| 71 … 75 | D72 … D76 | Samedi, vendredi, jeudi, mercredi, mardi |
| 76 | D77 | Lundi |

Les jours sont inversés dans la chaîne (choix de routage) : `idxJour()` fait le remappage.

---

## Périphériques I²C

Bus GPIO20 (SDA) / GPIO21 (SCL), 400 kHz. Adresses : 0x10, 0x18, 0x32.

### RX8900CE — RTC, 0x32

Tenu en **UTC**. Séquence : attente de 40 ms au démarrage, lecture du drapeau VLF (registre 0Eh, bit 1) avant tout. Si VLF est levé, l'heure est déclarée perdue et les registres de contrôle sont réinitialisés.

⚠️ **VLF n'est effacé que par `rtc_ecrire()`**, c'est-à-dire quand une heure juste est écrite. S'il était effacé à l'initialisation, un redémarrage avant la première synchronisation NTP ferait passer une heure fausse pour bonne.

**Diagnostic de la pile (v0.7.8).** Au démarrage, avant toute action, les registres 0Dh (extension), 0Eh (drapeaux), 0Fh (contrôle) et 18h (sauvegarde) sont relevés tels quels, et l'état lu (ok, heure perdue, absent) est gardé. Le NTP réécrit le RTC quelques secondes plus tard et efface la trace : c'est pourquoi on la garde. Lecture : commande `rtc` de la console (« RTC au demarrage : … ») ou `/api/etat`, champ `rtc_demarrage` (`etat`, `reg_0D_0E_0F_18`). Valeurs saines relevées sur les cartes n° 1 et n° 2 après coupure : `02 20 40 00` (VLF 0, VDET 0 ; 20h = drapeau UF de mise à jour, sans importance). Le registre 18h n'est jamais écrit par le firmware : il reste à 00, et la sauvegarde sur pile fonctionne ainsi.

Le RTC est réécrit à chaque synchronisation NTP (une par heure). Précision de l'écriture : ± 1 s. Mode polling, /INT non câblée, aucune interruption activée.

### LIS2DH12 — accéléromètre, 0x18

400 Hz, ± 2 g, haute résolution, filtre passe-haut sur la détection. **Détection matérielle du tapotement simple** sur les trois axes (`CLICK_CFG` = 0x15), interruption INT1 maintenue jusqu'à lecture de `CLICK_SRC`. `TIME_LIMIT` = 20 ms, `TIME_LATENCY` = 50 ms. Seuil `CLICK_THS` = 48 (0,75 g), **réglable sur la page web, à calibrer dans le boîtier définitif**.

Le firmware compte les tapotements (`taps.h`) : deux à moins de 600 ms = double, trois = triple.

### VEML7700 — lumière, 0x10

Gain × 2, intégration 100 ms : 0,0336 lux par pas, plein à 2 200 lux. Le seuil de 5 lux est à 150 pas.

---

## Heure

Ordre de confiance (`horloge.cpp`) :

| Source | Validée | Quand |
|---|---|---|
| NTP | oui | dès que le Wi-Fi répond (`fr.pool.ntp.org`, `pool.ntp.org`) |
| RTC | oui | au démarrage, si VLF est à 0 et la date vraisemblable |
| Manuel | oui | page web (v0.5.1) : « Régler la date et l'heure », ou commande `heure` de la console. Écrite dans le RTC et aussitôt en NVS |
| Sauvegarde NVS | **non** | au démarrage, si le RTC a échoué. Écrite toutes les 5 minutes |
| Aucune | non | tirets |

Une heure non validée fait pulser les digits et **n'autorise jamais le passage au vert** : la frise reste au jaune, curseur en bout de course.

**Réglage manuel depuis la page (v0.5.1, choix de conception).** Sans pile dans le RTC et sans Internet, une coupure laisse une heure non validée (sauvegarde NVS) ou inconnue, donc pas de jour de la semaine fiable ni de vert. Sur la page, sous l'heure, le bloc « Régler la date et l'heure » (ouvert tout seul si l'heure est inconnue ou non confirmée) propose :
- **« Prendre l'heure de ce téléphone »** : envoie `utc` = horloge du téléphone ; le fuseau de l'appareil fait le reste ;
- une **date et une heure saisies** (pré-remplies avec celles du téléphone) : `date=AAAA-MM-JJ`, `heure=HH:MM`, heure locale.

API : `POST /api/heure` → `{"ok":bool}` ; refusée avant 2026 (heure invraisemblable). Effet (`horloge_regler()`) : heure système posée, source « manuel » (validée), écrite dans le RTC et **aussitôt en NVS** (une coupure juste après repart de là), démonstration arrêtée. Un NTP ultérieur reprend la main. Même API dans le simulateur.

Fuseau : Europe/Paris par défaut, modifiable (chaîne POSIX). Les changements d'heure d'été sont gérés par le système ; les deux nuits concernées, le curseur fait un saut d'une heure.

---

## Logique produit

### Les six horaires

| | Semaine | Week-end |
|---|---|---|
| Coucher | 20:00 | 20:30 |
| Peut se réveiller | 06:45 | 07:30 |
| Peut se lever | 07:15 | 08:00 |

**Le profil d'une nuit est celui de son matin.** La nuit du vendredi au samedi suit la colonne week-end, coucher du vendredi compris ; la nuit du dimanche au lundi suit la colonne semaine. Un coucher réglé après minuit (heure inférieure au lever) est pris le jour même.

### Vacances scolaires

Option à cocher, désactivée par défaut. Pendant les vacances, les matins suivent le profil week-end. Calendrier lu par **zone A, B ou C** (v0.6.2 ; liste déroulante, zone B par défaut ; clé NVS `zone`, un caractère) sur `data.education.gouv.fr`, jeu `fr-en-calendrier-scolaire`, filtre `zones="Zone X"` et `group_by=start_date,end_date` (chaque période figure une fois par académie de la zone, le regroupement n'en garde qu'une), une fois par jour, gardé en NVS (12 périodes au plus). Changer de zone recharge aussitôt le calendrier. **Migration** de l'ancienne clé `academie` au premier démarrage en v0.6.2 : Besançon, Bordeaux, Clermont-Ferrand, Dijon, Grenoble, Limoges, Lyon, Poitiers → A ; Créteil, Montpellier, Paris, Toulouse, Versailles → C ; tout le reste → B. Corse et outre-mer ne sont plus proposés. Limites du jeu de données : les vacances d'été n'ont qu'une date de début (le firmware retient le 1er septembre comme reprise) ; les jours fériés n'y sont pas.

### Grasse matinée

Décale « peut se réveiller » et « peut se lever » d'une heure pour une seule nuit, pas le coucher.

- **Triple tapotement** : accepté de 3 h avant le coucher jusqu'à « peut se réveiller ». Un second triple tapotement annule.
- **Bouton de la page web** : vise la nuit en cours, sinon la prochaine.

Retour visuel pendant 3,5 s : les digits affichent en vert l'heure de lever qui en résulte, et la frise est balayée en bleu, de gauche à droite à l'activation, de droite à gauche à l'annulation. Le réglage survit à un redémarrage et s'efface une fois son matin passé.

---

## Réseau et page de réglage

- **Premier démarrage** : point d'accès ouvert `WakeBar-XXXX` avec portail captif. On s'y connecte, la page s'ouvre, on choisit le Wi-Fi de la maison, l'appareil redémarre.
- **Ensuite** : `http://wakebar.local` (nom modifiable) ou l'adresse IP.
- **Wi-Fi absent pendant 60 s** — au démarrage **ou en cours de route** depuis la v0.6.1 (box en panne, autre lieu) : point d'accès de secours pendant 10 minutes, une fois par absence (plus longtemps tant qu'un téléphone y est connecté). **Tant que l'heure n'est pas confirmée** (coupure sans pile, pas de NTP), il reste ouvert sans limite et se rouvre s'il a été fermé : c'est le seul moyen de remettre le réveil à l'heure (v0.6.1, choix de conception) pour corriger les identifiants ou régler l'heure. Tant qu'il est ouvert, la box n'est réessayée que toutes les 2 min (chaque essai brouille le point d'accès). La section Wi-Fi de la page s'affiche d'elle-même. **Réparé en v0.5.3** : avant, il se refermait aussitôt ouvert (débordement non signé de `ms - apDebutMs`), donc n'apparaissait jamais.
- **WPS « bouton poussoir » (v0.5.5)** : bouton « Associer par WPS » de la section Wi-Fi (`POST /api/wps`), puis bouton WPS de la box dans les 2 min. Identifiants reçus → **ajoutés aux Wi-Fi mémorisés** (en tête ; depuis la v0.6.0), redémarrage 3 s après. État dans `/api/etat` : `wifi.wps` = `aucun`, `en cours`, `reussi`, `echec`. Pas de WPS dans le simulateur (réponse `ok:false`).
- **Plusieurs Wi-Fi (v0.6.0, accepté le 2026-11-28)** : jusqu'à **4 réseaux mémorisés** (`reglages.wifi[]`, clés NVS `wifi_ssid`/`wifi_mdp` pour le premier — compatibles avec les versions précédentes —, puis `wifi_ssid1`…`wifi_ssid3`, `wifi_mdp1`…). Essayés **à tour de rôle**, un par essai de connexion (toutes les 15 s, ou 2 min quand le point d'accès de secours est ouvert), en commençant par `wifi[0]`. Le réseau qui réussit passe en tête (enregistré). Ajout par la page (« Ajouter et redémarrer »), par WPS ou par la console (`wifi <ssid> <mdp>`) : en tête, mot de passe mis à jour si le réseau est déjà connu ; liste pleine → le plus ancien est oublié. Page : liste des réseaux, « Oublier » (`POST /api/wifi-oublier`, `ssid=`). `/api/etat` : `wifi.ssid` (réseau connecté, sinon le premier mémorisé), `wifi.memorises` (liste). Le point d'accès de secours s'ouvre si **aucun** réseau n'a répondu dans les 60 s après le démarrage. Avec 4 réseaux, un tour complet prend 60 s.
- **Diagnostic (v0.5.4)** : `/api/etat` donne `depuis_s` et `demarrage` (cause du dernier démarrage : mise sous tension, redémarrage logiciel, PLANTAGE, CHIEN DE GARDE, BAISSE DE TENSION… ; « code 0 » après un flash par USB) ; même chose dans la commande console `etat`.

La page règle tout : horaires, grasse matinée, luminosités (avec aperçu en direct sur l'appareil pendant 15 s), veille de nuit, vacances, réglages avancés, mise à jour du logiciel, démonstration.

**Organisation en onglets (v0.7.4, choix de conception : « ça commence à être fouillis » ; onglets plutôt que rubriques repliables, chaque onglet sans défilement).** En-tête : heure, pastilles d'état (phase, heure non confirmée, Wi-Fi, pièce sombre ou éclairée, grasse matinée…), prochaine nuit. Barre d'onglets fixe en bas :

| Onglet | Contenu |
|---|---|
| Rythme | horaires, jours d'école, vacances et zone, grasse matinée |
| Affichage | luminosités jour / nuit / tapotement, ce qui reste allumé dans le noir, animations (deux-points, point blanc de la frise) |
| Couleurs | heures, minutes, deux-points, lettre du jour (3 types × jour / nuit), dégradé |
| Enfant | tutoriel, démonstration, réveiller l'affichage |
| Wi-Fi | réseaux mémorisés, ajout, WPS, réglage manuel de la date et de l'heure |
| Plus | réglages fins (rapports frise / lettres, durée du vert, seuils lux et tapotement, fuseau, nom, mot de passe), redémarrage, usine, mise à jour, état technique |

Vérifié au simulateur en 375 × 667 px (petit téléphone) : les cinq premiers onglets tiennent sans défiler, Couleurs compris avec toutes les couleurs cochées ; « Plus » défile (320 px), assumé pour l'onglet technique. Le dernier onglet ouvert est mémorisé dans le navigateur ; au premier affichage, l'onglet Wi-Fi s'ouvre de lui-même si le Wi-Fi ou l'heure sont à régler. Explications longues derrière des « ? ». Deux listes regroupent des cases : **Deux-points** (Fixes / pièce éclairée / noir / toujours → clés `clign_jour`, `clign_nuit`) et **Point blanc de la frise** (Fixe / en douceur / franchement → `frise_resp`, `frise_franc`). Clés de `/api/reglages` inchangées. **Lecture en lux (v0.7.5)** : la pastille de l'en-tête affiche « sombre · 0.4 lx » ou « éclairée · 8.1 lx », et l'onglet Plus répète la lecture sous les champs seuil et hystérésis, avec la règle (sombre sous le seuil, éclairée au-dessus du seuil + hystérésis, après 3 s stables), pour régler le seuil sans changer d'onglet.

**Accueil de première configuration (v0.7.7, idée de conception).** Carte « Bienvenue ! Le réveil est installé. » au-dessus des onglets, en deux étapes : (1) « Faire le tutoriel » ouvre l'onglet Enfant ; (2) mettre la page sur l'écran d'accueil du téléphone, avec la marche à suivre selon le navigateur (iPhone : Safari, Partager, « Sur l'écran d'accueil » ; Android : Chrome, ⋮, « Ajouter à l'écran d'accueil » ; autre : favoris), l'adresse conseillée `http://<nom>.local` et l'IP, et le conseil de réserver l'adresse dans la box si `.local` ne s'ouvre pas. Affichée seulement quand la page est ouverte depuis le Wi-Fi de la maison (`wifi.connecte` et adresse de la page différente de `wifi.ap_ip`, 192.168.4.1), jamais depuis le point d'accès dont l'adresse ne servirait plus. Mémorisée par téléphone : « Plus tard » (`sessionStorage`, revient à la prochaine visite), « C'est fait, ne plus afficher » (`localStorage`). Bouton « Revoir l'accueil » dans l'onglet Plus. Rien ne change sur le réveil. **Icône et manifeste** : `/icone.png` (192 × 192, « 07:00 » ambre et une frise, 583 octets, générée par `scripts/icone.py` dans `src/icone.h`) et `/manifest.json` (nom court « WakeBar », `display: standalone`), servis par la carte et par le simulateur.

**Mise à jour OTA** : onglet « Plus », « Mise à jour du logiciel », envoyer `firmware.bin` (compilé : `firmware/.pio/build/wakebar/firmware.bin` ; ou `site/flasheur/wakebar-clock-0.10.0-ota.bin`). Première installation sans outil : le flasheur en ligne (`README.md`).

**Démonstration** : fait défiler la prochaine nuit en accéléré (× 300 ou × 900), ou depuis la v0.8.0 la journée de demain (× 600), pour montrer la frise à l'enfant ou régler les niveaux.

Sécurité (v0.8.0, choix de conception du 2026-12-07) :
- **Mot de passe seul, sans identifiant** (facultatif, aucun par défaut). Il protège **toutes les modifications** (réglages, Wi-Fi, actions, heure, tutoriel, mise à jour) ; la **lecture** (page, `/api/etat`, `/api/reglages`) reste libre. La page l'envoie dans l'en-tête HTTP `X-Mdp` ; sans lui ou s'il est faux, réponse `401` `{"ok":false,"mdp":true}` et la page le demande (fenêtre `prompt`), puis le garde dans le navigateur (`localStorage`). Il se fixe dans l'accueil de première configuration ou dans « Plus » ; `/api/reglages` donne `"mdp":bool` (défini ou non), jamais sa valeur. Clé `mdp_admin`. Avant la v0.8.0 : authentification HTTP « basic » avec l'identifiant `admin`, abandonnée (un couple identifiant / mot de passe ouvre la porte aux dépannages pour identifiants perdus).
- **Point d'accès protégé** (WPA2) : mot de passe `0000xxxx`, xxxx = `codeAp` (0 à 9999) tiré au hasard au premier démarrage, gardé en NVS (`code_ap`), affiché sur les chiffres (voir « Messages sur les chiffres »). Limite acceptée : 10 000 combinaisons, suffisant contre un essai à la main, pas contre une attaque hors ligne.
- **Remises à zéro par débranchements rapides** (`main.cpp`, `remisesAZero()`) : chaque **mise sous tension** (cause `ESP_RST_POWERON` seulement ; les redémarrages par chute de tension, chien de garde, logiciel ou USB ne comptent pas) ajoute 1 au compteur NVS `coupures` ; il revient à 0 quand la carte a tourné 15 s. **3** démarrages de suite de moins de 15 s : mot de passe effacé et nouveau code de point d'accès, le reste gardé, « PASS » au démarrage. **5** : retour usine complet (Wi-Fi compris), « rSEt ». Geste conseillé : débrancher pendant « HELLO », trois (ou cinq) fois de suite.

API : `GET /api/etat`, `GET` et `POST /api/reglages`, `POST /api/wifi`, `GET /api/scan`, `POST /api/grasse-matinee`, `POST /api/apercu` (`mode`, `jeu` facultatif), `POST /api/action` (`nom` = `tap`, `demo` avec `vitesse`, `redemarrer`, `usine`, ou depuis la v0.7.9 `tout` avec `niveau` 0 à 100 : essai d'écrêtage, toutes les LED en blanc 5 s, réponse au bout de 5 s avec dix mesures VBUS, courant de lumière estimé, facteur d'écrêtage, plafond, et depuis la v0.7.10 `vbus_min` ; le plafond adaptatif tourne pendant l'essai sauf avec `fige=1` (ancien comportement) ; sert à l'essai sur chargeur, sans câble vers le PC ; depuis la v0.7.10 `bloquer` : bloque la boucle exprès pour essayer le chien de garde, la carte redémarre au bout de 15 s), `POST /maj`. `/api/etat` donne aussi `demarrage` (cause du dernier démarrage) et, depuis la v0.7.10, `blocage` (étape où la boucle était restée, après un redémarrage par chien de garde ou plantage ; vide sinon).

Mise à jour OTA en ligne de commande (essayée le 2026-11-27) : `curl -F "firmware=@.pio/build/wakebar/firmware.bin" http://wakebar.local/maj`. Réponse « ok », « donE » sur le réveil, redémarrage 2,5 s plus tard. Avec un mot de passe (v0.8.0) : ajouter `-H "X-Mdp: <mot de passe>"`.

---

### Home Assistant par MQTT (v0.9.0)

Option **désactivée par défaut**, réglée dans l'onglet « Plus », section « Home Assistant (MQTT) » : case « Envoyer à Home Assistant », serveur (IP ou nom), port (1883), identifiant et mot de passe (jamais renvoyé par l'API). Clés de `POST /api/reglages` : `mqtt` (0 / 1), `mqtt_hote`, `mqtt_port`, `mqtt_util`, `mqtt_mdp` ; NVS : mêmes noms. `GET /api/etat` donne `"mqtt"` : `desactive`, `sans serveur`, `attente wifi`, `connexion` ou `connecte` (aussi dans la commande `etat` de la console).

Code : `firmware/src/mqtt.cpp`, client **esp-mqtt** de l'ESP-IDF, qui tourne dans sa propre tâche (connexion, reconnexion toutes les 15 s, envois). La boucle principale (`mqtt_boucle()`, étape de trace « MQTT ») ne fait que déposer des messages (`esp_mqtt_client_enqueue`) ; un changement de réglage ou du nom arrête et relance le client (arrêt mesuré < 0,5 s, délai réseau borné à 3 s).

Sujets :

| Sujet | Contenu |
|---|---|
| `wakebar/<nom>/dispo` | `online` / `offline`, retenu ; `offline` est aussi le testament (perte du réveil) |
| `wakebar/<nom>/etat` | `{"lux":3.2,"ambiance":"sombre","phase":"Dodo","rssi":-61}`, retenu ; `lux` vaut `null` sans capteur |
| `homeassistant/sensor/<id>/<capteur>/config` | découverte, retenue ; `<id>` = `wakebar_<MAC>`, stable si le nom change |

Capteurs annoncés (appareil nommé `<nom>`, modèle « WakeBar Clock », version, lien vers la page) : **Luminosité** (lx, `illuminance`), **Ambiance** (`sombre` / `éclairée`, mêmes mots et même seuil que la page : seuil jour / nuit, hystérésis, 3 s de confirmation), **Phase** (`Dodo`, `Peut se réveiller`, `Peut se lever`, `Journée`, `Sieste`), **Signal Wi-Fi** (dBm, diagnostic). L'état est publié tout de suite quand l'ambiance ou la phase change, toutes les 2 s au plus si le lux varie d'au moins 0,5 lx et 15 %, et au moins une fois par minute.

Commandes depuis Home Assistant : à partir de la v0.10.0, section suivante. Le planning, l'heure et le passage au vert restent calculés par le réveil, qui fonctionne de la même façon sans serveur.

### Commandes et exceptions (v0.10.0)

Trois commandes ponctuelles, qui **s'effacent seules** une fois leur jour passé (`Coeur::expirerForcages`, heure validée requise). Elles sont enregistrées à part des réglages, avec la grasse matinée (clés NVS `override`, `type_fj`, `type_f`, `sieste_fj`, `sieste_f`), donc gardées après un redémarrage.

| Commande | Effet | Cœur |
|---|---|---|
| Grasse matinée du prochain matin | lever + 1 h, comme le bouton de la page | `reglerGrasseMatinee` (sans annonce) |
| Type du prochain matin : automatique / école / sans école | profil de la nuit qui s'y termine (**coucher de la veille compris**), lettre du jour, sieste de ce jour-là | `forcerTypeProchainMatin` |
| Sieste aujourd'hui : planning / oui / non | impose ou supprime la sieste du jour, à l'horaire réglé, quel que soit le type de journée | `forcerSiesteAujourdhui`, `reglerSiesteAujourdhui` |

« Prochain matin » = celui de la nuit en cours ou à venir, le premier dont « peut se lever » n'est pas passé (`Coeur::prochainMatin`) : à 21 h comme à 3 h du matin, c'est le matin qui vient.

**Aucun retour visuel** pour ces commandes : une automatisation du soir ne doit pas allumer la chambre. Le bouton « Grasse matinée » de la page et le triple tapotement gardent leur annonce.

**Page de réglage**, onglet Rythme, rubrique « Exceptions ». API : `POST /api/forcer` avec `prochain=auto|ecole|sans` et/ou `sieste=auto|oui|non` ; `/api/etat` renvoie `"prochain":{"force","type","grasse_matinee"}` et `"sieste_auj":{"force","prevue"}`.

**MQTT** : le réveil s'abonne à `wakebar/<nom>/cmd/#` (QoS 1) ; les messages **retenus sont ignorés** (une vieille commande ne doit pas s'appliquer). Le message arrive dans la tâche MQTT et passe par une file de 4 commandes vers la boucle principale, seule à toucher au cœur.

| Entité | Sujet de commande | Valeurs | État (dans `wakebar/<nom>/etat`) |
|---|---|---|---|
| interrupteur « Grasse matinée demain » | `cmd/grasse_matinee` | `ON` / `OFF` | `grasse_matinee` |
| liste « Type de journée demain » | `cmd/type_demain` | `Automatique` / `École` / `Sans école` | `type_demain` |
| interrupteur « Sieste aujourd'hui » | `cmd/sieste` | `ON` / `OFF` | `sieste` (sieste effective du jour) |

Basculer l'interrupteur de sieste vers la valeur que donne déjà le planning efface le forçage. **Le mot de passe de la page ne protège pas MQTT** : ce sont les identifiants du serveur MQTT qui protègent les commandes.

### Mise à jour visible (v0.9.0)

Pendant une mise à jour OTA (`POST /maj`), le réveil montre « UPdt » en magenta, une frise qui se remplit de magenta selon l'avancement (rapporté à la taille de la requête), le reste en violet sombre avec une comète blanche en aller-retour, et un chenillard blanc sur les lettres des jours, au moins à la luminosité « tapotement ». Fin : « donE » et frise verte, puis redémarrage 2,5 s après ; échec : « Err » et frise rouge clignotante 4 s. La réception OTA bloque la boucle principale pendant tout l'envoi : c'est elle qui rend l'image (`appli_majProgres()`, au plus 50 fois par seconde) et nourrit le chien de garde. Sans nouvelle depuis 10 s (envoi coupé), l'affichage habituel revient. Cœur : `Coeur::miseAJour()`, `finMiseAJour()` ; scène : `composerMaj()`. Le simulateur montre l'animation (bouton « Mise à jour (animation) », ou un envoi sur `/maj`) sans rien installer.

### Seuils de visibilité (v0.6.3)

Constat à l'usage (2026-11-29) : la nuit, il faut monter la luminosité vers 14-15 % pour bien voir la frise, alors qu'il voudrait les chiffres vers 5-10 %. Trois causes cumulées : (1) les zones de la frise sont à 40 % du curseur (`FOND_FRISE`) ; (2) le pourcentage est perçu, la lumière suit la puissance 2,2 : le rapport 1,65 × 0,4 = 0,66 en perçu ne fait que 0,40 en lumière ; (3) les 2020 donnent environ 3 fois moins de lumière que les 5050. Une LED de zone sort donc environ 13 % de la lumière d'une LED de chiffre, et à 10 % de nuit elle reçoit 0,6 pas PWM (5 unités) contre 1,6 pas (13 unités) pour un chiffre.

Remède (choix de conception : étalonner plutôt que trois curseurs) : chaque groupe a un **seuil de visibilité** (`ParamScene::seuilChiffres`, `seuilFrise`, `seuilJours`), consigne brute du canal le plus fort à laquelle une LED devient tout juste visible dans le noir, mesurée en rouge. Pour la frise, c'est une LED de zone. Le niveau perçu n du groupe devient `p + (1 − p) × n`, avec `p = (seuil / 2040)^(1/2,2)` (divisé par `FOND_FRISE` pour la frise) ; 0 reste éteint. Ainsi 1 % de nuit = tout juste visible pour chaque groupe. Les rapports « Frise » et « Lettres » s'appliquent avant le seuil. Valeurs : constantes `SEUIL_*` de `src/config.h`. **Mesurées le 2026-11-29 (v0.6.4)**, carte n° 1 dans son boîtier, chambre noire, en rouge : **chiffres 1, frise 11, lettres 1** (chiffres et lettres visibles dès la plus petite consigne ; frise vue à 11, rien à 8, sans scintillement). Essai sur la nuit à 11 % en démo : « c'est homogène ». Conséquence utile : baisser la luminosité « Nuit » baisse désormais beaucoup plus les chiffres que la frise (de 11 % à 5 % : lumière des chiffres × 0,3, frise × 0,57 environ), ce qui répond à la demande de chiffres plus discrets la nuit sans nouveau réglage.

Outil d'étalonnage (rien n'est enregistré) :
- console : `etal chiffres|frise|lettres <unités> [rouge|jaune|vert|blanc]` allume ce groupe seul à cette consigne (8 unités = 1 pas PWM ; les autres groupes gardent leur dernière consigne d'étalonnage, pour comparer) ; `etal fin` rend la main ; arrêt automatique au bout de 15 min. `seuils [ch fr le]` affiche ou essaie des seuils à chaud, jusqu'au prochain redémarrage ;
- Wi-Fi : `POST /api/etalonnage` avec `groupe` (chiffres, frise, lettres, fin), `u`, `couleur`, et/ou `sc`, `sf`, `sj` pour les seuils à chaud. Réponse : `{"actif":…, "seuils":[ch,fr,le]}`. Permet de mener l'étalonnage sans câble USB, carte dans la chambre.

Protocole (à faire le soir, carte dans son boîtier avec le pochoir, pièce dans le noir, yeux habitués 2 à 3 min) : pour chaque groupe, en rouge, monter la consigne depuis 1 (`etal frise 1`, `2`, `3`…) jusqu'à « je le vois tout juste », puis redescendre jusqu'à « je ne le vois plus » ; le seuil est la plus petite valeur vue. Ordre : frise, chiffres, lettres. Noter aussi si la LED scintille (en dessous de 8 unités, c'est le dithering qui fait le travail). Essayer ensuite les trois seuils à chaud (`seuils ch fr le`) avec la luminosité « Nuit » à 1 %, puis vers 10 % : chiffres, frise et lettres doivent paraître homogènes. Les valeurs retenues vont dans `src/config.h` (`SEUIL_CHIFFRES`, `SEUIL_FRISE`, `SEUIL_JOURS`). Ensuite, les rapports « Frise » et « Lettres » des réglages avancés devraient pouvoir revenir vers 100 %.

## Console série et banc de test

Port USB, 115200 bauds. `aide` donne la liste.

| Commande | Effet |
|---|---|
| `etat` | heure, phase, capteurs, alimentation, réseau |
| `test` | banc de réception complet |
| `i2c` | scan du bus |
| `leds a` / `leds b` | une chaîne, LED par LED, puis rouge, vert, bleu |
| `tout 50` | toutes les LED en blanc à 50 % pendant 5 s : essai d'écrêtage |
| `vbus`, `lux`, `rtc`, `acc` | une mesure ; `acc` écoute les tapotements 15 s |
| `tap`, `gm` | simule un double tapotement ; bascule la grasse matinée |
| `heure 2026-11-30 19:55` | règle l'heure locale |
| `simu 06:30 60` | heure simulée à partir de 06:30, 60 fois plus vite ; `simu fin` |
| `demo 300` | prochaine nuit en accéléré ; `demo 0` |
| `wifi <ssid> <mot de passe>`, `usine`, `reboot` | |

---

## Mise en service d'une carte neuve (banc de test)

Dans l'ordre (les relevés datés sont ceux des prototypes) :

1. Mesurer **+3V3** avant tout. Tension sur la broche 2 du RTC : environ 3,15 V.
2. Flasher `wakebar`. Ouvrir la console, taper `test`.
3. **I²C** : 0x10, 0x18, 0x32 attendus.
4. **LED** : `leds a` puis `leds b`. Vérifier l'ordre (D1 en premier, frise de gauche à droite, jours de dimanche à lundi) et les couleurs (rouge, vert, bleu dans cet ordre). Si rien ne s'allume : flasher `wakebar_rmt`.
5. **VBUS** sur deux chargeurs. **Écrêtage** : `tout 100` sur un chargeur 500 mA, l'appareil ne doit pas redémarrer. **Chargeur 1500 mA, carte n° 2, 2026-12-01** (par l'API) : pas de redémarrage, VBUS 5,07 V stable sur les 5 s, plafond 800 mA tenu, écrêtage ×0,32, courant de lumière estimé 620 mA (modèle de fiche, pas une mesure). **Alim 5 V 400 mA avec câble de 1 m, carte n° 2, 2026-12-02** : verrou en v0.7.9 à v0.7.12, tenue en v0.7.13 (voir « Protection des alimentations faibles »).
6. **Mesurer le courant réel** (une chaîne en blanc à niveau connu) et corriger `mA5050`, `mA2020`, `fixe_mA`.
7. Insérer la CR1220, laisser le NTP mettre à l'heure, couper l'alimentation, rebrancher sans Wi-Fi : l'heure doit être là, source « RTC ». **Fait sur les cartes n° 1 et n° 2 le 2026-12-01** (avec Wi-Fi, mais le relevé v0.7.8 du démarrage fait foi) : RTC ok au démarrage, VLF à 0.
8. Tapotements : `acc`, régler le seuil **dans le boîtier**. À faire **seulement une fois le boîtier fini** (choix de conception du 2026-12-02).
9. Lumière : vérifier que **l'éclairage propre de l'appareil ne fausse pas le capteur** (la nuit, digits allumés, la mesure doit rester sous le seuil). **Vérifié le 2026-12-02 avec le pochoir à chambres : capteur non leurré.**

## Protection des alimentations faibles (v0.7.11 à v0.7.13)

**Le verrou (constaté le 2026-12-02, carte n° 2, alim 5 V 400 mA qui donne 5,20 V à vide, câble de 1 m).** Un échelon de courant (toutes les LED en blanc d'un coup) effondre l'alim en moins de 10 ms. Le 3,3 V suit (AMS1117 : environ 1,1 V de chute) et l'ESP32 tombe. Or **une WS2812 garde sa dernière trame tant qu'elle n'en reçoit pas d'autre** : les LED restent allumées, l'alim reste effondrée, l'ESP32 ne peut jamais redémarrer pour les éteindre. Symptômes : image figée aux couleurs pâles (chiffres vert-bleuté, frise rosée), plus de Wi-Fi (le PC répond « hôte inaccessible »), aucun redémarrage par le chien de garde. Preuve par le journal UDP : dernière ligne reçue à l'instant même du lancement de l'essai, plus rien ensuite. Non mesuré au multimètre (VBUS et 3V3 pendant le figeage) : à faire pour confirmer. Seul remède matériel : couper l'alimentation des LED quand l'ESP32 ne tourne pas (point en attente de décision).

**Remède logiciel : ne jamais y arriver.** Trois étages, du plus lent au plus rapide :
1. **Plafond par paliers de VBUS** (une fois par seconde, section précédente) : réglage de fond.
2. **Garde rapide sur VBUS** (`wb::GardeVbus`, `lib/logique/courant.h`, v0.7.11). VBUS est mesuré toutes les 4 trames (10 ms) **dans la tâche des LED**, donc même si la boucle principale est bloquée. Sous **4,50 V** : luminosité × 0,5 à chaque mesure tant que VBUS reste bas, plancher 3 %. Au premier passage sous le seuil, une limite est apprise : 0,8 × la luminosité qui a fait chuter VBUS. Au-dessus de **4,60 V** : remontée de 5 % de la pleine échelle par seconde jusqu'à la limite ; la limite se relâche de 0,2 % par seconde (revient à 100 % en quelques minutes). Entre les deux : rien ne bouge. Le facteur s'applique à toute la trame, la teinte est conservée.
3. **Limiteur de montée du courant** (`wb::LimiteurPente`, v0.7.13). À chaque trame, le courant de lumière estimé (après la garde) ne peut monter que de **500 mA par seconde** ; il descend sans délai. C'est lui qui laisse à la garde le temps de voir la chute : sans lui, l'échelon effondrait l'alim entre deux mesures. En usage normal il ne se voit pas (les changements de luminosité sont des fondus) ; au démarrage, le premier affichage monte en environ 0,1 à 0,3 s.

Le filtre de VBUS_SENSE ne retarde pas la mesure : 3,2 kΩ × 100 nF ≈ 0,3 ms.

**Vérifié sur la carte n° 2, alim 400 mA, `tout 100`, deux fois de suite** : plus de verrou. Le limiteur monte (facteur 0,17 → 0,46) ; l'alim lâche brutalement vers 250 à 300 mA de LED (elle s'effondre sans s'affaisser d'abord) ; la garde coupe dans les 10 ms (VBUS rapide au plus bas **4,08 V** puis **4,19 V**), divise par deux deux fois, puis remonte doucement ; l'ESP32 n'a pas redémarré, retour à l'affichage normal. **Marge faible** : 4,08 V sur le 5 V, c'est environ 2,9 V sur le 3,3 V. Pistes si un cas réel la met en défaut : mesurer à chaque trame (2,5 ms) au lieu de toutes les 4, ou réduire la pente. Au démarrage sur cette alim, la garde coupe aussi une fois (VBUS rapide 4,48 V pendant « HELLO » et la connexion Wi-Fi).

**Durée d'une mesure de VBUS** (deux `analogReadMilliVolts`) : jusqu'à **2,8 ms** au pire, au lieu des 20 à 50 µs attendus. C'est un maximum, qui comprend probablement les interruptions par les tâches Wi-Fi, plus prioritaires. Non élucidé : à mesurer en typique, et au besoin passer à une lecture brute `adc1_get_raw` avec conversion précalculée. Sans effet visible pour l'instant (400 trames par seconde tenues).

**Journal UDP de diagnostic (v0.7.12).** Une tâche dédiée (`src/journal.cpp`) diffuse toutes les 100 ms, en UDP sur le port **4210**, une ligne : `t` (ms), `tours` (tours de `loop()`), `etape` (dernière étape notée), `trames` (trames LED envoyées), `garde`, `pente`, `lim`, `coupes`, `vbus`, `vmin`, `adc_us`, `rssi`, `tas`. Écoute sur le PC : `carte/scripts/journal_udp.py [fichier] [ip]`. Pendant un essai `tout`, `tours` ne bouge pas : c'est normal, l'essai occupe la boucle 5 s. `/api/etat` a un bloc `garde` (`facteur`, `pente`, `limite`, `coupes`, `vbus`, `vbus_min`, `adc_us`) ; l'essai `tout` renvoie aussi `vbus_min_rapide` et `coupes`.

## Chien de garde et trace du blocage (v0.7.10)

**Pourquoi.** Le 2026-12-02, sur une alimentation de 400 mA, l'affichage est resté figé jusqu'au débranchement ; on a d'abord cru à un blocage de la boucle principale. C'était en fait un verrou électrique (section précédente), contre lequel le chien de garde ne peut rien puisque le processeur ne tourne plus. Il reste utile contre un vrai blocage logiciel : pour un réveil d'enfant, une heure figée est pire qu'un redémarrage.

**Chien de garde.** À la fin de `setup()`, le chien de tâches de l'ESP-IDF (réglé d'usine à 5 s et ne surveillant que les tâches inactives) est reconfiguré à **15 s** (`DELAI_CHIEN_S`, `src/appli.h`) et la tâche de `loop()` y est inscrite (`enableLoopWDT()`). Le cœur Arduino le nourrit à chaque tour de `loop()`. Si `loop()` ne tourne plus pendant 15 s, l'ESP32 redémarre : cause « CHIEN DE GARDE ». Les traitements longs et volontaires (essai d'écrêtage, `leds a|b`, `acc`) appellent `appli_nourrirChien()`. **Tout nouveau traitement bloquant de plus de quelques secondes doit en faire autant.**

**Trace.** Avant chaque étape, `loop()` écrit son numéro (`appli_trace()`, énumération `Etape`) dans une mémoire `RTC_NOINIT` qui survit au redémarrage logiciel ou par chien de garde (pas à une coupure ; mot magique 0x57414B45 pour l'écarter après une mise sous tension). Au démarrage suivant, si la cause est chien de garde ou plantage, l'étape est donnée par `appli_traceBlocage()` : champ `blocage` de `/api/etat`, ligne « Blocage » de `etat` en console. Étapes : réseau et page web, console, accéléromètre (I²C), capteur de lumière (I²C), mesure VBUS, horloge et RTC (I²C), calendrier scolaire, rendu des LED, pause, essai d'écrêtage.

**Vérifié sur la carte n° 2 le 2026-12-02** : action `bloquer` à 19:01:01, carte de retour vers 19:01:16 (`depuis_s` 6 à 19:01:22), `demarrage` « CHIEN DE GARDE », `blocage` « reseau et page web ». Pendant le blocage, les LED gardent la dernière trame (la tâche de rafraîchissement continue).

## Jamais vérifié, à surveiller

- Tout le pilote SPI double ligne : ordre des lignes, niveau de repos entre trames.
- Tenue du 3,3 V en émission Wi-Fi (AMS1117).
- Valeurs de courant des LED (fiches techniques, pas mesurées).
- Couleurs, niveaux de nuit, intensité du fond de frise : réglés à l'aveugle.
- Portail captif sur téléphone (Android et iOS se comportent différemment).
- Les messages du chargeur de démarrage sortent sur GPIO21 (SCL) à la mise sous tension : sans effet attendu sur l'I²C (SDA reste haut), à confirmer.
