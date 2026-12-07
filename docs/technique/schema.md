# Schéma

Netlist complète, bloc par bloc. **Les signaux donnés par leur nom sont fiables.** Les numéros de broches ont été relus sur les fiches techniques sauf mention contraire.

Structure hiérarchique en 4 feuilles. Nets globaux via symboles d'alimentation : rien à câbler entre feuilles pour `GND`, `+5V`, `+3V3`, `VBUS`.

| Feuille | Contenu | Composants |
|---|---|---|
| `power` | USB-C, protection, régulation, diviseur VBUS, 4 trous de fixation H1 à H4 | 19 + 4 trous |
| `mcu` | ESP32, buffer, I²C, RTC, accéléromètre, capteur | 30 (dont 7 pastilles de test) |
| `chain_a` | D1 à D30, digits | 42 (30 LED, 10 × 100 nF, 2 × 100 µF) |
| `chain_b` | D31 à D77, frise et jours | 65 (47 LED, 16 × 100 nF, 2 × 100 µF) |

---

## Conventions KiCad — comment poser les nets

| Méthode | Touche | Nets concernés |
|---|---|---|
| **Symbole d'alimentation** | `P` | `GND`, `+5V`, `+3V3`, `VBUS` |
| **Étiquette globale** | menu Placer | `LED_A_DATA`, `LED_B_DATA`, `ESP_DP`, `ESP_DM`, `VBUS_SENSE` |
| **Étiquette locale** | `L` | `SDA`, `SCL`, `ACC_INT`, `LED_A_TTL`, `LED_B_TTL`, `USB_DP`, `USB_DM`, les 75 nets de chaînage |

Règle simple : **si ça alimente, c'est un symbole d'alimentation ; si ça informe, c'est une étiquette.**

⚠️ **`VBUS` et `+5V` sont deux nets distincts**, séparés par F1 et FB1. Leur donner le même nom court-circuiterait la protection et la ferrite sans que le DRC ne voie rien.

---

## FEUILLE `power`

### Bloc 1 — Entrée USB-C, protection, réservoir

```
--- Entrée USB-C ---
J1 : A4, B4, A9, B9      → net VBUS
J1 : A1, B1, A12, B12    → GND
J1 : SHIELD              → GND, liaison directe

VBUS → F1 (PTC 1,5 A) → FB1 (600 Ω / 2 A) → net +5V

J1.A5 → R1 (5,1 kΩ) → GND
J1.B5 → R2 (5,1 kΩ) → GND

J1.A6 + J1.B6 pontés → étiquette locale USB_DP
J1.A7 + J1.B7 pontés → étiquette locale USB_DM

C1, C45 (100 µF / 10 V)  : +5V / GND, au plus près du connecteur   [ex « C1a » et « C1b »]
C2, C3 (22 µF / 25 V)    : +5V / GND
C4 (100 nF)              : +5V / GND

--- Protection ESD ---
U3.VBUS → +5V              U3.GND → GND
U3 I/O1 entrée ← USB_DP    U3 I/O1 sortie → étiquette globale ESP_DP
U3 I/O2 entrée ← USB_DM    U3 I/O2 sortie → étiquette globale ESP_DM
```

**R1 et R2 sont deux résistances distinctes, jamais une seule partagée.** Sans elles, un chargeur USB-C ne délivre rien : il ne détecte aucun périphérique. Erreur n°1 sur une première carte USB-C, et elle se solde par une carte morte à la réception.

**FB1 amortit la résonance** entre l'inductance du câble USB et la batterie de condensateurs au branchement à chaud. Sans elle, on mesure couramment 8 à 9 V transitoires sur un rail 5 V. Son DCR de 100 mΩ produit 60 mV de chute à 600 mA, négligeable. **Elle est d'autant plus critique que C1 est maintenant une batterie de MLCC à très faible ESR** — voir `nomenclature.md`.

**Pontage A6/B6 et A7/B7** au plus près des pastilles, pour la réversibilité du connecteur.

### Bloc 2 — Régulation 3,3 V

