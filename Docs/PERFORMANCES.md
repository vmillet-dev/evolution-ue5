# Performances : état avant et après (22/12/2026)

Objectif : 2 000 individus à 144 images par seconde (6,94 ms par image), sans perdre de fonction ni de facteur évolutif.
Ces mesures ont été faites le 22 décembre 2026. Pour choisir les références actuelles, voir le [guide des tests](TESTS.md).
Le [calcul sur un autre fil](#parallele) est une piste reportée.

## Résultat

**L'objectif est tenu en moyenne dans toutes les vues mesurées et à toutes les vitesses. La vitesse ×100, elle, n'est pas atteinte :
le jeu avance alors à ×41–×50 réels** (×33 en orbite et ×10 au sol avant). La case de la roadmap reste donc ouverte.

Même monde avant et après : graine 8919 sur sol fertile, minute 15, 1 997 animaux, 1600 × 900, Ryzen 7 9800X3D et RTX 5070 Ti.

| Vue | Vitesse demandée | Avant (`ae9083f`) | Après | Vitesse réelle avant → après |
|---|---|---|---|---|
| Mi-hauteur | ×1 | 7,16 ms, 140 images/s | 3,77 ms, **265 images/s** | ×1 |
| Sol | ×1 | 52,4 ms, 19 images/s | 3,51 ms, **285 images/s** | ×1 |
| Orbite | ×100 | 25,7 ms, 39 images/s | 6,27 ms, **159 images/s** | ×33 → ×41 |
| Mi-hauteur | ×100 | 25,6 ms, 39 images/s | 6,29 ms, **159 images/s** | ×34 → ×46 |
| Sol | ×100 | 84,0 ms, 12 images/s | 6,22 ms, **161 images/s** | ×10 → ×50 |

- Orbite à ×1 : 234 images/s après. La mesure d'avant manque dans ce monde ; dans l'autre monde d'essai elle était de 103 images/s.
- ×10, mesuré après seulement : 228 / 257 / 278 images/s (orbite, mi-hauteur, sol), vitesse demandée atteinte.
- 2560 × 1440, après : 197 / 225 / 229 images/s à ×1, 159 à 160 à ×100.
- **Ce sont des moyennes.** Images plus lentes que 6,94 ms : environ 2 % à ×1 et 15 % à ×100, contre 100 % avant à ×100. Les pics
  de 10 à 15 ms relevés ce jour-là sont corrigés depuis : voir *Images isolées*.

Coût d'un pas de simulation à 1 997 animaux :

| Système | Avant | Après |
|---|---|---|
| Créatures (décisions, repas, déplacements, naissances) | 0,751 ms | 0,446 ms |
| Plantes et nourritures | 0,135 | 0,049 |
| Champs (lumière, vent, météo, odeurs, chaleur) | 0,133 | 0,125 |
| Climat | 0,032 | 0,030 |
| Statistiques, spéciation, arbres | 0,039 | 0,037 |
| **Pas complet** | **1,090 ms** | **0,687 ms (−37 %)** |

## Où était le goulot au-delà de 2 000 individus

Ce n'était pas d'abord la simulation, mais l'affichage. À ×1, un pas ne coûte que 0,1 ms par image en moyenne.

1. **Près du sol : la carte graphique.** Chaque plante et chaque morceau de créature entrait dans l'éclairage indirect (Lumen) et ses
   champs de distance, jusqu'à 88 ms par image.
2. **De loin : le fil principal et celui du rendu.** Les créatures étaient posées, assemblées et envoyées une par une (4,7 à 10 ms),
   la flore mise à jour d'un bloc, les limites des maillages recalculées à chaque image.
3. **À ×100 : la simulation**, qui prenait ses 9 ms à chaque image, quoi que l'affichage laisse.

## Ce qui a été corrigé

| Commit | Correction | Effet principal |
|---|---|---|
| Perf 1 `b5d1296` | Maillages instanciés hors de l'éclairage indirect (`UEvoInstancedMeshComponent`, réglable) | Sol à ×1 : 35,2 → 5,7 ms (autre monde d'essai) |
| Perf 2 `8962d6f` | Créatures posées et assemblées en parallèle ; seules les instances utiles sont envoyées | Orbite à ×1 : 10,1 → 4,9 ms |
| Perf 3 `e50fd90` | Flore étalée sur plusieurs images, limites fixes, blocs identiques non renvoyés | Moins d'à-coups : 95 % des images sous 5,4 ms à ×1 |
| Perf 4 `c6cddf1` | Plantes, nourritures, odeurs, environnement et chaleur en parallèle ; repas gardés par corps ; un animal passe de 3 360 à 1 464 octets dans le tableau | Pas : 1,09 → 0,73 ms |
| Perf 5 `1537a93` | Lectures répétées de pointeurs d'objets supprimées | Pas : 0,73 → 0,69 ms |
| Perf 6 `73984ce` | Les pas prennent le temps que l'image laisse libre, pour viser 144 images/s | ×100 : fluide au lieu de saccadé |

