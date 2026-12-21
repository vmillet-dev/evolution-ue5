# Témoins de la phase 7D (mains et manipulation)

- Bancs (`bench_s10_m*.csv`) : nouvelle référence depuis la 7D-1. Les mutations des extrémités (doigts, griffe, opposition,
  dextérité) tirent dans un flux dérivé de celui de la reproduction, sans l'avancer : les tirages des autres mutations sont
  ceux de la 7B, mais les phénotypes changent, donc les parties aussi.
- Preuve de parité : mutations des extrémités à 0, les 30 graines sont identiques au témoin `../7B` (archive `7D1-parite`).
- Les corps fixes et leurs articulations (`bodies.csv`, `joints.csv`) restent ceux de `../7C` : un ancien corps n'a que des
  pattes à doigts soudés. Pour comparer : `.\Tools\CompareBodies.ps1 Tools\Fixtures\Witness\7C bodies`.
- Comparer un banc : `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7D <archive>`.
