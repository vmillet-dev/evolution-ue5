# Phase 7 — Suivi entre les sessions

Relais d'une session à la suivante : une session neuve par lot, dans l'ordre. Ce fichier reste court ; le détail des vérifications va dans le [journal](JOURNAL.md), le contenu des lots dans [l'instruction technique](PHASE_7_INSTRUCTIONS_TECHNIQUES.md).

## Prochain lot

**7B-1 — B1 et B2 : hérédité, développement, appuis.** La 7A est faite (20/12/2026). Les optimisations sont
reportées à plus tard (décision du propriétaire) : la 7B peut commencer.

## À lire au début d'une session

1. Ce fichier.
2. Dans l'instruction technique : la section du lot, « Contrats communs », « Les douze arbitrages » et « Vérification et clôture ».
   Pour les outils de la 7A (témoins, chartes, validateur, galerie, banc des voies) : [PHASE_7_OUTILS.md](PHASE_7_OUTILS.md).
3. Dans la [roadmap](../ROADMAP.md) : « Arbitrages » et la phase 7 seulement.

## À faire à la fin d'une session

Compiler, vérifier, commiter, ajouter une ligne au journal, cocher dans la roadmap ce qui est vérifié, puis mettre à jour « Prochain lot », le tableau et « Notes pour la suite ».

## Lots

Le découpage de 7D à 7H est indicatif : l'ajuster après la 7A.

| Fait | Session | Contenu |
|---|---|---|
| [x] | 7A-1 | A1 témoins, A2 chartes et validateur |
| [x] | 7A-2 | A3 budgets, galerie, classification des formes |
| [x] | 7A-3 | A4 banc des voies de référence |
| [ ] | 7B-1 | B1 et B2 : hérédité, développement, appuis |
| [ ] | 7B-2 | B3 : mutation et viabilité |
| [ ] | 7B-3 | B4 et B5 : recherche, spéciation, sauvegarde |
| [ ] | 7C-1 | C1 et C2 : pose pilotée par les appuis |
| [ ] | 7C-2 | C3 : podium et métriques |
| [ ] | 7D-1 | D1 et D2 : membres et préhension |
| [ ] | 7D-2 | D3 et D4 : actions et premières historiques |
| [ ] | 7E-1 | E1 et E2 : champs, cadence, sauvegarde |
| [ ] | 7E-2 | E3 et E4 : effets, thermorégulation, cartes |
| [ ] | 7F-1 | F1 et F2 : organes et lecture des percepts |
| [ ] | 7F-2 | F3 : plus de connaissance directe |
| [ ] | 7G-1 | G1 et G2 : décisions et « voir comme lui » |
| [ ] | 7G-2 | G3 : livre et archives individuelles |
| [ ] | 7H | H1 et H2 : musée commun |

## Notes pour la suite

- Fait : sauvegarde témoin `EvoV12.sav` (chargée par `saves.txt`). Après tout changement : `.\Tools\Witness.ps1 -Name <nom>
  -Scripts bench_witness,witness_bodies`, puis `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7A <nom>` et
  `git diff --no-index` des CSV de corps. Une différence voulue (7B) donne une nouvelle référence, consignée.
- La 7B de la roadmap parle d'une « sauvegarde v5 » ; les arbitrages de l'instruction technique prévoient la **v13** après la v12. Suivre la v13.
- **144 images/s : optimisations reportées à plus tard** (décision du propriétaire, 20/12/2026). Mesuré (`frames.txt`) :
  le rendu seul dépasse déjà 6,94 ms au sol (93 images/s en pause, ~800 animaux) et frôle la limite d'orbite (143) ; la
  simulation coûte 0,6–0,7 ms par pas à 2 000 individus, et ×100 en demande 1 000 par seconde. `FrameBudgetMs` reste à
  9 ms. D'ici le chantier d'optimisation (rendu : LOD des créatures, ombres, couvert au sol ; pas de simulation), chaque
  tranche relance `evo.StepCost` et `frames.txt` et consigne au journal tout écart par rapport à ces chiffres.
- **Banc des voies.** Le bruit à 10 graines × 3 répétitions est large (A = B à tirages séparés : −30 % à +58 % en
  prairie ; sur les graines réservées 3000, un faux désavantage de −11 %) : un effet de ~10 % n'est pas tranché de façon
  fiable. Pour une preuve de marche : plus de graines ou de fondateurs, et toujours confirmer sur 3000. Les milieux avec 8 chasseurs s'effondrent (W ≈ 0,2), d'où
  des intervalles immenses : en 7B, moins de chasseurs ou plus de fondateurs. Un milieu où tous les A meurent est
  « indéterminé » : changer le milieu, pas la règle (fait pour la fourrure : −3 °C puis −8 °C, enfin 0 °C).
- **Ce que la 7B doit changer** (constats des voies) : perdre la dernière paire de pattes est avantagé même au témoin,
  et retrouver une paire est défavorable en forêt dense (s = −0,36) : le bourgeon et la patte auxiliaire doivent apporter
  un gain local mesurable.