```
+5V → U2 broche 3 (IN)
GND → U2 broche 1 (GND)
U2 broche 2 (OUT) + languette (broche 4) → net +3V3

C5 (22 µF / 25 V) : +5V  / GND, côté entrée
C6 (22 µF / 25 V) : +3V3 / GND, côté sortie
C7 (100 nF)       : +3V3 / GND, au pied de la broche
```

Brochage de l'AMS1117 en SOT-223 : 1 = GND, 2 = OUT, 3 = IN, **languette (broche 4 de l'empreinte) = OUT**.

⚠️ **La languette n'est PAS la masse.** Ce document disait « languette = GND » jusqu'au 2026-11-14 : c'était faux, et la relier à la masse aurait mis la sortie 3,3 V en court-circuit. Corrigé d'après le symbole JLCImport (broche 4 nommée VOUT) et la fiche AMS1117.

**Bilan thermique** : charge maximale 352 mA (ESP32 en pic Wi-Fi 350 mA + capteurs 2 mA). Dissipation crête `(5,0 − 3,3) × 0,352 ≈ 0,60 W`, moyenne réelle sous 0,15 W.

Prévoir **150 mm² de cuivre minimum** relié à la languette. Ce cuivre est donc au potentiel **+3V3** : les vias thermiques vont vers l'îlot `+3V3` de la couche 3, **jamais vers le plan de masse**. **Éloigner U2 de U6 et U7** au placement : leurs dérives sont thermiques.

### Bloc 4 — Mesure de la tension d'alimentation

```
+5V → R6 (5,1 kΩ) → R11 (5,1 kΩ) → étiquette globale VBUS_SENSE → R7 (4,7 kΩ) → GND
C12 (100 nF) : VBUS_SENSE / GND
```

Diviseur à trois résistances pour n'utiliser que des valeurs déjà présentes au BOM. Rapport `4,7 / 14,9 = 0,3154`.

| VBUS | Lecture ADC |
|---|---|
| 5,50 V | 1,735 V |
| 5,00 V | 1,577 V |
| 4,60 V | 1,451 V |

Pleinement dans la plage de l'ADC1 avec atténuation 11 dB (~0–3,1 V), et hors de la zone de non-linéarité haute. Impédance de source 3,2 kΩ, bien sous les 10 kΩ recommandés. Consommation permanente 336 µA.

**Rôle** : le firmware surveille cette tension et abaisse le plafond de courant LED si elle s'affaisse. L'appareil s'adapte seul au chargeur branché — brillant sur une alimentation 2 A, plus sobre sur un vieux bloc 500 mA, **jamais de redémarrage en boucle**.

### Déclaratif ERC

```
PWR_FLAG sur VBUS
PWR_FLAG sur +5V
PWR_FLAG sur +3V3
PWR_FLAG sur GND
```

Quatre et non trois : le symbole `power:VBUS` est lui aussi une entrée d'alimentation, l'ERC exige qu'elle soit pilotée (constaté le 2026-11-14).

KiCad vérifie que chaque net d'alimentation est *piloté*. Comme les rails viennent d'un connecteur et d'un régulateur dont les broches sont de type passif, l'ERC proteste sans ces quatre symboles. Ils n'apparaissent pas sur la carte.

---

## FEUILLE `mcu`

### Bloc 3 — ESP32-C3-MINI-1

```
U1.3V3 → +3V3     C8 (22 µF) et C9 (100 nF) au plus près
U1.GND → GND      toutes les broches + pavé thermique

U1.EN → R3 (4,7 kΩ) vers +3V3
      → C10 (100 nF) vers GND

U1.GPIO9 → TP7    TP6 (GND) placé à 2,54 mm de TP7

U1.GPIO2 → R12 (4,7 kΩ) vers +3V3     [strapping, rien d'autre sur ce net]
U1.GPIO8 → R13 (4,7 kΩ) vers +3V3     [strapping, rien d'autre sur ce net]
```

#### Affectation des broches — DÉFINITIVE, ne pas modifier

