# Vérifier Evolution dans Unreal

Les tests du jeu sont des tests d’Unreal. Ils se trouvent, se lancent et s’expliquent dans l’éditeur, sans script ni terminal.

[Lancer](#lancer) · [Que lancer](#choisir) · [Avant de livrer](#livrer) · [Lire un échec](#echec) · [Ajouter un test](#creer) · [Témoins](#format) · [Expériences](#experiences) · [Mesures](#mesures) · [Sans l’éditeur](#ligne)

<a id="lancer"></a>

## Lancer

1. Ouvrir `evolution.uproject`, puis **Tools → Test Automation** (ou **Tools → Session Frontend**). L’onglet **Automation** liste les tests.
2. Dans le menu des groupes, choisir **Evolution**. Seuls les tests du projet restent.
3. Cocher une catégorie ou un test, puis **Start Tests**. Un clic sur une ligne donne son résultat.

`Evolution.Interface` ouvre une vraie fenêtre de jeu et y promène la souris : ne toucher ni la souris ni le clavier pendant ce temps.
Pour continuer à travailler à côté, les lancer [sans fenêtre](#ligne).

**Les parties du joueur sont à l’abri.** Un test natif joue avec un profil à lui (`FEvoTestProfile`), effacé à la fin. Planètes, records,
modèles, photos, options et touches ont leur propre place, et l’éditeur retrouve ensuite ses réglages, même après un échec. Un test de carte
n’enregistre rien. Seule la [mesure des images](#ligne) joue dans une partie déjà ouverte : elle refuse de commencer ailleurs que dans un
espace vide. Les sauvegardes, les photos ou un fichier `GameUserSettings.ini` préexistant empêchent la mesure. Elle applique ses
réglages en mémoire. Le moteur peut créer son propre fichier au démarrage.

L’éditeur réécrit `GameUserSettings.ini` à chaque démarrage, avec les valeurs qu’il vient d’y lire. Une date récente ne dit donc pas
qu’un test y a touché.

<a id="choisir"></a>

## Que lancer

| Catégorie | Ce qu’elle vérifie | Durée |
|---|---|---|
| `Evolution.Rapide` | Calculs, mots, données du jeu, chartes, dépendances au moteur | secondes |
| `Evolution.Genetique` | Hérédité, corps, membres, ce que chaque caractère apporte et coûte | secondes |
| `Evolution.Environnement` | Champs, chaleur, effets du milieu, vent senti par les plantes, ce qu’il reste à manger visible dans une case, pluie, lieu et heure de naissance du premier troupeau | secondes |
| `Evolution.Creatures` | Gestes, poses, démarches, passages d’une chose à l’autre et d’un milieu à l’autre sans à-coup ; os de la [peau entière](Art/UNIVERS.md#les-os) | secondes |
| `Evolution.Simulation` | Milieux, mémoire du monde, membres libres | 20 s |
| `Evolution.Sauvegardes` | Reprise à l’identique, anciennes versions, planètes gardées, disque plein ou fichier abîmé | 20 s |
| `Evolution.Gameplay` | Outils, prodiges, objectifs, recherche, annonces, défis, fins de partie | 35 s |
| `Evolution.Regression` | Corps comparés aux [témoins](#format), témoins complets et lisibles, défis laissés sans joueur | 10 s |
| `Evolution.Interface` | Écrans joués à la souris et au clavier : menus, pages, outils, options, reprise | 7 min |
| `Evolution.Modeles` | [Passage de Blender à Unreal](Art/PASSAGE.md) : modèles et textures fidèles, vent, raccords fermés, retouche, relance, refus. Blender doit être installé | 2 min 30 |
| `Project.Functional Tests` | Tests en Blueprint, dans une carte de `Content/Tests` | secondes |

| Après avoir touché à… | Lancer au moins |
|---|---|
| Un asset de données | `Rapide.Contenu` et `Rapide.Chartes` (secondes), puis la ligne de ce qu’il règle |
| Une règle, un gène, un réglage de la simulation | `Rapide`, `Genetique`, `Environnement`, `Simulation`, puis `Regression` |
| Un outil, un prodige, un objectif, la recherche | `Gameplay` et `Interface.Outils` |
| Une donnée enregistrée | `Sauvegardes` et `Regression` |
| Un écran | `Interface` |
| Un Widget Blueprint, ses rangées, sa classe | `Interface.Gabarits` (secondes), puis `Interface.MiseEnPage` |
| Le corps, la pose, l’animation | `Genetique`, `Creatures`, `Regression.Corps`, `Interface.Animaux` |
| La peau entière (`EvoSkinPose`, `EvoSkinCrowd`) | `Creatures.Poses`, `Rapide.Dessin` et `Modeles`, puis `Performances.Animaux` |
| La commande des modèles, le gabarit, `M_CreatureHide`, `M_Foliage` | `Modeles` |
| Une plante, sa matière, le vent des feuilles | `Environnement.VentDesPlantes` et `Interface.Monde`, puis `Performances.Arbres` |
| Un aliment, ou ce que le joueur plante | `Environnement.Aliments`, puis la ligne précédente |

Les tests longs n’apparaissent que si le menu des filtres est sur **All Tests** ou **Stress Tests** : les 30 parties témoins
(`Evolution.Regression.Parties`, 2 min), l’écologie et les barrières (`Evolution.Simulation`, 40 s), les [expériences](#experiences).

<a id="livrer"></a>

## Avant de livrer

Sur la révision livrée, dans cet ordre. Un échec se corrige, puis la liste reprend.

1. `.\Tools\Build.ps1 -Strict` : l’éditeur et le jeu, chaque fichier seul. Un en-tête oublié et une fonction qui ne s’assemble que par
   chance s’y voient. Recompiler ensuite avec `.\Tools\Build.ps1`.
2. **Validate Assets in Folder** sur `Content`, ou `-run=DataValidation`, puis `-run=CompileAllBlueprints -ProjectOnly`. Seuls les brouillons des
   chartes donnent des avertissements. `.\Tools\Localize.ps1` ne laisse [aucun texte à traduire](CONTENU.md#traduire).
3. Le groupe **Evolution** entier, écrans compris, puis les tests longs. Un nombre de tests qui change s’explique.
4. Un paquet Development et un paquet Shipping ([comment](../README.md#lancer)). Jouer le second dans un espace vide : créer une planète, agir,
   fermer, reprendre, changer de langue. Créer aussi une planète dans le premier : lui seul efface la mémoire libérée, donc une fonction qui se sert d’un objet déjà détruit
   y plante à chaque fois, alors qu’elle passe par chance dans l’éditeur et dans le jeu livré.
   Après une nouvelle version du moteur ou du pilote, créer vingt planètes dans le second : un [blocage de la carte graphique](PERFORMANCES.md#carte) ne se montre pas à chaque fois.
5. Si le pas ou l’affichage a changé, [comparer les performances](PERFORMANCES.md#mesurer) en alternance.

<a id="echec"></a>

## Lire un échec

Chaque message dit ce qui était attendu et ce qui a été obtenu : le champ d’une sauvegarde, la graine et la colonne d’un témoin, le
bouton couvert et la pièce qui le couvre. Le nom du test dit la règle : la lire avant de lire le code.

- **La règle est juste, le jeu a tort.** Corriger le jeu.
- **La règle a changé.** Changer le test dans le même commit que le jeu, et dire pourquoi. Ne jamais adoucir une règle du vivant ni une
  tolérance pour faire passer un test.
- **Le test passe seul, pas avec les autres.** Il dépend d’un état laissé par un autre, ou d’un délai. Corriger le test.

Un délai dépassé, une erreur du moteur pendant le test ou une fermeture du programme sont des échecs. En ligne de commande, l’absence de
rapport en est un aussi, quel que soit le code de sortie.

<a id="creer"></a>

## Ajouter un test

Choisir la forme la plus simple qui montre la règle.

| Ce qu’il faut vérifier | Forme | Exemple |
|---|---|---|
| Un calcul, une règle, une reprise | Automation Spec : `Describe` donne la situation, `It` la règle | [EvoHeredityTests](../Source/evolution/Tests/EvoHeredityTests.cpp), [EvoResumeTests](../Source/evolution/Tests/EvoResumeTests.cpp) |
| Le même contrôle sur une liste de cas | Test complexe, un cas par ligne | [EvoWitnessTests](../Source/evolution/Tests/EvoWitnessTests.cpp) |
| Un geste du joueur à l’écran | Spec avec `FEvoScreen` | [EvoScreenToolTests](../Source/evolutionEditor/Private/Tests/EvoScreenToolTests.cpp) |
| Ce que le jeu offre aux Blueprints | Test fonctionnel dans une carte de `Content/Tests` | `BP_Test_BlueprintPower` |

- **Une partie sans écran.** `FEvoTestProfile` donne le profil, `FEvoTestGame` la partie : ouvrir une planète, avancer d’une image, jouer
  des minutes, quitter, reprendre. [EvoTestGame.h](../Source/evolution/Tests/EvoTestGame.h) décrit chaque geste. Ouvrir le profil d’abord :
  les services choisissent leurs dossiers au démarrage de la partie. Deux parties dans le même profil sont deux lancements du même joueur.
- **Deux vies à comparer.** [`FEvoTimeline`](../Source/evolution/Tests/EvoTestTimeline.h) regarde une partie à intervalles réguliers et donne la
  première divergence entre deux vies : l’intervalle, la part (biologie, règles, récit), l’entité, le champ et les deux valeurs. Un écart qui
  disparaît avant la fin est donc vu. Le temps y passe image par image, avec le directeur, les objectifs et les pouvoirs.
- **Une partie à l’écran.** [`FEvoScreen`](../Source/evolutionEditor/Private/Tests/EvoScreen.h) joue dans l’éditeur avec l’Automation
  Driver d’Epic. Un écran se nomme comme dans le Designer : `WBP_PauseMenu/OptionsButton`. Attendre un état avec `Expect`, jamais une durée.
- **Une carte.** Dupliquer `L_Test_BlueprintPower` et son test. `BP_TestGameMode` ouvre une vraie partie et n’enregistre rien. L’étiquette
  de l’acteur dans la carte devient le nom du test. `Content/Tests` n’est jamais livré.
- Écrire le nom et les messages en français, comme une règle du jeu : « Une météorite payée tombe une seule fois après une reprise ».
- Prouver que le test sert : fausser la règle dans le jeu, voir l’échec et son message, rétablir.
- `It` sans aucune vérification compte pour un succès. Une donnée absente doit donc échouer, avec `TestNotNull` ou `AddError`.
- Une liste de cas s’écrit dans le test, jamais d’après le fichier qu’il vérifie : un cas perdu dans le fichier emporterait son test avec lui.
- Un cas qui prend plus de quelques secondes porte `EvoTest::Long`.

**Ne pas recréer d’outil de test maison.** Pas de scénario en texte, de lanceur, de commande qui rend un verdict ni d’analyse de journal :
le moteur trouve, exécute et rapporte. Une exception se justifie d’abord dans la [feuille de route](../ROADMAP.md#decisions).

Les parcours à l’écran passent par l’Automation Driver plutôt que par des tests fonctionnels : ils traversent plusieurs cartes, quittent
et reprennent, et doivent éprouver la vraie souris, le vrai clavier et le profil d’un joueur. La comparaison de captures n’est pas
utilisée : la planète vit, et ses images changent avec la carte graphique. Gauntlet n’apporterait rien tant qu’un seul poste vérifie le jeu.

<a id="format"></a>

## Témoins

`Tools/Fixtures` garde ce que d’anciennes versions ont écrit. Ces fichiers ne se modifient jamais.

| Dossier | Contenu | Test |
|---|---|---|
| [Saves](../Tools/Fixtures/Saves) | Une sauvegarde par format, de V2 à V20, et une planète gardée par le jeu livré (`EvoV20_Jeu.evo`) | `Evolution.Sauvegardes.AnciennesVersions`, `.Importation`, `.JeuLivre` |
| [Witness](../Tools/Fixtures/Witness/LISEZMOI.md) | Parties et corps de référence, chiffre par chiffre | `Evolution.Regression` |

Les parties témoins sont **rejouées** depuis leur graine : aucun fichier n’y est relu. La **reprise** d’un fichier est vérifiée ailleurs, par
`Evolution.Sauvegardes.Continuite` (sur le disque, image par image) et `.Reprise`.

**Avant de changer le format des sauvegardes** : jouer une partie représentative, l’écrire avec `evo.ExportSave Tools/Fixtures/Saves/EvoV<N>.sav`,
puis seulement changer le format et `FEvoSimulationSnapshot::CurrentVersion`. Le test des anciennes versions réclame le fichier de chaque version.

**Après un changement voulu d’une règle du vivant**, les parties diffèrent des témoins. Vérifier d’abord que rien d’autre n’a changé. Une série
complète et reproductible laisse son relevé dans `Saved/Automation/Temoins/<date>` : [la notice](../Tools/Fixtures/Witness/LISEZMOI.md) dit comment
en faire le témoin suivant. Une partie qui ne se reproduit pas est un défaut, jamais un nouveau témoin.

<a id="experiences"></a>

## Expériences sur le vivant

Une expérience observe, un test vérifie. `Evolution.Experiences` joue des dizaines de parties pour répondre à une question d’équilibrage :
un caractère donne-t-il un avantage, un défi se perd-il sans joueur ? Elle échoue seulement si l’essai n’a pas pu avoir lieu, et écrit ses
chiffres dans le résultat du test et dans `Saved/Automation/Telemetry`.

| Expérience | Question |
|---|---|
| `Voies` | Chaque étape de `DA_PathCatalog` donne-t-elle l’avantage annoncé dans son milieu, et aucun dans le témoin ? |
| `Avantage`, `Naissances` | Un gène décalé change-t-il la descendance ? Quels petits ne naissent jamais ? |
| `Defis` | Un défi se perd-il sans joueur et se gagne-t-il avec un joueur simple, sur 24 planètes ? |
| `Diversite`, `Mondes`, `Recherche` | Que deviennent les espèces avec ou sans chasseurs, selon la planète, selon les pistes choisies ? |

- Comparer à graine, durée, données et réglages égaux. Changer un seul paramètre à la fois, et fixer la prédiction avant l’essai.
- Garder des graines de confirmation que l’on n’a pas regardées pendant le réglage. Rapporter la médiane, les extrêmes et les
  extinctions, jamais la seule moyenne.
- `W` est le nombre de survivants d’une lignée divisé par ses fondateurs, `s = moyenne(W_B) / moyenne(W_A) − 1`. L’intervalle à 95 %
  rééchantillonne des graines entières. Neutre : dans ±2 % au témoin. Si tous les A meurent, l’essai est indéterminé.
- Une innovation doit apparaître sans favoriser ses mutations. Compter dix graines de référence et dix réservées, sur 150 minutes simulées.

<a id="mesures"></a>

## Mesures

`Evolution.Performances` chronomètre le pas de simulation, une naissance, l’ouverture d’une planète et des pages. Un test n’y échoue que pour
un dépassement franc : un pas deux fois plus cher, une image sous 144 par seconde. Pour un vrai verdict, comparer deux versions sur la même
machine en suivant [le guide des performances](PERFORMANCES.md#mesurer). `Arbres`, `Animaux` et `Mouvement` comparent des rendus dans une même partie : ils
n’ont pas de seuil et ne servent qu’à choisir.

Les chiffres partent dans `Saved/Automation/Telemetry/<nom>.csv`. Le moteur y écrit de l’ASCII séparé par des virgules : ni accent ni
virgule dans les noms des mesures.

<a id="ligne"></a>

## Sans l’éditeur

La même suite et le même rapport, sans fenêtre. `-UserDir` donne au programme un espace à lui dès le démarrage, réglages de l’éditeur
compris. Créer un dossier distinct à chaque lancement.

```powershell
$espace = (New-Item -ItemType Directory -Path (Join-Path $env:TEMP ("evolution-essai-" + [guid]::NewGuid()))).FullName
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$PWD\evolution.uproject" -UserDir="$espace" -ExecCmds="Automation RunTests Group:Evolution;Quit" -ReportExportPath="$PWD\Saved\Automation\Rapport" -TestExit="Automation Test Queue Empty" -unattended -nullrhi -nosplash
```

`Saved/Automation/Rapport/index.html` se lit dans un navigateur. Avec `-nullrhi`, les tests à l’écran sont laissés de côté. Pour les jouer,
remplacer cette option par `-RenderOffscreen` : aucune fenêtre ne s’ouvre, et ils ne voient ni votre souris ni votre clavier. Pour les tests longs, écrire `Automation SetFilter All;RunTests Evolution.Regression;Quit`.

`Evolution.Performances.Images`, `Arbres`, `Animaux` et `Mouvement` mesurent le jeu, pas l’éditeur, et y jouent une vraie partie. Sans `-UserDir`, ou si le
dossier contient déjà une partie, le test échoue avant de jouer. Garder la fenêtre : `-RenderOffscreen` ajoute des à-coups de 20 à 100 ms, sans changer la moyenne.

```powershell
$espace = (New-Item -ItemType Directory -Path (Join-Path $env:TEMP ("evolution-mesure-" + [guid]::NewGuid()))).FullName
& "$env:USERPROFILE\Epic Games\UE_5.9\Engine\Binaries\Win64\UnrealEditor.exe" "$PWD\evolution.uproject" -game -windowed -ResX=1600 -ResY=900 -UserDir="$espace" -ExecCmds="Automation SetFilter All;RunTests Evolution.Performances.Images;Quit" -ReportExportPath="$PWD\Saved\Automation\Rapport" -TestExit="Automation Test Queue Empty"
```

Les chiffres partent alors dans `$espace\Saved\Automation\Telemetry`.

Documentation d’Epic : [exécuter des tests](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine) ·
[Automation Spec](https://dev.epicgames.com/documentation/en-us/unreal-engine/automation-spec-in-unreal-engine) ·
[tests fonctionnels](https://dev.epicgames.com/documentation/en-us/unreal-engine/functional-testing-in-unreal-engine)
