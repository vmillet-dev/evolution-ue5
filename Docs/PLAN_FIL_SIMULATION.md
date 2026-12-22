# Plan : la simulation à côté de l'affichage

Rédigé le 22/12/2026, après [PERFORMANCES.md](PERFORMANCES.md). **Rien n'est encore codé.** Chantier
reporté par le propriétaire le 22/12/2026 : ne pas le commencer sans sa demande.

## But

À ×100 avec 2 000 animaux, le jeu tient 144 images par seconde mais n'avance qu'à ×41–×50 réels. Il faudrait 6,94 pas par image, il en
passe 3. Le but est d'approcher ×100 **sans changer un seul résultat** : mêmes graines, mêmes sommes de contrôle.

## Où passe une image à ×100

Fil principal, 1 997 animaux, mi-hauteur (`frames_profile.txt`, 22/12/2026) :

| Travail | Temps | Lit la simulation ? |
|---|---|---|
| Pas de simulation | 2,0 ms | c'est elle |
| Reste du tick du monde : créatures (1,56 ms), flore, terrain, particules, envoi des instances | 2,2 ms | oui |
| Interface et moteur, après le tick du monde | 2,1 ms | presque jamais (rafraîchissement toutes les 0,2 s) |

Aujourd'hui tout se suit. Or, pendant 2,1 ms, personne ne regarde la simulation. À 144 images par seconde, si elle tournait dès que
l'affichage a fini de la lire, elle aurait 6,94 − 2,2 = **4,7 ms par image au lieu de 2 à 2,5**.

## Solution proposée : une fenêtre partagée

1. À la fin du tick du monde (`FWorldDelegates::OnWorldTickEnd`, après le ramasse-miettes), les pas de l'image partent sur un autre fil.
2. Le fil principal continue : interface, moteur, attente de la carte graphique.
3. Dès que quelqu'un demande la simulation (`UEvoSimulationSubsystem::Get`, `AEvoPlanet::GetSimulation`), on attend la fin du pas en
   cours, et les pas s'arrêtent là pour cette image. Le lecteur trouve le monde entre deux pas, comme aujourd'hui.

Il n'y a jamais deux fils sur le même état : pas de copie du monde, et les 42 commandes, les 45 accès directs et les 89 lectures du reste du
jeu ne changent pas. J'ai vérifié que personne ne garde la simulation d'une image à l'autre sans repasser par ces deux fonctions ; seuls
les 61 appels directs à `GetSubsystem<UEvoSimulationSubsystem>` sont à convertir.

**Gain attendu (estimation, à mesurer)** : 4,7 ms à 0,73 ms le pas, soit 6 pas par image, donc environ **×85 à ×95**.

### Si cela ne suffit pas

Donner à l'affichage des créatures sa propre copie légère (position, état, corps) sort 1,56 ms de lecture de la fenêtre : environ
6,2 ms, 8 pas, donc ×100 avec un peu de marge. C'est plus de code et un coût de copie : à décider sur mesure, après la première partie.

### Écarté : un fil permanent avec une copie complète du monde

Il faudrait copier animaux, espèces, champs et événements à chaque image, réécrire tous les lecteurs et mettre les commandes en file. Le
gain ne serait guère meilleur que la fenêtre plus la copie des créatures.

## Ce qui peut casser

| Risque | Parade |
|---|---|
| Un pas prévient le journal, les objectifs ou un Blueprint (7 délégués) : interdit hors du fil principal | Les messages sont gardés et envoyés, dans l'ordre, quand le fil principal reprend la main |
| Un défi est jugé pendant un pas, sur les statistiques | En défi, le lot s'arrête à ce pas et le jugement a lieu avant le suivant : même résultat qu'aujourd'hui |
| Le journal écrirait sa phrase quelques pas trop tard | Vérifier que `DescribeEvent` ne lit que l'événement ; sinon garder la phrase avec lui |
| Un facteur d'environnement écrit en Blueprint (`ComputeCellValue`) | S'il y en a un, les pas restent sur le fil principal, comme aujourd'hui |
| Réglages de console lus pendant un pas (croissance, métabolisme, mutations) | Lus une fois avant le lot |
| Ramasse-miettes, changement de niveau, sauvegarde, fermeture | Attendre la fin du lot avant chacun |
| Animal suivi : le HUD relit sa position à chaque image et fermerait la fenêtre trop tôt | Garder la position calculée pendant le tick du monde |
| L'interface attend un pas, toutes les 0,2 s | Un pas dure 0,7 ms, 3 ms au pire : à surveiller dans les images lentes |

## Étapes

Un commit par étape, chacune annulable. `evo.SimulationThread 0|1` permet de revenir au fonctionnement actuel à tout moment.

- [ ] **1. Un pas qui ne dépend plus du fil principal** : réglages lus avant le lot, messages gardés, pause demandée par un drapeau. Tout
  tourne encore comme avant.
- [ ] **2. La porte** : `Get` et `GetSimulation` attendent le lot ; les 61 appels directs sont convertis ; les pas passent à la fin du tick du
  monde, toujours sur le fil principal. Un mode de contrôle signale toute lecture qui contourne la porte.
- [ ] **3. L'autre fil** : le lot part dans une tâche.
- [ ] **4. Le temps donné aux pas** : `ComputeFrameBudget` compte la fenêtre, plus la somme des deux travaux.
- [ ] **5. Mesures**, puis décision sur la copie des créatures.

## Vérification

À chaque étape : `BenchParallel.ps1` contre 7E2 (30 graines, 30 rejeux identiques), `ChecksParallel.ps1`, `camera_check.txt` (la partie affichée finit
sur la somme de contrôle de la partie sans affichage).

À partir de l'étape 3, en plus : un script qui lance à ×100 des pouvoirs, des sauvegardes, des pauses et des changements de niveau pendant les
pas, répété plusieurs fois, car une erreur entre deux fils ne se montre pas à chaque essai. Puis `frames_quick.txt` avant et après.

**Réussi si** ×100 dépasse ×80 réels à 144 images par seconde de moyenne, sans plus d'images lentes qu'aujourd'hui (environ 15 % à ×100).

## À faire en même temps

Le découpage de l'en-tête `EvoSimulationSubsystem.h` (1 360 lignes, 355 méthodes) se ferait bien à l'étape 2, qui oblige déjà à trier ce que
le reste du jeu lit et commande.
