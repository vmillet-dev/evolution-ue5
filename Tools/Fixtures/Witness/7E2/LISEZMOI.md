# Témoins après la 7E-2 (effets des champs du monde, régulation thermique héritée)

- Bancs (`bench_s10_m*.csv`) : nouvelle référence depuis le 21/12/2026. Population moyenne 39,3 / 41,8 / 257,6 à 10, 12 et
  30 minutes (7D2 : 62,1 / 80,8 / 431,0), 2 extinctions sur 10 à 30 minutes, 30 rejeux identiques.
- L'écart avec `../7D2` vient surtout de la suite des tirages : le gène `Thermoregulation` ajouté tire sa mutation comme les
  autres. Sur 60 graines de 30 minutes (départs 1000 et 3000), la 7E-1 compte 8 extinctions, la 7E-2 sans aucun effet 12, la
  7E-2 complète 9 ; moyennes 411, 391 et 402 (voir le [protocole de comparaison](../../../../Docs/TESTS.md#experiences)). Ne jamais juger la survie sur ces
  10 graines seules.
- Les corps fixes et leurs articulations (`bodies.csv`, `joints.csv`) sont identiques à ceux de `../7D2`.
- Comparer un banc : `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7E2 <archive>`.
