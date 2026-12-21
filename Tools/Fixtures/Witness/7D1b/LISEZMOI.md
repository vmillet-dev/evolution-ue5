# Témoins après les restes de la 7D-1 (équilibre, ailes et nageoires)

- Bancs (`bench_s10_m*.csv`) : nouvelle référence depuis le 21/12/2026. L'équilibre d'un bipède à graphe suit son centre de
  masse, et les membranes et palmures mutent dans un flux à part, dérivé de celui de la reproduction sans l'avancer : les
  tirages des autres mutations et des extrémités sont ceux de la 7D-1, mais les phénotypes changent, donc les parties aussi.
  Population moyenne 62,1 / 80,8 / 431,0 à 10, 12 et 30 minutes (7D : 44,9 / 42,0 / 410,6), 30 rejeux identiques.
- Les corps fixes et leurs articulations (`bodies.csv`, `joints.csv`) sont ceux de `../7C` pour toutes les colonnes de
  `../7C` ; s'y ajoutent les colonnes des mains, de la portance et des palmures (nulles pour un ancien corps).
- Comparer un banc : `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7D1b <archive>`.
