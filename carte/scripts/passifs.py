"""passifs.py - références communes à tous les scripts gen_*.py.

UN SEUL endroit pour les numéros LCSC et les empreintes des passifs : les modifier ici,
puis relancer chaque script gen_*.py pour régénérer les feuilles.
"""

# Numéros LCSC des passifs, validés le 2026-11-14 (tous Basic chez JLCPCB ce jour-là).
#   R330  C23138  UNI-ROYAL 0603WAF3300T5E   330 Ω 1 % 0603
#   R4k7  C23162  UNI-ROYAL 0603WAF4701T5E   4,7 kΩ 1 % 0603
#   R5k1  C23186  UNI-ROYAL 0603WAF5101T5E   5,1 kΩ 1 % 0603
#   C100n C14663  YAGEO CC0603KRX7R9BB104    100 nF 50 V X7R 0603
#   C22u  C45783  Samsung CL21A226MAQNNNE    22 µF 25 V X5R 0805
#   C100u C883598 Murata GRM31CR61A107MEA8L    100 µF 10 V X5R 1206 (Extended ; choisi le 2026-11-14)
LCSC = {"R330": "C23138", "R4k7": "C23162", "R5k1": "C23186",
        "C100n": "C14663", "C22u": "C45783", "C100u": "C883598"}

FP_R = "Resistor_SMD:R_0603_1608Metric"
FP_C0603 = "Capacitor_SMD:C_0603_1608Metric"
FP_C0805 = "Capacitor_SMD:C_0805_2012Metric"
FP_C1206 = "Capacitor_SMD:C_1206_3216Metric"
FP_TP = "TestPoint:TestPoint_Pad_D1.5mm"

PROJECT = "Horloge-Frise-Reveil-Enfants"
ROOT_UUID = "0a0c1100-a87f-4b53-8869-602a48de21ac"   # uuid de la feuille racine

# uuid du symbole de sous-feuille dans la racine, et uuid du fichier de la sous-feuille
SHEETS = {
    "power": ("16f5051f-85f7-4815-b233-2e7f67e61155", "7d3b6c1e-2f4a-4b8e-9c55-0a1e5f20b001", "2"),
    "mcu": ("2a6f0d4c-91b7-4e33-8a5d-6c1f7e9b0002", "7d3b6c1e-2f4a-4b8e-9c55-0a1e5f20b002", "3"),
    "chain_a": ("2a6f0d4c-91b7-4e33-8a5d-6c1f7e9b0003", "7d3b6c1e-2f4a-4b8e-9c55-0a1e5f20b003", "4"),
    "chain_b": ("2a6f0d4c-91b7-4e33-8a5d-6c1f7e9b0004", "7d3b6c1e-2f4a-4b8e-9c55-0a1e5f20b004", "5"),
}