| Broche | Net | Direction | Fonction |
|---|---|---|---|
| GPIO0 | `ACC_INT` | Entrée | Interruption accéléromètre |
| GPIO1 | `LED_B_TTL` | Sortie | Données chaîne B |
| **GPIO2** | `GPIO2` | — | Strapping : **tirage R12 (4,7 kΩ) vers +3V3**, aucune autre connexion |
| GPIO3 | `VBUS_SENSE` | Entrée ADC1_CH3 | Mesure d'alimentation |
| GPIO4 | TP1 | — | Réserve |
| GPIO5 | TP2 | — | Réserve |
| GPIO6 | TP3 | — | Réserve |
| GPIO7 | TP4 | — | Réserve |
| **GPIO8** | `GPIO8` | — | Strapping : **tirage R13 (4,7 kΩ) vers +3V3**, aucune autre connexion |
| GPIO9 | TP7 | Entrée | Forçage BOOT |
| GPIO10 | `LED_A_TTL` | Sortie | Données chaîne A |
| GPIO18 | `ESP_DM` | — | USB natif |
| GPIO19 | `ESP_DP` | — | USB natif |
| GPIO20 | `SDA` | Bidir | I²C |
| GPIO21 | `SCL` | Sortie | I²C |

**Aucune broche de strapping détournée de sa fonction.** GPIO2, GPIO8 et GPIO9 sont les trois broches de strapping du C3 ; seule GPIO9 est utilisée, pour sa fonction native.

**GPIO2 et GPIO8 sont tirées à +3V3 par R12 et R13** (ajout du 2026-11-14). La table de démarrage Espressif exige GPIO2 = 1 pour démarrer, et GPIO8 = 1 avec GPIO9 = 0 pour le mode téléchargement ; la combinaison GPIO8 = 0 et GPIO9 = 0 est invalide. Ces deux broches n'ont pas de tirage interne (seule GPIO9 en a un) : les laisser en l'air ferait reposer le démarrage et le cavalier de secours TP6/TP7 sur un niveau flottant.

**GPIO3 est sur ADC1**, exploitable avec le Wi-Fi actif. ADC2 devient inutilisable dès que la radio tourne — c'est pour ça que la mesure VBUS est là et pas ailleurs.

**Pas de bouton BOOT.** Le contrôleur USB-Serial-JTAG intégré permet de flasher par l'USB-C sans aucune action manuelle, sans pont série ni circuit d'auto-boot. **TP6 et TP7 à 2,54 mm l'un de l'autre** : un cavalier ou une pince force le mode téléchargement si un firmware plante en boucle. Plus fiable qu'un bouton, et pas de référence supplémentaire au BOM.

⚠️ **Keep-out d'antenne** : zone documentée par Espressif, **aucun cuivre sur les 4 couches**, plans compris. Module en bord de carte, antenne vers l'extérieur. Irrattrapable après fabrication.

### Bloc 5 — Buffer SN74AHCT125D (SOIC-14)

```
Broche 14 (VCC) → +5V
Broche 7  (GND) → GND
C11 (100 nF) entre broches 14 et 7, au plus près

--- Porte 1 : chaîne A, digits ---
Broche 1  (1OE) → GND
Broche 2  (1A)  ← U1.GPIO10
Broche 3  (1Y)  → R4 (330 Ω) → étiquette globale LED_A_DATA

--- Porte 2 : chaîne B, frise et jours ---
Broche 4  (2OE) → GND
Broche 5  (2A)  ← U1.GPIO1
Broche 6  (2Y)  → R5 (330 Ω) → étiquette globale LED_B_DATA

--- Portes 3 et 4, inutilisées ---
Broche 9  (3A)  → GND
Broche 10 (3OE) → +5V
Broche 8  (3Y)  → croix « non connecté »
Broche 12 (4A)  → GND
Broche 13 (4OE) → +5V
Broche 11 (4Y)  → croix « non connecté »
```

**AHCT et non AHC.** Seuils d'entrée TTL (VIH = 2,0 V sous alimentation 5 V), donc le 3,3 V de l'ESP est reconnu sans ambiguïté. L'AHC exigerait 3,5 V : ça marche sur le prototype et ça échoue en série selon les lots de LED. C'est une panne intermittente qui coûte des semaines.

