# Audit Unreal : ce qui suit les recommandations d'Epic, et ce qui s'en écarte

Écrit le 23/12/2026 sur `main` (`1d7ff28`), après la refonte de l'interface. J'ai lu le code (104 000 lignes de C++), la configuration, les
scripts et les documents, puis comparé avec la documentation officielle d'Unreal 5.9. Rien n'a été compilé ni lancé : voir [Limites](#limites).
La localisation a déjà sa tâche, elle n'est pas traitée ici. Rien n'est inscrit dans la roadmap : c'est à vous de choisir ce qui y entre.

## En bref

Oui, il y a d'autres écarts que la localisation, mais le projet n'est pas bricolé dans son ensemble. La mémoire, les tâches en arrière-plan,
les données, la saisie et les réglages de compilation suivent les usages d'Unreal 5.9. Les écarts se concentrent sur quatre points :

1. **Le jeu n'est vérifié que dans l'éditeur.** Je ne trouve aucune trace d'une version empaquetée, celle qu'un joueur installerait.
2. **L'interface est fabriquée et mise en page par du C++**, alors que votre règle est de tout régler dans l'éditeur.
3. **Des services d'Unreal ont été réécrits à la main** : options, touches, infobulles, tests.
4. **Quatre contournements s'appuient sur le fonctionnement interne du moteur** et peuvent casser quand vous changerez de version d'Unreal.

| N° | Écart | Gravité | Ampleur | Quand |
|---|---|---|---|---|
| 1 | Jeu vérifié seulement dans l'éditeur | Forte | Moyenne | Maintenant |
| 2 | Asset des lentilles rechargé après chaque nettoyage mémoire | Moyenne | Petite | Maintenant |
| 3 | Un asset mal enregistré ne compte pas comme une erreur | Faible | Petite | Maintenant |
| 4 | Écrans et données écrits en C++ | Forte | Grande | Décision avant le prochain écran |
| 5 | Rangées retrouvées par leur nom | Moyenne | Grande | Écran par écran |
| 6 | Contraste et grand texte devinés d'après les couleurs | Moyenne | Moyenne | Au prochain travail sur l'interface |
| 7 | HUD qui place, survole et explique tout lui-même | Moyenne | Grande | Avec la manette, ou avant de nouvelles pages |
| 8 | Options et touches hors des classes du moteur | Moyenne | Moyenne | Avant la première version publique |
| 9 | Interface à la souris seulement | À vous de dire | Grande | Décision |
| 10 | Simulation fabriquée hors de son monde | Moyenne | Moyenne | Avec `PLAN_FIL_SIMULATION.md` |
| 11 | Tests hors du système d'Unreal | Moyenne | Moyenne | Après le n° 1 |
| 12 | Un seul module, dépendances à l'envers | Faible | Moyenne | Après le n° 11 |
| 13 | Quatre contournements du moteur | Moyenne | Moyenne | À chaque changement de version |
| 14 | Effets, matériaux et dégradés en C++ | Faible | Moyenne | Avec la refonte 3D |
| 15 | Peu de garde-fous, mesures maison | Faible | Petite | Au fil de l'eau |

*Gravité :* forte = peut casser le jeu livré ou bloquer votre façon de travailler ; moyenne = coûte à chaque modification ; faible = propreté.
*Ampleur :* petite = quelques lignes ; moyenne = plusieurs fichiers ; grande = un chantier.

## À corriger maintenant

### 1. Le jeu n'est vérifié que dans l'éditeur

`Tools/Build.ps1` ne compile que la cible de l'éditeur, et tous les scripts lancent `UnrealEditor.exe ... -game`. Ni les scripts, ni le journal,
ni la roadmap ne parlent d'empaquetage. Si vous l'avez fait de votre côté, dites-le : ce point change.

Un jeu empaqueté ne lit pas les mêmes fichiers : les assets sont convertis, ceux que rien ne référence peuvent manquer, le code de l'éditeur
disparaît. Plus on attend, plus les pannes s'accumulent. Les mesures de performance sont elles aussi faites avec l'éditeur, pas avec le jeu livré.

**Epic** présente l'empaquetage comme un moyen de vérifier le projet pendant la production. La configuration *Test* est celle du jeu livré, avec
les outils de mesure en plus.

**À faire :** un script `Tools/Package.ps1` (`RunUAT BuildCookRun`, configuration *Test*), puis rejouer quelques scripts `interface_*` et
`frames_quick.txt` sur le jeu empaqueté. Les commandes `evo.*` y existent encore. À refaire à chaque fin de phase.

- Pour la tâche de localisation : rien dans `Config/DefaultGame.ini` ne demande d'embarquer le français (`CulturesToStage`).
- Presque tout le code de test sort de la version livrée. Il y reste environ 1 700 lignes qui ne servent pas (`EvoDevSubsystem`, `EvoBodyProbe`).

### 2. L'asset des lentilles est rechargé après chaque nettoyage mémoire

`UEvoLensSet::Get()` (`EvoLensSet.cpp:88`) charge `DA_Lenses` à la demande, mais personne ne le retient. Or le terrain le demande toutes les
0,35 s (`EvoPlanetTerrainComponent.cpp:478`). Après chaque passage du ramasse-miettes, environ une fois par minute par défaut, l'asset et ses
pictogrammes sont donc relus d'un coup sur le fil du jeu. L'éditeur ne le montre pas, car il garde tous les assets chargés.

C'est un à-coup possible, pas un risque de plantage : les images déjà affichées sont retenues par ailleurs. Sa durée n'est pas mesurée.

**À faire :** le retenir dans `UEvoGameInstance`, comme `DA_UIStyle` l'est déjà (`EvoGameInstance.h:90`). Deux lignes.

### 3. Un asset mal enregistré ne fait pas échouer la génération

`FEvoContentBuilder::SaveAsset` écrit « FAILED to save » dans le journal (`EvoContentBuilder.cpp:252`) sans augmenter le compteur d'erreurs. La
commande peut donc se terminer comme si tout allait bien. **À faire :** compter cet échec.

## L'interface

### 4. Les écrans et les données sont écrits en C++, pas dans l'éditeur

4 500 lignes de C++ fabriquent les 55 Widget Blueprints. Les couleurs, les tailles et la police de `DA_UIStyle` sont **recopiées** dans chaque
widget à ce moment-là : changer le style oblige à tout régénérer, et `-Force -Only=Widgets` efface vos retouches. Les données suivent le même
chemin : `BuildGameplayData` décrit gènes, pouvoirs et niveaux dans une seule fonction de 2 314 lignes.

L'origine est sans doute pratique : un agent ne peut pas écrire à la main un `.uasset`, qui est un fichier binaire.

**Epic**, avec son plugin *Common UI*, garde le style dans des assets séparés des widgets. L'écran, lui, se dessine dans l'éditeur UMG.

**Proposition :** la refonte est finie, c'est le bon moment pour décider que **les assets deviennent la source**. Le générateur ne ferait plus que
créer ce qui manque. Pour les agents, Unreal 5.9 fournit un plugin officiel, *Unreal MCP*, qui leur permet de modifier widgets, matériaux et
effets dans l'éditeur ouvert. Epic le marque « expérimental » : à essayer sur un écran avant de choisir.

### 5. Des rangées retrouvées par leur nom

Les listes sont des widgets copiés et numérotés : le code cherche `Need0`, `Need1`, `Need2`... On compte 227 familles de ce genre dans 20 classes,
et 283 endroits qui les cherchent hors de la construction, donc pendant que l'écran vit.

- Renommer une de ces pièces dans l'éditeur laisse sa rangée vide ou figée, sans aucun message : le contrôle du générateur ne couvre que les
  pièces `BindWidget`.
- Quatre onglets demandent quatre fonctions (`HandleTab0` à `HandleTab3`).
- Les fichiers gonflent : 1,1 Mo pour `WBP_CollectionView`, 0,9 Mo pour `WBP_AnimalPage`.

**Epic** conseille de faire un widget réutilisable de ce qui sert à plusieurs endroits. Le projet le fait déjà bien pour les outils, les lentilles
et les espèces (`WBP_ToolTile`, `WBP_LensTile`, `WBP_SpeciesCell`). **Proposition :** étendre ce modèle, la collection et la fiche de l'animal
d'abord.

### 6. Le contraste et le grand texte : le passage le plus bricolé

`UEvoUserWidget::RefreshContrast` (`EvoUserWidget.cpp:64`) parcourt tous les widgets et **devine leur rôle en comparant leur couleur** à celles du
style. Pour pouvoir revenir en arrière, il cache l'ancienne opacité dans les décimales de la nouvelle. Le grand texte ajoute 2 points à chaque
police. Conséquence : une couleur retouchée dans l'éditeur n'est plus reconnue, et l'option cesse d'agir sur ce widget sans le dire.

**Proposition :** un widget de texte et un widget de vitre qui connaissent leur rôle (légende, titre, danger) et relisent leur style quand
l'option change. Cela allège aussi le n° 4 : le style ne serait plus recopié.

### 7. Le HUD place, survole et explique tout lui-même

`UEvoHUDWidget` (1 467 lignes) refait plusieurs services d'Unreal :

- `Arrange()` (`:1377`) calcule les positions avec des nombres écrits dans le code (108, 150, 218, 390, 430...). Déplacer une pièce dans l'éditeur
  ne suffit donc pas.
- `BlocksPlanetAt` (`:638`) recalcule quel widget est sous la souris, et `UpdateTip` (`:756`) remplace les infobulles.
- Ses 10 pages sont construites avec lui, même celles que le joueur n'ouvrira pas.
- Dans toute l'interface, 25 widgets ont leur propre `NativeTick`, exécuté à chaque image.

**Epic** conseille des boîtes et des superpositions pour placer, des événements plutôt que `Tick`, et rappelle que tout enfant d'un widget est
chargé et construit, visible ou non. Son plugin *Common UI* gère les couches d'écrans, le retour arrière et le partage de la saisie.

**Proposition :** ne pas le refaire maintenant. Il fonctionne, et son coût mesuré tient dans votre objectif. Premier pas utile et peu risqué :
créer chaque page à sa première ouverture. Passer à *Common UI* n'a de sens que si vous voulez la manette (n° 9).

### 8. Les options et les touches vivent hors des classes du moteur

`UEvoOptions` est un objet à part qui pilote de l'extérieur les réglages d'Unreal. `EvoKeys` copie les touches du projet et modifie la copie.

**Un vrai défaut :** chaque touche est écrite deux fois, dans l'asset et dans `EvoKeys.cpp:16`. Si vous la changez dans l'asset, comme le commentaire
de `EvoInputConfig.h` y invite, le jeu obéit à l'asset, mais tous les textes continuent d'afficher l'ancienne.

**Epic** prévoit une sous-classe de `UGameUserSettings` pour les options (son exemple *Lyra* fait ainsi) et `UEnhancedInputUserSettings` pour les
touches choisies par le joueur. **Proposition :** faire ce passage avant la première version publique. Après, il faudra convertir les réglages déjà
enregistrés chez les joueurs.

### 9. Une interface à la souris seulement

Tous les boutons sont générés sans pouvoir recevoir le focus (`EvoGlass.h:114`), pour qu'Échap et Espace restent au jeu. Ni le clavier ni une manette
ne peuvent donc parcourir les menus. Ce n'est pas une faute, c'est un choix de produit, mais il décide du n° 7 : autant le trancher tôt.

## L'architecture et les outils

### 10. La simulation est fabriquée hors de son monde

`UEvoSimulationSubsystem` est un service qu'Unreal crée avec chaque monde. Pour l'aperçu d'une planète et les globes de « Mes planètes », le code en
fabrique un à la main, hors de tout monde (`EvoPlanetPreview.cpp:37`, `EvoFaceSubsystem.cpp:115`), avec un drapeau pour qu'il se tienne tranquille.
La classe porte aussi presque tout : 1 406 lignes d'en-tête, dont dépendent 123 fichiers.

**Proposition :** séparer le **modèle** (l'état et le calcul d'un pas) du **service** qui le fait vivre. La coupure sera propre, car le calcul ne lit
jamais son monde. L'étape 2 de `PLAN_FIL_SIMULATION.md` prévoit déjà de découper cet en-tête : le faire en même temps.

### 11. Les tests sont hors du système d'Unreal

143 commandes `evo.*` et 15 200 lignes de contrôles vivent dans le module du jeu, pilotées par 164 scripts. PowerShell cherche ensuite « PASSED »
dans le journal. Unreal ne connaît aucun de ces tests, et 20 endroits du code du jeu se demandent s'il est en train d'être testé (`IsScriptedRun`).

La couverture est réelle : **il ne faut pas la jeter**. **Epic** fournit l'*Automation Test Framework*, visible dans l'éditeur, lançable en ligne de
commande, avec un rapport JSON et HTML.

**Proposition :** envelopper chaque script dans un test Unreal plutôt que le réécrire, écrire les nouveaux tests au format standard, et déplacer ce
code dans son propre module de développement.

### 12. Un seul module, et des dépendances à l'envers

Les 90 000 lignes du jeu forment un seul module. Des couches basses connaissent l'interface : `Save`, `Narrative`, `Creatures` et `Powers` incluent
des fichiers de `UI`. **Proposition :** couper ces quatre liens, puis faire de l'interface et de la simulation deux modules. Le compilateur interdirait
alors ces dépendances de lui-même.

### 13. Quatre contournements du moteur

| Où | Ce que fait le code | Ce que prévoit Unreal |
|---|---|---|
| `EvoGeneratedMeshComponent.cpp:11` | Atteint par son nom un champ privé de `UProceduralMeshComponent`, pour ne pas enregistrer la géométrie | `UDynamicMeshComponent`, à essayer sur le terrain |
| `EvoPlanetTerrainComponent.cpp:651` | Saute un envoi au rendu pour ne pas refaire les ombres quand seules les couleurs changent | `UDynamicMeshComponent::FastNotifyColorsUpdated()`, fait pour ce cas |
| `EvoStillBody.cpp:378` | Remplit à la main la mémoire graphique d'un maillage, dix fois plus vite selon son commentaire | Les constructeurs du moteur, plus lents : garder, mais isoler |
| `EvoPlanetSubsystem.cpp:180` | Convertit la sauvegarde sur un autre fil | Epic le fait sur le fil du jeu |

Le dernier est sans danger aujourd'hui, car la sauvegarde ne contient aucune référence d'objet (vérifié). Un contrôle devrait l'imposer.

**Proposition :** essayer `UDynamicMeshComponent` sur le terrain, mesures à l'appui, car il n'est pas toujours plus rapide. Tenir la liste des autres,
à revérifier à chaque version d'Unreal.

### 14. Des effets, des matériaux et des dégradés en C++

- Les particules des pouvoirs, des cellules et des comportements sont déplacées une par une par le processeur. *Niagara*, l'outil d'Unreal pour les
  effets, n'est pas utilisé : leurs réglages sont des nombres, sans éditeur visuel.
- Les 21 matériaux sont générés avec 34 blocs de code graphique. **Epic** réserve ces blocs à ce que les nœuds normaux ne savent pas faire, car ils
  peuvent coûter plus cher.
- 17 dégradés de l'interface sont peints pixel par pixel en C++ (`EvoPageWidget.cpp:79`). Un seul matériau d'interface suffirait.

**Proposition :** ne rien convertir pour le principe. Pendant la refonte 3D, faire les **nouveaux** effets dans Niagara et les **nouveaux** matériaux
dans l'éditeur.

### 15. Peu de garde-fous, et des mesures maison

- Le module du jeu contient 2 contrôles `ensure` ou `check`, contre environ 390 retours silencieux (`if (!x) return;`). Une situation impossible ne
  laisse aucune trace. À ajouter là où l'absence serait un bug.
- Presque aucun repère pour *Unreal Insights*, mais un profileur écrit à la main (`evo.StepSamples`). Une vingtaine de `TRACE_CPUPROFILER_EVENT_SCOPE` sur les
  systèmes principaux rendraient les mesures lisibles dans l'outil d'Epic.

**Petits nettoyages :** réglages *Common UI* dans la configuration alors que le plugin n'est pas activé ; nom et version du projet vides ; en-tête
« Copyright Epic Games » dans trois fichiers à vous ; lignes de l'interface très denses, jusqu'à 485 caractères, loin de la norme d'Epic. Appliquer
celle-ci au nouveau code suffit.

## Ce qui est bien fait, à garder

- **Mémoire :** hors du n° 2, les objets d'Unreal sont retenus correctement. J'ai trouvé 22 pointeurs nus, tous retenus par ailleurs.
- **Arrière-plan :** tâches et files d'attente modernes d'Unreal, résultats rendus au fil du jeu, attente propre à la fermeture.
- **Structure :** Enhanced Input, assets de données, réglages de projet, vraie pause du moteur, aucune dépendance du jeu envers l'éditeur.
- **Dessins sur mesure :** l'arbre de la vie, la frise du temps et les lignes sur le monde sont des widgets Slate, le bon outil pour cela.
- **Simulation :** séparée de l'affichage, à pas fixe, sans acteur par animal, mesurée avant d'être optimisée.

## Atypique, mais justifié : ne pas « corriger »

- **Le format des sauvegardes.** Epic conseille `AsyncSaveGameToSlot`. Celui du projet va plus loin : il n'écrase jamais un bon fichier et ses pannes
  sont testées.
- **Des animaux sans squelette Unreal.** Avec 2 000 corps de formes variables, les maillages instanciés se défendent. Pour la peau continue que vous
  voulez, regarder d'abord les *Instanced Skinned Mesh*, que la 5.9 améliore encore.
- **Les photos prises en déplaçant la caméra du joueur.** L'herbe et la lumière ne sont préparées qu'autour d'une seule caméra.
- **La relecture des nombres cinq fois par seconde.** Epic préfère les événements, mais ici presque tout change sans cesse.
- **Le *Viewmodel* d'UMG** est encore marqué « bêta » : rien ne presse.
- Vos décisions du 22/12 (interface redessinée à chaque image, simulation sur un autre fil reportée) ne sont pas rouvertes.

## Ordre proposé

1. Corriger les n° 2 et 3.
2. Empaqueter une première fois (n° 1) et réparer ce qui casse.
3. Trancher les deux décisions ci-dessous.
4. Faire entrer les scripts dans le système de tests d'Unreal (n° 11), pour protéger la suite.
5. Séparer le modèle de la simulation (n° 10) avec le chantier du fil, et les options (n° 8) avant la première version publique.
6. Reprendre les n° 5, 6 et 7 écran par écran, et le n° 14 avec la refonte 3D.

## Vos décisions

1. **Qui est la source des écrans : l'éditeur ou le générateur C++ ?** Je recommande l'éditeur, après un essai d'*Unreal MCP* sur un écran. Garder le
   générateur reste possible, mais il faut alors renoncer aux retouches à la main.
2. **Voulez-vous un jour la manette, ou les menus au clavier ?** Si oui, *Common UI* devient le bon chantier pour les pages, et chaque nouvel écran
   fait à l'ancienne sera à reprendre. Sinon, le HUD actuel peut rester.

## Limites

- Unreal n'est pas installé là où j'ai travaillé : rien n'a été compilé, lancé ni mesuré. Les coûts sont déduits de la lecture.
- Des widgets, Blueprints, cartes et données (72 fichiers), je n'ai lu que les références, pas le contenu dans l'éditeur.
- J'ai lu de près le HUD, la base des pages, la fiche de l'animal, les options, les touches, les sauvegardes, le chargement, les photos et les
  portraits ; le reste par recherches ciblées. Les formules de la simulation et de la génétique n'ont pas été relues.

## Sources

Documentation officielle d'Unreal 5.9, lue le 23/12/2026 :
[bonnes pratiques UMG](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-best-practices-in-unreal-engine),
[optimisation d'UMG](https://dev.epicgames.com/documentation/en-us/unreal-engine/optimization-guidelines-for-umg-in-unreal-engine),
[Common UI](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-advanced-multiplatform-user-interfaces-with-common-ui-for-unreal-engine),
[Viewmodel](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-viewmodel-for-unreal-engine),
[réglages du joueur dans Lyra](https://dev.epicgames.com/documentation/en-us/unreal-engine/scalability-and-device-profiles-in-lyra-sample-game-for-unreal-engine),
[touches du joueur](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/EnhancedInput/UEnhancedInputUserSettings),
[gestion des objets](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-object-handling-in-unreal-engine),
[empaquetage](https://dev.epicgames.com/documentation/en-us/unreal-engine/packaging-your-project),
[configurations de compilation](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-configurations-reference-for-unreal-engine),
[tests automatiques](https://dev.epicgames.com/documentation/en-us/unreal-engine/automation-test-framework-in-unreal-engine) et
[leur lancement](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine),
[sauvegarde](https://dev.epicgames.com/documentation/en-us/unreal-engine/saving-and-loading-your-game-in-unreal-engine) et
[AsyncSaveGameToSlot](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UGameplayStatics/AsyncSaveGameToSlot),
[UDynamicMeshComponent](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/GeometryFramework/UDynamicMeshComponent),
[blocs de code dans les matériaux](https://dev.epicgames.com/documentation/en-us/unreal-engine/custom-material-expressions-in-unreal-engine),
[Niagara](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-niagara-effects-for-unreal-engine),
[Unreal MCP](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-mcp-in-unreal-editor),
[repères pour Insights](https://dev.epicgames.com/documentation/en-us/unreal-engine/developer-guide-to-tracing-in-unreal-engine),
[norme de code](https://dev.epicgames.com/documentation/en-us/unreal-engine/epic-cplusplus-coding-standard-for-unreal-engine),
[notes de la 5.9](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes).
La lenteur possible de `UDynamicMeshComponent` vient d'un [fil du forum](https://forums.unrealengine.com/t/dynamicmeshcomponent-is-slower-then-proceduralmeshcomponent/1603522), pas d'Epic.
