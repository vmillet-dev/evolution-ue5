# Des vies plus longues, puis des animaux qui apprennent

Document de conception, écrit le 27/12/2026 à la demande du propriétaire. **Rien n'est codé.** Il prépare deux étapes de la
phase 7 : la **7I**, le rythme de vie (sections 2 à 10), à faire avant la 7F ; la **7J**, l'apprentissage (sections 11 à 17), à
faire entre la 7F et la 7G.

Les nombres « aujourd'hui » viennent du code et des assets de `Content/Data`, relus un par un. Les nombres « mesurés » viennent
d'un mini-monde hors du jeu (section 18) : ils disent dans quel sens un réglage pousse, jamais de combien. Vos bancs
trancheront.

## 1. En bref, et ce qu'il faut valider

**Durée de vie.** Aujourd'hui, même ×1 est le temps de l'espèce. Un seul réglage, `LifePace`, allonge les vies. À 1, c'est le
jeu actuel, à l'identique. À 5, un herbivore vit six minutes et chaque vitesse du jeu a son échelle : l'animal, sa famille, son
espèce.

**Cohérence.** Chaque paramètre de temps appartient à une horloge et une seule : le corps, les gestes, le ciel ou l'histoire.
Presque tous suivent leur horloge sans qu'on touche à leur valeur. Le vrai rééquilibrage tient en cinq réglages, là où deux
horloges se rencontrent (section 5).

**Apprentissage.** Une seule règle, sans cas particulier. Elle vient après la durée de vie : ses réglages en dépendent, et un
animal suivi soixante-dix secondes n'a pas le temps de montrer ce qu'il a appris.

| N° | Décision à valider | Proposition |
|---|---|---|
| 1 | Longueur des vies | `LifePace` 5, avec 3 en repli si l'équilibre ne tient pas au banc (comparaison en section 3) |
| 2 | Jour et année | Inchangés : jour de 5 minutes, année de 30 |
| 3 | Vitesse au début d'une partie | ×1 pour la rencontre ; le conseil « ×10 » arrive plus tôt |
| 4 | Mort de l'animal suivi | La caméra passe à son petit : on suit une famille |
| 5 | Défis, pouvoirs, paliers | Mêmes durées en générations, donc ×5 en minutes de la planète |
| 6 | Parties déjà commencées | Elles gardent leur rythme (`LifePace` 1) |
| 7 | Force d'apprentissage | Un seul gène nouveau, qui coûte de l'énergie et se voit sur la tête |
| 8 | Ordre des étapes | 7I, 7F, 7J, 7G, 7H |

## 2. Le constat

| Durée | Aujourd'hui | En vies d'herbivore |
|---|---|---|
| Vie d'un herbivore, d'un chasseur | 70 s, 150 s | 1 ; 2,1 |
| Croissance d'un petit | 14 s | 0,2 |
| Une génération (bancs `I34`) | 26 à 28 s | 0,4 |
| Un jour | 300 s | 4,3 |
| Une saison, une année | 450 s, 1 800 s | 6,4 ; 26 |
| Un front de pluie | 300 s | 4,3 |

- Aucun animal ne vit un jour entier. Certains naissent et meurent dans la même nuit.
- Une saison dure environ 17 générations. C'est l'espèce qui s'adapte à l'hiver, jamais l'animal.
- [INTERFACE.md](INTERFACE.md) le note déjà : « une vie dure moins qu'une saison : la frise compte en parts de vie ».

La durée de vie n'est donc pas un détail d'affichage. **Elle décide qui s'adapte** : les gènes, quand le monde change plus
lentement que les vies ; l'animal, quand il change pendant la sienne.

## 3. Ce que l'on veut : trois vitesses, trois échelles

| Vitesse | On suit | Une vie aujourd'hui | Une vie à `LifePace` 5 | Une génération à 5 |
|---|---|---|---|---|
| ×1 | l'animal | 70 s | 5 min 50 | 2 min 15 |
| ×10 | sa famille | 7 s | 35 s | 14 s |
| ×100 | son espèce | 0,7 s | 3,5 s | 1,4 s |

À ×10, les générations passent encore deux fois plus vite qu'aujourd'hui à ×1. Celui qui joue l'espèce ne perd rien, il démarre
un cran plus haut. Voir 60 générations à ×100 prend environ 1 min 20 au lieu de 16 s, et 3 min au lieu de 36 s sur une planète
pleine, où ×100 n'avance qu'à ×41–×50 réels ([PERFORMANCES.md](PERFORMANCES.md)).

**Pourquoi 5, et pas 3 ou 10 ?** Comparaison dans le mini-monde, avec le rééquilibrage de la section 5 et les mêmes réglages
partout, sans les ajuster à chaque longueur :

