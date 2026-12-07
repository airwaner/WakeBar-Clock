# Carte électronique — WakeBar Clock v1.0

Projet **KiCad 10** : ouvrir `WakeBar-Clock.kicad_pro`. Les symboles, empreintes et modèles 3D propres au projet sont dans la bibliothèque `JLCImport` (dossiers `JLCImport.*`), référencée par le projet lui-même.

| Face avant | Face arrière |
|---|---|
| ![Face avant](../docs/img/T10-face-avant.png) | ![Face arrière](../docs/img/T10-face-arriere.png) |

![Cuivre](../docs/img/T10-cuivre.png)

- **152 × 64 mm**, 4 couches, 1,6 mm, assemblage **double face** (LED, capteur de lumière en face avant ; ESP32-C3, USB-C, RTC, accéléromètre, régulateur en face arrière).
- **77 LED RGB adressables** en deux chaînes : 4 chiffres de 7 segments, deux-points, 7 lettres de jour (5050), frise de 40 LED (2020).
- ESP32-C3 (Wi-Fi), RTC RX8900CE sauvegardé par pile CR1220, accéléromètre LIS2DH12 (tapotements), capteur de lumière VEML7700, alimentation et programmation par USB-C, mesure de VBUS pour limiter le courant.

| Fichier | Contenu |
|---|---|
| `WakeBar-Clock.kicad_sch` et `power`, `mcu`, `chain_a`, `chain_b` | schéma hiérarchique |
| `WakeBar-Clock.kicad_pcb` | circuit routé |
| `WakeBar-Clock.step` | modèle 3D de la carte assemblée (pour la CAO du boîtier) |
| `production/` | fichiers pour JLCPCB : Gerber (`WakeBar-Clock_gerber.zip`), nomenclature (`bom.csv`), positions (`positions.csv`), netlist IPC |
| `scripts/` | scripts Python qui ont généré le schéma, placé et routé la carte (voir leur README) |

Vérifications à la publication : ERC sans erreur ; DRC sans erreur ni piste non connectée (3 avertissements de sérigraphie coupée par le bord de carte, sans conséquence). Cinq prototypes fabriqués et en service.

Documentation : [nomenclature](../docs/technique/nomenclature.md) · [schéma](../docs/technique/schema.md) · [implantation](../docs/technique/implantation.md). Commande et assemblage : [guide de montage](../docs/guide-montage.md).

Licence : CERN-OHL-S v2 (`LICENCE`).
