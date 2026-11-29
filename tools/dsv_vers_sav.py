#!/usr/bin/env python3
"""Convertit des sauvegardes DeSmuME (.dsv) en sauvegardes brutes (.sav)
utilisables par melonDS et la plupart des autres émulateurs DS.

Utilisation :
  python dsv_vers_sav.py MonJeu.dsv            -> crée MonJeu.sav
  python dsv_vers_sav.py *.dsv                 -> convertit tout
Les fichiers .dsv d'origine ne sont jamais modifiés.
"""
import sys
from pathlib import Path

# Le .dsv de DeSmuME = sauvegarde brute + un pied de page commençant par ce texte
MARQUEUR = b"|<--Snip above here to create a raw sav by excluding this DeSmuME savedata footer:"


def convertir(chemin: Path) -> None:
    donnees = chemin.read_bytes()
    pos = donnees.find(MARQUEUR)
    if pos < 0:
        print(f"[ignoré] {chemin.name} : pas de pied de page DeSmuME (déjà un .sav ?)")
        return
    sortie = chemin.with_suffix(".sav")
    if sortie.exists():
        print(f"[ignoré] {sortie.name} existe déjà, rien n'est écrasé")
        return
    sortie.write_bytes(donnees[:pos])
    print(f"[ok] {chemin.name} -> {sortie.name} ({pos} octets)")


if __name__ == "__main__":
    if len(sys.argv) < 2:
        print(__doc__)
        sys.exit(1)
    for arg in sys.argv[1:]:
        convertir(Path(arg))
