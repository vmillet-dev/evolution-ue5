# Témoins après l'étape 3.4 de l'interface (les espèces comptées aussi en évolution libre)

- Bancs (`bench_s10_m*.csv`) : nouvelle référence depuis le 23/12/2026. Toutes les colonnes de vie sont celles de `../7E2` ; seule
  l'empreinte des 10 parties de 30 minutes change.
- Pourquoi : en évolution libre, le jeu ne recomptait pas les espèces vivantes, et la première fois « trois espèces partagent la
  planète » n'arrivait jamais. Elle arrive maintenant, et un événement compte dans l'empreinte.
- Preuve : le même code avec cette première fois hors d'atteinte redonne les 30 empreintes de `../7E2` (`CompareBench` : 30 identiques).
- Les corps fixes et leurs articulations n'ont pas changé : ils restent dans `../7E2`.
- Comparer un banc : `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\I34 <archive>`.