| | Aujourd'hui | 3 | 5 | 10 |
|---|---|---|---|---|
| Vie d'un herbivore | 70 s | 3 min 30 | 5 min 50 | 11 min 40 |
| En jours ; en saisons | 0,2 ; 0,2 | 0,7 ; 0,5 | 1,2 ; 0,8 | 2,3 ; 1,6 |
| Animaux que la nourriture fait vivre | 350 | 339 | 351 | 375 |
| Morts de faim | 27 % | 25 % | 15 % | 8 % |
| Temps passé à marcher | 60 % | 45 % | 27 % | 11 % |
| Fièvres par vie | 0,6 | 0,8 | 0,5 | 0 |
| Chasseurs et proies encore là après 9 vies, sur 36 mondes | 22 | 33 | 26 | 36 |
| Deux jumeaux choisissent autrement (apprentissage léger) | 29 % | 30 % | 22 % | 13 % |
| Calcul pour la même histoire | 1 | 3 | 5 | 10 |

- **3** dérange le moins le jeu actuel, mais une vie reste plus courte qu'une journée.
- **5** fait vivre à chaque animal un jour, une nuit et les trois quarts d'une saison. C'est la proposition.
- **10** donne des animaux presque immobiles, que la faim et la maladie ne trient presque plus, pour deux fois plus de calcul.

## 4. Le principe : quatre horloges

| Horloge | Ce qu'elle règle | À `LifePace` 5 |
|---|---|---|
| **Corps** | Vieillir, grandir, avoir faim, digérer, guérir, être malade, repousser, pourrir | 5 fois plus lente |
| **Gestes** | Marcher, voir, réfléchir, fuir, saisir, sentir une piste | Inchangée |
| **Ciel** | Jour, saisons, vent, pluie, température de l'air | Inchangée |
| **Histoire** | Bilans, spéciation, chronique, paliers, défis, effets des pouvoirs | Compte en générations : 5 fois plus longue |

S'y ajoute le **temps réel du joueur** (ralentis, annulation, sauvegardes), que rien de tout cela ne touche.

**Règle pour la suite : aucun paramètre de temps sans horloge.** Un nouvel aliment, une nouvelle maladie, un nouveau pouvoir
déclare la sienne, et le validateur (`-ValidateEvolution`) refuse un paramètre qui n'en a pas. C'est ce qui garde le jeu
cohérent quand on ajoute quelque chose.

**Pourquoi ne pas allonger seulement l'âge ?** La faim des chasseurs ne ralentit pas, mais il naît cinq fois moins de petits.
Dans le mini-monde, la part des morts dues aux chasseurs passe de 11 à 45 %.

**Pourquoi ne pas tout ralentir ?** Ce serait le jeu actuel au ralenti : des animaux qui se traînent, et autant de moments par
vie. Garder les gestes à leur vitesse remplit la vie : cinq fois plus de réflexions, deux fois plus de chemin.

**Dans le code.** Un petit bloc de réglages (`FEvoPaceSettings`, dans `DA_SimulationConfig`, gardé avec la partie) contient
`LifePace` et les deux multiplicateurs de la section 5.2 (goût du voyage, réussite des chasses). Neutre, il vaut 1, 1, 1.

- **Débits du corps**, divisés par `LifePace` à leur source : dépense de base et vitesse des repas dans `ComputePhenotype` ;
  dépense et dégâts du milieu dans `EvaluateEnvironment` ; guérison, fièvre et parasites dans `FeelEnvironment` ; plantes,
  aliments et arbres en donnant un temps plus court à `UpdatePlants`, `UpdateFoods` et `UpdateTrees`.
- **Durées du corps et de l'histoire**, multipliées là où elles sont posées : âges et repos dans `ComputePhenotype`, puis chaque
  minuteur et chaque fenêtre de la section 6.
- **Gestes et ciel** : rien à toucher.

Les valeurs des assets ne changent pas : elles restent écrites « au rythme 1 ». Une date de naissance reste `temps − âge`,
puisque les âges se comptent toujours en secondes de la planète. À 1, multiplier ou diviser ne change aucun bit : le banc doit
être identique.

## 5. Le rééquilibrage : là où deux horloges se rencontrent

Ralentir le corps sans les gestes rend l'animal cinq fois plus mobile par rapport à sa faim. Presque tous les déséquilibres
viennent de là.

### 5.1 Mesuré

| Mini-monde, mêmes graines | Aujourd'hui | ×5 sans réglage | ×5 rééquilibré |
|---|---|---|---|
| Animaux que la nourriture fait vivre | 350 | 462 | 351 |
| Morts de faim | 27 % | 10 % | 15 % |
| Temps passé à marcher | 60 % | 56 % | 27 % |
| Distance entre naissance et mort | 5,3 cases | 7,7 | 6,5 |
| Fièvres par vie | 0,6 | 1,3 | 0,5 |
| Morts de froid dans une glaciation | 23 % | 4 % | 33 % |
| Chasseurs et proies encore là après 9 vies | 22 mondes sur 36 | 0 sur 36 | 26 sur 36 |
| Attaques réchappées par vie | 0,7 | 0,6 | 3,0 |

La glaciation dure 6 minutes dans les deux premières colonnes, 30 dans la dernière : son effet se compte en vies.

