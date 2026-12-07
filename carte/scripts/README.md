# Scripts de conception de la carte

Scripts Python qui ont servi à concevoir la carte : génération des feuilles du schéma (`gen_*.py`, `kisch.py`), placement (`place_all.py`, `place_leds.py`), routage (`route.py`, `router.py`), sérigraphie (`silk.py`), gabarits de façade pour le boîtier (`gabarit_*.py`), modèles STEP simplifiés (`step_un_corps*.py`), icône de la page web (`icone.py`), écoute du journal UDP du firmware (`journal_udp.py`).

Ils sont publiés **pour référence** : ils ont été écrits pour l'arborescence de travail d'origine (projet KiCad dans `Carte/Horloge-Frise-Reveil-Enfants/`, documentation dans `docs/`) et s'exécutent avec le Python fourni par KiCad. Pour les relancer, adapter les chemins en tête de chaque script. Le projet KiCad publié dans `carte/` est la référence : il ne dépend pas de ces scripts.
