# Se repérer dans le code

Le module [evolution](../Source/evolution) fait tourner le jeu. Ses dépendances sont dans
[evolution.Build.cs](../Source/evolution/evolution.Build.cs), publiques pour ce que ses en-têtes demandent, privées pour le reste.
Le module [evolutionEditor](../Source/evolutionEditor) réunit ce qui n’existe que dans l’éditeur : fabrication des modèles,
[contrôle du contenu](CONTENU.md#controler), tests des écrans. Le jeu ne dépend jamais de lui.
Les répertoires ci-dessous sont relatifs à `Source/evolution`.

<a id="dossiers"></a>

## Dossiers et sens des dépendances

Un dossier s’appuie sur ceux placés avant lui dans ce tableau, y compris dans une même ligne, jamais l’inverse. Un type partagé vit chez le premier
qui le lit. Quand un dossier a besoin de ceux d’après, il déclare ce qu’il attend et les laisse répondre (`IEvoMenuBackdrop`, un délégué).

| Dossiers | Rôle |
|---|---|
| `Core` | Types partagés, réglages du projet, profil et options du joueur. |
| `Environment`, `Genetics`, `Ecology`, `Research`, `Charter` | Définitions lues par la simulation : facteurs, gènes, aliments, recherche, catalogue des corps. |
| `Simulation` | La planète et son vivant : grille, relief, niveaux, climat, animaux, événements. Ignore le rendu, la caméra et l’interface. |
| `Planet`, `Creatures` | Rendu de la planète et des animaux, caméra, photos, ce que le joueur regarde. |
| `Narrative`, `Powers`, `Objectives`, `Save` | Journal et mise en mots, gestes du joueur, buts, parties conservées. |
| `UI` | Écrans, voyages d’un monde à l’autre, portraits, style. |
| `Game` | Cadre d’Unreal qui assemble le reste : instance, modes de jeu, contrôleur. Seuls `Debug` et `Tests` l’incluent. |
| `Debug` | [Commandes de la console](COMMANDES.md). Rien ne l’inclut. Absent de Shipping. |
| `Tests` | [Tests natifs](TESTS.md) des règles et des parties. Ceux des écrans sont dans `evolutionEditor/Private/Tests`. Absents d’un jeu livré. |

Une seule exception, dans un `.cpp` : l’acteur `AEvoPlanet` crée le composant de `Creatures` qui dessine les animaux.

<a id="etats"></a>

## Où vit chaque état

| État | Propriétaire | Durée |
|---|---|---|
| La planète, son vivant, son horloge, son hasard | `UEvoSimulation` | Une partie. Sauvegardé. |
| Règles et contenus | Assets de `Content`, lus par `UEvoSimulationConfig` et ses voisins | Jamais modifiés par une partie. |
| Réglages du joueur | `UEvoOptions` pour les valeurs, [`EvoOptionChoices`](../Source/evolution/Core/EvoOptionChoices.h) pour les réponses permises, `UEvoInputSettings` pour les touches | Toutes les parties. |
| Où écrire tout cela | `FEvoProfile` : le joueur, ou un essai | Le processus. |
| Multiplicateurs de la console (`evo.*`) | `FEvoLiveScales` | Lus une fois au début de chaque pas. Aucune règle n’interroge la console. |
| Façon de lire les pages, en mots ou en chiffres | `UEvoReadingHabits` | Jusqu’à la fermeture du jeu. |
| Ce que le joueur regarde, l’outil qu’il tient, les écrans ouverts | Les trois composants du [contrôleur](#interface) | Un monde. Remis à zéro quand un autre commence. |
| Le monde vers lequel on va | `UEvoJourneySubsystem` | Du départ à l’arrivée. |
| Repas d’un corps | `FEvoPhenotype::Meals`, clé `ComputeMealRules` | Tant qu’aucun réglage lu par `EvaluateFoodAccess` ne change. `Evolution.Rapide.Repas` essaie chacun d’eux et nomme celui qui manque à la clé. |

Un état de plus reçoit un propriétaire de cette liste. Une variable statique n’en est pas un : elle passe d’une partie et d’un essai à l’autre.

## Simulation

| Besoin | Point d’entrée | Invariant |
|---|---|---|
| Avancer la planète | [`UEvoSimulation`](../Source/evolution/Simulation/EvoSimulation.h), `Step`, `UEvoSimulationConfig` | La planète et son vivant, sans monde ni rendu. Conserver le pas fixe, l’ordre des systèmes et le flux `FRandomStream`. Une cadence plus lente s’exprime en nombre de pas. Le module calcule en flottants exacts (`FPSemantics`) : le même monde donne la même suite dans l’éditeur et dans le jeu livré. |
| Faire passer le temps | [`UEvoSimulationSubsystem`](../Source/evolution/Simulation/EvoSimulationSubsystem.h), `SetTimeSpeed`, `Tick` | Le service possède la simulation jouée, règle la vitesse et le budget par image. Il ne change jamais un résultat. |
| Simuler à part | `NewObject<UEvoSimulation>` dans le paquet temporaire | Aperçus, visages des planètes, expériences. Hors d’un monde, aucun service ne les écoute ni ne les sauvegarde. |
| Expérimenter | [`FEvoSimulationLab`](../Source/evolution/Simulation/EvoSimulationLab.h) | Actes que le jeu ne fait jamais, réservés aux essais. Absent de Shipping. |
| Changer une règle animale | `EvoSimulationCreatures.cpp`, `UpdateCreatures`, `FLivingStep` | Placer la règle dans l’étape concernée, de `AgeCreature` à `SettleStep`. Les étapes suivantes voient déjà son effet. |
| Décider où aller | [`EvoSimulationDecisions.cpp`](../Source/evolution/Simulation/EvoSimulationDecisions.cpp), [`EvoDecision.h`](../Source/evolution/Simulation/EvoDecision.h) | Trois temps qui ne se mélangent pas. `PerceivePlace` relève des faits : un sens de plus s’écrit là. `EvoDecision::Weigh` dit ce qu’ils valent, sans monde ni tirage. `GoTowards` agit. Un tirage par lieu comparé, bon ou mauvais. `WatchDecisions` garde les raisons d’un animal telles qu’elles ont servi. |
| Chasser | `EvoSimulationHunting.cpp`, `TryHunt` | Même découpage : `FindPrey`, `GetHuntChance`, puis `CatchPrey` ou `MissPrey`. |
| Déplacer un animal | `RelocateCreature`, `SetCreatureLayer`, `StartMove` | Maintenir les effectifs par case et couche. Ne jamais écrire directement dans `Layer`. |
| Nourrir un animal | `Ecology/EvoFoodResource.h`, `EvaluateFoodAccess` | `GetMeals` mémorise les résultats, voir [les états](#etats). `GetBite` dit ce qu’un corps prend d’un stock ; `EstimateIntake` la suit pas à pas pour l’estimation montrée au joueur. |
| Agir sur le milieu | `Environment`, `EvoSimulationClimate.cpp`, `EvoSimulationFields.cpp`, `EvoSimulationLevers.cpp` | Distinguer état du monde, réglage persistant et perception. Un levier neutre doit laisser la trajectoire intacte. |
| Dater, connaître une saison | [`FEvoCalendar`](../Source/evolution/Simulation/EvoCalendar.h) | Jours, années et saisons sont une fonction pure du pas. Changer une durée ne déplace ni le soleil ni l’année. |
| Réglages du joueur par case | [`FEvoCellLevers`](../Source/evolution/Simulation/EvoCellLevers.h) | Vent, temps, sol. Un calque neutre n’existe pas. Sauvegardés par leur nom. |
| Zones d’expérience | [`FEvoZoneLayers`](../Source/evolution/Simulation/EvoZoneLayers.h) | Recalculés depuis la liste des zones, et d’elle seule. Jamais sauvegardés. |
| Terres reliées | [`FEvoRegions`](../Source/evolution/Simulation/EvoRegions.h) | Une seule façon de remplir une région : les terres, un relief envisagé, ce qui se parcourt à pied. |
| Séparer une espèce | `EvoSimulationSpeciation.cpp`, [`EvoSplit`](../Source/evolution/Simulation/EvoSplit.h) | `EvoSplit` trouve deux groupes et mesure ce qui les sépare, sans monde. Le modèle décide s’ils échangent encore des gènes. |
| Relater un événement | `EvoSimulationEvents.cpp`, `FEvoLifeRegistry`, `Narrative` | Les observations, statistiques et rapports de sélection ne consomment aucun tirage de la simulation. Une simulation hors d’un monde n’annonce rien au joueur. Objectifs et directeur sont appelés par `OnStatisticsUpdated`, à pas fixes : ce qu’une partie raconte et récompense ne dépend ni de la vitesse, ni du nombre d’images. |

**Une règle de plus.** Quand elle n’a besoin que de ses entrées, l’écrire à côté du modèle, comme les types ci-dessus, avec un essai dans
[`Evolution.Rapide.Modele`](../Source/evolution/Tests/EvoModelPartsTests.cpp). `UEvoSimulation` garde l’ordre des pas, les tirages et l’état partagé.

**Parallélisme.** Réserver `EvoParallel::Cells` aux calculs sans tirage aléatoire où chaque case ou animal écrit uniquement ses propres valeurs.
Ne jamais copier `FEvoCreature` ou `FEvoPhenotype` avec `memcpy`. Le génome, les origines et le corps développé contiennent des références.
Pour les limites de budget et les mesures, lire [PERFORMANCES.md](PERFORMANCES.md).

## Génétique et corps

- Les noms de `UEvoGenomeConfig` déterminent les emplacements. Passer par `FindGene`, `FindModule` et `Sanitize` pour les données importées.
  Les distances passent par `FEvoGeneScales`. Conserver les tirages prévus même lorsqu’un verrou de recherche empêche une modification.
  Les sauvegardes réordonnent les valeurs par identifiant avec `FEvoGenomeRemap`. Contrôler aussi les génomes des niveaux et des pouvoirs,
  dont les valeurs sont définies par position dans les assets.
- `ComputePhenotype` transforme le génome en caractères et en plan du corps. Les formules physiologiques passent par les caractères.
  `EvaluateEnvironment` calcule les effets d’une case. `EvaluatePerformance` ajoute l’alimentation et le bilan énergétique.
  `EvoBodyGraph` porte la structure.
  `IsViable` distingue un échec du développement d’un décès dans la population. Vérifier la cohérence des coûts, avantages et descriptions.
- Préserver la provenance des paires et l’historique des lignées. Le calcul des niches tient compte des couches accessibles.
- Voir [le corps et le mouvement](PLANS_DU_CORPS.md), [le milieu et la perception](MONDE.md)
  et [le protocole de comparaison](TESTS.md#experiences).

## Affichage

`FEvoHexGrid` fournit la grille. Pour poser un objet, échantillonner le relief rendu avec
`AEvoPlanet::GetSurfaceRadius` ou `GetGroundOrWaterRadius`. L’altitude de la case seule ne suffit pas. `AEvoSkyEnvironment` pilote le jour, le ciel et `MPC_Planet`.
Les cartes suivent l’ordre de `GetHeatmapLayers`. Préserver les indices déjà utilisés.

`UEvoCreatureRendererComponent` conduit l’image : réunir les vivants et les morts, les poser et les assembler sur plusieurs fils, envoyer les instances.
Chaque travail a son fichier dans `Creatures`, et se lit seul :

| Travail | Où |
|---|---|
| Un ensemble visuel lu pour le génome du jeu, ses maillages, la taille et la couleur d’un corps | `FEvoCreatureLook` |
| Où un animal se tient : relief, arbre, eau, chemin d’une case à l’autre | `FEvoCreaturePlacement` |
| Sa pose, d’après ce que la simulation dit qu’il fait, et les passages d’une chose à l’autre | `EvoPoses`, `EvoMotion` |
| La pose en instances, la même pour la planète et pour un portrait ; où était chaque pièce à l’image d’avant | `EvoAssembly`, `EvoSkeleton::Build` en [couches](PLANS_DU_CORPS.md#pose-et-animation), `FEvoDrawChunks` ; un portrait ajoute `FEvoCreatureStill` et `EvoStillBody` |
| La même pose en os d’une [peau entière](Art/UNIVERS.md#mesure-a1), et la foule qui la porte : l’essai de la refonte 3D, éteint par défaut (`evo.WholeSkin`) | `FEvoSkinPlan`, `FEvoSkinPose`, `FEvoSkinCrowd` |
| Ce qui l’entoure : acteurs Blueprint, particules, repères | `FEvoCreatureCloseUps`, `FEvoCreatureEffects`, `FEvoCreatureSigns` |

`FEvoSkeletonLook` décrit les mouvements et `M_CreatureSkin` adoucit les raccords. Créer les instances via `UEvoInstancedMeshComponent::Make`.
Répartir les envois périodiques au GPU sur plusieurs images et n’envoyer que les changements. Rien de tout cela ne modifie la partie.

`UEvoVegetationComponent` sème les plantes d’un `UEvoFloraSet`, `UEvoGroundCoverComponent` le tapis près de la caméra. `FEvoPlantWind` porte le vent de chaque
case jusqu’à leurs matières ([comment](Art/UNIVERS.md#vent)), seulement si le jeu de flore le demande.

<a id="planetes"></a>

## Parties, planètes et voyages

- `UEvoSaveSubsystem` capture et restaure `FEvoSimulationSnapshot`. La version écrite est `FEvoSimulationSnapshot::CurrentVersion`.
  Les références de gènes, modules, aliments et archétypes doivent survivre à un changement d’ordre. Examiner aussi les génomes archivés.
- `UEvoPlanetSubsystem` garde ce qui a besoin d’Unreal : les mondes en route, le fil qui touche au disque, les réponses au joueur. Le reste se
  lit et se teste à part : `FEvoPlanetCatalogue` (la liste, et ce que les dossiers contiennent vraiment), `EvoMomentFile` (le fichier d’un moment),
  `EvoRetention` (qui reste, qui part), `FEvoLandmarks` (les repères d’une histoire), `EvoFormerSlots` (les anciennes versions),
  `EvoFaceMaker` (l’aperçu : caméra, globe, portraits).
- `Keep` prend une copie sur le fil du jeu. `EvoStore` écrit un fichier distinct par moment, le relit, puis seulement lui donne son nom.
  La liste existe en deux exemplaires. Une panne laisse toujours le dernier moment entier.
- Une planète gardée par le jeu livré s’ouvre dans l’éditeur et s’y rejoue à l’identique : c’est ainsi que l’on comprend celle d’un joueur
  (`evo.ImportSave`, ou son dossier). Unreal n’écrit pas les textes de la même façon des deux côtés, donc le jeu signe ce qu’il écrit (`EvoPack`).
  L’inverse est vrai de la vie, pas des textes : une planète de l’éditeur ouverte dans le jeu livré perd son journal.
- La liste note la planète jouée tant que sa fin n’est pas gardée. Une fermeture que le disque refuse, ou un arrêt brutal, se sait donc au
  lancement suivant : la planète revient à son dernier moment, et une carte le dit.
- Une planète garde au plus huit moments, dont trois automatiques qui tournent. Les plus légers partent d’abord, jamais le dernier
  ni le monde « d’avant » une transformation. Tant que le temps est arrêté ou que plus rien ne vit, le monde gardé de nouveau remplace
  le précédent, jamais un jour plus ancien. Disque plein : les plus anciens moments automatiques laissent leur place si cela suffit,
  sinon aucun ne part et une carte le dit. Une planète supprimée reste trente jours dans la corbeille.
- `UEvoJourneySubsystem` mène d’un monde à l’autre : lire celui où l’on va, garder celui que l’on quitte, couvrir l’écran, ouvrir la carte, puis
  remettre le tout au mode de jeu. Rien n’est quitté avant que l’autre monde soit lu. Un voyage de plus passe par lui.
- `UEvoPlanetPreview` produit les aperçus. Dans l’éditeur, `AEvoPlanet::BuildEditorPreview` ouvre la planète d’une partie sans ses animaux, et les composants du jeu la dessinent : la fenêtre de l’éditeur montre ce qui sera joué. `AEvoMenuGameMode` pilote le décor du menu, que les pages connaissent par `IEvoMenuBackdrop`.
  Un décor ne doit ni progresser, ni écrire des records, ni remplacer une sauvegarde. Séparer les records de défis des parties libres.
- `FEvoProfile` donne leur place à toutes les données gardées. Le joueur n’a pas de nom ; un [test](TESTS.md#creer) reçoit un profil à lui
  (`FEvoTestProfile`), options et touches comprises, effacé à la fin.

<a id="musee"></a>

### Musée entre parties — conception prévue

Cette extension relève de la [feuille de route](../ROADMAP.md#travail). La restauration d’une partie et la conservation
des découvertes ont des durées de vie différentes. Une suppression de planète doit laisser ses découvertes accessibles.

| Objet | Identité et données à conserver |
|---|---|
| Monde | `Setup.GameId`, niveau, graine, mode, modèle, empreinte et grille. Deux parties de même graine sont distinctes. |
| Espèce | Monde, identifiant local, fondation et branche, parenté, dates et noms. |
| Spécimen | Espèce, individu, parents, génération, date, case, cause, génome et phénotype figés, graine d’apparence et version du format. |
| Événement | Monde, branche, occurrence, pas, type, sujet, lieu, espèces et mesures utiles. |

- Capturer l’événement avant élagage des registres. Pour le dernier représentant, vérifier les décès groupés.
  `RememberDeath` lit un effectif actualisé périodiquement. Vérifier le cas d’une extinction entre deux mises à jour.
  Conserver les liens de naissance et de décès, les génomes des vivants, des spécimens
  et des ancêtres d’une innovation. Borner le journal ordinaire en préservant les faits majeurs.
- Importer deux fois le même lot doit donner les mêmes clés et les mêmes effectifs. Un retour en arrière réemploie le
  préfixe commun. Si la suite diverge, distinguer les branches, même si les identifiants locaux sont réutilisés.
- Prévoir deux emplacements alternés avec numéro de génération, contrôle de lecture et reprise des lots non confirmés.
  Préserver la dernière copie valide et les données trop récentes. L’échec d’archivage doit laisser la partie jouable.
- Le codex doit retrouver un fossile sans interroger le monde actif. Afficher son corps figé ou un substitut 3D
  si une définition manque. Vérifier la réouverture, les doublons, les dispositions inversées et l’écriture interrompue.

<a id="interface"></a>

## Interface et commandes du joueur

| Sujet | Responsabilité |
|---|---|
| Gestes | `AEvoPlayerController` traduit la souris, les touches et la manette, et décide qui répond le premier : un écran, l’outil, un animal, le sol. Ses fonctions Blueprint sont des relais vers ses trois composants, que le C++ interroge directement. |
| Ce que le joueur regarde | `UEvoSelectionComponent` : case sous la souris, animal, espèce, carte affichée, et le chemin de la caméra jusqu’à eux. |
| L’outil en main | `UEvoToolComponent` : outil, visée, enjeux, confirmation, trait en cours, carte allumée. Ce que le geste fait à la planète et ce qu’il coûte restent dans `UEvoPowerSubsystem`. |
| Les écrans | `UEvoScreensComponent` : HUD, pause, ligne qui répond au joueur. |
| HUD | `UEvoHUDWidget` tient les bords de l’écran : barres, plateau, nouvelles, observation. `BlocksPlanetAt` protège les clics. `UEvoTipWidget` suit la souris et explique la pièce qui répond à `ReadTip`. |
| Ce qui est accroché au monde | `UEvoWorldLayerWidget` : repères des troupeaux, signes, viseur, cartes d’un animal, d’un lieu, d’un enjeu. Il lit son état dans `FEvoLayerState` et prévient le HUD par des délégués. |
| Pages | `UEvoPagesWidget` ouvre une page à la fois, la construit à sa première ouverture et garde le chemin du retour. Échap ou `BackButton` revient d’un niveau. `CloseButton` retourne au monde. |
| Clavier et manette | `UEvoScreenWidget`, base des menus et des pages : première pièce, déplacements bornés à l’écran, retour à la pièce d’où l’on vient. Le reste est la navigation de Slate. La planète se joue à la souris et au clavier ; une flèche donne les touches à la page ouverte. Common UI n’apporterait rien de plus à une seule couche de pages et un seul joueur : le reconsidérer pour une version console. |
| Saisie | `IMC_Planet` donne les touches du premier jour. `UEvoInputSettings` garde celles que le joueur change (Enhanced Input, `EvolutionKeys.sav`) et dit ce qu’est devenue chaque demande. Les touches d’avant Enhanced Input y sont recopiées une fois, attendent leur action si elle manque, et ne quittent les options qu’une fois relues sur le disque. Dans un texte, `UEvoInputSettings::Word` donne la touche du joueur : ne jamais l’écrire en dur. La vraie pause laisse passer `IA_Cancel`. Espace arrête uniquement la simulation. |
| Options | `UEvoOptions` est le `UGameUserSettings` du projet. La fenêtre, les images par seconde et la qualité sont celles du moteur, le reste s’y ajoute. Un changement de format du moteur ne remet à zéro que sa part. |
| Outils | `UEvoToolTrayWidget` lit `Shelf` et `Order`. `UEvoPowerAction::GetSettings` expose les réglages. `DescribeStakes` explique les conséquences. `UEvoAimWidget` projette via `FEvoProjector`. |
| Animaux et lieux | `UEvoCensusSubsystem` fournit les nombres. `EvoTell` décrit les lieux sans montrer de numéro de case. `EvoTraitWords` traduit chaque nouveau caractère. `EvoNames` ne doit pas consommer le hasard de la simulation. |
| Portraits et cartes | `UEvoPortraitSubsystem` photographie dans une scène d’aperçu. Renouveler les demandes d’image à chaque actualisation. `FEvoGlobePainter` peint la carte de `UEvoMiniPlanetWidget`. Pour les sommets Slate, utiliser `GenericWhiteBox` et `ToFColor(true)`. |
| Livre et nouvelles | `UEvoNewsSubsystem::Write` formule les nouveaux événements. `UEvoBookWidget` réunit recherche, chronique, collection et planète. `UEvoTimeline` trace les événements. |

Pour retrouver un écran et son widget, voir [le guide de l’interface](INTERFACE.md).