Sans réglage, la faim et le froid ne trient presque plus personne, les fièvres doublent et les chasseurs exterminent leurs
proies. Rééquilibré, le monde ressemble à celui d'aujourd'hui, avec des vies plus riches.

### 5.2 Les cinq réglages qui décident

| Réglage | Aujourd'hui | À 5 | Pourquoi |
|---|---|---|---|
| Prix d'un pas (`MoveBurnPerSpeed`) | 1,1 ; chasseur 0,7 | **identique**, sur l'horloge des gestes | Si le pas coûtait cinq fois moins, marcher serait gratuit : plus de famine, plus de sélection sur la vitesse et la vue |
| Goût du voyage (`DistancePenalty`) | 3 | **7,5** | Une herbe à peine meilleure ne vaut plus un déplacement. C'est ce réglage qui ramène l'effectif et la dispersion à ceux d'aujourd'hui |
| Promenades au hasard (`WanderChance`, par réflexion) | 0,15 ; chasseur 0,2 | **0,03 ; 0,04** | Autant de promenades par vie, et non cinq fois plus |
| Tentatives de chasse (`HuntInterval`) | 1,5 s | **7,5 s**, sur l'horloge du corps | Sinon un chasseur affamé réessaie cinq fois plus par repas |
| Réussite d'une chasse (`HuntSuccess`) | 0,5 | **0,18** | Compense la mobilité des chasseurs. Une chasse sur six réussit, au lieu de presque une sur deux, et une proie échappe quatre fois plus souvent dans sa vie |

Les deux derniers vont ensemble : à ces valeurs, l'un sans l'autre n'a sauvé aucun monde.

`DistancePenalty` et `HuntSuccess` sont les deux boutons à régler au banc. Le premier arbitre entre la faim et l'effectif : à 6,
on retrouve la famine d'aujourd'hui (27 % des morts) avec 9 % d'animaux en moins ; à 7,5, l'effectif d'aujourd'hui avec moins de
famine. Le second règle la coexistence.

### 5.3 Les autres rencontres

| Rencontre | Risque à 5 | Décision |
|---|---|---|
| Maladie longue, contacts à chaque seconde | Un malade contamine cinq fois plus | Tirer la contagion et les parasites toutes les 5 s au lieu de chaque seconde. Surveiller les cas par vie (`Ecology.Cases`) |
| Froid, chaleur, sécheresse contre la fuite | On quitte une zone hostile avant d'en souffrir | Les dégâts suivent le corps, les zones durent cinq fois plus : même part de morts |
| Chasseur repu | 15 % de chances de repartir à chaque réflexion | 3 %, comme les promenades |
| Cadavres qui durent, charognards aussi rapides | La charogne se trouve trop facilement | Suivre la part d'énergie tirée des cadavres ; baisser `AmountPerMass` si elle monte |
| Graines portées (18 s) | Cinq fois plus loin si on allonge | Horloge des gestes : même distance qu'aujourd'hui |
| Saisons et repousse | Une famine chaque hiver ? | Non : même amplitude mesurée sur deux ans (146 à 542 animaux, puis 144 à 520). Le ciel ne change pas |
| Nuit (150 s) | Durait deux vies, elle en dure moins de la moitié | Tous vivent le jour et la nuit : suivre le gène de vision et `NightVision` au banc |
| Dispersion et isolement | Un animal meurt un peu plus loin de son lieu de naissance : les groupes se mélangent | À mesurer sur 60 graines et avec `bench_speciation.txt`. Levier : `DistancePenalty`, jamais les seuils de spéciation |
| Refroidissement des défis et de l'objectif | Cinq fois plus de degrés par génération | Diviser la dérive par 5 |
| Bilan de sélection sur 60 s | Cinq fois moins de naissances et de morts dedans | Fenêtre ×5 : même taille d'échantillon |

## 6. Inventaire complet

Tout ce qui dépend du temps, avec son horloge. « → » donne la valeur ressentie à `LifePace` 5. L'asset garde la valeur de
gauche, sauf les réglages de la section 5.2.

### 6.1 Horloge du corps