**Ne jamais laisser flotter une entrée CMOS inutilisée.** Broches 9 et 12 à la masse impérativement : une entrée en l'air oscille, consomme et injecte du bruit dans toute la puce.

**R4 et R5 au plus près des sorties du buffer**, pas des LED. Elles amortissent les réflexions sur la piste ; leur absence provoque des scintillements aléatoires très difficiles à diagnostiquer.

### Bloc 7 — Bus I²C

**Trois adresses attendues au scan : 0x10, 0x18, 0x32.**

```
R8 (4,7 kΩ) : SDA → +3V3
R9 (4,7 kΩ) : SCL → +3V3
```

#### U6 — RX8900CE-NF, RTC, boîtier 3225-10, adresse 0x32

```
  Broche 1  (FOE)  → GND              [désactive FOUT]
  Broche 2  (VDD)  ← D78 cathode
  Broche 3  (VBAT) ← R10 (4,7 kΩ) ← BT1(+)
  Broche 4  (FOUT) → croix « non connecté »
  Broche 5  (SCL)  → net SCL
  Broche 6  (T1)   → NE RIEN CONNECTER
  Broche 7  (SDA)  → net SDA
  Broche 8  (T2)   → NE RIEN CONNECTER
  Broche 9  (GND)  → GND
  Broche 10 (/INT) → croix « non connecté »

  +3V3 → D78 anode (BAT54)
  BT1(−) → GND
  C43 (100 nF) : broche 2 (VDD)  / GND
  C47 (100 nF) : broche 3 (VBAT) / GND
```

Quatre points issus de la fiche technique, tous contre-intuitifs :

**L'adresse est 0x32, pas 0x52.** La fiche donne l'adresse 7 bits `0110010`, soit 0x32 — 0x64 en écriture, 0x65 en lecture.

**FOE va à la masse, pas au 3,3 V.** Le circuit d'application de la fiche montre un pull-up de 10 kΩ, qui **active** la sortie FOUT et fait passer la consommation de 0,54 µA à 1,18 µA. Ça diviserait par deux l'autonomie de la pile pour une fonction inutile ici.

**T1 et T2 sont des broches de test usine.** La fiche est explicite : « Do not connect externally ». Pas de piste, pas de pastille, rien.

**D78 est sur VDD, pas sur VBAT.** La fiche précise : « a diode might be set between VDD pin to power line ». Le rôle de la Schottky n'est pas d'empêcher la charge de la pile, mais **d'empêcher la pile de se vider dans le rail 3,3 V mort** pendant les fenêtres où le commutateur P-MOS interne est fermé, une fois par seconde. R10 en série avec la pile limite, elle, tout courant de charge parasite.

Bilan : 3,3 V moins ~0,15 V de chute Schottky à quelques µA donne **3,15 V sur VDD**, très au-dessus du minimum de 2,5 V en mode normal et du seuil de bascule VDET3 (2,3 à 2,5 V). À la coupure, VDD s'effondre sous VDET3 et le RTC bascule en mode sauvegarde. Autonomie : `40 mAh / 0,54 µA` ≈ **8 ans**.

⚠️ **Vérifier l'orientation de D78 dans l'empreinte** : anode côté +3V3, cathode côté broche 2.

**Conséquence appréciable** : la Schottky externe rend inutile la désactivation du trickle charge par firmware. Un point de vigilance en moins.

#### U7 — LIS2DH12, accéléromètre, LGA-12, adresse 0x18

```
  VDD, VDD_IO → +3V3      GND → GND
  RES → GND               [broche de réserve, PAS un reset]
  CS  → +3V3              [force le mode I²C]
  SDO / SA0 → GND         [sélectionne l'adresse 0x18]
  SDA → net SDA           SCL → net SCL
  INT1 → U1.GPIO0         INT2 → croix « non connecté »
  C44 (100 nF) : VDD / GND
```

**La broche RES n'est pas un reset.** Elle doit impérativement aller à la masse. C'est l'erreur classique sur ce composant.

