# Phase 7 — Suivi entre les sessions

Relais d'une session à la suivante : une session neuve par lot, dans l'ordre. Ce fichier reste court ; le détail des vérifications va dans le [journal](JOURNAL.md), le contenu des lots dans [l'instruction technique](PHASE_7_INSTRUCTIONS_TECHNIQUES.md).

## Prochain lot

**D'abord la 7I-1, rythme de vie**, dès que le propriétaire a validé [VIES_ET_APPRENTISSAGE.md](VIES_ET_APPRENTISSAGE.md) (huit décisions,
section 1) : donner une horloge à chaque paramètre de temps, sans rien changer (`LifePace` 1, banc identique). Lire ses sections 4 à 7
et 10. Sans validation, passer à la 7F-1 ci-dessous.

**7F-1 — F1 et F2 : organes et lecture des percepts.** La 7E est faite (22/12/2026) : champs, effets, régulation thermique,
flèches du vent, signature de la régulation sur le corps et leviers du monde (outils, nœuds planétaires, modèle de planète,
sauvegarde v18). Lire les sections F1 et F2 de l'instruction technique et [PHASE_7_MONDE.md](PHASE_7_MONDE.md) (les champs que
les sens liront : lumière par couche, bruit émis et ambiant, odeurs et pistes, chaleur des corps). À faire : un profil par sens
(organe, taille, portée, seuil, sensibilité, précision, coût, signe visible) qui partage la ressource neurale avec la
dextérité ; une lecture bornée par décision (`GatherRings`, signal utile contre masque, `FEvoPercept`), sans parcourir tous
les animaux. Avant de commencer, trancher la question laissée par la voie thermique (notes ci-dessous).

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
| [x] | 7B-1 | B1 et B2 : hérédité, développement, appuis |
| [x] | 7B-2 | B3 : mutation et viabilité (et verrous de recherche du graphe) |
| [x] | 7B-3 | B4 et B5 : recherche, spéciation, sauvegarde |
| [x] | 7C-1 | C1 et C2 : pose pilotée par les appuis (et métriques du podium) |
| [x] | 7C-2 | C3 : podium et métriques (et passages entre couches, coût à effectif égal) |
| [x] | 7D-1 | D1 et D2 : membres et préhension |
| [x] | 7D-2 | D3 et D4 : actions et premières historiques |
| [x] | 7E-1 | E1 et E2 : champs, cadence, sauvegarde |
| [x] | 7E-2 | E3 et E4 : effets, thermorégulation, lecture des cartes |
| [x] | 7E-3 | E4 : flèches du vent, signature de la régulation, leviers (voie thermique : voir les notes) |
| [ ] | 7I-1 | Horloges du temps, sans changer une partie ([document](VIES_ET_APPRENTISSAGE.md)) |
| [ ] | 7I-2 | Vies cinq fois plus longues, rééquilibrage |
| [ ] | 7I-3 | Ce que voit le joueur : vitesses, famille suivie, âges, défis |
| [ ] | 7F-1 | F1 et F2 : organes et lecture des percepts |
| [ ] | 7F-2 | F3 : plus de connaissance directe |
| [ ] | 7J-1 à 7J-3 | Apprentissage : la règle, le gène, la lecture |
| [ ] | 7G-1 | G1 et G2 : décisions et « voir comme lui » |
| [ ] | 7G-2 | G3 : livre et archives individuelles |
| [ ] | 7H | H1 et H2 : musée commun |

## Notes pour la suite

- **Après la 7E-3** (22/12/2026) : la référence des bancs reste `Tools/Fixtures/Witness/7E2` (leviers neutres : 30 parties et
  30 rejeux identiques). Sauvegarde v18, témoin `EvoV17.sav`. **Question ouverte avant la 7F** : la voie thermique en survie
  (charte des voies v6, `paths_warmth.txt`, une demi-heure) ne montre que le sens « sobriété » (moins réguler paie au doux et
  pauvre : +0,27 et +0,43). Réguler davantage n'est favorable nulle part : le froid avec un chasseur rend la régulation faible
  neutre au lieu de coûteuse (−0,33 → −0,15 ; −0,26 → −0,03), la forte reste défavorable (−0,30, −0,41). Pistes : baisser
  `Thermal.FixedCost` (0,3), faire payer davantage la lenteur au froid (`ColdSlowdown` 0,6) ou alléger plus son stress
  (`ColdRelief` 0,8), puis relancer la voie, une nouvelle référence de banc et 60 graines (`evo.Bench 30 30 5 0` et
  `evo.Bench 30 30 5 0 3000`). Attention : les fondateurs sont à l'aise jusqu'à −11 °C environ ; la voie part de corps nus. Les
  essais `evo.TestResearch locks` et `evo.TestEdition palette` ont été rendus robustes (jalon atteint pendant l'essai, `Legs`
  projeté par le graphe, fongivore apparu en deux minutes). Le coût d'image varie beaucoup d'une session à l'autre (orbite en
  pause : 91 puis 121 images/s à 2 000 animaux sur la même version) : comparer dans la même partie (`frames_regulation.txt`).

