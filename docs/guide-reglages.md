# Régler le WakeBar Clock

La page de réglage s'ouvre depuis un téléphone (ou un ordinateur) relié au Wi-Fi de la maison, à l'adresse **`http://wakebar.local`** (ou l'adresse IP du réveil). Pas d'application, pas de compte : la page est servie par le réveil lui-même. Pour la mise en service, voir le [guide de montage](guide-montage.md).

Une **[notice à imprimer](notice/WakeBar-Clock_notice.pdf)** (PDF A4, 8 pages, imprimable en livret) reprend l'essentiel pour les parents.

Pour découvrir la page sans réveil : le **[simulateur en ligne](https://airwaner.github.io/WakeBar-Clock/simulateur/)** montre exactement la même.

**Sans aucun réglage, le réveil fonctionne** avec les valeurs ci-dessous. Chaque personnalisation est une option indépendante : en cocher une ne change rien aux autres.

## Ce que voit l'enfant

| Moment | La barre (frise) | Les chiffres |
|---|---|---|
| Du coucher à « peut se réveiller » | rouge, le point blanc avance de gauche à droite ; au bout, un peu de jaune et de vert annoncent le matin | rouges |
| De « peut se réveiller » à « peut se lever » | le rouge sort par la gauche, la barre devient jaune ; le point la traverse | jaunes |
| À « peut se lever » | toute la barre passe au vert pendant 60 min | verts |
| La journée, jusqu'au coucher | verte, le point avance ; au bout, le rouge du soir. La sieste, si elle est prévue, apparaît en orange à sa place | couleur de jour (orange pendant la sieste) |
| Au coucher | le vert sort par la gauche, la barre de nuit entre par la droite | |

| Nuit | Jaune | Vert | Journée et sieste |
|---|---|---|---|
| ![Nuit](img/facade-nuit.png) | ![Jaune](img/facade-jaune.png) | ![Vert](img/facade-vert.png) | ![Sieste](img/facade-sieste.png) |

Dans le noir, tout est très doux ; dans une pièce éclairée, l'affichage est franc. Un **double tapotement** éclaire l'affichage 10 secondes.

## Onglet Rythme

<img src="img/page-rythme.png" width="260" align="right" alt="Onglet Rythme">


- **Horaires** : deux colonnes, **jours d'école** et **sans école**, avec pour chacune le coucher, « peut se réveiller » et « peut se lever ». Par défaut : 20:00 · 06:45 · 07:15 les jours d'école, 20:30 · 07:30 · 08:00 sinon.
- **Jours d'école** : cochez-les (par défaut lundi, mardi, jeudi, vendredi). Une nuit suit les horaires de **son matin** : la nuit du vendredi au samedi suit « sans école », coucher du vendredi compris.
- **Vacances** : cochez pour que les vacances scolaires suivent les horaires « sans école », et choisissez la **zone** (A, B ou C). Le calendrier officiel est lu sur Internet une fois par jour.
- **Sieste** : cochez les types de journée où elle a lieu (école, sans école, vacances), son heure et sa durée (par défaut 13:30, 90 min). Elle s'affiche en orange sur la barre de jour ; les chiffres prennent la même couleur pendant la sieste.
- **Grasse matinée : +1 h** : décale « peut se réveiller » et « peut se lever » d'une heure, pour une seule nuit. Même effet qu'un **triple tapotement** sur le réveil (accepté de 3 h avant le coucher jusqu'au réveil ; un second triple tapotement annule). Le réveil confirme en affichant en vert la nouvelle heure de lever.
- **Exceptions** : pour un pont, une journée sans classe ou un enfant malade. **Prochain matin** impose « jour d'école » ou « sans école » à la nuit qui vient (coucher de ce soir compris) ; **Sieste aujourd'hui** impose ou supprime la sieste du jour. Ces exceptions s'effacent d'elles-mêmes le lendemain et n'allument rien sur le réveil.

<br clear="right">

## Onglet Affichage

<img src="img/page-affichage.png" width="260" align="right" alt="Onglet Affichage">


- **Luminosités** : jour, nuit, et après un double tapotement. Pendant le réglage, le réveil montre le résultat en direct.
- **Dans le noir** : ce qui reste allumé (l'heure et le jour, la frise). Tout décocher donne le noir complet, sauf après un tapotement.
- **Le jour : la frise, jusqu'au coucher** : la barre de jour (activée par défaut). Décochée, la barre s'éteint après le vert du matin et revient au coucher ; la sieste, si elle est prévue, l'allume le temps de la sieste.
- **Deux-points** : fixes, ou clignotants dans une pièce éclairée, dans le noir, ou toujours ; clignotement doux ou franc.
- **Point blanc de la frise** : fixe, ou qui « respire » à la seconde (en douceur ou franchement) ; **diffus** (glisse d'une LED à l'autre, par défaut) ou **précis** (une seule LED).

<br clear="right">

## Onglet Couleurs

Toutes facultatives (non cochées : couleurs d'origine).

- Couleur des **heures**, des **minutes**, des **deux-points**, ou un **dégradé** sur les chiffres (6 formes). Elles s'appliquent hors nuit : la nuit, les chiffres prennent la couleur de la barre.
- **Lettre du jour** : une couleur par type de journée (école, sans école, vacances), de jour et de nuit. L'enfant apprend ainsi à reconnaître un jour d'école.
- **Point blanc de la frise**, de jour et de nuit.
- **Sieste** : la couleur de la sieste sur la barre et les chiffres (orange par défaut).

## Onglet Enfant

- **Tutoriel** : le téléphone devient une télécommande pour le parent, qui explique le réveil à l'enfant en le lui montrant **en vrai** : les jours, la nuit, le coucher, que faire si on se réveille la nuit (double tapotement), le jaune, le vert, la journée. Une phrase est proposée à chaque étape ; le prénom de l'enfant peut y être inséré. Rien n'est modifié pendant le tutoriel.
- **Démonstration** : la prochaine nuit en accéléré (2 min ou 45 s), ou la journée de demain en 1 min.
- **Réveiller l'affichage** : comme un double tapotement.

## Onglet Wi-Fi

Réseaux mémorisés (jusqu'à 4), ajout d'un réseau, association par **WPS**, et **réglage de la date et de l'heure** à la main (« Prendre l'heure de ce téléphone ») si le réveil n'a pas Internet.

## Onglet Plus

- Rapports de luminosité de la frise et des lettres par rapport aux chiffres.
- **Durée du vert** après « peut se lever » (60 min par défaut).
- **Seuil jour / nuit** en lux et son hystérésis ; la lecture actuelle du capteur est affichée à côté.
- **Seuil de tapotement** (plus bas = plus sensible), à régler une fois le réveil dans son boîtier.
- **Fuseau horaire** (vide = Europe/Paris) et **nom sur le réseau** (adresse `http://nom.local`, utile avec plusieurs réveils).
- **Mot de passe des réglages** : un mot de passe seul, sans identifiant, facultatif. Il protège toutes les modifications ; la consultation reste libre. Le téléphone le retient.
- Redémarrer, réglages d'usine, **mise à jour du logiciel** (fichier `.bin`), état technique. Pendant une mise à jour, le réveil affiche « UPdt » et une frise magenta et violette qui se remplit, traversée d'un point blanc ; puis « donE » (frise verte) avant de redémarrer, ou « Err » (frise rouge) en cas d'échec.
- **Home Assistant (MQTT)**, désactivé par défaut : voir ci-dessous.

## Home Assistant

Le réveil peut envoyer ce que voit son capteur à [Home Assistant](https://www.home-assistant.io/), pour savoir depuis la maison si la lumière est restée allumée dans la chambre. Il faut un serveur MQTT (le module Mosquitto de Home Assistant convient) avec l'intégration MQTT.

1. Onglet **Plus**, section **Home Assistant (MQTT)** : cocher « Envoyer à Home Assistant », indiquer l'adresse IP du serveur (de préférence réservée dans la box ; un nom en `.local` ne convient pas), le port (1883) et, si le serveur en demande, l'identifiant et le mot de passe. L'état de la connexion s'affiche à côté du titre.
2. Le réveil apparaît tout seul dans Home Assistant (Paramètres, Appareils, MQTT), sous son **nom sur le réseau**, avec quatre capteurs :

| Capteur | Valeurs |
|---|---|
| Luminosité | en lux |
| Ambiance | `sombre` ou `éclairée`, avec le seuil et l'hystérésis réglés dans l'onglet Plus |
| Phase | Dodo, Peut se réveiller, Peut se lever, Journée, Sieste |
| Signal Wi-Fi | en dBm (diagnostic) |

Et trois commandes (v0.10.0), les mêmes que les exceptions de l'onglet Rythme, sans rien allumer sur le réveil :

| Commande | Effet |
|---|---|
| Grasse matinée demain (interrupteur) | lever une heure plus tard le prochain matin |
| Type de journée demain (liste) | Automatique, École ou Sans école pour la nuit qui vient |
| Sieste aujourd'hui (interrupteur) | impose ou supprime la sieste du jour |

Elles se prêtent aux automatisations (jour férié, agenda familial…). Le mot de passe de la page ne s'applique pas ici : protégez le serveur MQTT par un identifiant.

Les valeurs arrivent tout de suite quand l'ambiance ou la phase change, et au moins une fois par minute. Si le réveil est débranché, ses capteurs passent en « indisponible ». Le réveil n'a pas besoin de Home Assistant : sans serveur, il fonctionne exactement de la même façon.

## Mot de passe ou code oublié

Débrancher et rebrancher le réveil pendant `HELLO`, plusieurs fois de suite (chaque branchement de moins de 15 s) :

- **3 fois** : le mot de passe de la page est effacé et un nouveau code de point d'accès est tiré ; le reste est gardé. Le réveil affiche `PASS`.
- **5 fois** : retour usine complet, Wi-Fi compris. Le réveil affiche `rSEt`.
