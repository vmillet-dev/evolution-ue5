# Témoins de la phase 7A (révision `7f36eec`, avant tout changement)

- `bench_s10_*.csv` : les trois bancs de référence, 30 parties et 30 rejeux (`Tools/Scripts/bench_witness.txt`).
  Comparer une révision : `.\Tools\Witness.ps1 -Name <nom> -Scripts bench_witness`, puis
  `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7A <nom>`. Les colonnes `step_ms` sont des coûts, pas de la biologie.
- `bodies.csv`, `joints.csv` : 139 corps fixes (génome par défaut, fondateurs réels, chaque niveau de chaque structure,
  limites des quatre longueurs pour 0 à 4 paires), plan du corps, physiologie, capacités, articulations au repos
  (`Tools/Scripts/witness_bodies.txt`). Comparer avec `git diff --no-index`.
- `conditions.json` : machine, moteur, résolution et version git de chaque Data Asset. Un éditeur était ouvert pendant les
  mesures de coût.

La sauvegarde témoin de la version 12 est `Tools/Fixtures/Saves/EvoV12.sav`.
