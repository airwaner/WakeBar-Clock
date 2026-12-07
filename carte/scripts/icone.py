"""Génère src/icone.h : icône 192 x 192 de la page de réglage (écran d'accueil du téléphone).

Dessin : « 07:00 » en 7 segments ambre et une frise rouge / jaune / vert avec son point blanc,
sur fond sombre. PNG écrit à la main (zlib), sans dépendance.
Lancer depuis la racine : python scripts/icone.py
"""
import struct, zlib

N = 192
FOND = (20, 22, 26)
img = [[FOND] * N for _ in range(N)]

def rect(x0, y0, x1, y1, c):
    for y in range(max(0, y0), min(N, y1)):
        for x in range(max(0, x0), min(N, x1)):
            img[y][x] = c

AMBRE = (255, 179, 71)
SEG = {"0": "abcdef", "7": "abc"}
def chiffre(x, y, ch, w=30, h=56, e=7):
    s = SEG[ch]
    m = y + h // 2
    if "a" in s: rect(x + e, y, x + w - e, y + e, AMBRE)
    if "b" in s: rect(x + w - e, y + e, x + w, m, AMBRE)
    if "c" in s: rect(x + w - e, m, x + w, y + h - e, AMBRE)
    if "d" in s: rect(x + e, y + h - e, x + w - e, y + h, AMBRE)
    if "e" in s: rect(x, m, x + e, y + h - e, AMBRE)
    if "f" in s: rect(x, y + e, x + e, m, AMBRE)
    if "g" in s: rect(x + e, m - e // 2, x + w - e, m + e - e // 2, AMBRE)

Y = 46
for x, ch in ((14, "0"), (52, "7"), (110, "0"), (148, "0")):
    chiffre(x, Y, ch)
rect(92, Y + 14, 100, Y + 22, AMBRE)
rect(92, Y + 34, 100, Y + 42, AMBRE)

def terne(c, k=0.45):
    return tuple(int(FOND[i] + (c[i] - FOND[i]) * k) for i in range(3))
ROUGE, JAUNE, VERT = (229, 70, 60), (255, 200, 40), (70, 210, 110)
fy0, fy1 = 128, 144
rect(14, fy0, 112, fy1, terne(ROUGE))
rect(112, fy0, 146, fy1, terne(JAUNE))
rect(146, fy0, 178, fy1, terne(VERT))
rect(96, fy0 - 3, 108, fy1 + 3, (255, 255, 255))

brut = b"".join(b"\x00" + bytes(v for p in ligne for v in p) for ligne in img)
def bloc(t, d):
    return struct.pack(">I", len(d)) + t + d + struct.pack(">I", zlib.crc32(t + d) & 0xFFFFFFFF)
png = (b"\x89PNG\r\n\x1a\n" + bloc(b"IHDR", struct.pack(">IIBBBBB", N, N, 8, 2, 0, 0, 0))
       + bloc(b"IDAT", zlib.compress(brut, 9)) + bloc(b"IEND", b""))

lignes = ["// Généré par scripts/icone.py — ne pas modifier à la main.",
          "// Icône 192 x 192 de la page de réglage (écran d'accueil du téléphone).",
          "#pragma once", "#include <stdint.h>", "#include <stddef.h>",
          "#ifndef PROGMEM", "#define PROGMEM", "#endif",
          "static const uint8_t ICONE_PNG[] PROGMEM = {"]
for i in range(0, len(png), 16):
    lignes.append("    " + ",".join("0x%02x" % b for b in png[i:i + 16]) + ",")
lignes += ["};", "static const size_t TAILLE_ICONE_PNG = sizeof(ICONE_PNG);", ""]
open("src/icone.h", "w", encoding="utf-8", newline="\n").write("\n".join(lignes))
print(len(png), "octets")
