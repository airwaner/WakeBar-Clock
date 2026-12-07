# Implantation et routage

PCB **152 × 64 mm**, 4 couches, 1,6 mm, cuivre 1 oz, finition HASL sans plomb, assemblage **double face**.

## Repère de coordonnées — LIRE AVANT TOUT

Toutes les coordonnées de ce document utilisent l'origine au **coin inférieur gauche**, X vers la droite, **Y vers le haut** (convention schéma).

⚠️ **L'éditeur de PCB KiCad utilise Y vers le BAS.**

Conversion : `Y_kicad = Y_origine_carte + (64 − Y_dossier)`, l'origine étant le coin **supérieur** gauche du contour.

**Dans le fichier `.kicad_pcb` du projet, ce coin supérieur gauche est en X = 100 mm, Y = 50 mm** (c'est la valeur par défaut de `carte/scripts/place_leds.py`). Donc `X_kicad = 100 + X_dossier` et `Y_kicad = 50 + (64 − Y_dossier) = 114 − Y_dossier`. Exemple : le trou H1 (4 ; 4) est en (104 ; 110) dans KiCad.

Saisies telles quelles, les coordonnées produiraient une implantation **inversée verticalement** : frise en haut, jours en bas, digits à l'envers. Et le défaut ne saute pas aux yeux, parce que le résultat reste cohérent avec lui-même.

Le script `carte/scripts/place_leds.py` fait la conversion. **Contrôle immédiat après exécution : les jours doivent être en HAUT et la frise en BAS.**

---

## Empilage 4 couches

| Couche | Contenu |
|---|---|
| **L1, avant** | 77 LED, U8, chaînage local |
| **L2** | Plan de masse continu |
| **L3** | Plan +5V, avec îlot +3V3 séparé |
| **L4, arrière** | ESP, régulation, I²C, connectique, signaux |

Sur 2 couches, la face avant serait saturée par les LED et leur chaînage : il ne resterait rien pour distribuer 5 V et masse à 77 composants, avec des chutes de tension qui décaleraient les couleurs en fin de chaîne. Avec des plans, chaque LED se raccorde par deux vias. Surcoût de l'ordre de 1 € par carte en quantité 100.

## Classes de nets

| Classe | Nets | Largeur | Via |
|---|---|---|---|
| Default | tout le reste | 0,20 mm | 0,30 / 0,60 |
| Power | `+5V`, `+3V3`, `GND`, `VBUS` | **0,50 mm** (0,20 à 0,25 au départ des pastilles fines) | 0,30 / 0,60 |
| USB | `ESP_DP`, `ESP_DM`, `/power/USB_DP`, `/power/USB_DM` | **0,29 mm, écart 0,20 mm** (calculateur JLCPCB, JLC04161H-7628, 90 Ω, relevé le 2026-11-15) | 0,30 / 0,60 |

Pour la paire USB, **ne pas inventer les largeurs** : JLCPCB publie un calculateur d'impédance associé à chaque empilage. Viser 90 Ω différentiel et reporter ses valeurs.

## Contraintes DRC

| Paramètre | Valeur |
|---|---|
| Piste minimale | 0,20 mm |
| Isolement minimal | **0,15 mm** (0,20 mm avant le 2026-11-15 ; imposé par J1) |
| Perçage de via | 0,30 mm |
| Pastille de via | 0,60 mm |
| Anneau minimal | 0,15 mm |
| Cuivre au bord de carte | 0,50 mm |
| Trou au bord de carte | 0,50 mm |

Volontairement plus larges que les minima JLCPCB, pour éviter la facturation en procédé fin et les rendements dégradés.

---

## Organisation verticale de la façade

| Zone | Y | Contenu |
|---|---|---|
| Jours | 58,0 | 7 × 5050 |
| Digits | 24,5 à 47,5 | 30 × 5050, hauteur de digit 25 mm, centre Y = 36 |
| Frise | 7,0 | 40 × 2020 |
| Capteur U8 | 58,0 | X = 137, **face avant** |

## Géométrie d'un digit

Hauteur 25 mm, largeur 18 mm, centre vertical Y = 36.

| Segment | ΔX | ΔY | Longueur du segment |
|---|---|---|---|
| A haut | 0 | +11,5 | 12 mm horizontal |
| B haut droit | +6,5 | +5,75 | 10 mm vertical |
| C bas droit | +6,5 | −5,75 | 10 mm vertical |
| D bas | 0 | −11,5 | 12 mm horizontal |
| E bas gauche | −6,5 | −5,75 | 10 mm vertical |
| F haut gauche | −6,5 | +5,75 | 10 mm vertical |
| G milieu | 0 | 0 | 12 mm horizontal |

Écart minimal entre deux LED voisines : **8,68 mm** entre A et B. Confortable pour du 5050.

Centres horizontaux : digit 1 à X = 41,0 · digit 2 à 62,0 · deux-points à 76,0 · digit 3 à 90,0 · digit 4 à 111,0.

L'écart entre le segment B du digit 2 et le point haut des deux-points est de **7,5 mm**, la marge la plus serrée entre deux 5050 de la carte. À surveiller au DRC.

## Chaîne A — D1 à D30 (5050)

| Réf | Segment | X | Y |
|---|---|---|---|
| D1 | 1-A | 41,0 | 47,5 |
| D2 | 1-B | 47,5 | 41,75 |
| D3 | 1-C | 47,5 | 30,25 |
| D4 | 1-D | 41,0 | 24,5 |
| D5 | 1-E | 34,5 | 30,25 |
| D6 | 1-F | 34,5 | 41,75 |
| D7 | 1-G | 41,0 | 36,0 |
| D8 | 2-A | 62,0 | 47,5 |
| D9 | 2-B | 68,5 | 41,75 |
| D10 | 2-C | 68,5 | 30,25 |
| D11 | 2-D | 62,0 | 24,5 |
| D12 | 2-E | 55,5 | 30,25 |
| D13 | 2-F | 55,5 | 41,75 |
| D14 | 2-G | 62,0 | 36,0 |
| D15 | Point haut | 76,0 | 41,0 |
| D16 | Point bas | 76,0 | 31,0 |
| D17 | 3-A | 90,0 | 47,5 |
| D18 | 3-B | 96,5 | 41,75 |
| D19 | 3-C | 96,5 | 30,25 |
| D20 | 3-D | 90,0 | 24,5 |
| D21 | 3-E | 83,5 | 30,25 |
| D22 | 3-F | 83,5 | 41,75 |
| D23 | 3-G | 90,0 | 36,0 |
| D24 | 4-A | 111,0 | 47,5 |
| D25 | 4-B | 117,5 | 41,75 |
| D26 | 4-C | 117,5 | 30,25 |
| D27 | 4-D | 111,0 | 24,5 |
| D28 | 4-E | 104,5 | 30,25 |
| D29 | 4-F | 104,5 | 41,75 |
| D30 | 4-G | 111,0 | 36,0 |

## Chaîne B, frise — D31 à D70 (2020)

Pas de **3,4 mm**, tous à **Y = 7,0**. Longueur utile 132,6 mm. Espace entre boîtiers : 1,4 mm.

| Réf | X | Réf | X | Réf | X | Réf | X |
|---|---|---|---|---|---|---|---|
| D31 | 9,7 | D41 | 43,7 | D51 | 77,7 | D61 | 111,7 |
| D32 | 13,1 | D42 | 47,1 | D52 | 81,1 | D62 | 115,1 |
| D33 | 16,5 | D43 | 50,5 | D53 | 84,5 | D63 | 118,5 |
| D34 | 19,9 | D44 | 53,9 | D54 | 87,9 | D64 | 121,9 |
| D35 | 23,3 | D45 | 57,3 | D55 | 91,3 | D65 | 125,3 |
| D36 | 26,7 | D46 | 60,7 | D56 | 94,7 | D66 | 128,7 |
| D37 | 30,1 | D47 | 64,1 | D57 | 98,1 | D67 | 132,1 |
| D38 | 33,5 | D48 | 67,5 | D58 | 101,5 | D68 | 135,5 |
| D39 | 36,9 | D49 | 70,9 | D59 | 104,9 | D69 | 138,9 |
| D40 | 40,3 | D50 | 74,3 | D60 | 108,3 | D70 | 142,3 |

Formule : `X = 9,7 + n × 3,4` pour n de 0 à 39.

## Chaîne B, jours — D71 à D77 (5050)

Tous à **Y = 58,0**, pas de 15 mm.

| Réf | Jour | X |
|---|---|---|
| D71 | Dimanche | 121,0 |
| D72 | Samedi | 106,0 |
| D73 | Vendredi | 91,0 |
| D74 | Jeudi | 76,0 |
| D75 | Mercredi | 61,0 |
| D76 | Mardi | 46,0 |
| D77 | Lundi | 31,0 |

Ordre physique de gauche à droite : **L M M J V S D**. Ordre dans la chaîne : inverse. Voir `schema.md` pour la raison.

## Trous de fixation

Quatre M2,5, perçage 2,7 mm, références **H1 à H4** (symboles `Mechanical:MountingHole` sur la feuille `power`). Empreinte `MountingHole:MountingHole_2.7mm_M2.5` : trou **non métallisé, sans pastille de cuivre**, donc sans liaison électrique. Les « 5,0 mm » sont l'emprise de la tête de vis : un disque de 5,0 mm de diamètre autour de chaque trou est interdit de pistes, vias, plans et sérigraphie sur les deux faces (zones `Vis_H1` à `Vis_H4`).

| Position | X | Y |
|---|---|---|
| H1, bas gauche | 4,0 | 4,0 |
| H2, bas droit | 148,0 | 4,0 |
| H3, haut gauche | 4,0 | 60,0 |
| H4, haut droit | 148,0 | 60,0 |

Point le plus serré : trou bas gauche à D31, 6,7 mm entre centres, soit **3,2 mm** entre le bord de la pastille et le bord du boîtier LED. Correct mais à vérifier au DRC.

---

## Placement face arrière

| Réf | X | Y | Contrainte |
|---|---|---|---|
| U1 ESP | **11,0** | 33 | Bord gauche, **antenne vers l'extérieur**, bord de l'antenne exactement au ras du bord de carte (X = 0). 11,0 est la position de l'origine de l'empreinte (centre du pavé de masse), rotation −90° en face arrière |
| J1 USB-C | 125 | 20 | Vertical, câble sortant vers l'arrière |
| U3 ESD | 134 | 20 | Au plus près de J1 |
| U2 LDO | 140 | 8 | Bas droit, **loin de U6 et U7** |
| U6 + BT1 + D78 + R10 | U6 (13 ; 49,5), BT1 (31,2 ; 52,5) | | Haut gauche, zone thermiquement calme. Le support de pile fait 21,7 × 14,7 mm |
| U7 accéléromètre | 76 | 50 | Centre haut, **à distance des vis** |
| U4 buffer | 26 | 22 | Entre les deux départs de chaîne |
| C1, C45 réservoir | 132 | 32 | Au plus près de J1 et FB1 |
| TP1–TP7 | 50 à 67,5 | 58 | Groupés. TP1 à TP6 au pas de 3,0 mm (X = 50, 53, 56, 59, 62, 65), TP7 à 2,54 mm de TP6 (X = 67,54) |

Coordonnées dans le repère du dossier : appliquer la même conversion d'axe Y.

**La position exacte de chaque empreinte de la face arrière (y compris les 47 condensateurs et les 13 résistances) est dans la table `BACK` de `carte/scripts/place_all.py`, qui fait foi.** Le tableau ci-dessus n'en donne que les grandes lignes.

## Les trois contraintes de placement qui comptent

### 1. Le keep-out d'antenne

**Deux zones d'exclusion, toutes deux sur les 4 couches** (pistes, vias et remplissage de plans interdits) :

- `Antenne_keepout`, dans l'empreinte de U1 : la partie antenne du module, soit X 0 à 5,4, Y 26,4 à 39,6 une fois U1 placé.
- `Antenne_carte`, sur la carte : **X 0 à 6, Y 11,4 à 54,6**, c'est-à-dire la longueur de l'antenne plus 15 mm de dégagement de chaque côté le long du bord (recommandation Espressif).

La frise est à Y = 7 et les jours à Y = 58, donc hors de ces zones ; les trous H1 (Y = 4) et H3 (Y = 60) aussi.

*Ce document indiquait auparavant « zone X 0 à 20, Y 22 à 45 ». C'était inapplicable tel quel : elle aurait interdit tout cuivre sous le module entier, y compris sous ses pastilles et son pavé de masse. Corrigé le 2026-11-14.*

Seule erreur **totalement irrattrapable** après fabrication. Vérifier que l'empreinte JLCImport porte bien la zone d'exclusion ; sinon la tracer manuellement d'après la fiche Espressif.

### 2. U8, le capteur de lumière

C'est le **seul composant de la face avant qui ne soit pas une LED**.

Il lui faut sa propre fenêtre dans la façade, dans un volume **isolé de la frise et des digits par une paroi noire pleine hauteur**. Sans cette séparation, l'affichage éclaire le capteur, qui conclut qu'il fait jour, qui monte la luminosité, qui éclaire davantage le capteur : la boucle s'emballe en quelques secondes. Ce n'est pas de la malchance, c'est inévitable.

### 3. Butée mécanique derrière J1

Le connecteur vertical est en CMS pur, sans picots traversants : l'effort d'insertion passe intégralement dans les soudures. Prévoir dans le boîtier une butée imprimée appuyée derrière le connecteur. Trois lignes de CAO maintenant, un rework pénible après. → à reporter dans `40-mecanique.md`.

---

## Routage — ordre de priorité

**État au 2026-11-15 : routage fait par `carte/scripts/route.py`** (relançable, 3 min 30), qui suit cet ordre. Écarts assumés par rapport au texte ci-dessous : la paire USB est en face arrière avec L3 (+5V) pour plan de référence ; R1 est en (118,2 ; 18) et R2 en (118,2 ; 22).

**1. Vérifier le keep-out d'antenne** avant tout tracé.

**2. La paire différentielle USB.** `ESP_DP` et `ESP_DM` appariées à 2 mm près, 90 Ω différentiel, **aucun via si possible**, plan de masse continu en L2 juste en dessous, sans découpe. KiCad a un routeur de paires différentielles dédié : l'utiliser plutôt que de tracer deux pistes à la main.

**3. Les lignes de données LED.** `LED_A_DATA` et `LED_B_DATA` sont des signaux à fronts raides. Sur L1, à l'écart du bus I²C, avec une garde de masse si le tracé passe à proximité.

**4. Le bus I²C.** Court, sur L4, à l'écart des lignes de données LED.

**5. Le chaînage des LED.** DOUT vers DIN, sur L1, pistes courtes de LED à LED. C'est le gros du travail mais c'est mécanique.

**6. Le reste.**

## Alimentation

**Alimenter chaque zone LED par ses deux extrémités.** Chaque chaîne consomme sur toute sa longueur : un gradient de tension décalerait les couleurs en fin de chaîne. Avec un plan en L3 c'est automatique, mais **vérifier qu'aucune découpe ne crée d'étranglement**, notamment sous la frise qui traverse toute la carte.

## Découplage

Chaque 100 nF au pied du groupe de trois LED qu'il dessert, avec **un via vers L2 et un via vers L3**. Ne pas mutualiser les vias : c'est ce qui fait la différence entre un découplage efficace et un découplage décoratif.

---

## Zones de cuivre

Une zone sur L2 affectée à `GND` (`Plan_GND`), une sur L3 affectée à `+5V` (`Plan_5V`), toutes deux pleines. **Pas d'îlot +3V3** : le +3V3 est routé en pistes de 0,5 mm. Les deux zones sont créées et remplies par `carte/scripts/route.py`.

**Les zones ne se remplissent pas toutes seules.** Touche **B**. Après chaque modification de routage, refaire un B avant de juger du résultat.

## Bilan thermique

77 LED écrêtées à 600 mA dissipent 3 W. Pour un boîtier de 158 × 70 × 55 mm, soit 0,046 m² de surface externe, la convection naturelle donne une élévation de **7 à 10 °C**. Le PLA ramollit vers 55-60 °C : aucun risque.

Des fentes discrètes en haut et en bas de la face arrière restent une assurance gratuite, et évitent l'accumulation d'air chaud autour du capteur de lumière.

---

## Export fabrication

Le plugin JLCPCB Tools produit en une opération Gerbers, perçage, BOM et CPL, **avec les corrections de rotation appliquées automatiquement** depuis sa base communautaire. C'est le piège n°1 des cartes ratées, et il disparaît en grande partie.

### Contrôle obligatoire sur la prévisualisation JLCPCB

Le plugin corrige la majorité des rotations, **pas toutes** — les composants absents de sa base restent à vérifier. Regarder composant par composant, pas en survolant :

- [ ] Orientation de la broche 1 sur U1, U3, U4, U6, U7
- [ ] Sens de la fenêtre optique de U8
- [ ] **Orientation de D78** — anode côté +3V3
- [ ] **Au moins cinq LED réparties**, dont une de chaque famille et une de chaque zone
- [ ] Sens de J1

Si une famille entière est tournée, corriger la rotation **dans le CPL** plutôt que dans l'empreinte : c'est réversible.

### Paramètres de commande

| Paramètre | Choix |
|---|---|
| Couches | 4 |
| Dimensions | 152 × 64 mm |
| Épaisseur | 1,6 mm |
| Cuivre | 1 oz |
| Finition | HASL sans plomb |
| Assemblage | **Double face** |
| Quantité | **5 cartes** |

