# Créer et mettre à jour le contenu

Les assets de `Content` sont la référence. Les écrans, les données, les matériaux, les cartes et les Blueprints
se modifient dans l’éditeur, et aucune commande ne les réécrit. Un nouveau contenu part d’un asset voisin
dupliqué dans le Content Browser. Les `.uasset` et `.umap` passent par Git LFS.

[Où intervenir](#ou) · [Contrôler](#controler) · [Art](#art) · [Chartes](#chartes) · [Traduire](#traduire)

<a id="ou"></a>

## Où intervenir

| Ressource | Où intervenir |
|---|---|
| Règles du jeu | `Content/Data` : gènes (`DA_Genome`), monde et aliments (`DA_SimulationConfig`), recherche (`DA_ResearchTree`), chronique (`DA_Chronicle`), niveaux et défis (`Levels`), pouvoirs (`Powers`), animaux (`Creatures`). |
| Écrans | [Modifier un écran](INTERFACE.md#modifier). |
| Style, pictogrammes, cartes du monde | `Content/UI/DA_UIStyle` et `DA_Lenses`. |
| Matériaux, effets | `Content/Materials`, `Content/Effects`. |
| Réglages du projet | **Project Settings > Game > Evolution** nomme les assets que le jeu charge au départ. |
| Tests en Blueprint, [scène d’essai des modèles](Art/PASSAGE.md#scene) | `Content/Tests` ([ajouter un test](TESTS.md#creer)). Ni livré ni traduit. |

Un défaut écrit en C++ change tous les assets qui ne le surchargent pas. Pour une valeur qui doit rester celle
d’un asset, la régler dans l’asset.

Pour les triangles fabriqués par le code, `cross(B-A, C-A)` pointe à l’opposé de l’observateur. Les couleurs de sommets
s’écrivent en linéaire avec `bSRGBConversion = false`. Les composants `UEvoGeneratedMeshComponent` reconstruisent leur
géométrie au chargement ou à `BeginPlay`.

<a id="controler"></a>

## Contrôler un asset

Un nom emprunté à un autre asset (gène, aliment, facteur, carte, pictogramme, touche) se choisit dans la liste que propose l’éditeur.
À l’enregistrement, ou avec **Validate Assets** dans le Content Browser, l’éditeur refuse un nom inconnu, une place vide dans une
liste, un défi sans but, un outil trop cher pour son niveau, une forêt sans arbres à une température, une herbe si serrée qu’on ne verrait plus ce qui en est mangé, un aliment à qui il manque un modèle mangé, un arbre dont le fruit ne pend nulle part. Le message donne l’asset, le champ, sa valeur et ce qui est attendu.

Une nouvelle règle va dans `IsDataValid` si l’asset se suffit à lui-même, dans `UEvoContentValidator` si elle en compare plusieurs.
Un `FName` qui emprunte un nom reçoit `meta = (GetOptions = …)`, et ce nom est alors exigé partout. Un widget se contrôle à sa compilation,
dans `ValidateCompiledDefaults`. `Evolution.Rapide.Contenu` contrôle tous les assets du jeu, et chaque règle sur une copie fausse.

<a id="art"></a>

## Art

| Ressource | Procédure |
|---|---|
| Pictogramme | Garder le dessin dans `Tools/Art/Icons/<Nom>.svg`, puis le glisser dans `Content/UI/Icons`. La texture reçoit les bons réglages, **Reimport** la redessine. La nommer dans `DA_UIStyle > Signs`. |
| Flore | [Guide de la flore](Art/FLORE.md). Les modèles viennent de Blender, ligne ci-dessous. Ceux qui sont encore générés : modifier une recette de `DA_FloraRecipes`, puis **Generate Meshes**. |
| Animaux | [Guide des créatures](Art/CREATURES.md). Exporter depuis Blender, puis **Import From Blender** sur `DA_CreatureArt`. |
| Modèles faits dans Blender, avec leurs textures | [De Blender à Unreal](Art/PASSAGE.md). Enregistrer le `.blend`, puis **Tools > Update From Blender** dans Unreal, ou `.\Tools\Models.ps1`. |
| Police, affiches des défis | Import standard d’Unreal depuis `Tools/Art/Fonts` et `Tools/Art/Posters`. |

Les deux boutons et la commande réécrivent les maillages existants, dont les références restent valables. Vérifier le résultat ; après un bouton, enregistrer.

<a id="chartes"></a>

## Déclarer une pièce, un champ ou un sens

Dans `Content/Charters`, partir d’une fiche existante, choisir un identifiant stable et conserver le statut
`Draft` jusqu’à ce que les effets et le coût aient été mesurés. Une mesure inconnue reste décochée.

| Asset | Informations à tenir à jour |
|---|---|
| `DA_PartCharter` | Courbes des gènes, ancrage, symétrie, mécanismes, bénéfice, coût, apparences, pose et rendu à distance. |
| `DA_FieldSenseCharter` | Unité, plage, sources, période, propagation, effets, lecteurs, légende et organes visibles avec leur coût énergétique. |
| `DA_FormCatalog` | Critères de classement du corps développé. Aucun objectif morphologique imposé à la simulation. |
| `DA_PathCatalog` | Étapes et [expériences témoins](TESTS.md#experiences) qui établissent l’utilité du caractère. |

Réserver `ActiveParts` et `ActiveFields` aux fiches `Ready`. Le [contrôle d’une fiche](#controler) porte aussi sur les références,
les cycles d’ancrage, les limites, les effets annoncés et l’existence d’un témoin. Un brouillon ne donne que des avertissements.

<a id="traduire"></a>

## Traduire

Les textes s’écrivent en anglais : avec `LOCTEXT` ou `NSLOCTEXT` dans le code, directement dans le champ d’un asset. Chacun a une clé, par
exemple `EvoAnimal,ItsMother`, et chaque langue traduit cette clé : un même mot anglais peut donc se traduire de deux façons.
Tant qu’une traduction manque, le jeu montre l’anglais.

Tout se fait dans l’éditeur, avec **Tools > Localization Dashboard**. La cible **Game** s’ouvre à droite, ses langues et ses boutons sont en bas,
partie **Languages** :

| Je veux… | Procédure |
|---|---|
| Ajouter un texte | L’écrire en anglais, compiler, puis **Gather Text**. Ouvrir chaque langue avec le premier bouton de sa ligne, onglet **Untranslated**, taper la traduction. **Compile Text**, puis **Export Text**. |
| Corriger une traduction | Ouvrir la langue, trouver le texte avec **Search**, le corriger. **Compile Text**, puis **Export Text**. |
| Ajouter une langue | **Add New Language**, puis **Gather Text** et **Export Text** : son `Game.po` contient tous les textes à traduire. Une fois rempli, **Import Text** et **Compile Text**. Le menu Options la propose alors de lui-même. L’ajouter à **Project Settings > Packaging > Advanced > Languages to Package**, et vérifier que **Internationalization Support** la couvre, sinon le jeu livré ne sait pas la nommer. |

**F2** ouvre une traduction, Entrée l’enregistre. **Import Text** et **Export Text** demandent un dossier : garder celui qui est proposé,
`Content/Localization/Game`. Un autre resterait écrit dans les réglages, que `Localize.ps1` lit aussi.

`Content/Localization/Game/<langue>/Game.po` est la référence : un fichier texte, que l’on peut aussi remplir à la main ou confier à un
traducteur, puis ramener avec **Import Text** et **Compile Text**. **Export Text** y écrit ce qui a été tapé dans l’éditeur. Sans lui,
l’import suivant remettrait l’ancienne traduction.

`.\Tools\Localize.ps1` enchaîne les quatre boutons avec les mêmes réglages : `Config/Localization/Game_*.ini`, que le Dashboard réécrit à chaque
clic et qui ne se modifient pas à la main. Il nomme les textes sans traduction et ceux qui ont quitté le jeu. Il s’arrête avant d’écraser une
correction tapée dans l’éditeur et jamais exportée.

- Changer l’anglais d’un texte, ou sa clé, oblige à le retraduire.
- Pour relire une langue dans l’éditeur : **Editor Preferences > General > Region & Language > Preview Game Language**.
- Le code met en minuscule la première lettre de certains mots traduits (`EvoTell::Small`). En allemand, les noms la gardent en majuscule : à revoir
  avant d’ajouter cette langue.
- La ligne du menu Options a la place d’environ sept langues.
