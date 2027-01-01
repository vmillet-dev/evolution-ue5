# Tenir 144 images par seconde

[État](#etat) · [Mesurer](#mesurer) · [Où va le temps](#couts) · [Décisions](#decisions) · [Complexité](#complexite) · [Écarts au moteur](#moteur) · [Carte figée](#carte) · [Autre fil](#parallele)

**Objectif.** 2 000 animaux à 144 images par seconde (6,94 ms par image), sans perdre de fonction ni de facteur évolutif.
Il est tenu en moyenne dans toutes les vues et à toutes les vitesses. La vitesse ×100 n’est pas atteinte : la planète avance alors
entre ×49 et ×74. Lever cette limite demande le [calcul sur un autre fil](#parallele), reporté.

<a id="etat"></a>

## État au 31 décembre 2026

Paquet Development, graine 8919 sur sol fertile, quinzième minute, 1600 × 900, Ryzen 7 9800X3D et RTX 5070 Ti. Six séries, l’ancienne version (`3196a24`) et
la nouvelle l’une après l’autre, dans un ordre qui alterne. 1 997 animaux en moyenne, jamais moins de 1 966.

| Vue | Vitesse | Avant | Après | 95 % sous | 99 % sous | Vitesse réelle |
|---|---|---|---|---|---|---|
| Orbite | ×1 | 4,20 ms | 4,24 ms, **236 images/s** | 5,1 ms | 5,7 ms | ×1 |
| Mi-hauteur | ×1 | 4,12 ms | 4,23 ms, **237 images/s** | 5,1 ms | 5,5 ms | ×1 |
| Sol | ×1 | 4,04 ms | 4,21 ms, **238 images/s** | 5,1 ms | 5,4 ms | ×1 |
| Orbite | ×100 | 6,56 ms | 6,63 ms, **151 images/s** | 7,7 ms | 8,5 ms | ×56 → ×54 |
| Mi-hauteur | ×100 | 6,61 ms | 6,62 ms, **151 images/s** | 7,6 ms | 8,5 ms | ×64 → ×62 |
| Sol | ×100 | 6,66 ms | 6,63 ms, **151 images/s** | 7,8 ms | 9,2 ms | ×65 → ×62 |

À ×100, l’image vise 144 images/s en moyenne et tout le temps gagné va à la simulation : une image sur vingt dépasse alors 6,94 ms, et la vitesse
atteinte va de ×49 à ×74 d’une série à l’autre.

La consolidation de fin décembre coûte un peu : 0,013 ms par pas (1,9 %, dans les six séries), dont un tiers est le directeur du récit, appelé à pas
fixes au lieu de l’être à chaque image, et la moitié la décision d’un animal, séparée en perception, jugement et action. Les calculs en flottants
exacts ne coûtent rien au pas, et 0,06 ms par image près du sol.

La vue de mi-hauteur regarde la mer de cette planète : au-dessus d’une forêt, une image coûte autant que depuis l’orbite (`Arbres`).

| Mesure à 2 000 animaux | Valeur |
|---|---|
| Un pas de simulation | 0,70 ms en moyenne (paquet) |
| dont animaux · champs · nourritures · climat · statistiques | 0,44 · 0,13 · 0,04 · 0,03 · 0,03 ms |
| Une naissance, du génome au corps | 1,2 µs |
| Ouvrir une planète, sans son décor | 8 ms depuis le 1/1/2027 (5 avant) : le [lieu de naissance](MONDE.md#climat) du troupeau se juge sur neuf cases à la ronde |
| Garder un moment | 0,5 ms prises au jeu, le premier d’une session compris, sur le disque en 0,5 s, 1,5 Mo |
| Un animal en mémoire | 1 464 octets |
| Première ouverture d’une page | recherche 27 ms, animal 9, comparaison 8, arbre 7, espèce 5, les autres sous 1,2 ; ensuite 1,7 au plus |

<a id="mesurer"></a>

## Mesurer

1. Fermer les autres programmes et l’éditeur. Mesurer l’ancienne version et la nouvelle **en alternance**, trois fois chacune : une mesure isolée
   varie de 20 % avec l’état de la machine. `git worktree add <dossier> <commit>` pose l’ancienne version à côté du projet, à compiler puis à retirer.
2. Lancer les tests `Evolution.Performances` ([comment](TESTS.md#lancer)). `Pas`, `Naissance`, `Planete` et `Pages` se jouent dans l’éditeur, `Images`,
   `Arbres`, `Animaux` et `Mouvement` dans le jeu ([commande](TESTS.md#ligne)). Ils posent eux-mêmes la graine, les animaux, les caméras et la vitesse. Ces quatre-là comptent les animaux à chaque
   image et refusent un relevé qui s’écarte de 2 000. Les chiffres s’ajoutent à `Saved/Automation/Telemetry/Performances.csv`.
3. Pour savoir d’où vient un écart, ouvrir une trace dans **Unreal Insights** : lancer le jeu avec `-trace=cpu,gpu,frame,bookmark` et filtrer les
   minuteurs sur `Evo_`. Chaque système y a son nom, le pas (`Evo_StepTotal`, `Evo_StepCreatures`), l’affichage (`Evo_DrawCreatures`,
   `Evo_ColourTerrain`, `Evo_HUD`) et les sauvegardes (`Evo_WriteMoment`). Le canal `stacksampling` dit quelle fonction coûte dans un système.
4. Regarder la moyenne, la valeur sous laquelle passent 95 % des images et les pires. Une moyenne juste cache un à-coup.
5. Pour deux rendus d’une même version, préférer une mesure qui les alterne dans la même partie : `Arbres` compare la flore du jeu à celles [à l’essai](Art/FLORE.md#essai), s’il y en a,
   `Animaux` ceux du jeu à la [peau entière](Art/UNIVERS.md#mesure-a1), et à un monde sans animal, `Mouvement` les animaux avec et sans leurs ressorts. Chaque cas des deux premiers, et le premier de `Mouvement`, passe deux
   fois : l’écart entre ses passages est le bruit. `Arbres` et `Animaux` verdissent la planète avant chaque vue : dans le monde habituel de la mesure, les 2 000 animaux ont tout brouté et les plantes semblent gratuites.
   **Comparer dans une même vue, à quelques secondes d’écart, à l’aller puis au retour**, comme `Arbres` : plus tard, le troupeau est ailleurs, et la première flore d’une vue paie
   sa mise en place. Refaire la mesure dans le même ordre refait la même erreur, jusqu’à 0,3 ms.
6. Vérifier ensuite que la vie n’a pas changé : `Evolution.Regression` ([témoins](TESTS.md#format)).

Ces mesures passent par l’éditeur, qui ajoute ses contrôles et, de loin en loin, une image de 17 ms : le ramasse-miettes, dont 7 ms de Python absentes
d’un jeu livré. Comparer deux versions reste juste. Pour un chiffre absolu, mesurer un paquet Development, qui contient les tests (Shipping n’en a aucun) :

```powershell
$espace = Join-Path $env:TEMP "evolution-mesure"; Remove-Item $espace -Recurse -Force -ErrorAction SilentlyContinue
& "<paquet>\evolution.exe" -windowed -ResX=1600 -ResY=900 -UserDir="$espace" -ExecCmds="Automation SetFilter All;RunTests Evolution.Performances;Quit" -TestExit="Automation Test Queue Empty"
```

Ne jamais comparer un chiffre du paquet à un chiffre de l’éditeur.

<a id="couts"></a>

## Où va le temps

À ×1, un pas ne coûte que 0,1 ms par image : l’affichage fait presque tout. À ×100, il faudrait 1 000 pas par seconde, soit 7 par image.
L’affichage occupe environ 3,5 ms du fil principal et le reste laisse cinq pas. Le coût du pas est réparti sur des dizaines de petites
fonctions : aucune correction isolée ne le divisera encore par deux.

Ce qui a compté, et qu’il ne faut pas défaire sans mesurer :

- **Les objets instanciés restent hors de l’éclairage par rebond** (`UEvoInstancedMeshComponent`). Chaque plante et chaque morceau d’animal
  y entrait, jusqu’à 88 ms par image près du sol.
- **Les animaux sont posés et assemblés en parallèle**, et seules les instances utiles partent à la carte graphique.
- **La flore et les couleurs du terrain partent en plusieurs images.** Le terrain renvoyait d’un bloc tous ses sommets toutes les 0,35 s, soit
  deux images de 10 à 15 ms de suite. Ses 20 morceaux partent maintenant sur 0,2 s (`ColorRefreshSpread`), et seulement s’ils ont changé.
  Un geste du joueur et un changement de carte s’affichent toujours d’un coup.
- **Les repas d’un corps sont gardés** (`GetMeals`), et un animal tient dans 1 464 octets : tous passent par les caches du processeur à chaque pas.
- **Les ressorts des corps et la netteté de leurs pièces** ([d’une chose à l’autre](PLANS_DU_CORPS.md#mouvement)) coûtent au plus 0,2 ms par image : ceux d’un animal
  au repos ne calculent presque rien.
- **Les pages naissent à leur première ouverture.** Le HUD fait 1 074 pièces en 19 à 35 ms, au lieu de 4 929 en 62 à 66 ms.

<a id="decisions"></a>

## Décisions du propriétaire (22 décembre 2026)

1. **Fluidité avant vitesse** à ×10 et ×100. Le jeu vise 144 images/s et donne le reste à la simulation (`TargetFrameRate` dans
   `DA_SimulationConfig > Time`, 0 pour l’ancien choix).
2. **Pas d’éclairage par rebond** pour les plantes et les animaux. `evo.IndirectLighting 15` montre l’ancien rendu.
3. **Interface redessinée à chaque image.** L’option d’Unreal qui ne redessine que les changements (0,65 ms de moins) reste éteinte.
4. **Simulation à côté de l’affichage** : [reportée](#parallele).

<a id="complexite"></a>

## Complexité du code

Au 22 décembre 2026. N animaux (2 000), C cellules (2 562), S espèces, F nourritures, G gènes, A animaux dans la cellule et ses voisines, V cellules en vue.

| Classe et méthode | Complexité | Fréquence | Remarque |
|---|---|---|---|
| **`UEvoSimulation`** | | | Toute la simulation, un fichier par sujet |
| `UpdateCreatures` et ses parties (`AgeCreature`… `SettleStep`) | O(N) + décisions | chaque pas | Le poste principal, reste sur un seul fil |
| `ChooseDestination` | O(V · (F + A)) | par animal qui décide (~37 par pas) | 1,7 µs l'appel |
| `TryHunt`, `FindMate` | O(A), × G pour la parenté | par chasse, par essai de naissance | Devient O(N²) si tous se massent |
| `TryReproduce` | O(G) + `FindMate` | ~415 par pas | S'arrête tout de suite au plafond de population |
| `PrepareCreatures` | O(N · facteurs) | chaque pas | En parallèle |
| `RemoveDeadCreatures` | O(N) | seulement s'il y a un mort | Déplace 2,9 Mo |
| `UpdatePlants`, `UpdateFoods` | O(C), O(C · F) | tous les 2 pas | En parallèle |
| `UpdateClimate`, `UpdateTrees` | O(C) | tous les 3 et 10 pas | |
| Champs : jour, vent, météo, sol, bruit | O(C) | cadence de chaque champ | Météo × fronts, sol × matières |
| `AdvanceScent` | O(odeurs · C) | selon sa cadence | Une odeur par fil |
| `UpdateEcology` | O(N · A) | 1 s | Infections, dispersion |
| `DetectMigrations` | O(déplacés²) | 1 s | À surveiller si N monte |
| `UpdateStatistics` | O(N · (G + traits)) | 1 s | |
| `UpdateSpeciation` | O(C + Nₛ · G), pire cas O(Nₛ²) | 12 s | Nₛ : animaux de l'espèce ; 0,7 ms l'appel |
| **`UEvoGenomeConfig`** : `Mutate`, `Recombine`, `ComputePhenotype` | O(G + traits) | par naissance | |
| **`UEvoCreatureRendererComponent`** | O(N + morceaux visibles) | chaque image | En parallèle, 0,8 à 1,6 ms |
| **`UEvoVegetationComponent`** | O(C · emplacements) | étalé sur 12 étapes | |
| **`UEvoGroundCoverComponent`** | O(cellules proches) | quand la caméra bouge | |
| **`UEvoPlanetTerrainComponent`** : couleurs | O(C) | 0,35 s | |
| **`UEvoCellParticlesComponent`** : `Select` | O(C) | 0,3 s | |
| **Interface** (`UEvoHUDWidget`, livre) | O(N + S + G) | 0,2 s, ou page ouverte | 0,3 ms par image et 0,4 à 0,9 ms du fil de jeu |
| **Pouvoirs, édition, relief** | O(C) ou O(C + N) | à l'action du joueur | |

<a id="moteur"></a>

## Optimisations qui s’écartent du moteur

Comparées à la solution d’Unreal 5.9 le 30 décembre 2026, à charge égale : mêmes sommets, mêmes couleurs, travail du rendu compris. À chaque
nouvelle version du moteur, lancer `Evolution.Rapide.Moteur` et refaire la mesure avant de garder ou de remplacer.

| Sujet | Choix | Mesure |
|---|---|---|
| Relief et couleurs du terrain | `UProceduralMeshComponent`, 20 morceaux | 230 400 sommets. Création : 20 ms contre 64 ms avec `UDynamicMeshComponent`. Toutes les couleurs, fil du jeu puis rendu : 2,9 + 13,5 ms contre 6,2 + 3,8 ms. Le total nous est défavorable, mais un morceau à la fois ne coûte que 0,1 + 1,1 ms, sur deux fils. |
| Corps des portraits | Tampons du maillage remplis directement | 26 900 sommets : 0,7 ms du fil de jeu, contre 6,7 ms avec `BuildFromMeshDescriptions` après 45 ms de description. |
| Écriture d’une planète | `SaveGameToMemory` hors du fil de jeu, ramasse-miettes retenu | 15 ms qui coûteraient une image. L’objet est créé pour l’écriture et n’a aucun autre lecteur. |
| Particules des cases, faune d’ambiance | Instances déplacées par le processeur | Les retirer toutes gagne 0,18 ms par image en orbite, 0,32 à mi-hauteur, 0,44 au sol, sur 4,0 à 4,5. Niagara ne peut pas gagner davantage. |

Une cinquième a été retirée après mesure : ne pas renvoyer la position du terrain quand seules ses couleurs changent. En orbite et au sol, à ×1 et ×100,
et à l’arrêt en orbite, avec ou sans elle, l’image moyenne et celle de la carte graphique sont les mêmes. L’étalement des couleurs faisait tout le gain.

Un nouvel effet se crée dans Niagara et se branche sur `OnEffectStarted` du Blueprint de l’effet. Activer alors le plugin
dans `evolution.uproject`.

<a id="carte"></a>

## Quand la carte graphique se fige

`r.Lumen.DiffuseIndirect.AsyncCompute=0` ([DefaultEngine.ini](../Config/DefaultEngine.ini)) n’est pas une optimisation, c’est la parade à un défaut du moteur. Par défaut, Unreal calcule l’éclairage
par rebond en même temps que les ombres. À l’ouverture d’un monde, la carte se bloque alors parfois (`DXGI_ERROR_DEVICE_HUNG`) dans le tri des ombres des objets sans Nanite, `CullPerPageDrawCommandsCs`, et le jeu
s’arrête. Le défaut est signalé depuis la version 5.8, [avec ce calcul](https://forums.unrealengine.com/t/ue-5-8-2-dx12-repeated-device-hung-crashes-in-nanite-vsm-shortly-after-map-load-on-rtx-4080-super/2836649)
et [avec cette parade](https://forums.unrealengine.com/t/5-8-4-gpu-hang-dxgi-error-device-hung-in-nanite-micropolyrasterize-with-lumen-on-async-compute/2857439), sans réponse d’Epic.

Compté le 1er janvier 2027 en créant 129 planètes dans le paquet Shipping, dont 86 en alternant la parade et le réglage du moteur (RTX 5070 Ti, pilote 616.56) :

| Version | Réglage | Blocages |
|---|---|---|
| Monde avec régions humides et sèches | celui du moteur | 5 sur 31 |
| La même | le nôtre | 0 sur 58 |
| La même, avec la naissance au cœur des terres vertes et le matin | le nôtre | 0 sur 15 |
| Précédente (`39c5029`) | celui du moteur | 0 sur 25 |

La parade coûte 0,44 ms de carte graphique par image. L’image moyenne passe de 5,92 à 6,12 ms en orbite et de 5,65 à 6,05 ms au-dessus d’une prairie ; ailleurs, l’écart va de −0,11 à +0,18 ms. Mesuré avec
`Arbres` et 2 000 animaux, sans fenêtre, deux séries de chaque en alternance : le repère de 6,94 ms est tenu dans toutes les vues.

À chaque nouvelle version du moteur, retirer la ligne et créer une vingtaine de planètes dans le paquet Shipping : un seul blocage, et elle revient. Le blocage laisse une trace `.nv-gpudmp` dans
`Saved/Crashes`, et un événement `nvlddmkm` 153 dans le journal Système de Windows. Ni l’éditeur ni les tests automatisés ne l’ont montré.

<a id="parallele"></a>

## Simulation sur un autre fil · décision reportée

**Ne pas démarrer sans nouvelle décision du propriétaire.** Le gain attendu de ×85 à ×95 est une estimation.
La priorité reste la fluidité. Un fil permanent copiant l’intégralité du monde à chaque image a été écarté.

La piste étudiée consiste à démarrer le calcul en fin de tick du monde, pendant que l’interface et le moteur travaillent.
Le prochain lecteur attendrait la fin du pas en cours. Aucun accès concurrent à l’état mutable n’est permis.

1. Isoler le calcul d’un pas. Lire les réglages en amont et différer les notifications dans leur ordre d’émission.
   Une règle Blueprint active doit permettre le retour au fil principal. Un objectif atteint doit être jugé avant le pas suivant.
2. Les lecteurs passent par `UEvoSimulation::Get` et `AEvoPlanet::GetSimulation`. Seul `UEvoSimulationSubsystem` fait avancer
   la planète jouée. Identifier les lectures directes avant de déplacer le calcul.
3. Attendre la fin du travail avant sauvegarde, changement de monde, collecte mémoire et fermeture. Garder le suivi
   de caméra indépendant du travail en cours. Ajuster ensuite le budget de calcul par image.
4. Comparer les mêmes graines et gestes avec et sans exécution parallèle. Vérifier les interruptions, la pause,
   les pouvoirs, les objectifs, les changements de niveau et les reprises. Contrôler aussi les images lentes.
   Un premier résultat supérieur à ×80 réels à 144 images/s de moyenne constituerait un jalon mesuré.
   La cible finale reste ×100 effectif. Évaluer une copie légère des créatures uniquement si les mesures le justifient.
