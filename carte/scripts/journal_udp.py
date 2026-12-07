"""Écoute le journal UDP de diagnostic du WakeBar (firmware v0.7.12 et suivants).

La carte diffuse une ligne d'état toutes les 100 ms sur le port 4210. Ce script affiche
chaque ligne précédée de l'heure du PC et de l'adresse de la carte, et l'ajoute au fichier
donné en argument (facultatif).

    ~/.platformio/penv/Scripts/python.exe -I scripts/journal_udp.py [fichier] [ip_filtre]
"""
import socket
import sys
import time

PORT = 4210
fichier = open(sys.argv[1], 'a', encoding='utf-8') if len(sys.argv) > 1 else None
filtre = sys.argv[2] if len(sys.argv) > 2 else None

s = socket.socket(socket.AF_INET, socket.SOCK_DGRAM)
s.setsockopt(socket.SOL_SOCKET, socket.SO_REUSEADDR, 1)
s.bind(('', PORT))
while True:
    donnees, (ip, _) = s.recvfrom(512)
    if filtre and ip != filtre:
        continue
    ligne = '%s %s %s' % (time.strftime('%H:%M:%S'), ip, donnees.decode(errors='replace').strip())
    print(ligne, flush=True)
    if fichier:
        fichier.write(ligne + '\n')
        fichier.flush()
