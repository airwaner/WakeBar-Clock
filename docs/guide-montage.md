# Monter et installer un WakeBar Clock

Ce guide va de la commande de la carte au réveil posé sur la table de nuit, relié au Wi-Fi. Pour les réglages, voir le [guide de réglage](guide-reglages.md).

## 1. Faire fabriquer la carte

La carte est conçue pour être **fabriquée et assemblée par JLCPCB** : tous les composants sont des CMS posés par la machine, des deux côtés. Il n'y a rien à souder soi-même.

Fichiers, dans [`carte/production/`](../carte/production/) :

| Fichier | Rôle chez JLCPCB |
|---|---|
| `WakeBar-Clock_gerber.zip` | fabrication du circuit (Gerber et perçages) |
| `bom.csv` | nomenclature, avec les références LCSC |
| `positions.csv` | positions et rotations des composants (fichier « CPL ») |

Options de fabrication : **4 couches**, épaisseur **1,6 mm**, finition **HASL sans plomb**, assemblage **des deux faces**. Avant de valider, vérifier dans l'aperçu d'assemblage de JLCPCB que chaque composant est **dans le bon sens** (l'orientation des LED et des circuits intégrés est la cause n° 1 des cartes ratées).

Ordre de grandeur, pour les prototypes : environ 230 € pour 5 cartes montées, port compris, dont une bonne part de frais fixes par commande (chargement des composants, second passage d'assemblage) ; commander plus de cartes fait baisser le prix unitaire. Détail dans la [nomenclature](technique/nomenclature.md).

La conception complète (KiCad 10) est dans [`carte/`](../carte/) pour qui veut la modifier.

## 2. La pile de l'horloge

Insérer une pile bouton **CR1220** dans son support, au dos de la carte. Elle garde l'heure pendant une coupure de courant. Sans pile, le réveil fonctionne, mais après une coupure il attend le Wi-Fi (ou un réglage manuel) pour retrouver l'heure.

## 3. Imprimer le boîtier

Ouvrir [`boitier/WakeBarClock_Reveil-Complet_RtP.3mf`](../boitier/) dans **Bambu Studio** : les pièces sont déjà disposées sur le plateau, avec leurs réglages d'impression. Le modèle monté (`WakeBarClock_Complet.3mf`) montre comment les pièces s'assemblent ; la source Fusion 360 (`WakeBarClock_Complet.f3d`) permet de l'adapter.

La carte se fixe par ses **4 trous M2,5**. Le connecteur USB-C sort à l'arrière.

## 4. Installer le logiciel

Le plus simple : **[le flasheur en ligne](https://airwaner.github.io/WakeBar-Clock/flasheur/)**, depuis Chrome ou Edge sur un ordinateur, avec un câble USB-C qui transporte les données. Lors de la première installation, accepter d'effacer l'appareil. Après un effacement, le réveil reprend le nom d'usine `wakebar` : avec plusieurs réveils, le renommer aussitôt (onglet **Plus**), en l'ouvrant par son adresse IP.

Pour compiler soi-même : ouvrir le dossier [`firmware/`](../firmware/) dans VSCode avec l'extension PlatformIO, puis *Upload* (environnement `wakebar`). Détails dans la [doc firmware](technique/firmware.md).

Si la carte n'est pas reconnue : débrancher, relier les pastilles de test **TP7** (GPIO9) et **TP6** (masse), voisines au dos de la carte, rebrancher, relâcher, et recommencer : la carte démarre en mode programmation.

## 5. Relier le réveil au Wi-Fi

1. Brancher le réveil sur un chargeur USB (5 V, 1 A conseillé ; il s'adapte à un chargeur plus faible en baissant sa luminosité).
2. Il affiche `HELLO`, puis en boucle `ConF`, un **code à 4 chiffres**, et l'heure.
3. Avec le téléphone, se connecter au Wi-Fi **`WakeBar-XXXX`**. Mot de passe : **`0000` suivi du code affiché** (par exemple `00004271`).
4. La page de réglage s'ouvre d'elle-même (sinon : `http://192.168.4.1`). Onglet **Wi-Fi** : choisir le réseau de la maison et son mot de passe. Le réveil redémarre et s'y connecte.
5. Revenir sur le Wi-Fi de la maison. La page de réglage est maintenant à l'adresse **`http://wakebar.local`** (ou l'adresse IP donnée par la box). Une carte « Bienvenue » propose d'ajouter la page à l'écran d'accueil du téléphone et de faire le tutoriel avec l'enfant.

Il est aussi possible d'associer le réveil par le **bouton WPS** de la box (onglet Wi-Fi, « Associer par WPS »). Le réveil retient jusqu'à **4 réseaux Wi-Fi**.

Si le Wi-Fi disparaît (box en panne, déménagement), le réveil rouvre son point d'accès `WakeBar-XXXX` pendant 10 minutes : il suffit de recommencer à l'étape 3.

## 6. Derniers réglages dans le boîtier

- **Tapotements** : une fois le réveil dans son boîtier, essayer le double tapotement. S'il réagit mal, régler la sensibilité dans l'onglet **Plus** (seuil de tapotement : plus petit = plus sensible).
- **Lumière** : le réveil passe en mode nuit quand la pièce est sombre (environ 5 lux, confirmé pendant 3 s). Le seuil se règle dans l'onglet **Plus**, qui affiche la lecture en lux.

## En cas d'oubli

| Débrancher, puis rebrancher, pendant `HELLO`… | Effet | Le réveil affiche |
|---|---|---|
| 3 fois de suite | mot de passe de la page effacé, nouveau code de point d'accès ; le reste est gardé | `PASS` |
| 5 fois de suite | **retour usine** : tous les réglages et le Wi-Fi sont effacés | `rSEt` |

Chaque branchement doit durer moins de 15 secondes.

## Pour aller plus loin

La console série ([en ligne](https://airwaner.github.io/WakeBar-Clock/console/), ou tout terminal série : USB, 115200 bauds, commande `aide`) donne l'état complet de la carte et un banc de test (`test`, `i2c`, `leds a`, `leds b`…) : voir la [doc firmware](technique/firmware.md), « Console série et banc de test ».
