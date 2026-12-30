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
- Les limites configurables sont de huit paires d’appendices, cinq doigts par extrémité et huit emplacements sensoriels.
  Une paire conserve sa clé, son ancrage et son identité ancestrale, même dormante. Une réexpression suppose une perte attestée.
  L’identité d’une paire (patte, aile, nageoire) ne mute pas (`IdentityChance` vaut 0). Une membrane ou une palmure s’ajoute à une paire existante.
- À la transmission, l’axe et la tête proviennent d’un parent. Apparier les appendices par clé en ordre croissant,
  transmettre aussi les absences et garder la position d’une paire si son ancrage disparaît.
  `FEvoGeneOrigins::PairsFather` enregistre sa provenance.
- Un ancien génome sans graphe se reconstruit par `ConvertBodyGenome`, sans tirage ni invention d’ancêtres.
  Les modules `Legs`, `Tail` et `Sensors` en donnent la structure. Dès que le graphe existe, il décide des membres.
  `Legs` n’en est plus qu’une projection plafonnée à quatre paires. Conserver les tirages de compatibilité.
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

Vérifier sur les mêmes trajectoires la marche en pente, les virages, la reptation, le décollage et l’atterrissage,
le passage du sol aux branches, la nage et les gestes de prise. Utiliser des séquences en mouvement pour juger les contacts.
Les réglages visuels ne doivent changer ni le calcul des appuis ni la suite des tirages.

`Evolution.Creatures` contrôle les poses, les gestes et seize démarches à plusieurs cadences d’image, `Evolution.Regression.Corps` compare
139 corps à leurs témoins. Pour regarder un corps en jeu : `evo.Podium <corps>`, puis `evo.PodiumMove <couche>` ([commandes](COMMANDES.md)).