## Rien n'a changé dans l'évolution : vérifications

- Témoin : 30 graines et 30 rejeux **identiques** à la référence 7E2, somme de contrôle comprise.
- 139 corps fixes et leurs articulations : identiques à 7E2, octet pour octet.
- Une partie affichée avec la caméra en mouvement finit sur la même somme de contrôle que sans affichage.
- Autotests réussis : actions, champs, effets des champs, mains, marches, graphe du corps, compromis, édition, chronique, famille,
  recherche, départs. Les anciennes sauvegardes se chargent.
- Captures avant / après : seuls le vent, le pollen et l'éclairage indirect des instances diffèrent.
- Non relancés : l'expérience complète de la voie des pattes (`body_graph.txt`, prévue pour une heure ; son autotest passe) et les
  captures des écrans du livre et de la lignée, que je n'ai pas modifiés.

## Complexité du code

Le tableau suivant vient de la lecture du code et des mesures du 22 décembre 2026.

N animaux (2 000), C cellules (2 562), S espèces, F nourritures, G gènes, A animaux dans la cellule et ses voisines, V cellules en vue.

| Classe et méthode | Complexité | Fréquence | Remarque |
|---|---|---|---|
| **`UEvoSimulation`** | | | Toute la simulation, un fichier par sujet |
| `UpdateCreatures` et ses parties (`AgeCreature`… `SettleStep`) | O(N) + décisions | chaque pas | Le poste principal, reste sur un seul fil |
| `ChooseDestination` | O(V · (F + A)) | par animal qui décide (~37 par pas) | 1,7 µs l'appel |
| `TryHunt`, `FindMate` | O(A), × G pour la parenté | par chasse, par essai de naissance | Devient O(N²) si tous se massent |
| `TryReproduce` | O(G) + `FindMate` | ~415 par pas | S'arrête tout de suite au plafond de population |
| `PrepareCreatures` (nouveau) | O(N · facteurs) | chaque pas | En parallèle |
| `RemoveDeadCreatures` | O(N) | seulement s'il y a un mort | Déplaçait 6,7 Mo, 2,9 Mo maintenant |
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
| **`UEvoVegetationComponent`** | O(C · emplacements) | étalé sur 12 étapes | Était fait d'un bloc |
| **`UEvoGroundCoverComponent`** | O(cellules proches) | quand la caméra bouge | |
| **`UEvoPlanetTerrainComponent`** : couleurs | O(C) | 0,35 s | |
| **`UEvoCellParticlesComponent`** : `Select` | O(C) | 0,3 s | |
| **Interface** (`UEvoHUDWidget`, livre) | O(N + S + G) | 0,2 s, ou page ouverte | 0,3 ms par image avec 2 000 animaux, et 0,4 à 0,9 ms du fil de jeu (refonte, 12/2026) |
| Construction du HUD, puis d’une page | pièces de l’écran | au départ, puis à la première ouverture | 1 074 pièces en 19 à 35 ms, au lieu de 4 929 en 62 à 66 ms avec toutes les pages. Une page : 12 ms en moyenne, 29 ms pour le livre (30/12/2026) |
| **Pouvoirs, édition, relief** | O(C) ou O(C + N) | à l'action du joueur | |

## Ce qui bloque encore à ×100

×100 demande 1 000 pas par seconde, soit 6,94 pas par image à 144 images/s. L'affichage occupe environ 3,7 ms du fil principal, il reste
donc 3,2 ms : 4 pas à 0,7 ms. Le coût du pas est maintenant réparti sur des dizaines de petites fonctions ;
aucune correction isolée ne le divisera encore par deux.

