# Du génome au mouvement

[Architecture](ARCHITECTURE.md) · [Modèles et courbes Blender](Art/CREATURES.md) · [Vérifier une forme](TESTS.md#choisir)

La simulation développe le corps à partir du génome. Les noms « bipède », « main » ou « aile » décrivent
le résultat. Ils ne guident ni les mutations ni les choix de l’animal. Toute structure doit avoir un coût,
un effet mesurable et une expression visible.

## Où intervient chaque donnée

| Donnée | Rôle | Quand elle change |
|---|---|---|
| `FEvoGenome::BodyGraph` | Structure héritée, clés, ancrages, croissance, robustesse et extrémités | Transmission et mutations. Conserver le graphe présent dans la sauvegarde. |
| `FEvoPhenotype::Developed` | Corps développé, répartition de la masse, rôles et force des appuis | Naissance, restauration ou édition expérimentale. Le corps développé reste stable pendant la vie. |
| `FEvoPhenotype::Body` | Synthèse des capacités utilisée par la simulation, les portraits et le rendu | Calculée avec le phénotype. |
| `FEvoCreature` | Mouvement, couche, charge et geste en cours | À chaque pas. Les verrous des pieds appartiennent au rendu. |

Les réglages se trouvent sous `DA_Genome > Body plan > Body Graph`.
Consulter [le graphe](../Source/evolution/Genetics/EvoBodyGraph.h) pour la structure
et [le calcul du phénotype](../Source/evolution/Genetics/EvoGenomeConfig.cpp) pour les formules.

## Hérédité et compatibilité

- Un axe bilatéral comporte jusqu’à 16 segments de cou, tronc et queue. Dans chaque région,
  les poids répartissent la longueur totale. Scinder un segment à longueur constante préserve le volume et le centre de masse.
- Les limites configurables sont de huit paires d’appendices, chacune patte, bras, aile ou nageoire à part, cinq doigts par
  extrémité et huit emplacements sensoriels (`EvoCap*` dans [EvoTypes.h](../Source/evolution/Core/EvoTypes.h)).
  Une paire conserve sa clé, son ancrage et son identité ancestrale, même dormante. Une réexpression suppose une perte attestée.
  L’identité d’une paire (patte, aile, nageoire) ne mute pas (`IdentityChance` vaut 0). Une membrane ou une palmure s’ajoute à une paire existante.
- À la transmission, l’axe et la tête proviennent d’un parent. Apparier les appendices par clé en ordre croissant,
  transmettre aussi les absences et garder la position d’une paire si son ancrage disparaît.
  `FEvoGeneOrigins::PairsFather` enregistre sa provenance.
- Un ancien génome sans graphe se reconstruit par `ConvertBodyGenome`, sans tirage ni invention d’ancêtres.
  Les modules `Legs`, `Tail` et `Sensors` en donnent la structure. Dès que le graphe existe, il décide des membres.
  `Legs` n’en est plus qu’une projection plafonnée à quatre paires : ne jamais y lire les limites d’un corps. Conserver les tirages
  de compatibilité.
- Bourgeon, croissance, robustesse, déplacement, dormance, réveil et division ou fusion de segments ont leurs propres
  probabilités. Préserver la suite des tirages même si une opération est verrouillée ou plafonnée.
  Les extrémités utilisent un flux dérivé de la reproduction.
- `IsViable` sépare un échec du développement d’un décès. Le parent paie la conception.
  Compter l’échec sous `EvoDeath::Development()`, sans naissance viable ni cadavre.

## Capacités et compromis

Les mécanismes sont la masse, la locomotion par milieu, la stature, l’appui, la manipulation et la perception.
La dernière est encore à étendre selon le [modèle sensoriel](MONDE.md#perception).
Les formules lisent les caractères développés. Une vitesse combine la puissance du corps et l’allure dans le milieu.

| Forme ou segment | Avantage possible | Contrepartie |
|---|---|---|
| Corps sans pattes | Dissimulation dans l’herbe, ondulation pour l’eau et le terrier | Fuite au sol et accès aux feuilles hautes difficiles |
| Bipède | Stature et libération de membres | Besoin de contrepoids, prise et charge de l’armure |
| Paires supplémentaires | Appui, fouille et port de l’armure | Dépense de mouvement et encombrement sur un tronc court |
| Pattes longues | Foulée et hauteur de vue | Masse, pâture plus difficile sans long cou, pertes thermiques |
| Cou long | Portée et accès à la nourriture | Masse, visibilité et déséquilibre |
| Queue et tronc longs | Équilibre, ondulation et place pour les paires | Masse, pertes thermiques et affaissement |

Pour une paire, la longueur suit la croissance. La section dépend de la croissance et de la robustesse.
La force varie avec le carré de la section et le contact au sol. Évaluer les appuis avant d’attribuer la prise et la fouille.
Une paire auxiliaire peut aider sans porter entièrement. Une paire isolée au bassin permet le redressement,
une paire trop en avant laisse traîner l’arrière. Mélanger les plans voisins en continu pour éviter les sauts de forme.
Pour un ancien corps canonique, les corrections de charge et d’équilibre doivent rester nulles.
Comparer à `ComputeLegacyBodyPlan` et aux [témoins articulaires](../Tools/Fixtures/Witness/7E2).

## Manipulation et conservation

Les doigts, la griffe, l’opposition et la dextérité partagent les ressources du membre.
`EvaluateFoodAccess` applique la portée et l’extraction propres à chaque aliment.
La membrane `Vane` et la palmure `Webbing` interviennent dans les capacités de planage et de nage.

Dans [les actions](../Source/evolution/Simulation/EvoSimulationActions.cpp), `CarryGrasp` réserve le transport aux
membres sans appui ni contact. Un membre qui tient à l’arrêt ne transporte pas forcément en marchant.
Une seule action est active. Un adulte qui part peut prendre un petit ou une poignée de nourriture.

1. Approche et prise immobilisent temporairement le déplacement. Débiter le stock à la prise.
2. La charge ralentit et coûte de l’énergie. Créditer l’énergie une seule fois à l’ingestion.
3. En fuite, garder le petit et lâcher la nourriture. À la mort, tout lâcher. À expiration du délai de portage,
   rendre la nourriture dans la limite de la capacité locale. Comptabiliser l’excédent perdu.
4. En cas de reprise, retrouver la phase, le porteur, la charge et les durées. Avec `FEvoCarryLedger`, comparer par aliment
   le stock initial et la production au total final en stock, en main, consommé et perdu.

Dater séparément première apparition viable, premier usage et première transmission. Le mouvement observé et la lignée
servent de preuves. Une mutation seule ne suffit pas à démontrer une innovation fonctionnelle.

## Pose et animation

`EvoSkeleton::Build` place chaque paire selon le corps développé. Conserver les mêmes ancrages pour le dessin,
le portrait et les mesures. Le ventre d’un animal rampant repose sur la surface. Les pieds suivent la distance parcourue
dans le plan tangent. Près de la caméra, résoudre les deux os de chaque patte vers le relief effectivement rendu.

La pose se construit en couches, un fichier chacune. Chaque couche lit ce que les précédentes ont placé, dans un même
`FEvoPoseContext` ([EvoSkeletonLayers.h](../Source/evolution/Creatures/EvoSkeletonLayers.h)). Placer un changement dans sa couche.

| Couche | Ce qu’elle place | Fichier |
|---|---|---|
| Posture | Tronc, queue, cou, tête ; corps qui rampe | `EvoSkeletonPosture.cpp` |
| Pas | Allure, appuis sur le relief, genoux | `EvoSkeletonSteps.cpp` |
| Gestes | Membres libres, courbes ajoutées dans l’apparence | `EvoSkeletonGestures.cpp` |
| Pièces | Colonne et membres habillés | `EvoCreatureSkeleton.cpp` |

`Build` reste une fonction pure de son entrée : même entrée, même pose, sans mémoire. Les chiffres d’un geste vont dans l’apparence
(`FEvoGestureLook`), jamais dans le code. Un geste nouveau du cou, du tronc ou de la queue est un jeu de courbes, `FEvoGesture`,
que l’on [ajoute sans code](Art/CREATURES.md#7-ajouter-un-geste-sans-code).

<a id="mouvement"></a>

### D’une chose à l’autre

Rien ne commence ni ne s’arrête d’un coup. La simulation, elle, arrête un animal dans chaque case et le relance aussitôt à pleine vitesse. Ce qui passe
d’une image à la suivante est gardé par le rendu, pour chaque animal :

- **Des ressorts**, ceux du moteur (`EvoMotion`, [EvoCreatureMotion.h](../Source/evolution/Creatures/EvoCreatureMotion.h), réglages `FEvoMotionLook`).
  - *Le corps entier* suit sa place avec son poids (`Carry`), jusqu’à une épaisseur de corps derrière la simulation. La caméra et les marques de l’interface
    vont où il est dessiné (`GetCreatureLocation`). Arrêté, il garde son cap.
  - *Chaque chose qu’il fait* vient et s’en va en douceur : son cou descend et remonte, sa tête tourne avant le corps et sa queue après lui.
  - *D’un milieu à l’autre* (tronc, branches, air, eau, terrier), le chemin d’`EvoLayerMoves` part de l’arrêt et y finit. Le corps prend peu à peu
    la direction du chemin (`Stand`). En l’air, il ne fait aucun pas, si vite qu’il aille.
- **Les contacts** (`FEvoFootAnchors`), près de la caméra. Un pied hors de portée fait un pas de rattrapage au lieu de glisser. Un pied resté en l’air à l’arrêt
  est reposé. Quand son appui change ou disparaît (l’écorce, l’eau, un envol), le pied va de l’un à l’autre sans saut, et pend sous sa hanche si le sol est hors
  d’atteinte. Le tronc et la queue passent sur les marches du terrain sans les prendre d’un coup. Un corps qui se dresse contre un tronc ne descend pas vers un
  sol hors de portée de ses pattes : ce sol s’éloigne sans fin à mesure qu’il se dresse.
- **La place de chaque pièce à l’image d’avant**, donnée à l’anti-crénelage (`FEvoDrawChunks::Append`, `UEvoInstancedMeshComponent`). Sans elle, le moteur croit la
  pièce immobile comme le sol derrière elle, et l’étale.

**Une quantité qui glisse ne multiplie jamais le temps d’une oscillation** : sa phase s’emballerait. La queue balançait ainsi au rythme de l’allure et aurait vibré
à chaque arrêt. Mélanger deux oscillations, l’une à l’arrêt, l’autre en marche.

Un animal qui meurt repart de là où il est dessiné : il s’arrête sur son élan, quitte son geste et rapetisse sur ses appuis.

La mesure est l’à-coup, le changement de mouvement d’une image à l’autre. Pour une partie du corps, il se prend dans le repère où il est le plus petit : porté par
le corps, ou posé dans le monde. Un corps entier qui saute ne s’y voit donc pas : il a sa propre mesure, dans le monde.
`Evolution.Creatures.Passages` mène chacun des seize corps comme la simulation, de case en case : partir, s’arrêter un instant, tourner de 60°, s’arrêter, manger,
s’alarmer, repartir, franchir une marche. `Evolution.Creatures.ChangementsDeMilieu` les prend au repos, tournés ailleurs, et leur fait changer de milieu.
À 60 images par seconde, avec les ressorts puis sans :

| Partie | Seuil | De case en case | D’un milieu à l’autre |
|---|---|---|---|
| Tête | 0,15 épaisseur de corps | 0,07 au plus, contre 0,5 à 2,8 | 0,05 au plus, contre 1,2 |
| Bout de la queue | 0,15 épaisseur de corps | 0,10 au plus, contre 0,3 à 0,8 | 0,08 au plus, contre 2,1 |
| Pieds | 0,25 longueur de patte | 0,12 au plus, contre 0,4 à 0,5 | 0,17 au plus, contre 2,0 |
| Bras et ailes | 0,15 longueur de membre | | 0,07 au plus, contre 0,8 |
| Corps entier | 0,15 de son allure ; 0,5 au pied d’un tronc, où le chemin tourne à angle droit | 0,06, contre 1 | 0,09 ; 0,42 contre 1,6 au pied d’un tronc |
| Virage | 3 degrés par image | 1,1, contre 6,6 | 1,1 au plus, contre 138 |

Les pieds restent posés sans glisser, aucun n’est laissé en l’air à l’arrêt. Le même essai se joue aussi aux proportions du jeu, en une seconde : un arbre haut de deux
épaisseurs, trop près pour se tourner, et un rivage si court que la queue est encore sur l’eau. Tout y va quatre fois plus vite, et a droit au double.
`Evolution.Interface.Animaux` fait la même mesure du corps entier et du cap sur les animaux que le jeu dessine vraiment.

**Suivre une cible qui bouge** se fait avec `FEvoSpring::Chase`, sur l’écart à cette cible. Un ressort du moteur tiré vers elle la dépasse, d’autant plus que les
images sont longues.

### Vérifier

Vérifier sur les mêmes trajectoires la marche en pente, les virages, la reptation, le décollage et l’atterrissage,
le passage du sol aux branches, la nage et les gestes de prise. Utiliser des séquences en mouvement pour juger les contacts.
Les réglages visuels ne doivent changer ni le calcul des appuis ni la suite des tirages.

`Evolution.Creatures` contrôle les poses, les gestes, les passages, les changements de milieu et seize démarches à plusieurs cadences d’image, `Evolution.Regression.Corps` compare
139 corps à leurs témoins. Pour regarder un corps en jeu : `evo.Podium <corps>`, puis `evo.PodiumMove <couche>` ; `evo.EasedPoses 0` remontre les
animaux sans leurs ressorts ([commandes](COMMANDES.md)).
