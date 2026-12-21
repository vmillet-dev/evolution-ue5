# Témoins de la phase 7C (pose pilotée par les appuis)

- `joints.csv` : les articulations au repos des 139 corps fixes. Par rapport au témoin 7A, seuls les corps sans pattes
  changent : leur ventre repose sur le sol au lieu de s'y enfoncer, donc colonne et tête sont plus hautes. Pattes et autres
  corps sont identiques. `bodies.csv` reste identique à celui de la 7A sur les colonnes communes.
  Pour comparer : `.\Tools\CompareBodies.ps1 Tools\Fixtures\Witness\7C bodies`.
- `gaits.csv` : le podium des allures (`Tools/Scripts/gaits.txt`). Il contient 216 lignes, toutes dans les seuils.
- Les bancs n'ont pas changé depuis la 7B : la référence reste `../7B`.