La piste sérieuse est de faire tourner la simulation à côté de l'affichage, pendant que personne ne la lit :
[simulation sur un autre fil](#parallele) (étapes, risques, gain attendu ×85 à ×95). Rien n'est encore codé.

## Images isolées de 10 à 15 ms : cause et correction (22/12/2026)

Trouvées dans une trace Unreal Insights : deux images lentes de suite, exactement toutes les 0,35 s.

- **Cause.** Le terrain recalculait ses couleurs toutes les 0,35 s et renvoyait d'un bloc tous les sommets de la planète, même inchangés :
  ~5 ms sur le fil principal, puis ~10 ms sur le fil de rendu, que l'image suivante attendait. En pause, rien n'est recolorié et aucune
  image ne dépasse 5,2 ms.
- **À ×100, une troisième image lente** suivait : le budget des pas voyait le fil de rendu en retard et donnait aussitôt plus de temps à la
  simulation.
- **Correction.** Les 20 morceaux du terrain partent sur 0,2 s (`ColorRefreshSpread`, 0 = l'ancien envoi) ; ceux dont les couleurs n'ont pas
  changé ne partent pas ; de nouvelles couleurs ne refont plus les ombres de la planète. Un geste du joueur et un changement de carte
  s'affichent toujours d'un coup. Le budget des pas ignore un retard isolé.

Même session, 1 997 animaux, ancien code puis nouveau (orbite / mi-hauteur / sol) :

| | Image la plus lente sur cent | Images de plus de 9 ms | Vitesse réelle |
|---|---|---|---|
| ×1 | 11,5 / 11,8 / 11,4 → **5,8 / 5,6 / 5,8 ms** | 2 % → **0 %** | ×1 |
| ×100 | 13,8 / 13,9 / 12,8 → **8,6 / 8,6 / 8,6 ms** | 4 à 5 % → **0,2 à 0,4 %** | ×31 / ×35 / ×35 → ×33 / ×37 / ×39 |

La machine était plus chargée que pour le tableau du haut (0,9 ms le pas au lieu de 0,7) : comparer les deux colonnes d'une ligne, pas les deux
tableaux. À ×100, environ 15 % des images restent entre 6,94 et 9 ms : c'est le temps laissé à la simulation.

Il reste une image d'environ 17 ms, vue une fois par lancement assez long : le ramasse-miettes d'Unreal. Près de 7 ms y viennent de Python,
présent seulement dans l'éditeur, donc absent d'un jeu livré. Non corrigé.

## Décisions du propriétaire (22/12/2026)

1. **Fluidité avant vitesse** à ×10 et ×100 : le jeu vise 144 images/s et donne le reste à la simulation (`TargetFrameRate` = 144 dans
   `DA_SimulationConfig > Time`, 0 = l'ancien choix). La vitesse réelle à ×100 se réglera quand l'affichage et la simulation seront séparés.
2. **Pas d'éclairage par rebond** pour les plantes et les créatures : accepté. `evo.IndirectLighting 15` montre l'ancien rendu.
3. **Interface redessinée à chaque image** : conservé. L'option d'Unreal qui ne redessine que les changements (0,65 ms de moins) reste
   éteinte.
4. **Simulation à côté de l'affichage** ([plan](#parallele)) : reporté.

<a id="moteur"></a>

## Optimisations qui s’écartent du moteur

Chacune a été comparée à la solution d’Unreal 5.9 le 29 décembre 2026. À chaque nouvelle version du moteur, lancer
`Evolution.Rapide.Moteur` et refaire la mesure avant de garder ou de remplacer.

| Sujet | Choix | Mesure |
|---|---|---|
| Relief et couleurs du terrain | `UProceduralMeshComponent`, 20 morceaux | 230 700 sommets. Création : 3,9 ms contre 54,6 ms avec `UDynamicMeshComponent`. Couleurs, fil du jeu puis rendu : 2,8 + 14,4 ms contre 9,0 + 1,8 ms, étalées sur 0,2 s. |
| Ombres du terrain | `SendRenderTransform_Concurrent` ne part pas pour de simples couleurs | Image la plus lente sur cent : 11,5 → 5,8 ms (voir plus haut). |
| Corps des portraits | Tampons du maillage remplis directement | 25 000 sommets : 0,6 ms du fil de jeu, contre 6,0 ms avec `BuildFromMeshDescriptions` après 40 ms de description. |
| Écriture d’une planète | `SaveGameToMemory` hors du fil de jeu, ramasse-miettes retenu | 15 ms qui coûteraient une image. L’objet est créé pour l’écriture et n’a aucun autre lecteur. |
| Particules des cases, faune d’ambiance, effets des pouvoirs | Instances déplacées par le processeur | 0,19 ms par image sur 4,2 ms à 2 000 animaux. Niagara n’y gagnerait rien de visible. |

Un nouvel effet se crée dans Niagara et se branche sur `OnEffectStarted` du Blueprint de l’effet. Activer alors le plugin
dans `evolution.uproject`.

## Refaire les mesures

Chaque système du jeu pose un événement `Evo_…` dans Unreal Insights : le pas (`Evo_StepTotal`, `Evo_StepCreatures`, `Evo_StepClimate`…),
l’affichage (`Evo_DrawCreatures`, `Evo_ColourTerrain`, `Evo_HUD`…) et les sauvegardes (`Evo_WriteMoment`). Lancer le jeu avec
`-trace=cpu,frame,bookmark`, ouvrir la trace dans Unreal Insights et filtrer les minuteurs sur `Evo_`.
Pour savoir quelle fonction coûte dans un système, ajouter le canal `stacksampling`.

Reprendre la même graine, le même pas, la même population, la même caméra et la même résolution.
Isoler l’essai des autres charges. Distinguer éditeur et jeu empaqueté. Avec Unreal Insights, relever le temps du fil de jeu,
du rendu et du GPU, les pas par image, la vitesse effective, la moyenne, le 95ᵉ percentile et les pointes.
Les conditions de `frames_quick.txt` et `step_cost.txt` servent de repères. Vérifier le comportement séparément
avec les [témoins de simulation](TESTS.md#experiences).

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