- **Après la 7E-2** (21/12/2026) : référence des bancs `Tools/Fixtures/Witness/7E2` (39,3 / 41,8 / 257,6 individus, 2 extinctions sur 10 à 30 minutes ; 30 rejeux
  identiques ; corps et articulations de la 7D2). Un banc de 10 graines ne
  juge pas les extinctions : sur 60 graines de 30 minutes (départs 1000 et 3000, prédateurs à la 5e minute), la 7E-1 en
  perd 8, la 7E-2 sans effet (seul le gène ajouté change les tirages) 12, la 7E-2 complète 9. Toute comparaison de survie
  passe par 60 graines (`evo.Bench 30 30 5 0` et `evo.Bench 30 30 5 0 3000`). Témoins : `evo.Config Fields.Calendar.SeasonTilt 0`
  (sans saisons), `evo.Config Fields.Substrate.EffectScale 0` (sol neutre), les coûts et effets de `Thermal.*` à 0. Coût :
  pas complet 0,42 ms à 496 individus (graine 8919, minute 30), champs 0,089 ms dont odeurs 0,043 (toujours
  au-dessus de la cible de 0,05 de la charte). Le brouillard ne voile encore que la chasse et le choix du trajet ; bruit, odeurs et chaleur des corps attendent les
  sens (7F). La voie thermique est vérifiée en bilan d'énergie, pas encore en survie.

- **Après la 7E-1** (21/12/2026) : la référence des bancs reste `Tools/Fixtures/Witness/7D2` (30 parties identiques, champs
  sans lecteur). `evo.Checksum` affiche `fields=` à part ; `evo.StepCost` a une ligne « fields » et le détail par partie.
  Les champs coûtent 0,066 ms par pas (odeurs 0,031 : au-dessus de la cible 0,05 ; pistes si besoin : lecture par
  rassemblement, moins de canaux). Les cartes « Monde » sont les numéros 24 à 36 avec la config par défaut
  (`evo.Fields` les liste). Plateau de la planète de test : neige 11 %, roche 8 %, sable 16 %, dunes 12 %, boue 1 %,
  terre 52 % (règles en données, à revoir quand le substrat aura un effet). Le bruit n'est pas propagé dans le champ :
  l'oreille (7F) lira les cases de son anneau, avec le bruit ambiant chez elle.

