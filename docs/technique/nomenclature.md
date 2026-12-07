# Nomenclature

**Les 14 composants actifs sont verrouillés** : référence LCSC vérifiée, prix et stock relevés le 2026-11-14. Toute substitution impose de reprendre le schéma et l'implantation.

**Les 6 références de passifs sont sourcées** (tableau « Références retenues » plus bas). Le 100 µF est un Murata en **10 V** (C883598), choisi le 2026-11-14 faute de 16 V en boîtier 1206.

---

## Composants actifs et connectique

| Réf | Composant | LCSC | Prix | Stock | Boîtier |
|---|---|---|---|---|---|
| U1 | ESP32-C3-MINI-1-N4 (Espressif) | **C2838502** | 3,840 $ | 17 261 | SMD 16,6 × 13,2 |
| U2 | AMS1117-3.3 (**Basic**) | **C6186** | 0,218 $ | 1 423 582 | SOT-223 |
| U3 | USBLC6-2SC6 (UMW) | **C2687116** | 0,048 $ | 69 708 | SOT-23-6 |
| U4 | SN74AHCT125DR (TI) | **C155176** | 0,397 $ | 7 514 | SOIC-14 |
| U5 | *— référence supprimée, laisser le trou —* | — | — | — | — |
| U6 | RX8900CE-NF (Nyfea) | **C54946598** | 0,778 $ | 2 271 | 3225-10 |
| U7 | LIS2DH12TR (ST) | **C110926** | 0,926 $ | 22 465 | LGA-12 |
| U8 | VEML7700-**TT** (Vishay), vue de dessus | **C1850416** | 1,198 $ | 6 217 | SMD-4P |
| J1 | USB4120-03-C (GCT) | **C3445864** | 1,214 $ | 544 | SMD vertical |
| BT1 | CR1220-A1 (HanElectricity) | **C48601334** | 0,123 $ | 13 849 | SMD |
| D78 | BAT54 (FOSAN, **Independent**) | **C2926171** | 0,009 $ | 66 184 | SOT-23 |
| F1 | 1812L150/16GR (LUTE) | **C22392775** | 0,046 $ | 10 529 | 1812 |
| FB1 | MPZ2012S601AT000 (TDK) | **C21519** | 0,022 $ | 68 510 | 0805 |
| D1–D30, D71–D77 | XL-5050RGBC-2812B (XINGLIGHT) | **C2843785** | 0,055 $ | 822 459 | SMD5050-4P |
| D31–D70 | WS2812B-2020-V6 (Worldsemi) | **C52917434** | 0,091 $ | 704 447 | SMD2020-4P |

### Pièges de sourcing, documentés

**U8 doit être le VEML7700-TT, pas le -TR.** Même puce, même boîtier 6,8 × 2,35 × 3,0 mm, mais le suffixe fixe la face de pose : **-TT = « top view »** (regarde perpendiculairement à la carte, vers la façade), **-TR = « side view »** (regarde le long de la carte). Le -TR (C504893) avait été verrouillé par erreur ; corrigé le 2026-11-14, prix et stock du -TT relevés ce jour-là. Symbole et empreinte : `JLCImport:VEML7700-TT`.

**D78 doit être la version « Independent »**, une diode simple. Les BAT54**A**, BAT54**C** et BAT54**S** sont des doubles et laisseraient une broche en l'air.

**F1 : seul le courant de maintien compte.** 1,5 A hold / 16 V / 160 mΩ. Une PTC en `005` ou `010` (50 ou 100 mA) déclencherait dès l'allumage de la troisième LED. C'est une erreur commise puis corrigée lors du sourcing.

**U2 est la seule pièce Basic du lot.** Plus chère que les équivalents Extended, elle économise ~8 $ de frais fixes de chargement machine : rentable dès la première commande.

**J1 n'a que 544 pièces en stock.** Confortable pour 5 prototypes, mince pour une série. Repli documenté : SHOU HAN TYPE-C 16P LTH6.8, **C5187468**, 0,32 $, 12 315 en stock — mais absent de SnapMagic, il faudrait superposer son plan coté à l'empreinte GCT. Garder le GCT pour la v1.

**Les 5050 XINGLIGHT** sont à la fois les moins chères et les plus lumineuses de leur catégorie (1300–1800 mcd sur le vert contre 600–1000 pour les Worldsemi). Cette luminosité compte : chaque LED éclaire un segment de 12 mm à travers 12 mm de cavité et un diffuseur teinté.

---

## Passifs — 6 références

Rationalisation délibérée : minimiser le nombre de références pour éviter d'acheter des lots de 50 utilisés à 1 ou 2 pièces. **Aucune concession technique** — chaque substitution est justifiée ci-dessous.

