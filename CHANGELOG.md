# Historique des versions du firmware

| Version | Nouveautés |
|---|---|
| **0.10.0** | Commandes depuis Home Assistant : grasse matinée demain, type de journée demain (automatique, école, sans école), sieste aujourd'hui (oui ou non) ; les mêmes « exceptions » dans l'onglet Rythme de la page. Ponctuelles, elles s'effacent seules le lendemain et n'allument rien sur le réveil. Le flasheur propose aussi les versions précédentes. |
| 0.9.0 | Home Assistant par MQTT, en option désactivée par défaut : le réveil s'annonce tout seul (découverte MQTT) avec sa luminosité en lux, l'ambiance (sombre / éclairée), la phase et le signal Wi-Fi. Mise à jour du logiciel visible sur le réveil : « UPdt » et frise magenta qui se remplit, puis « donE » ou « Err ». |
| 0.8.0 | Frise de jour (le jour, la barre verte avance jusqu'au coucher ; bascule animée au coucher), sieste par type de journée dans sa couleur (orange par défaut), point blanc précis ou diffus et sa couleur de jour et de nuit, mot de passe seul (sans identifiant) pour protéger les réglages, point d'accès protégé par un code affiché sur le réveil, remises à zéro par débranchements rapides (3 : mot de passe ; 5 : usine), étape « La journée » du tutoriel. |
| 0.7.x | Frise en deux décomptes linéaires (rouge, puis jaune), point blanc qui respire, clignotements francs ou doux, messages sur les chiffres (`HELLO`, `ConF`), page de réglage en onglets, accueil de première configuration et icône d'écran d'accueil, bascule jour/nuit confirmée en 3 s, diagnostic du RTC, chien de garde, protection des alimentations faibles (garde rapide sur VBUS, limiteur de montée du courant), journal UDP. |
| 0.6.x | Jusqu'à 4 Wi-Fi mémorisés, point d'accès de secours à chaque perte du Wi-Fi, zones de vacances A / B / C, seuils de visibilité de nuit étalonnés. |
| 0.5.x | Chiffres à la couleur de la frise la nuit, réglage de la date et de l'heure depuis la page, association WPS. |
| 0.4.0 | Tutoriel parent / enfant. |
| 0.2 – 0.3 | Options d'affichage indépendantes : couleurs, dégradé, lettre du jour par type de journée, jours d'école, deux-points clignotants. |
| 0.1.0 | Première version validée sur la carte : LED, capteurs, Wi-Fi, NTP, RTC, page web, vacances, mise à jour OTA. |