Le LGA-12 n'a pas de repère visuel évident : soigner le marquage de la broche 1 en sérigraphie.

#### U8 — VEML7700, capteur de lumière, adresse 0x10

Référence : **VEML7700-TT** (vue de dessus, LCSC C1850416), symbole `JLCImport:VEML7700-TT`. Broches : 1 = SCL, 2 = VDD, 3 = GND, 4 = SDA. Ne pas utiliser le symbole `VEML7700-TR` (visée latérale) resté dans la bibliothèque.

```
  VDD → +3V3              GND → GND
  SDA → net SDA           SCL → net SCL
  C46 (100 nF) : VDD / GND
```

Bus à 400 kHz, pistes courtes, **à l'écart de `LED_A_DATA` et `LED_B_DATA`**.

### Pastilles de test

```
TP1 → U1.GPIO4        TP5 → +3V3
TP2 → U1.GPIO5        TP6 → GND
TP3 → U1.GPIO6        TP7 → U1.GPIO9
TP4 → U1.GPIO7
```

Pastilles rondes de 1,5 mm sans masque, groupées sur la face arrière. Les quatre GPIO libres sont l'assurance de la v2 : un bouton parent, un encodeur, un capteur supplémentaire, sans refaire de carte.

### Contrôle de fin de feuille `mcu`

- [ ] GPIO2 et GPIO8 reliées uniquement à leur tirage (R12, R13) vers +3V3
- [ ] Croix « non connecté » sur : 3Y, 4Y, INT2, FOUT, /INT, T1, T2, broche 2 de D78, et les 14 broches NC du module ESP32
- [ ] **T1 et T2 du RTC absolument non connectées**
- [ ] FOE à la masse
- [ ] Broches 9 et 12 du buffer à la masse
- [ ] RES du LIS2DH12 à la masse
- [ ] Orientation de D78 vérifiée (anode côté +3V3)
- [ ] TP6 et TP7 adjacents, 2,54 mm

---

## FEUILLE `chain_a` — digits, 30 LED 5050

```
Étiquette globale LED_A_DATA → D1.DIN
D1.DOUT → D2.DIN → ... → D29.DOUT → D30.DIN
Toutes : VDD → +5V, VSS → GND

Découplage : C13 à C22 (100 nF), un pour trois LED
Bulk : C39 (100 µF) en tête de chaîne, C40 (100 µF) au milieu
```

### Ordre logique — IMPÉRATIF

| Réf | Contenu |
|---|---|
| D1–D7 | Digit 1, dizaines d'heures, segments **A B C D E F G** |
| D8–D14 | Digit 2, unités d'heures, segments A B C D E F G |
| D15 | Deux-points, point haut |
| D16 | Deux-points, point bas |
| D17–D23 | Digit 3, dizaines de minutes, segments A B C D E F G |
| D24–D30 | Digit 4, unités de minutes, segments A B C D E F G |

**Forcer manuellement les références à l'annotation.** Le script `place_leds.py` cherche `D1` à `D77` par leur référence exacte, et le firmware mappe les segments dans cet ordre. Une annotation automatique qui redistribue les références casse les deux.

### Méthode de saisie

Dessiner **une** LED avec son condensateur, sélectionner le bloc, `Ctrl+C`, puis `Édition > Collage spécial` avec attribution de références uniques. Par paquets de dix.

Ne pas tirer de fils de chaînage sur toute la feuille : placer les LED en **rangées de dix**, relier DOUT→DIN dans la rangée, et utiliser une **étiquette locale** en fin de rangée reprise en début de la suivante (`CHA_10_11`, `CHA_20_21`).

---

## FEUILLE `chain_b` — frise et jours, 47 LED

```
Étiquette globale LED_B_DATA → D31.DIN
D31.DOUT → D32.DIN → ... → D76.DOUT → D77.DIN
Toutes : VDD → +5V, VSS → GND

Découplage : C23 à C38 (100 nF), un pour trois LED
Bulk : C41 (100 µF) en tête de chaîne, C42 (100 µF) au milieu de la frise
```