### Résistances — 3 valeurs

**Spécification unique : 0603, film épais, 1/10 W, 1 %, 100 ppm.**

| Valeur | Qté/carte | Références | Usage |
|---|---|---|---|
| **330 Ω** | 2 | R4, R5 | Série données LED |
| **4,7 kΩ** | 7 | R3, R7, R8, R9, R10, R12, R13 | Pull-up I²C, pull-up EN, diviseur bas, série pile, tirages GPIO2 et GPIO8 |
| **5,1 kΩ** | 4 | R1, R2, R6, R11 | CC USB-C, diviseur haut |

**Total : 13 résistances, 3 valeurs.** (R12 et R13 ajoutées le 2026-11-14 : tirages des broches de strapping GPIO2 et GPIO8.)

Prendre du 1 % partout : même prix en Basic, et ça réduit la nomenclature à une seule ligne de critères.

#### Substitutions, et pourquoi elles tiennent

| Avant | Après | Justification |
|---|---|---|
| R10 = 100 Ω | **4,7 kΩ** | Série avec la pile de sauvegarde. Le RTC tire 0,54 µA : la chute passe de 0,05 µV à 2,5 µV. Sans effet. Et une valeur **plus élevée limite mieux** le courant de charge parasite de la diode interne du RTC. Substitution strictement meilleure. |
| R3 = 10 kΩ | **4,7 kΩ** | Pull-up sur EN de l'ESP32. Avec C10 = 100 nF, la constante de temps passe de 1 ms à 0,47 ms, toujours très au-dessus du temps de montée du LDO. |
| R6 = 100 kΩ, R7 = 47 kΩ | **R6 + R11 = 2 × 5,1 kΩ en série (haut), R7 = 4,7 kΩ (bas)** | Voir le calcul ci-dessous. |

#### Diviseur VBUS recalculé

```
+5V → R6 (5,1 kΩ) → R11 (5,1 kΩ) → net VBUS_SENSE → R7 (4,7 kΩ) → GND
C12 (100 nF) : VBUS_SENSE / GND
```

| Paramètre | Ancien (100k/47k) | Nouveau (10,2k/4,7k) |
|---|---|---|
| Rapport | 0,3197 | **0,3154** |
| Lecture à 5,00 V | 1,599 V | **1,577 V** |
| Lecture à 5,50 V | 1,758 V | **1,735 V** |
| Lecture à 4,60 V | 1,471 V | **1,451 V** |
| Consommation permanente | 34 µA | **336 µA** |
| Impédance de source | 32 kΩ | **3,2 kΩ** |

Le point de fonctionnement est quasi identique : ~1,58 V, bien au milieu de la plage de l'ADC1 avec atténuation 11 dB (~0–3,1 V), donc **hors de la zone de non-linéarité haute** du convertisseur de l'ESP32-C3.

Les 336 µA permanents représentent **0,06 % du budget** d'un appareil qui tire 100 à 600 mA. Négligeable.

Bénéfice secondaire non négligeable : l'impédance de source descend de 32 kΩ à 3,2 kΩ, **bien en dessous des 10 kΩ** recommandés pour l'ADC de l'ESP32. La lecture sera plus propre qu'avec les valeurs d'origine.

Les seuils du firmware (`firmware.md`) sont inchangés : ils raisonnent en volts VBUS, pas en volts ADC.

### Condensateurs — 3 valeurs

**Règle non négociable : tension nominale au moins double de la tension de service.** Un MLCC X5R/X7R perd 50 à 80 % de sa capacité sous sa tension nominale. Un 22 µF/6,3 V sur un rail 5 V se comporte comme un 6 µF — cause classique des rails instables sur les cartes à LED adressables.

**Jamais de Y5V ni de Z5U**, qui perdent en plus 80 % en variation de température.

| Valeur | Tension | Diélectrique | Boîtier | Qté/carte | Références |
|---|---|---|---|---|---|
| **100 nF** | **50 V** | X7R | 0603 | **36** | C4, C7, C9, C10, C11, C12, C43, C44, C46, C47 + C13→C38 |
| **22 µF** | **16 V** minimum (retenu : 25 V) | X5R | 0805 | **5** | C2, C3, C5, C6, C8 |
| **100 µF** | **10 V** (16 V visé, introuvable en 1206 : voir « Références retenues ») | X5R | 1206 | **6** | C1, C45, C39, C40, C41, C42 |

**Total : 47 condensateurs, 3 valeurs.**

#### Substitutions, et pourquoi elles tiennent

