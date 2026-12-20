# WakeBar Clock

**Réveil-veilleuse pour enfants, libre et open source.** *([English version](README.en.md))*

> 🌐 **[Le site du projet](https://airwaner.github.io/WakeBar-Clock/)** : présentation, simulateur, installation du logiciel · 📄 **[Notice à imprimer (PDF)](docs/notice/WakeBar-Clock_notice.pdf)** · 🛠️ [Monter le sien](docs/guide-montage.md)

[![Offrir un café sur Ko-fi](https://img.shields.io/badge/Ko--fi-Offrir%20un%20caf%C3%A9-FF5E5B?logo=ko-fi&logoColor=white)](https://ko-fi.com/airwaner)

![WakeBar Clock dans une chambre d'enfant, la nuit : barre rouge, l'enfant dort](docs/img/photo-nuit.jpg)

### « Maman, je peux me lever ? » — la barre répond.

L'enfant ne lit pas encore l'heure ? Une **barre lumineuse** lui montre où en est sa nuit. Plus besoin de négocier à 5 h du matin : il regarde la couleur, et il sait.

| 🔴 La nuit : on dort | 🟡 On peut se réveiller | 🟢 On peut se lever |
|---|---|---|
| ![La nuit, barre rouge](docs/img/photo-nuit.jpg) | ![Peut se réveiller, jaune](docs/img/photo-reveil.jpg) | ![Peut se lever, tout vert](docs/img/photo-lever.jpg) |
| Chiffres et barre rouges, tout doux. | On joue calmement dans son lit. | Tout passe au vert : bonjour ! |

<sub>Mises en situation : illustrations générées par IA, enfants fictifs, par choix : aucun enfant ni aucune maison réels ne sont montrés. Le comportement exact du réveil est montré plus bas par le simulateur, qui fait tourner son vrai logiciel.</sub>

Un **point blanc** avance le long de la barre : une moitié de barre, c'est une moitié de nuit. Le jour, la barre reste verte et avance jusqu'au coucher, avec la **sieste** dans sa couleur si vous en prévoyez une.

**Pourquoi il plaît :**

- ✅ **Compris dès 2 ou 3 ans** : trois couleurs et une barre qui avance, rien à lire.
- ✅ **Doux la nuit** : la luminosité suit la chambre ; dans le noir, une lueur à peine visible.
- ✅ **Rien à installer** : réglages depuis le téléphone, sans application, sans compte, sans cloud.
- ✅ **Libre et ouvert** : carte, boîtier et logiciel publiés ; on le fabrique, on le répare, on le modifie.

### Ce que voit l'enfant, en vrai

| La nuit : rouge, on dort | « Peut se réveiller » : jaune |
|---|---|
| ![Nuit](docs/img/facade-nuit.png) | ![Jaune](docs/img/facade-jaune.png) |
| **« Peut se lever » : tout passe au vert** | **Le jour : la barre verte avance jusqu'au coucher** |
| ![Vert](docs/img/facade-vert.png) | ![Journée](docs/img/facade-journee.png) |
| **Pendant la sieste : sa propre couleur** | **Dans le noir : très doux** |
| ![Sieste](docs/img/facade-sieste.png) | ![Dans le noir](docs/img/facade-noir.png) |

*Images du simulateur, qui fait tourner le vrai logiciel du réveil (rendu derrière le diffuseur approximatif).*

Le réveil affiche aussi l'heure (quatre chiffres) et le jour de la semaine (L M M J V S D). La luminosité s'adapte seule à la pièce : franche le jour, très douce dans le noir. Un **double tapotement** sur le réveil éclaire l'affichage quelques secondes.

## Essayer sans rien acheter

**[Le simulateur en ligne](https://airwaner.github.io/WakeBar-Clock/simulateur/)** fait tourner le vrai logiciel du réveil dans votre navigateur : la façade, l'heure que l'on fait défiler, et la vraie page de réglage.

## Pour les parents

- **Tout se règle depuis le téléphone**, sur le Wi-Fi de la maison : pas d'application, pas de compte, pas de cloud. La page de réglage est servie par le réveil lui-même.
- **Deux jeux d'horaires** (jours d'école et jours sans école) : coucher, « peut se réveiller », « peut se lever ». Vous choisissez les jours d'école ; les **vacances scolaires** (zone A, B ou C) peuvent être suivies automatiquement.
- **Grasse matinée** : un triple tapotement (ou un bouton de la page) décale le réveil d'une heure, pour une nuit.
- **Tutoriel** : la page guide le parent pour expliquer le réveil à l'enfant, étape par étape, en le lui montrant en vrai.
- **Personnalisation** : couleurs des chiffres, de la lettre du jour, du curseur, de la sieste, luminosités, ce qui reste allumé dans le noir. Par défaut, rien n'est à régler.
- **Mot de passe** facultatif pour protéger les réglages ; l'enfant ne peut rien dérégler en tapotant.
- **Home Assistant** (option) : la luminosité de la chambre, l'ambiance (sombre / éclairée) et la phase arrivent toutes seules dans Home Assistant, par MQTT. Pratique pour savoir si la lumière est restée allumée. Et dans l'autre sens : grasse matinée, « demain pas d'école » ou sieste du jour, depuis Home Assistant ou ses automatisations.

<p align="center"><img src="docs/img/page-rythme.png" width="300" alt="Page de réglage : horaires"> &nbsp; <img src="docs/img/page-affichage.png" width="300" alt="Page de réglage : affichage"></p>

Guides : [monter et installer](docs/guide-montage.md) · [régler](docs/guide-reglages.md) · [notice à imprimer (PDF)](docs/notice/WakeBar-Clock_notice.pdf).

## Fabriquer le sien

![Montage : la carte glisse dans le boîtier, le capot droit se clipse, sans vis](docs/img/montage-boitier.gif)

| Dossier | Contenu |
|---|---|
| [`carte/`](carte/) | Carte électronique (KiCad 10) et fichiers de fabrication prêts pour JLCPCB : Gerber, nomenclature, positions. |
| [`boitier/`](boitier/) | Boîtier : fichier prêt à imprimer (Bambu Studio), modèle monté, source Fusion 360. |
| [`firmware/`](firmware/) | Logiciel de la carte (PlatformIO, ESP32-C3, Arduino). |
| [`simulateur/`](simulateur/) | Simulateur : le cœur du firmware sur PC ou dans le navigateur. |
| [`docs/`](docs/) | Guides et documentation technique. |
| [`site/`](site/) | Site du projet (simulateur et flasheur en ligne). |

**Installer le logiciel** : [le flasheur en ligne](https://airwaner.github.io/WakeBar-Clock/flasheur/) programme la carte par un câble USB-C, depuis Chrome ou Edge, sans rien installer. La [console série en ligne](https://airwaner.github.io/WakeBar-Clock/console/) sert au diagnostic, par le même câble.

| Face avant | Face arrière |
|---|---|
| ![Carte, face avant](docs/img/T10-face-avant.png) | ![Carte, face arrière](docs/img/T10-face-arriere.png) |

La carte (152 × 64 mm, 4 couches) porte 77 LED RGB adressables, un ESP32-C3, une horloge temps réel sauvegardée par pile, un capteur de lumière et un accéléromètre (pour les tapotements). Elle s'alimente et se programme par USB-C ; elle limite elle-même son courant pour tenir sur un petit chargeur.

Documentation technique : [nomenclature](docs/technique/nomenclature.md) · [schéma](docs/technique/schema.md) · [implantation](docs/technique/implantation.md) · [firmware](docs/technique/firmware.md) · [historique des versions](CHANGELOG.md).

## Dire merci

WakeBar Clock est gratuit et le restera. S'il vous a sauvé quelques grasses matinées, vous pouvez [offrir un café à son auteur sur Ko-fi](https://ko-fi.com/airwaner) ☕

## Licences

- Logiciel (firmware, simulateur, site, scripts) : **GPL v3** ([`LICENSE`](LICENSE)).
- Matériel (carte et boîtier) : **CERN-OHL-S v2** ([`carte/LICENCE`](carte/LICENCE)).

Ce projet est fourni tel quel, sans garantie. C'est un objet pour une chambre d'enfant : vérifiez votre montage, utilisez un chargeur USB de qualité, et ne laissez pas un jeune enfant manipuler la carte nue.
