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
| Tests en Blueprint | `Content/Tests` ([ajouter un test](TESTS.md#creer)). Ni livré ni traduit. |

Un défaut écrit en C++ change tous les assets qui ne le surchargent pas. Pour une valeur qui doit rester celle
d’un asset, la régler dans l’asset.

Pour les triangles fabriqués par le code, `cross(B-A, C-A)` pointe à l’opposé de l’observateur. Les couleurs de sommets
s’écrivent en linéaire avec `bSRGBConversion = false`. Les composants `UEvoGeneratedMeshComponent` reconstruisent leur
géométrie au chargement ou à `BeginPlay`.

<a id="controler"></a>

## Contrôler un asset

Un nom emprunté à un autre asset (gène, aliment, facteur, carte, pictogramme, touche) se choisit dans la liste que propose l’éditeur.
À l’enregistrement, ou avec **Validate Assets** dans le Content Browser, l’éditeur refuse un nom inconnu, une place vide dans une
liste, un défi sans but, un outil trop cher pour son niveau. Le message donne l’asset, le champ, sa valeur et ce qui est attendu.

Une nouvelle règle va dans `IsDataValid` si l’asset se suffit à lui-même, dans `UEvoContentValidator` si elle en compare plusieurs.
Un `FName` qui emprunte un nom reçoit `meta = (GetOptions = …)`, et ce nom est alors exigé partout. Un widget se contrôle à sa compilation,
dans `ValidateCompiledDefaults`. `Evolution.Rapide.Contenu` contrôle tous les assets du jeu, et chaque règle sur une copie fausse.

<a id="art"></a>

## Art

| Ressource | Procédure |
|---|---|
| Pictogramme | Garder le dessin dans `Tools/Art/Icons/<Nom>.svg`, puis le glisser dans `Content/UI/Icons`. La texture reçoit les bons réglages, **Reimport** la redessine. La nommer dans `DA_UIStyle > Signs`. |
| Flore | [Guide de la flore](Art/FLORE.md). Modifier une recette de `DA_FloraRecipes`, puis **Generate Meshes**. |
| Animaux | [Guide des créatures](Art/CREATURES.md). Exporter depuis Blender, puis **Import From Blender** sur `DA_CreatureArt`. |
| Police, affiches des défis | Import standard d’Unreal depuis `Tools/Art/Fonts` et `Tools/Art/Posters`. |

Les deux boutons réécrivent les maillages existants, dont les références restent valables. Vérifier le résultat avant d’enregistrer.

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

## Traduire un libellé

Écrire les textes en anglais, avec `LOCTEXT` ou `NSLOCTEXT` dans le code et directement dans les assets.
`.\Tools\Localize.ps1` collecte les textes et compile les traductions. Compléter les entrées vides de
`Content/Localization/Game/fr/Game.po` avec un éditeur de fichiers PO, relancer la commande, puis vérifier le texte dans les deux langues.
