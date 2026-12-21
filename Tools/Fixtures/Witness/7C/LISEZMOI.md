# Témoins de la phase 7C (pose pilotée par les appuis)

- `joints.csv` : les articulations au repos des 139 corps fixes. Par rapport au témoin 7A, seuls les corps sans pattes
  changent : leur ventre repose sur le sol au lieu de s'y enfoncer, donc colonne et tête sont plus hautes. Pattes et autres
  corps sont identiques. `bodies.csv` reste identique à celui de la 7A sur les colonnes communes.
  Pour comparer : `.\Tools\CompareBodies.ps1 Tools\Fixtures\Witness\7C bodies`.
- `gaits.csv` : le podium des allures (`Tools/Scripts/gaits.txt`). Il contient 264 lignes, toutes dans les seuils : 216 de
  marche (7C-1) et 48 de passages entre couches (7C-2 : montée, descente, branche, terrier, envol, atterrissage, plongée,
  remontée, entrée et sortie de l'eau). La colonne `worst_stages` donne l'étape du trajet de la pire image.
- La 7C-2 ne change ni les articulations témoins ni les bancs (vérifié : `CompareBodies` identique, `CompareBench` 30 graines
  identiques).
- Les bancs n'ont pas changé depuis la 7B : la référence reste `../7B`.
