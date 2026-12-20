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

Coût réel de la commande des prototypes (5 cartes assemblées des deux faces, livrées en France) :

| Poste | Montant |
|---|---|
| Commande JLCPCB, port compris | 227,66 € |
| Supplément : préparation des composants sensibles à l'humidité (étuvage) | 18,01 € |
| TVA d'importation et frais de dédouanement, payés à la livraison | ≈ 70 € |
| **Total** | **≈ 316 €, soit ≈ 63 € par carte montée** |

**Ce coût par carte ne vaut que pour 5 cartes assemblées.** Une bonne part du montant est fixe pour chaque commande (chargement des composants, second passage d'assemblage, port, étuvage) :

- en ne faisant assembler que **2 cartes**, la facture baisse un peu (moins de composants), mais les frais fixes se partagent sur 2 : le **coût par carte est nettement plus élevé** ;
- au-delà de 5, il baisse.

Ce guide ne chiffre que la commande réellement passée. Pour une autre quantité, **faire un devis sur jlcpcb.com** : il est gratuit et immédiat en déposant les fichiers ci-dessus. Les taxes à la livraison dépendent aussi du montant. Détail dans la [nomenclature](technique/nomenclature.md).

### Quantités : on ne peut pas commander une seule carte

- JLCPCB fabrique les circuits **par 5 au minimum**, mais peut n'en **assembler que 2** : les 3 autres arrivent nues (circuit seul, sans composants), pour quelques euros. Les frais fixes d'assemblage, eux, sont les mêmes pour 2 ou pour 5 cartes montées.
- **Le plus économique : commander à plusieurs** (famille, amis, club, forum) et se partager les cartes montées.

### Taxes et frais à la livraison

La commande part de Chine. Selon le montant, la TVA d'importation est payée à la commande ou réclamée **à la livraison par le transporteur, avec ses frais de dédouanement**. Sur la commande des 5 prototypes, cela a représenté **environ 70 € de plus** que le total affiché (voir le tableau ci-dessus). À prévoir dans le budget.

### Disponibilité des composants

Les fichiers donnés ici sont **ceux de la commande des prototypes** : cartes reçues, flashées, fonctionnelles du premier coup, sans aucune retouche. Mais le stock de JLCPCB évolue : si une référence est en rupture au moment de votre commande, JLCPCB le signale, et c'est à vous d'attendre son retour ou de choisir un équivalent (même valeur, même boîtier). Ce choix est sous votre responsabilité.

### Et chez un autre fabricant ?

La nomenclature utilise les **références LCSC**, le catalogue de JLCPCB. Un autre assembleur (PCBWay, par exemple) peut fabriquer la carte à partir des mêmes Gerber, mais il achètera les composants lui-même : il faudra lui donner la référence fabricant de chacun (indiquée dans la [nomenclature](technique/nomenclature.md)) et vérifier ses équivalences. C'est faisable, mais **non essayé** : seule la commande JLCPCB a été validée sur de vraies cartes.

La conception complète (KiCad 10) est dans [`carte/`](../carte/) pour qui veut la modifier.

> **Projet personnel, partagé tel quel.** WakeBar Clock n'est pas un produit vendu : ce sont les fichiers d’un réveil conçu pour un usage familial, publiés pour que d'autres puissent le fabriquer. Il n'y a ni garantie, ni support assuré. Les questions et les améliorations sont les bienvenues dans les [issues](https://github.com/airwaner/WakeBar-Clock/issues), sans promesse de réponse.

## 2. La pile de l'horloge

Insérer une pile bouton **CR1220** dans son support, au dos de la carte. Elle garde l'heure pendant une coupure de courant. Sans pile, le réveil fonctionne, mais après une coupure il attend le Wi-Fi (ou un réglage manuel) pour retrouver l'heure.

## 3. Imprimer le boîtier

Ouvrir [`boitier/WakeBarClock_Reveil-Complet_RtP.3mf`](../boitier/) dans **Bambu Studio** : les pièces sont déjà disposées sur le plateau, avec leurs réglages d'impression. Le modèle monté (`WakeBarClock_Complet.3mf`) montre comment les pièces s'assemblent ; la source Fusion 360 (`WakeBarClock_Complet.f3d`) permet de l'adapter.

![Montage : la carte glisse dans le boîtier, puis le capot droit se clipse](img/montage-boitier.gif)

La carte **se glisse** dans le boîtier, sans vis : le guidage se resserre tout au long de l'insertion, jusqu'à la bloquer complètement. Ce serrage, le même d'un réveil à l'autre, donne aussi à tous la même sensibilité au tapotement ; elle reste réglable dans la page de réglage (onglet **Plus**, « Seuil de tapotement »). Le connecteur USB-C sort à l'arrière.

La carte garde **4 trous M2,5** (perçage 2,7 mm, positions dans [l'implantation](technique/implantation.md)) : inutiles avec ce boîtier, ils sont là pour qui préfère dessiner le sien et visser la carte.

## 4. Installer le logiciel

Le plus simple : **[le flasheur en ligne](https://airwaner.github.io/WakeBar-Clock/flasheur/)**, depuis Chrome ou Edge sur un ordinateur, avec un câble USB-C qui transporte les données. Lors de la première installation, accepter d'effacer l'appareil. Après un effacement, le réveil reprend le nom d'usine `wakebar` : avec plusieurs réveils, le renommer aussitôt (onglet **Plus**), en l'ouvrant par son adresse IP.

Pour compiler soi-même : ouvrir le dossier [`firmware/`](../firmware/) dans VSCode avec l'extension PlatformIO, puis *Upload* (environnement `wakebar`). Détails dans la [doc firmware](technique/firmware.md).

### Première programmation d'une carte neuve

Une carte qui sort de chez JLCPCB a une mémoire **vide** : sans programme à lancer, elle **redémarre toutes les 2 secondes environ**, et l'ordinateur la voit apparaître et disparaître sans cesse (le son de branchement USB se répète). Le flasheur en ligne n'a pas le temps de s'y connecter. Deux solutions, à n'utiliser **qu'une fois** : dès qu'un programme est installé, la carte est reconnue normalement.

1. **Avec PlatformIO** (le plus simple, ci-dessus) : *Upload* se connecte assez vite pour attraper la carte entre deux redémarrages, sans rien toucher sur la carte. Essayé sur une carte neuve : ça fonctionne du premier coup.
2. **Sans PlatformIO, avec le flasheur en ligne** : débrancher la carte, relier les pastilles de test **TP7** et **TP6**, voisines au dos de la carte (pince, trombone ou bout de fil), rebrancher, puis retirer le pont. La carte reste alors en mode programmation, son port ne bouge plus : lancer l'installation. À la fin, débrancher et rebrancher.

Une fois ce premier programme installé, **toutes les mises à jour se font simplement** : depuis le flasheur en ligne par le câble USB-C, ou sans câble depuis la page de réglage (onglet **Plus**).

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