| Paramètre | Aujourd'hui | → à 5 |
|---|---|---|
| `Lifespan` | herbivore 70 s, chasseur 150 s | 5 min 50, 12 min 30 |
| `MaturityAge` | 14 s, 24 s | 1 min 10, 2 min |
| `ReproCooldown` | 9 s, 26 s | 45 s, 2 min 10 |
| `BaseBurnPerMass` | 0,9 et 0,45 par s | 0,18 et 0,09 |
| `StressBurnPerUnit` (température, humidité, altitude) | 0,12 ; 4 ; 0,0005 par s | ÷ 5 |
| `StressDamagePerUnit` (température, humidité, altitude) | 0,006 ; 0,2 ; 0,00002 par s | ÷ 5 |
| `EatRatePerMass` | 4 par s | 0,8 |
| `CarrySeconds`, `MaxHoldSeconds` | 6 s, 60 s | 30 s, 5 min (même poignée) |
| `FeedingTime` (repas d'un chasseur) | 4 s | 20 s |
| `HealthRegenPerSecond` | 0,05 (guéri en 20 s) | 0,01 (1 min 40) |
| Viabilité d'un nouveau-né : `MinReserveSeconds` | 5 s de réserves | 25 s (même exigence) |
| Fièvre : `Duration`, `Severity`, `Recovery` | 24 s ; 0,053 par s ; 45 s | 2 min ; 0,0106 ; 3 min 45 |
| Parasites : `ParasiteDrain`, `ParasiteDuration` | 0,24 par s ; 55 s | 0,048 ; 4 min 35 |
| Contagion : `OutbreakChance`, `ContactChance`, `ParasiteChance` | 0,0007 ; 0,22 ; 0,00025, tirés chaque seconde | tirés toutes les 5 s |
| `HuntInterval`, repos du chasseur repu, `WanderChance` | 1,5 s ; 15 % ; 0,15 et 0,2 | 7,5 s ; 3 % ; 0,03 et 0,04 |
| Herbe : `PlantGrowthRate`, `PlantSeedRate`, `PlantSpreadRate`, `PlantWitherRate` | 0,04 ; 0,015 ; 0,03 ; 0,12 par s | ÷ 5 |
| Arbres et fruits : `TreeGrowthRate`, `TreeDeclineRate`, `FruitGrowthRate` | 0,005 ; 0,02 ; 0,03 par s | ÷ 5 (une forêt pousse en un quart d'heure) |
| `GrowthRate` : insectes, champignons | 0,04 ; 0,03 par s | ÷ 5 |
| `GrowthRate` : algues, feuilles, graines, essaims | 0,022 ; 0,02 ; 0,02 ; 0,015 par s | ÷ 5 |
| `GrowthRate` : varech, tubercules, lichen, cactus | 0,012 ; 0,012 ; 0,01 ; 0,009 par s | ÷ 5 |
| Cadavres : `DecayHalfLife` | 40 s | 3 min 20 |
| Sol : `FertilityRecovery` | 0,003 par s | ÷ 5 |
| Plantations : `PlantingGrowthRate`, `PlantingSpreadRate`, `PlantingDeclineRate` | 0,006 ; 0,0008 ; 0,02 par s | ÷ 5 |

**Suivent sans rien faire**, parce que ce sont des parts de la dépense de base, d'un débit ou de la vie : coûts des gènes et des
modules, effets du métabolisme, régulation thermique (`FixedCost`, `HeatingCost`, `CoolingCost`), `CarryBurn`, `HandlingBurn`,
`ComfortCurvature`, `ReachRate`, `ExtractRate`, `MinFoodIntake`, `CarryYoungAge`, `LifespanJitter`, effets des plantations sur
les maladies, seuils de faim et de reproduction.

### 6.2 Horloge des gestes (inchangée)

| Paramètre | Valeur |
|---|---|
| `MinSpeed` à `MaxSpeed` | 0,25 à 0,9 case/s ; chasseur 0,3 à 1,15 |
| Vitesse par milieu et par sol : `SpeedScale`, `WalkSpeed`, `CanopySpeedScale`, `ClimbRate`, `GlideSpeed` | inchangées |
| `ThinkInterval` | 0,8 s |
| Prix d'un pas : `MoveBurnPerSpeed`, `WalkBurn`, `GlideBurnScale` ; lutte (`WrestleBurn`) ; chasse manquée (la moitié de `MoveBurn`) | inchangé |
| `DistancePenalty`, `HuntSuccess` | 3 → 7,5 ; 0,5 → 0,18 (section 5.2) |
| Prise : `ApproachSteps`, `GraspSteps` | 2 pas, 2 pas |
| Graines portées (18 s, écrit en dur) | inchangé |
| Odeurs : demi-vies des proies, de la charogne, des partenaires, du territoire | 20, 30, 10, 180 s |
| Odeurs : `Rate`, `Diffusion`, `RainWash`, `TrackKeep` ; bruit des pas et des cris | inchangés |

### 6.3 Horloge du ciel (inchangée)

| Paramètre | Valeur |
|---|---|
| `DaySeconds`, `YearSeconds` | 300 s, 1 800 s (réglables par l'outil Ciel) |
| Fronts et vents : `FrontSeconds`, `SwirlSeconds`, vitesses des vents | 300 s, 900 s |
| Air : `TemperatureResponseTime`, `HumidityResponseTime`, diffusions | 20 s ; 4 s ; 0,08 et 0,12 par s |
| Cadences : climat, arbres, vent, météo, odeurs, sol, chaleur | 3, 10, 10, 10, 4, 30, 3 pas |
| Effets des saisons : `GrowthSwing`, `FruitSwing`, `WinterBreeding` | des parts, sans durée |

### 6.4 Horloge de l'histoire (durées × 5, dérives et gains ÷ 5)

| Famille | Paramètres, aujourd'hui | → à 5 |
|---|---|---|
| Bilans et espèces | `SelectionReportInterval` 60 s ; `SpeciationInterval` 12 s ; `AncestorFormInterval` 30 s ; `HistoryInterval` 2 s | 5 min ; 1 min ; 2 min 30 ; 10 s |
| Migrations | `MigrationSeconds` 40 s, `MigrationRings` 3 ; trajet dessiné `RouteSeconds` 150 s | 200 s ; 5 anneaux à essayer ; 12 min 30 |
| Annonces | `DirectorInterval` 30 s ; `StagnationSeconds` 480 s ; rappels de 120, 240, 600 et 900 s ; épidémie 90 s | × 5 |
| Chronique | `Looks` 60, 180 et 420 s ; `MinEraSeconds` 240 s ; relevé toutes les 30 s ; extinctions récentes 300 s ; titre de longévité à 10 min | × 5 |
| Recherche | `HoldSeconds` 30 à 60 s | 2 min 30 à 5 min |
| Objectifs | `MinActiveSeconds` 20 s ; `MinZoneSeconds` 120 s ; stabilité 300 s | × 5 |
| Défis | Refuge 25 min ; Long hiver 30 min ; Archipel 60 min | 2 h 05 ; 2 h 30 ; 5 h (à ×10 : 13, 15 et 30 min réelles) |
| Dérive du climat | objectif −1,6 °C/min ; Long hiver −0,9 °C/min | −0,32 ; −0,18 |
| Énergie divine des défis | 0,15 par s ; 1 par espèce et par minute | 0,03 ; 0,2 |
| Zones et bénédictions | obscurité et sanctuaire 180 s ; glaciation 360 s ; bénédiction 240 s ; bruit, odeur, chaleur 120 s ; curseurs (60 à 600 s, 30 à 300 s) | × 5 |
| Effets qui s'effacent | `HumidityOffsetHalfLife` 90 s ; `TransientTemperatureHalfLife` 40 s ; `OffsetHalfLife` 120 s ; `MutationBoostHalfLife` 60 s | × 5 |

Restent tels quels : `StatsInterval` (0,5 s, fraîcheur de l'interface) et `MergeSeconds` (20 s, gestes groupés).

### 6.5 Temps réel du joueur (jamais touché)

Ralenti d'une naissance d'espèce (3 s), annulation (10 s), conseils du début, sauvegardes automatiques, cadence des pinceaux,
chute d'une météorite, animations, énergie divine du bac à sable (0,8 par s et 4 par espèce et par minute, en temps réel). Le
pas de la simulation reste de 10 par seconde, avec le même budget par image.

### 6.6 Sans durée (rien à faire)

Mutations et recombinaison (par naissance), taille des portées, coût d'une naissance, réserves, capacités des cases, seuils de
spéciation, jalons de générations et de population, défense, portées de vue.

## 7. Pièges relevés dans le code

- **Une quantité faite avec un débit.** La poignée de nourriture vaut `CarrySeconds × EatRate` (`EvoSimulationActions.cpp:48`) :
  sans allonger `CarrySeconds`, elle serait cinq fois plus petite. La chasse manquée et la lutte utilisent aussi `MoveBurn`
  comme une quantité (`EvoSimulationCreatures.cpp:1179` et `:1099`) : sans danger, puisque le prix d'un pas ne change pas.
- **Une exigence comptée en secondes.** Un nouveau-né n'est viable que s'il a de quoi vivre `MinReserveSeconds`
  (`EvoGenomeConfig.cpp:1056`). La faim ralentie, le filtre laisserait passer des corps cinq fois plus dépensiers.
- **Un seuil sur un débit.** Les besoins de la fiche lisent « dégâts × 25 » (`EvoSimulationLife.cpp:171`), son milieu « dégâts >
  0,004 » (`EvoAnimalPageWidget.cpp:636`) : multiplier les dégâts par `LifePace` avant de comparer.
- **Des phrases qui disent « la dernière minute »** ou comptent en secondes : une douzaine (recherche, chronique, fin d'un défi,
  fiches, nouvelles). La durée doit venir de la fenêtre.
- **La contagion ne se divise pas.** `ContactChance` est forte et se multiplie par le nombre de malades : espacer les tirages
  est exact, diviser la chance ne l'est pas.
- **Aucun tirage en plus ni en moins à `LifePace` 1**, sinon toutes les parties changent.

**Durées écrites en dur**, à passer en données avec leur horloge (l'histoire, sauf mention) :

| Durée | Rôle | Où |
|---|---|---|
| 30 s | Une génération, pour juger si un gène dérive | `EvoSimulationEvents.cpp:476` |
| 90 s | Entre deux annonces d'épidémie | `EvoSimulationHabitats.cpp:272` |
| 300 s ; 30 s | Extinctions récentes ; relevé de la chronique | `EvoSimulationChronicle.cpp:245` ; `:320` |
| 120 à 900 s | Rappels et conseils | `EvoDirectorSubsystem.cpp:125` à `:231` |
| 60 s | « La dernière minute » du recensement | `EvoCensusSubsystem.h:60` |
| 40 s | Trop tôt pour départager deux colonies | `EvoCompareTell.cpp:72` et `:120` |
| 900 s ; 60 s | Cause d'une extinction ; tournant d'une partie | `EvoEndTell.cpp:229` ; `:374` |
| 60 s | Jeunes pousses à l'écran (corps) | `EvoCellParticlesComponent.cpp:70` |
| 18 s | Graines portées (gestes : ne change pas) | `EvoSimulationCreatures.cpp:790`, `EvoSimulationActions.cpp:286` |
| 0,85 par réflexion | Repos du chasseur repu (corps) | `EvoSimulationCreatures.cpp:879` |

## 8. Ce que voit le joueur

- **Les vitesses parlent** : « l'animal », « sa famille », « son espèce » à côté de ×1, ×10, ×100. Option à décider plus tard :
  la vitesse suit le zoom (près ×1, loin ×10). Elle ne change que l'allure, jamais la simulation.
- **La caméra passe au petit** quand l'animal suivi meurt, et une phrase le dit : « Nima est mort de vieillesse. Voici Oba, son
  petit. »
- **Les âges** se lisent en minutes et en jours. La frise d'une vie peut porter la nuit et la saison traversées.
- **À ×1, les gestes du joueur agissent lentement sur le vivant** : une forêt pousse en un quart d'heure. Le conseil « ×10 »
  doit venir dès le premier geste.
- **Les défis** annoncent leur durée à la vitesse conseillée.

## 9. Sauvegardes, bancs, coût

- **Sauvegarde v20** : `LifePace` est gardé avec la partie, 1 pour les anciennes. Convertir une partie est possible plus tard :
  multiplier âges, repos, maladies et durées restantes, chaque animal garde sa place dans sa vie. Dans le mini-monde, un monde
  étiré en pleine vie retrouve le même équilibre, et le chemin inverse aussi.
- **Bancs** : leurs minutes se comptent au rythme du corps. `evo.Bench 10 30 5` simule 150 minutes à `LifePace` 5, soit les
  mêmes générations. Les scripts ne changent pas et les résultats se comparent génération par génération. Ils prennent cinq fois
  plus de temps.
- **Coût** : le prix d'un pas ne bouge presque pas (moins de naissances, autant de décisions). Il faut cinq fois plus de pas
  pour la même histoire. [PLAN_FIL_SIMULATION.md](PLAN_FIL_SIMULATION.md) doublerait la vitesse réelle à ×100 sur une planète
  pleine : il devient plus utile, sans être nécessaire.

## 10. Étapes de la 7I

1. **7I-1, les horloges, sans rien changer.** Le bloc `FEvoPaceSettings` neutre, le bon temps donné à chaque système, les durées
   en dur passées en données, l'horloge déclarée et vérifiée par le validateur, `LifePace` 1.
   *Réussi si* le banc est identique bit à bit (30 graines, 30 rejeux) et si les anciennes sauvegardes se chargent.
2. **7I-2, `LifePace` 5 et le rééquilibrage.** Les cinq réglages, puis les bancs à 3, 5 et 10.
   *Réussi si*, génération par génération et sur 60 graines, par rapport à aujourd'hui : effectif à ±15 %, aucune cause
   de mort deux fois plus fréquente ni deux fois plus rare, chasseurs vivants au moins aussi souvent, spéciations du même ordre,
   fièvres par vie à ±30 %. Un écart se corrige par les réglages de la section 5, jamais par les mutations.
3. **7I-3, ce que voit le joueur.** Vitesses, caméra qui passe au petit, âges et phrases, défis, pouvoirs, conseils.
   *Réussi si* les suites d'interface passent et si le propriétaire a suivi une vie entière à ×1.

---

## 11. L'apprentissage : ce que l'on veut

Que la vie de chaque animal change sa manière d'être, « sans coder chaque condition à la main », avec « l'impression que c'est
organique » (demande du 27/12/2026). Les règles du jeu restent les siennes : rien n'est choisi d'avance, chaque gain a un prix,
tout se voit et s'explique.

`ChooseDestination` s'y prête : c'est déjà une somme pondérée de ce que l'animal perçoit (nourriture, chasseurs, compagnie,
foule, climat, distance). Les gènes fixent les poids. **La vie les déplace.**

## 12. La règle

À chaque réflexion, une seule question : **est-ce que ça va mieux ou moins bien que prévu ?** L'écart est attribué à tout ce que
l'animal percevait à ce moment-là et juste avant.

1. **Ce qu'il ressent** : un seul nombre, la distance à la mort, `santé × √(énergie / réserve)`. Une attaque manquée ne laisse
   aujourd'hui aucune trace dans le corps : on y ajoute la frayeur, égale au risque de mort que `TryHunt` calcule déjà.
2. **Ce qu'il perçoit** : une liste de signaux en données (section 13), entre 0 et 1, avec une trace qui s'efface en quelques
   secondes. La cause peut ainsi précéder l'effet.
3. **Ce qu'il retient** : `poids += force × surprise × trace / (1 + somme des traces²)`. La force est la part d'une surprise
   gardée d'un coup. Diviser par les traces évite de tout régler à nouveau quand on ajoute un signal.
4. **Ce qu'il en fait** : le score d'une case gagne `Σ poids × signal`, à côté des termes innés. Le choix d'un aliment aussi.
5. **Les lieux** : six souvenirs au plus, nés d'une surprise forte. Un lieu est un signal comme un autre.

La surprise, précisément : `changement ressenti − ordinaire × durée + frayeur + 0,9 × attente ici − attente juste avant`, où
l'attente est `Σ poids × signal`. C'est elle qui fait remonter la leçon : après une attaque sous les arbres, les arbres seuls
inquiètent déjà.

Personne n'apprend de la même façon d'une frayeur et d'une indigestion : la première s'associe au lieu et à ce qui s'y tient, la
seconde à ce qu'on a mangé (effet Garcia). Ce sont deux poids par signal, en données.

**Apprendre des autres** compte autant, car une vie contient peu d'événements forts. Les témoins retiennent une part de ce qui
arrive à un autre, mort comprise. Un petit prend de sa mère tant qu'il est près d'elle. Rien ne passe dans les gènes.

Valeurs de départ, chacune avec son horloge comme le reste (section 4) :

| Réglage | Départ | Horloge |
|---|---|---|
| Trace d'un aliment ; de tout le reste | 0,8 gardé par réflexion | corps ; gestes |
| Poids de l'attente | 0,9 par réflexion | corps |
| Ordinaire de l'animal (moyenne lente) ; oubli | 5 % par s ; 0,4 % par s | corps |
| Ce qu'un petit prend de sa mère | 15 % par s passé près d'elle | corps |
| Changement qu'un témoin remarque | 0,08, cumulé sur une douzaine de secondes | corps |
| Prix d'une surprise dans le score | 250 points pour toute la distance à la mort | sans durée |
| Poids d'un signal du décor ; de ce qu'il mange | 0,3 ; 1 | sans durée |
| Frayeur : poids des aliments ; du reste | 0,15 ; 1 | sans durée |
| Souvenir d'un lieu : sur place, à une case, à deux | 1 ; 0,5 ; 0,2 | sans durée |

## 13. Les signaux

Une liste dans `DA_SimulationConfig` : identifiant, source, poids pour une frayeur, poids pour un malaise, mots. Au plus 24.

- **Déjà calculés** : chaque aliment, chasseurs, congénères, foule, et tout `EEvoCellQuantity` (couvert, rivage, pente, saison,
  température ressentie…).
- **Champs de la 7E** : bruit, odeurs, pluie, brouillard, obscurité, nature du sol.
- **Après la 7F**, un signal ne vaut que ce que les organes de l'animal en perçoivent. C'est pourquoi l'apprentissage vient
  après.

Ajouter un aliment ou un facteur l'ajoute à la liste : il s'apprend sans une ligne de code. Les phrases se composent de même,
avec quatre tournures (« évite », « se méfie de », « apprécie », « adore ») et un nom par signal.

## 14. Un gène, un prix, un signe

- **Gène `Learning`** (comportement, 0 à 1) : il règle ensemble la force, l'attention aux autres et ce qu'un petit prend de sa
  mère. Fondateurs à 0 : une lignée le découvre par mutation, comme le reste. Un nœud de recherche l'ouvre.
- **Prix** : une part de la dépense de base (20 % à pleine force, à régler au banc), prise dans le budget neural de la 7F.
- **Signe visible** : un front plus haut, et une tête qui se tourne davantage vers ce qui l'entoure (à accorder avec la refonte
  3D des animaux).

Mesuré à `LifePace` 5 rééquilibré, l'apprentissage coûtant 20 % d'énergie quelle que soit sa force :

| | Sans | Légère | Forte |
|---|---|---|---|
| Deux jumeaux choisissent autrement dans la même situation | 0 % | 22 % | 51 % |
| Morts par un poison dont la règle ignore tout | 91 % | 76 % | 39 % |
| Avantage par génération, monde tranquille | | −14 % [−19 ; −9] | −39 % |
| Avantage par génération, monde empoisonné | | +19 % [+13 ; +25] | nul |
| Avantage par génération, poison qui change | | +10 % [+6 ; +13] | −8 % |

Le compromis est là : apprendre est un handicap quand rien ne menace, un avantage quand le monde est piégé. À ce rythme, trop
apprendre rend craintif et ne paie nulle part. Aucune valeur du gène n'est donc la meilleure partout.

**Des vies plus longues ne rendent pas l'apprentissage plus fort.** Au rythme actuel, il change même un peu plus de choses : 29 et
55 % de choix différents, 42 et 14 % de morts par le poison. Son avantage est du même ordre (−10, +13 et +11 % en force légère).
Ce que les vies longues apportent, c'est le temps de le voir.

## 15. Ce que voit le joueur

- **Sur la fiche** : ce que la vie lui a appris, en phrases, avec leur force ; ses mauvais et ses bons souvenirs de lieux.
- **Dans le monde**, animal suivi : ces lieux sont marqués, et « dernier choix contre son instinct, à cause des baies rouges »
  quand c'est le cas. C'est la raison que la 7G doit afficher.
- **Dans le troupeau** : quand l'un est attaqué, les têtes se lèvent autour de lui. Ce sont ceux qui apprennent.

La page [Ce que la vie leur apprend](https://claude.ai/artifact/NsPTsLMseZFLh6G61yP8PL) (privée) montre l'effet recherché.

## 16. Code, sauvegarde, coût, étapes

- **Où** : le score dans `ChooseDestination` et `ChooseMeal` ; la leçon dans `ThinkIfDue`, et dans `TryHunt` pour la frayeur ;
  les témoins par les listes de case déjà prêtes. Un fichier `Simulation/EvoSimulationLearning.cpp`. Aucun tirage aléatoire.
- **Données de l'individu** : à part du reste (comme `FFar`), 336 octets pour 24 signaux et six lieux, soit 0,7 Mo à 2 000
  animaux. Sauvées par identifiant de signal.
- **Coût** : 0,015 à 0,035 ms par pas à 2 000 animaux, mesuré hors du jeu en C++ (2 à 5 % du pas actuel). À confirmer par
  `evo.StepCost`.

1. **7J-1, la règle, muette.** Signaux, leçon, sauvegarde, gène à 0 partout.
   *Réussi si* le banc est identique.
2. **7J-2, le gène.** Prix, signe visible, bancs.
   *Réussi si* `evo.TestAdvantage Learning` est négatif en monde calme et positif en monde changeant, sur des graines réservées,
   et si la survie ne baisse pas sur 60 graines.
3. **7J-3, la lecture.** Fiche, lieux marqués, raison du dernier choix.
   *Réussi si* un nouveau joueur sait dire ce qu'un animal a appris et d'où ça vient.

## 17. Ce qui a été essayé et écarté

À ne pas refaire sans raison nouvelle.

| Essai | Résultat |
|---|---|
| Quitter son repas dès que ça va un peu moins bien que prévu | Les apprenants disparaissent en huit générations. Garder la règle actuelle : on reste tant qu'on mange |
| Raconter aux autres ce qu'on *attend* | La rumeur se nourrit d'elle-même et s'emballe. Ne transmettre que ce que le corps a vécu |
| Remarquer chez un autre un changement *rapide* seulement | Une maladie lente devient invisible, plus personne n'en apprend rien. Juger l'ampleur du changement, pas sa vitesse |
| Faire compter davantage les fortes surprises | Moins bon partout. La règle en tient déjà compte en proportion |
| Moins compter un aliment vu mais pas mangé | Aucun effet mesurable |

**Ce que la règle ne fait pas**, à ne pas promettre :

- **Éviter un lieu dangereux** : à `LifePace` 5, une vallée pleine de chasseurs n'est fréquentée que 8 % de moins en force
  légère, 15 % en forte.
- **Une culture** : quand tous ceux qui ont connu le poison sont morts, le tabou a disparu.
- **Ne jamais se tromper** : certains tirent une mauvaise leçon, comme se méfier de l'herbe. C'est crédible, mais cela peut tuer
  (5 % de morts de faim en force forte).

## 18. Refaire les mesures

`Tools/MiniWorld` contient le mini-monde (`model.mjs`) et son lanceur, sans dépendance, moins d'une minute par tableau :

```powershell
node Tools/MiniWorld/run.mjs balance     # 5.1 : effectif, faim, marche, fièvre, froid
node Tools/MiniWorld/run.mjs hunters     # 5.1 : chasseurs et proies, 12 mondes (puis `hunters 100` et `hunters 200`)
node Tools/MiniWorld/run.mjs learning    # 14 : jumeaux, poison, avantage
node Tools/MiniWorld/run.mjs limits      # 17 : vallée, tabou
node Tools/MiniWorld/run.mjs balance 0 3 # 3 : les mêmes avec des vies 3 fois plus longues (premier nombre : autres graines)
```

**Ce qu'il partage avec le jeu** : la formule de décision, les constantes de la faim, de la chasse, de la fièvre, du froid et
des saisons. **Ce qu'il n'a pas** : le relief, les couches d'habitat, les gènes qui mutent, la spéciation, les régimes, la
défense, la nuit, les sens. L'amplitude des saisons, l'allongement de l'âge seul et les essais écartés viennent de versions
antérieures du même modèle.

## 19. Questions ouvertes

- Le joueur devrait-il choisir le rythme en créant sa planète (« suivre des animaux » ou « suivre des espèces ») ? Possible,
  puisque c'est un seul réglage gardé avec la partie, mais cela fait deux équilibres à tenir. Pas au début.
- Les chasseurs vivent deux fois plus longtemps que leurs proies. À 5, ils traversent presque deux saisons : faut-il un écart
  plus petit ?
- Une année plus courte (15 minutes) ferait vivre à chaque animal une saison et demie. Elle n'a rien déséquilibré dans le
  mini-monde (128 à 562 animaux). À essayer une fois la 7I faite.
