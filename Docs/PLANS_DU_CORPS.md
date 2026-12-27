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

Rien ne commence ni ne s’arrête d’un coup. Ce qui passe d’une image à la suivante est gardé par le rendu, pour chaque animal :

- **Des ressorts**, ceux du moteur (`EvoMotion`, [EvoCreatureMotion.h](../Source/evolution/Creatures/EvoCreatureMotion.h), réglages `FEvoMotionLook`). L’animal
  part et s’arrête en douceur, son cou descend et remonte, sa tête tourne avant le corps et sa queue après lui.
- **Les appuis des pieds** (`FEvoFootAnchors`). Un pied hors de portée fait un pas de rattrapage au lieu de glisser. Un pied resté en l’air à l’arrêt est reposé.
- **La place de chaque pièce à l’image d’avant**, donnée à l’anti-crénelage (`AppendTraced`, `UEvoInstancedMeshComponent`). Sans elle, le moteur croit la
  pièce immobile comme le sol derrière elle, et l’étale.

**Une quantité qui glisse ne multiplie jamais le temps d’une oscillation** : sa phase s’emballerait. La queue balançait ainsi au rythme de l’allure et aurait vibré
à chaque arrêt. Mélanger deux oscillations, l’une à l’arrêt, l’autre en marche.

La mesure est l’à-coup, le changement de mouvement d’une image à l’autre, dans le repère où il est le plus petit : porté par le corps, ou posé dans le monde.
`Evolution.Creatures.Passages` fait partir, tourner de 60°, s’arrêter, manger, s’alarmer et repartir chacun des seize corps. À 60 images par seconde :

| Partie | Seuil | Avec les ressorts | Sans |
|---|---|---|---|
| Tête | 0,15 épaisseur de corps | 0,02 à 0,08 | 0,5 à 2,8 |
| Bout de la queue | 0,15 épaisseur de corps | 0,04 à 0,10 | 0,3 à 0,8 |
| Pieds | 0,25 longueur de patte | 0,09 à 0,20 | 0,2 à 0,5 ; 0,8 à 1,3 avant le pas de rattrapage |

Les pieds y restent posés sans glisser, et aucun n’est laissé en l’air à l’arrêt.

### Vérifier

Vérifier sur les mêmes trajectoires la marche en pente, les virages, la reptation, le décollage et l’atterrissage,
le passage du sol aux branches, la nage et les gestes de prise. Utiliser des séquences en mouvement pour juger les contacts.
Les réglages visuels ne doivent changer ni le calcul des appuis ni la suite des tirages.

`Evolution.Creatures` contrôle les poses, les gestes, les passages et seize démarches à plusieurs cadences d’image, `Evolution.Regression.Corps` compare
139 corps à leurs témoins. Pour regarder un corps en jeu : `evo.Podium <corps>`, puis `evo.PodiumMove <couche>` ; `evo.EasedPoses 0` remontre les
animaux sans leurs ressorts ([commandes](COMMANDES.md)).
