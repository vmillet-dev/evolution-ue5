# Commandes de la console

[Vérifier avec les tests](TESTS.md) · [Mesurer](PERFORMANCES.md#mesurer)

Les 22 commandes aident à comprendre une partie en cours : que mange cet animal, pourquoi cette espèce recule, quel temps
fait-il sur cette case. Elles ne vérifient rien. Pour savoir si un comportement est juste, lancer les [tests](TESTS.md).

Dans l’éditeur comme dans un jeu de développement, ouvrir la console avec **²** (ou la touche de **Project Settings → Input →
Console Keys**) et taper `evo.` : les noms et leur aide apparaissent. L’aide de chaque commande dit ce qu’elle attend, ce qu’elle change
et où lire sa réponse. Les réponses longues sont dans **Output Log**, filtre `LogEvolution`. Rien de tout cela n’existe dans une
version Shipping.

**Celles qui changent une partie.** `evo.NewGame` et `evo.Skip` changent de planète et font passer le temps, `evo.Podium` et `evo.PodiumMove`
transforment et déplacent un animal, `evo.ImportSave` ajoute une planète. Les employer sur une planète dont on peut se passer.
Les autres ne font que lire ou montrer.

## Conduire une partie

| Commande | Usage |
|---|---|
| `evo.NewGame <graine> [free]` | Partir sur une nouvelle planète du bac à sable. `free` : tous les gènes possibles dès le premier jour, sans arbre de recherche. |
| `evo.Skip [minutes]` | Jouer d’un coup ces minutes simulées. Le jeu attend pendant ce temps. |
| `evo.State` | La planète, son pas, ses animaux et l’empreinte de son état. À graine et gestes égaux, l’empreinte est la même. Entre l’éditeur et le jeu livré, partir d’une [sauvegarde](ARCHITECTURE.md#planetes) et non d’une graine : le bruit d’Unreal y arrondit autrement le relief. |

## Comprendre le milieu

| Commande | Usage |
|---|---|
| `evo.Cell [numéro]` | Tous les chiffres de la case sous la souris, ou d’une case donnée. |
| `evo.Fields` | Lumière, vent, météo, bruit, odeurs, sol et chaleur, avec l’étape de chacun. |
| `evo.Habitats` | Par couche et par biome : temps passé, nourriture prise, naissances. |

## Comprendre le vivant

| Commande | Usage |
|---|---|
| `evo.Species [numéro]` | Les espèces vivantes, ou l’une d’elles : effectif, gènes moyens, causes de mort. |
| `evo.Selection [espèce]` | Ce qu’un animal mange et dépense par seconde, et les pressions mesurées sur son espèce, la plus lourde d’abord. |
| `evo.Animal [numéro]` | Génome, caractères, corps, membres et régime de l’animal dont la fiche est ouverte. Redemandée un peu plus tard : son dernier choix de lieu, et ce que chaque raison a pesé. |
| `evo.Events [combien] [espèce]` | Les derniers événements de l’histoire, avec tous leurs champs. |
| `evo.Milestones` | Les formes atteintes (pattes retrouvées, station droite, mains), par qui et quand. |
| `evo.BodyChanges [animal]` | Bourgeons, pertes et retours de membres depuis le début, ou la lignée d’un animal. |

## Cadrer et comparer une image

| Commande | Usage |
|---|---|
| `evo.Camera <altitude> [latitude longitude]` | Poser la caméra. 2 montre la planète entière, 0,06 est près du sol. |
| `evo.Sun [latitude longitude]` | Tourner le soleil vers un point, ou derrière la caméra. À faire temps arrêté. |
| `evo.Podium <corps> [altitude] [forest\|shore]` | Donner un corps de référence à un adulte vivant et le suivre. Sans numéro : la liste des corps. |
| `evo.PodiumMove <couche>` | Envoyer cet animal dans une autre couche, pour voir ses gestes. |
| `evo.FloraSet [Leafy]` | Montrer une autre flore sur cette planète, pour la comparer à celle du jeu : l’[essai](Art/FLORE.md#essai) des arbres à feuilles et de la prairie. Sans nom, la flore du jeu. |
| `evo.Visuals` | Plantes, couverture du sol, particules, animaux et portraits dessinés, avec leur coût. |
| `evo.ClearPortraits` | Refaire tous les portraits après un changement de style ou de corps. |

<a id="filmer"></a>

**Filmer un mouvement.** Lancer le jeu avec `-game -UseFixedTimeStep -FPS=60`, puis taper `r.DumpingMovie 600` : dix secondes, une image par soixantième de seconde
aussi longue soit-elle à dessiner, dans `Saved/Screenshots`. Ne pas capturer avec `HighResShot` : les animaux y perdent leur tronc et leurs pattes. Le mode
photo du jeu n’est pas concerné.

## Retrouver et transmettre une planète

| Commande | Usage |
|---|---|
| `evo.Planets` | Les planètes gardées, leurs moments et les fichiers illisibles. |
| `evo.ImportSave <fichier.sav>` | Ajouter une planète à partir d’une sauvegarde de n’importe quel dossier. Le fichier d’origine n’est pas touché. |
| `evo.ExportSave <fichier.sav>` | Écrire le monde présent dans un nouveau fichier. C’est ainsi que l’on garde un [témoin](TESTS.md#format) avant de changer le format des sauvegardes. Refuse d’écraser un fichier. |

<a id="variables"></a>

## Variables

Elles changent un réglage pour la durée du processus. `evo.Nom` seul affiche la valeur présente.

| Variable | Par défaut | Effet |
|---|---|---|
| `evo.MutationScale` | 1 | Multiplie l’intensité des mutations. |
| `evo.LockGenes` | vide | Gènes et modules, séparés par des virgules, qui ne mutent jamais dans une nouvelle partie sans arbre de recherche. |
| `evo.PlantGrowthScale` | 1 | Multiplie la croissance des plantes. |
| `evo.MetabolismScale` | 1 | Multiplie la dépense d’énergie des animaux. |
| `evo.FootAnchors` | 1 | 0 : rien n’est gardé des contacts. Les pieds suivent le seul cycle du pas, sans rester plantés ; le tronc et la queue prennent chaque marche du terrain d’un coup. |
| `evo.EasedPoses` | 1 | 0 : les animaux commencent et s’arrêtent d’un coup, sans [leurs ressorts](PLANS_DU_CORPS.md#mouvement). |
| `evo.PieceMotion` | 1 | 0 : leurs pièces ne disent plus où elles étaient à l’image d’avant ; l’anti-crénelage les étale. `show VisualizeMotionBlur` montre ce mouvement. |
| `evo.RegulationLook` | 1 | 0 : ni pelage dressé ni peau rougie par la chaleur ou le froid. |
| `evo.WholeSkin` | 0 | 1 : l’[essai](Art/UNIVERS.md#mesure-a1) des animaux à venir, une seule peau chacun, faite de pièces provisoires. Lancer une fois `.\Tools\Models.ps1`, qui les fabrique. Le premier passage à 1 les charge : une seconde d’arrêt environ. |
| `evo.IndirectLighting` | −1 | Familles d’objets éclairées par rebond : 1 animaux, 2 flore, 4 couverture du sol, 8 particules, à additionner. −1 : réglage des composants. |

Pour les réglages du jeu lui-même (naissances, nourriture, climat), ouvrir `DA_SimulationConfig` dans l’éditeur pendant la partie :
la planète jouée suit les valeurs modifiées.

## Ajouter une commande

Seulement pour observer ou reproduire, jamais pour rendre un verdict : une règle à vérifier s’écrit dans un [test](TESTS.md#creer).
Placer la commande dans le fichier de son sujet, sous [Debug](../Source/evolution/Debug), et donner dans son aide l’usage, les
paramètres, ce qu’elle change et où lire sa réponse.