| Avant | Après | Justification |
|---|---|---|
| C45 = 10 nF | **supprimé** | Découplage HF en parallèle du 100 nF sur l'accéléromètre. Pour un composant qui tire 2 µA en veille et communique à 400 kHz, le 100 nF seul suffit largement. |
| C10 = 1 µF | **100 nF** | Temporisation EN. Constante de temps 0,47 ms avec R3 = 4,7 kΩ, très au-dessus du temps de montée du LDO. |
| C5 = 10 µF / 25 V | **22 µF / 16 V** | Entrée du LDO. La fiche demande ≥ 10 µF : 22 µF fait mieux. Sur un rail 5 V, 16 V respecte la règle du double. Même référence que C2/C3/C6/C8. |
| C1 = 470 µF polymère alu | **2 × 100 µF MLCC** (C1, C45) | Voir ci-dessous. |

#### Le cas C1, réservoir principal

*Les deux condensateurs s'appelaient « C1a » et « C1b » avant le 2026-11-14. KiCad refuse une référence qui ne se termine pas par un chiffre : ils s'appellent maintenant **C1** et **C45** (C45 était libre depuis la suppression du 10 nF de l'accéléromètre).*

C'était la référence la plus chère du lot (3 à 5 € pièce, lot minimum de 10) pour **une seule pièce par carte**.

Remplacé par **deux 100 µF MLCC** placés près du connecteur, soit la même référence que le bulk LED.

| | Avant | Après |
|---|---|---|
| Capacité nominale totale | 470 + 400 = 870 µF | **600 µF** |
| Capacité effective à 5 V | ~730 µF | **~390 µF** |
| ESR | basse (polymère) | **très basse** (MLCC) |
| Épaisseur | 6 à 8 mm | **1,2 mm** |
| Références au BOM | +1, chère | **0** |

La réduction de capacité effective est d'environ 45 %, mais le budget reste très confortable : le courant est **écrêté à 600 mA par firmware** et les transitions d'affichage sont des fondus de plusieurs secondes, pas des commutations brutales. Les 4 × 100 µF répartis près des chaînes LED font l'essentiel du travail de découplage local.

L'ESR des MLCC est meilleure que celle d'un polymère, donc le comportement en transitoire rapide est supérieur.

**Le point de vigilance** : une batterie de MLCC à très faible ESR sur VBUS favorise la résonance au branchement à chaud (jusqu'à 8-9 V transitoires avec l'inductance du câble USB). C'est précisément le rôle de **FB1**, qui est déjà au schéma et qui devient encore plus importante. Ne jamais la remplacer par un pont.

**Réversible** : si le prototype montre une instabilité sur le rail 5 V, l'empreinte 1206 de C1 accepte directement un tantale ou un polymère plus gros. Rien à redessiner.

---

## Quantités à commander

**Les rebuts d'assemblage sont à la charge de JLCPCB**, pas du client. Ce qui contraint, ce sont les minima d'achat LCSC (souvent par multiples de 50 ou 100 sur les 0603).

| Référence | Besoin / carte | Besoin 5 cartes | Commande |
|---|---|---|---|
| 100 nF / 50 V / 0603 | 36 | 180 | 250 |
| 22 µF / 25 V / 0805 | 5 | 25 | 50 |
| 100 µF / 10 V / 1206 | 6 | 30 | 50 |
| 330 Ω / 0603 | 2 | 10 | 50 |
| 4,7 kΩ / 0603 | 7 | 35 | 50 |
| 5,1 kΩ / 0603 | 4 | 20 | 50 |

**Six lots au lieu de douze**, et chacun est consommé à 20 % au minimum au lieu de 2 %.

---

## Méthode de saisie des passifs

**Symboles génériques KiCad**, pas d'import JLCImport. C'est plus rapide et le résultat au BOM est identique.

| Élément | Symbole | Empreinte |
|---|---|---|
| Résistances | `Device:R` | `Resistor_SMD:R_0603_1608Metric` |
| Condensateurs 0603 | `Device:C` | `Capacitor_SMD:C_0603_1608Metric` |
| Condensateurs 0805 | `Device:C` | `Capacitor_SMD:C_0805_2012Metric` |
| Condensateurs 1206 | `Device:C` | `Capacitor_SMD:C_1206_3216Metric` |
| Pastilles de test | `Connector:TestPoint` | `TestPoint:TestPoint_Pad_D1.5mm` |
| Trous de fixation | `Mechanical:MountingHole` | `MountingHole:MountingHole_2.7mm_M2.5` |
| Alimentations | `power:+5V`, `power:+3V3`, `power:GND`, `power:VBUS`, `power:PWR_FLAG` | — |

Sur chaque symbole, ajouter un **champ personnalisé nommé `LCSC`** avec le numéro C-xxxxx. C'est ce que lit le plugin d'export pour générer le BOM.

### Références retenues

Validées le 2026-11-14. Catégorie, prix et stock relevés ce jour-là sur JLCPCB.

| Valeur | Boîtier | LCSC | Référence fabricant | Catégorie | Prix | Stock |
|---|---|---|---|---|---|---|
| 100 nF / 50 V / X7R / ±10 % | 0603 | **C14663** | YAGEO CC0603KRX7R9BB104 | Basic | 0,0104 $ | 34 567 230 |
| 22 µF / **25 V** / X5R / ±20 % | 0805 | **C45783** | Samsung CL21A226MAQNNNE | Basic | 0,1084 $ | 4 136 364 |
| 100 µF / **10 V** / X5R / ±20 % | 1206 | **C883598** | Murata GRM31CR61A107MEA8L | Extended | 0,27 $ | 32 222 |
| 330 Ω / 1 % | 0603 | **C23138** | UNI-ROYAL 0603WAF3300T5E | Basic | 0,0020 $ | 2 329 437 |
| 4,7 kΩ / 1 % | 0603 | **C23162** | UNI-ROYAL 0603WAF4701T5E | Basic | 0,0028 $ | 14 945 993 |
| 5,1 kΩ / 1 % | 0603 | **C23186** | UNI-ROYAL 0603WAF5101T5E | Basic | 0,0015 $ | 19 226 208 |

Le 22 µF retenu est en **25 V** et non 16 V : c'est mieux que la spécification (moins de perte de capacité sous 5 V) et c'est la référence Basic disponible. Dans le schéma, sa valeur est écrite « 22µF 25V ».

Le 100 µF retenu est en **10 V** et non 16 V. Aucun 100 µF / 16 V n'existe en boîtier 1206 chez JLCPCB (recherche du 2026-11-14). Trois options ont été étudiées ; la première a été retenue le 2026-11-14 :

- **Retenu : Murata GRM31CR61A107MEA8L, C883598, 1206, 10 V**, Extended, 0,27 $, 32 222 en stock. Aucune modification de carte, et 10 V respecte la règle « tension nominale au moins double » sur un rail 5 V. Dans le schéma, sa valeur est écrite « 100µF 10V ». C'est la seule référence Extended parmi les passifs : elle ajoute les frais d'installation d'un composant Extended à l'assemblage (environ 3 $ par référence).
- Écarté : un 16 V en boîtier 1210 (Taiyo Yuden EMK325ABJ107MM-P, C90143, 1,02 $). Il aurait fallu changer six empreintes pour un gain sans effet pratique sur un rail 5 V.
- Écarté : Samsung CL31A107MQHNNNE, C15008, 1206, **6,3 V**, Basic, 0,094 $. Le moins cher, mais il viole la règle du double et ne garde qu'environ un quart de sa capacité sous 5 V.

Ces numéros sont saisis à **un seul endroit**, le dictionnaire `LCSC` de `carte/scripts/passifs.py`, puis propagés au schéma en relançant `gen_power.py`, `gen_mcu.py` et `gen_chain.py`.

---

## Coût estimé, quantité 100

| Poste | Prix |
|---|---|
| 14 actifs + connectique | 8,82 $ |
| 37 × LED 5050 | 2,04 $ |
| 40 × LED 2020 | 3,64 $ |
| 13 résistances 0603 | 0,07 $ |
| 47 condensateurs | 0,95 $ |
| **Sous-total composants** | **≈ 15,50 $** |
| PCB 4 couches 152 × 64, HASL sans plomb | ≈ 1,80 € |
| Assemblage double face, amorti | ≈ 3,00 € |
| **TOTAL** | **≈ 19 € par carte** |

Frais fixes par commande, **indépendants de la quantité** : environ 8 $ par référence Extended (13 des 14 actifs le sont), plus 25 à 50 $ pour le second passage d'assemblage. Compter une centaine d'euros de frais fixes sur la première commande.

La rationalisation des passifs retire 6 références potentiellement Extended, soit jusqu'à **48 $ de frais fixes économisés** si elles l'étaient — sur une commande de 5 cartes, c'est plus que le coût des cartes elles-mêmes.

## Note sur le rework

Si une carte sort mauvaise, c'est **une carte perdue sur les cinq** : un 0603 se reprend au fer avec de la patience, un LGA-12 ou un module ESP non. C'est la raison pour laquelle on commande 5 cartes et pas 30.