- **Après la 7D-2** (21/12/2026) : référence des bancs `Tools/Fixtures/Witness/7D2`. La biologie est celle de 7D1b ; seule la
  somme de contrôle change, parce que les premières de formes (observation) ajoutent des événements. Contrôle de parité :
  `bench_witness_nomilestones.txt` (premières hors d'atteinte) doit redonner exactement les sommes de 7D1b.
- **Actions** : elles ne se déclenchent jamais dans une partie ordinaire, faute de membres libres (aucune paire n'y change
  d'identité, `IdentityChance` 0). Elles ne pèseront qu'avec des bras apparus naturellement, ou dans les voies du banc. Le
  bilan des stocks n'est exact qu'avec les créatures seules (`DevStepCreatures`) : la production des plantes n'est pas
  comptée.
- **Premières** : la forme dressée apparaît dans presque toutes les parties ordinaires vers la 4e minute (un quadrupède qui
  perd sa paire avant devient un bipède équilibré par sa queue, à la formule ancienne) ; ni pattes retrouvées ni mains en
  30 minutes (ligne « Bench milestones »). Si la forme dressée doit rester un événement rare, durcir le prédicat (redressement
  réalisé par la pose, durée) plutôt que la mutation. `evo.Milestones` liste les preuves. Pour la clôture de la phase, il
  faut encore des pattes retrouvées et des mains préhensiles apparues naturellement.
- **Chronique** : `evo.TestChronicle forest` échoue déjà avec la biologie de la 7D-1 (l'herbe qui recule n'est plus racontée) ;
  l'essai n'avait plus tourné depuis la phase 6. À reprendre à part.
- **FreeHands** : conforme sur les graines 1000 (50 × 5), non tranché sur les 3000 (20 × 5). La cible (herbe haute, un
  chasseur) décline (W ≈ 0,14 à 0,34). Le mécanisme qui paie (petit hors de portée, lutte, repas emporté) n'est pas encore
  séparé : à mesurer avec le registre `FEvoCarryLedger` par bras si la marche doit être expliquée.
- **7E/7F** : la perception devra lire les actions (un petit porté ne se voit plus seul, un repas emporté non plus).

- **Référence des bancs depuis les restes de la 7D-1** (21/12/2026) : `Tools/Fixtures/Witness/7D1b` (équilibre par le
  centre de masse, membranes et palmures). `Tools/Fixtures/Witness/7D` garde les chiffres de la 7D-1. Les corps fixes et
  articulations restent ceux de `Tools/Fixtures/Witness/7C`.
- **Ailes et nageoires** : une membrane (`Vane`) et une palmure (`Webbing`) par paire, dans le budget du membre ; portance et
  poussée en niveaux des modules `Membrane` et `Fins` (règles `MinLift`, `MinPaddle`, planage `MinLift`). L'identité d'une
  paire ne mute toujours pas. Aucune voie du banc ne mesure encore une aile ou une nageoire : à ajouter (membre antérieur →
  aile en forêt de cimes espacées, patte → palmure sur une côte), avec le coût d'une main en vol et en nage.
- **Gestes** : ailes, palmures, mains sur l'écorce et à la bouche sont tirés de l'état existant (`FlyAmount`, `Grip`,
  `EatAmount`) et mesurés au podium (lignes « gestures »). La 7D-2 y branche la portée IK vers une cible et le portage.
- **Équilibre** : `BalanceLever` (écart de levier sur le bipède ancien) ; l'ancienne formule de la queue garde sa marge
  avant le plafond, si bien qu'un bipède à longue queue n'est pas gêné par ses bras.
- **Mains (7D-1)** : les extrémités restent minimes dans les parties ordinaires (aucune main à 30 minutes). La voie
  membre avant → main mesure des effets de 1 à 4 % ; seuls les doigts sont tranchés à 20 × 5. Pour aller plus loin, il
  faudrait plus de graines ou un milieu où le fruit limite davantage (W ≈ 6 dans la forêt à fruits hauts : l'île sature). Le
  premier pas (griffe de prise, +0,011) est le plus faible : à surveiller si la voie ne se franchit jamais (on corrige alors
  le bénéfice, pas la mutation). **Tranché le 21/12/2026** (`paths_hand_decide.txt`, `paths_hand_decide2.txt`, roadmap 7D-1) :
  griffe de prise non confirmée sur les graines 3000, pouce aussi favorable au témoin forestier. Revoir leur bénéfice
  (portée dès la griffe, témoin en plaine rase pour le pouce) avant la voie complète.
- **Spéciations** : plus nombreuses avec les extrémités sur les deux lots de graines (0,6 → 1,9 et 0,2 → 1,3 à 30 minutes).
  Cause non établie : les extrémités ne comptent pas dans la distance génétique. À expliquer avec `bench_speciation.txt`.
- **Portage (7D-2)** : `FEvoDevelopedBody::CarryGrasp` est déjà la prise des membres qui ne portent pas. Une paire porteuse ne
  peut rien porter en marchant.

- Fait : sauvegarde témoin `EvoV12.sav` (chargée par `saves.txt`). Depuis la 7B-2, la référence des bancs est
  `Tools/Fixtures/Witness/7B`. Après tout changement :
  1. `.\Tools\Witness.ps1 -Name <nom> -Scripts bench_witness,witness_bodies` ;
  2. `.\Tools\CompareBench.ps1 Tools\Fixtures\Witness\7B <nom>` ;
  3. `.\Tools\CompareBodies.ps1 Tools\Fixtures\Witness\7A bodies` : les anciens corps restent ceux d'avant la phase 7.
- La 7B de la roadmap parle d'une « sauvegarde v5 » ; les arbitrages de l'instruction technique prévoient la **v13** après la v12. Suivre la v13.
- **144 images/s : chantier fait le 22/12/2026** (rapport et décisions du propriétaire dans
  `Docs/PERFORMANCES.md`). Reste ×100 : ×41–×50 réels ; plan reporté par le propriétaire : `Docs/PLAN_FIL_SIMULATION.md`. Après un changement de la
  simulation : `BenchParallel.ps1` contre 7E2 et `ChecksParallel.ps1`. Pour mémoire, l'état d'avant (`frames.txt`) :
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
- **Après la 7B-1** (`Tools/Scripts/body_graph.txt`, 20 graines × 5 répétitions ; 10 × 3 ne tranche pas un effet de
  ~15 %). En pente rocheuse, le bourgeon donne +0,14 [−0,02 ; +0,31] et la patte auxiliaire −0,01 [−0,15 ; +0,17]. Au
  témoin (plaine rase), l'auxiliaire est défavorable (−0,26), ce qui est conforme. Le compromis existe donc, mais la
  vitesse sur pente raide ne paie pas sur une île sans prédateur. En 7B-2, donner aux membres auxiliaires un gain d'accès
  et pas seulement de vitesse :
  - grimpe (`Grip` vers `Climbing`, canopée et fruits) ;
  - terrier (fouille) ;
  - sous-bois pour un corps assez léger (limite de masse 0,95, inaccessible au corps long du banc).

  Refaire les deux marches, et la paire porteuse, une fois les mutations en place.
- **Après la 7B-2** : avec les mutations actives, aucune marche des pattes n'est tranchée. Le corps léger (taille 0,15,
  nécessaire pour atteindre les terriers) sature l'île en pente rocheuse, ce qui ne prouve rien. Pour la suite :
  - un banc de voie plus long ou avec moins de fondateurs pour ce corps ;
  - le gain d'accès des membres auxiliaires reste faible (+5 à +22 %).

  Le compromis, lui, est mesuré : auxiliaire défavorable au témoin en 7B-1 (−0,26).
- **Podium** : `Tools/Scripts/gaits.txt` ; référence `Tools/Fixtures/Witness/7C/gaits.csv`. Les articulations témoins
  sont désormais `Tools/Fixtures/Witness/7C` (ventre des corps sans pattes relevé). Un virage serré fait faire des pas
  rapides aux corps longs (comptés dans la colonne `releases`) plutôt que de les laisser glisser.
- **Coût de la 7B-2** : 0,52 ms par pas à 954 individus (graine 8919, minute 30), soit +18 % par individu sur la 7B-1. Il
  vient de la projection `Legs` recalculée à la recombinaison et à la mutation. Le phénotype du nouveau-né est maintenant
  réutilisé par `AddCreature`.
- **Restes du B1/B2 traités en 7B-2** (pour mémoire) :
  - recombinaison paire par paire par clé (la 7B-1 transmet le graphe entier d'un parent, avec un tirage seulement quand
    un parent a un graphe) ;
  - remplacement du tirage `Legs ±1`, encore fait mais sans effet quand le graphe est présent, par les opérations de
    structure ;
  - représentation simple des bourgeons à l'écran (le squelette dessine `LegPairs`, les paires porteuses arrondies) ;
  - fiche `ForelimbBud` à compléter puis passer en Ready.

  Seule la fiche `ForelimbBud` reste à compléter. Le graphe n'entre dans les sauvegardes qu'une fois présent ; la v13
  (7B-3) doit le valider (empreinte déjà faite dans `ComputeStateChecksum`).
- **Équilibre et centre de masse** : le redressement dépend de la place de la paire (bassin), mais `Balance` lit encore
  l'ancienne formule de la queue. À relier au centre de masse avec la pose (7C).
- **Coût de la 7B-1** : +5 % par pas (0,43 ms à 840 individus), dû à la taille de l'individu (2 384 octets, dont
  `FEvoDevelopedBody` 780). Si le chantier d'optimisation le demande, sortir le corps développé de l'individu : les
  outils peuvent le recalculer depuis le génome.
- **Compiler avec l'éditeur ouvert** : `Saved/Phase7B` est une copie du projet dont `Source` et `Tools` sont des
  jonctions vers le dépôt. Faire `& Saved\Phase7B\Tools\Build.ps1 -IgnoreLiveCoding`, puis lancer les scripts par
  `Saved\Phase7B\Tools\*.ps1`. Recopier dans le dépôt les assets régénérés (`Content/Charters`).
- **7C-2, passages entre couches** (`Creatures/EvoLayerMoves.*`) : une fonction pure dit où est le corps pendant un
  changement de couche. Le podium (`evo.TestGaits`, 264 lignes) la mesure avec le même support analytique que le rendu
  (sol au pied de l'arbre et cylindre du tronc). La semelle d'un pied posé est désormais tenue au point du monde (plus de
  reprojection le long du bas du corps). Gestes Blender de ces passages : pas faits.
- **Coût d'affichage à effectif égal** : `Saved/Phase7A` est une copie du projet au commit b13bc07 (fin de la 7A, sources
  tirées par `git archive`, `Content` copié), avec le même découpage de `evo.Visuals` ajouté à la main (poses et états,
  assemblage, squelettes, tampons). `cost_scene.txt` y écrit `CostScene.sav` (v12) ; `cost_compare.txt` le charge dans les
  deux versions. Le bruit d'une session à l'autre est de l'ordre de 0,3 ms : toujours alterner les versions et comparer
  des médianes. Reste +0,05 à 0,19 ms dans la boucle sur tous les animaux, attribué à la taille de l'individu depuis la 7B
  (piste du chantier d'optimisation : sortir `FEvoDevelopedBody` de l'individu).
