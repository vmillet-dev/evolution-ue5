# Témoins après l'étape 3.4 de l'interface (les espèces comptées aussi en évolution libre)

- Les bancs `bench_s10_m*.csv` sont la référence depuis le 23/12/2026. Les colonnes biologiques concordent avec `../7E2`.
  Hors temps de calcul, seules dix empreintes diffèrent. Le 26/12/2026, la comparaison des CSV par graine a montré
  que les écarts se répartissent entre les parties de 12 minutes (graines 1000, 32676 et 64352) et sept parties de 30 minutes.
- Pourquoi : en évolution libre, le jeu ne recomptait pas les espèces vivantes, et la première fois « trois espèces partagent la
  planète » n'arrivait jamais. Elle arrive maintenant, et un événement compte dans l'empreinte.
- Preuve : le même code avec cette première fois hors d'atteinte redonne les 30 empreintes de `../7E2` (`CompareBench` : 30 identiques).
- Les corps fixes et leurs articulations n'ont pas changé : ils restent dans `../7E2`.
- Comparer un banc : `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\I34 <archive>`.