### Ordre logique — IMPÉRATIF

| Réf | Contenu | Boîtier |
|---|---|---|
| D31–D70 | Frise, **de gauche à droite** | 2020 |
| D71 | Jour : **dimanche** | 5050 |
| D72 | Jour : samedi | 5050 |
| D73 | Jour : vendredi | 5050 |
| D74 | Jour : jeudi | 5050 |
| D75 | Jour : mercredi | 5050 |
| D76 | Jour : mardi | 5050 |
| D77 | Jour : **lundi** | 5050 |

⚠️ **L'ordre des jours est inversé par rapport à leur position physique.** Physiquement, de gauche à droite : L M M J V S D. Dans la chaîne : D71 = dimanche (le plus à droite), D77 = lundi (le plus à gauche).

La raison est électrique : la frise se termine à droite de la carte, à X = 142,3. Enchaîner sur le jour le plus à droite évite une traversée de 90 mm avec une ligne de données à fronts raides. Le firmware fait le remappage, ça ne coûte rien.

**Les 2020 et les 5050 partagent le même protocole et la même tension** : le mélange dans une chaîne unique ne pose aucun problème.

---

## Récapitulatif des nets

### Alimentation

| Net | Description | Support |
|---|---|---|
| `VBUS` | Sortie brute connecteur, **avant F1** | Piste 0,8 mm |
| `+5V` | Après F1 et FB1. LED et U4 | Plan, couche 3 |
| `+3V3` | Sortie LDO. U1, U6, U7, U8 | Îlot de plan, couche 3 |
| `GND` | Masse générale | Plan, couche 2 |

### Signaux

| Net | De | Vers | Portée |
|---|---|---|---|
| `USB_DP` | J1 (A6+B6) | U3 entrée | Locale, `power` |
| `USB_DM` | J1 (A7+B7) | U3 entrée | Locale, `power` |
| `ESP_DP` | U3 sortie | U1.GPIO19 | **Globale** |
| `ESP_DM` | U3 sortie | U1.GPIO18 | **Globale** |
| `VBUS_SENSE` | R11 / R7 / C12 | U1.GPIO3 | **Globale** |
| `SDA` | R8 | U1.GPIO20, U6.7, U7, U8 | Locale, `mcu` |
| `SCL` | R9 | U1.GPIO21, U6.5, U7, U8 | Locale, `mcu` |
| `ACC_INT` | U7.INT1 | U1.GPIO0 | Locale, `mcu` |
| `LED_A_TTL` | U1.GPIO10 | U4 broche 2 | Locale, `mcu` |
| `LED_B_TTL` | U1.GPIO1 | U4 broche 5 | Locale, `mcu` |
| `LED_A_DATA` | U4 broche 3 → R4 | D1.DIN | **Globale** |
| `LED_B_DATA` | U4 broche 6 → R5 | D31.DIN | **Globale** |
| chaînage A | Dn.DOUT | Dn+1.DIN | Locale, 29 nets. Seuls les passages de rangée sont nommés : `CHAIN_A_10` (D10 → D11) et `CHAIN_A_20` (D20 → D21). Les autres portent le nom automatique de KiCad, `Net-(Dn-DOU)`. |
| chaînage B | Dn.DOUT | Dn+1.DIN | Locale, 46 nets. Nommés : `CHAIN_B_40`, `CHAIN_B_50`, `CHAIN_B_60`, `CHAIN_B_70` (le numéro est celui de la LED de départ). Les autres : `Net-(Dn-DO)` pour les 2020, `Net-(Dn-DOU)` pour les 5050. |

---

## Les trois pièges ERC

**« Alimentation non pilotée »** → les quatre PWR_FLAG (VBUS, +5V, +3V3, GND). Le classique absolu.

**« Broche non connectée »** → une croix de non-connexion sur chaque broche listée dans les contrôles de fin de feuille. C'est aussi de la documentation : ça dit « c'est volontaire ».

**« Champ Footprint vide »** → ne bloque pas l'ERC mais bloque la synchronisation vers le PCB.
