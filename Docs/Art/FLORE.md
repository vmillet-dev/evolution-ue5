# Flore, sol et eau : comment ça marche et comment les modifier

Tout se règle dans l'éditeur, avec deux Data Assets et cinq matériaux. Le code C++ fournit les générateurs et le
placement, mais aucun maillage ni réglage n'y est écrit en dur.

| Où | Rôle | Qui le lit |
|---|---|---|
| `Content/Art/DA_FloraRecipes` | Recettes des modèles 3D : générateur, style, graines (une graine = une variante), détail, LOD | Son bouton **Generate Meshes** (éditeur uniquement, jamais dans le jeu) |
| `Content/Meshes/SM_*` | Les modèles générés : `SM_TreePine`, `SM_TreePine_1`, `SM_TreePine_2`... | `DA_Flora` |
| `Content/Data/DA_Flora` | Ce que le jeu affiche : types de plantes, variantes, tailles, densités, biomes, tapis de sol | `UEvoVegetationComponent`, `UEvoGroundCoverComponent` (sur `BP_Planet`) |
| `M_Vegetation`, `M_Grass`, `M_Terrain`, `M_Water`, `M_Spray` | Couleurs, vent, détail du sol de près, eau et vagues, embruns | Instances de matériaux ou valeurs par défaut |

## 1. Modèles 3D générés dans Unreal

Les arbres, plantes, plantes à nourriture, rochers, nuages et embruns sont générés par le bouton **Generate Meshes** de `DA_FloraRecipes`, avec le
code Geometry Processing d'Unreal (`Source/evolutionEditor/Private/EvoFloraGenerator.cpp`). Aucun outil externe n'est nécessaire. Le générateur
assemble :

- des tubes : troncs, branches, tiges, colonnes de cactus ;
- des cônes à branches tombantes pour les conifères ;
- des brins arqués pour l'herbe et les fougères, des feuilles larges sur nervure courbe (tubercules, varech), des
  grains en losange pour les épis ;
- des « blobs » doux pour les couronnes, buissons et nuages : une union de sphères transformée en maillage par
  marching cubes, puis simplifiée ;
- des rochers à cassures planes.

L'occlusion ambiante est cuite par lancer de rayons dans les couleurs des sommets.

### Modifier un modèle ou ajouter une variante

1. Ouvrir `Content/Art/DA_FloraRecipes`.
2. Modifier une recette :
   - **Variants** : ajouter une ligne (une graine et un style) donne une nouvelle variante ;
   - **Detail** : budget de triangles des couronnes et des rochers ;
   - **Scale** : taille globale du modèle ;
   - réglages des touffes d'herbe : nombre de brins, rayon, hauteurs, largeurs, épis.
3. Cliquer sur **Generate Meshes** dans le panneau de détails. Les maillages existants sont réécrits sur place, donc
   `DA_Flora` garde ses références.
4. Une nouvelle variante doit être ajoutée dans `DA_Flora` : liste **Variants** du type concerné.

Les maillages réécrits restent à enregistrer, comme toute modification dans l’éditeur.

### Générateurs et styles

| Générateur | Styles | Modèles par défaut |
|---|---|---|
| Conifer | Default (épicéa), Slender (sapin élancé) | TreePine ×4, TreeFir ×3 |
| RoundTree | — (1 ou 2 lobes selon la graine) | TreeRound ×4 |
| BroadTree | Default (chêne), Acacia (parasol) | TreeBroad ×3 |
| Birch | — (1 à 3 troncs clairs) | TreeBirch ×3 |
| Palm | Default, Double (deux troncs) | PalmTree ×3 |
| DeadTree | — | DeadTree ×2 |
| Bush | Default, Wide, Tall, Flowering | Bush ×4 |
| Fern, Shrub | — | Fern ×2, Shrub ×2 |
| Cactus | Saguaro, Barrel, PricklyPear | Cactus ×3 |
| GrassTuft | réglages de touffe | GrassTuft ×3, GrassClump ×3, DryClump ×2 |
| Flowers | Daisy, Cup, Spike | Flower ×3 |
| Mushrooms | Default, Cluster | Mushroom ×2 |
| Reeds, Clover, TinyFlowers, Litter | — | Reed, Clover, TinyFlowers, Litter |
| Deadwood | Default (tronc couché moussu), Stump (souche) | Deadwood ×2 |
| Rock | Default, Slab, Cluster, Spire | Rock ×4 |
| Pebbles | — | Pebbles ×2 |
| Cloud | — | CloudPuff |
| Fruit | Default (fruits ronds), Berries (grappe), Pod (gousses) | Fruit ×3 |
| Browse | Default, Tall (pousses dressées) | Browse ×3 |
| GrainEar | Default (blé barbu), Plume (panache penché), Panicle (épillets pendants) | GrainEar ×3 |
| TuberPlant | Default (rosette), Broad (grandes feuilles en cœur), Spiky (feuilles raides) | TuberPlant ×3 |
| AlgaeMat | — (tapis lobé flottant, flotteurs) | AlgaeMat ×2 |
| Sapling | Default (pousse feuillue), Needles (petit pin) | Sapling ×2 |
| Kelp | — (tiges ondulées, lanières, flotteurs) | Kelp ×3 |
| Coral | Default (corne de cerf), Brain (dôme à sillons), Wide (table) | Coral ×3 |
| Spray | — (bouffées d'écume, animées par `M_Spray`) | SprayPuff ×3 |
| MeadowPatch, FlowerPatch | Plaques d'herbe ; nappes de fleurs ouvertes (Default) ou en épis (Spike) | Seulement dans l'essai des [arbres à feuilles](#essai) |

Les plantes à nourriture montrent un stock de la simulation : la partie mangée (R = 1) prend la couleur du type,
pâlit et rapetisse quand le stock baisse. Elles restent sous 700 triangles environ, car elles sont nombreuses.

### Couleur des sommets

Elle relie un modèle aux matériaux ; un modèle fait à la main doit suivre la même convention :

- **R** : masque de couleur de l'instance. 1 = la couleur du type dans `DA_Flora` (feuilles, pétales, chapeaux,
  mousse, roche).
- **G** : occlusion ambiante (1 = à découvert, 0 = caché).
- **B** : couleur des parties où R = 0 :
  - 0 : écorce (`TrunkColor`) ;
  - 0,3 : marques sombres ;
  - 0,42 : bois mort gris ;
  - 0,5 : écorce claire (`PaleBarkColor` : bouleau, pieds de champignons, fleurs des buissons) ;
  - 1 : tige verte (`StemColor`).
- **A** : poids du vent (0 = rigide, 1 = bout de brin ou de feuille qui bouge pleinement).

## 2. Archive Blender et modèles faits à la main

Chaque génération écrit aussi un fichier OBJ par modèle dans `Saved/FloraModels`. Le script optionnel
`Tools/Art/Blender/archive_flora.py` les rassemble dans `Tools/Art/Blender/flora.blend`, une ligne par espèce :

```
blender -b -P Tools/Art/Blender/archive_flora.py
```

Ce fichier sert d'archive et de base de retouche ; il ne fait pas partie de la chaîne de production. Les arbres de la
refonte, eux, passent de Blender au jeu [en une seule commande](PASSAGE.md). Pour remplacer un modèle d'aujourd'hui par une
version faite à la main :

1. Retoucher le modèle dans `flora.blend` en gardant les couleurs de sommets (l'OBJ perd le canal A du vent : le
   repeindre si besoin).
2. L'exporter en FBX, puis l'importer dans Unreal, par exemple dans `Content/Art/Meshes`. Ne pas le mettre dans
   `Content/Meshes`, qui est régénéré.
3. Le choisir dans `DA_Flora`, dans le champ **Mesh** ou **Variants** du type.

Un modèle qui a ses propres textures, et se passe du vent et des teintes du jeu, vient bien plus simplement [par la commande des décors](PASSAGE.md#decors).

## 3. Ce que le jeu affiche : `DA_Flora`

### Plantes des cases (`Types`)

Chaque case de la planète a quelques emplacements par étage (`SlotsPerLayer` : 20 arbres, 4 arbustes, 12 au sol,
3 rochers...). Un emplacement affiche le type de son étage le mieux adapté à la case (poids par biome, température).
Il pousse et dépérit avec la simulation : couvert forestier pour les arbres, herbe pour les plantes, stock pour les
nourritures. Par type :

- **Mesh** et **Variants** : chaque emplacement tire l'un de ces modèles.
- **Size**, **SizeJitter** : hauteur, en fraction de la taille d'une case.
- **WidthJitter** : largeur relative tirée par plante (individus élancés ou étalés).
- **SizeFromGrowth** : arbres plus petits là où le couvert est faible, grands dans les vieilles forêts.
- **Density**, **BiomeWeights**, **TemperatureRange**, **CullDistance** : présence et distance d'affichage.

### Tapis de sol près de la caméra (`GroundCover`)

Quand la caméra descend sous `GroundCoverMaxAltitude`, `UEvoGroundCoverComponent` sème des milliers de petits
éléments sur les triangles du terrain affiché, autour du point visé : prairie, touffes sèches, trèfle, fleurs
sauvages, feuilles mortes, fougères, cailloux. Leur nombre suit l'herbe, la sécheresse ou les arbres de chaque case.
Ils s'éclaircissent et rapetissent vers le bord de la zone, et ne poussent jamais sur les plages, la roche raide ou
la neige (mêmes seuils que `M_Terrain`). La prairie prend la couleur du sol sous elle : elle se fond dans le terrain
vue de plus loin.

Les embruns (`ShoreSpray`, source Shore) utilisent le même mécanisme : seuls les tirages qui tombent là où le terrain
affiché croise la mer sont gardés, et l'élément se pose à la surface de l'eau, droit. `M_Spray` les anime : chaque
bouffée jaillit, gonfle et s'efface à son propre rythme.

| Réglage | Effet |
|---|---|
| **ItemsPerCell** | Densité par case à pleine présence |
| **Source** | Ce qui fait pousser l'élément : Grass, Dryness, Trees, Always, ou Shore (ligne d'eau) |
| **ShoreBand**, **ShoreCellAltitude** | Shore : hauteur du sol autour du niveau de la mer où l'élément se pose, cases côtières fouillées |
| **Size**, **Tint** | Hauteur de l'élément ; couleur : Leaves (couleur du sol), Flowers, Ground, Fixed |
| **GroundCoverRadius** | Rayon de la zone semée, en tailles de case |
| **MaxGroundCoverItems** | Plafond d'éléments affichés |

## 4. Matériaux

- **M_Vegetation / M_Grass** : couleur de l'instance, écorces et tiges selon B, vent selon A. `M_Grass` est à deux
  faces et éclairé par le haut de la planète : brins, frondes et pétales.
- **M_Terrain** : plages, roche, neige, nuances d'herbe. De près (`DetailNear` → `DetailFar`), chaque sol reçoit son
  détail et un léger relief (bump calculé sans texture) :
  - herbe : touffes et terre entre elles, cailloux sur le sol sec ;
  - sable : rides de vent ;
  - roche : strates, fissures, lichen ;
  - neige : congères et scintillements.
- **M_Water** : eau claire couleur jade.
  - Le fond est vu à travers la surface et légèrement déformé par les vaguelettes.
  - La lumière est absorbée le long de son trajet (`AbsorptionDistance` par canal : rouge d'abord, puis bleu) : les
    hauts-fonds sableux virent au jade pâle, les profondeurs au vert sarcelle (`ScatterColor`).
  - Reflets du ciel (`ReflectionTint`), écume au rivage, éclats de soleil.
  - Près de la caméra (`ShoreWaveNear` → `ShoreWaveFar`), des vagues déferlent sur les hauts-fonds : les crêtes
    suivent les lignes de profondeur égale et avancent vers la côte (`ShoreWaveSpacing`, `ShoreWaveSpeed`). Elles
    s'éclaircissent en montant et se brisent en écume (`ShoreWaveFoam`) quand le fond remonte (`ShoreWaveDepth`).
  - La houle (`WaveAmplitude`) soulève la mer vue de loin ; elle s'efface près de la caméra, où les vagues prennent
    le relais.
- **M_Terrain**, au bord de l'eau : chaque vague remonte la plage puis redescend, avec une dentelle d'écume, et laisse
  le sable mouillé, plus sombre et brillant (`SwashHeight`). Le composant du terrain recopie `WaveAmplitude`,
  `ShoreWaveSpeed`, `ShoreWaveNear` et `ShoreWaveFar` depuis le matériau de l'eau : on ne les règle qu'à un endroit.
- **M_Spray** : bouffées d'écume blanches et translucides (`BurstRate`, `Rise`, `Swell`, `Opacity`).

## 5. Niveaux de détail (LOD)

Un seul modèle suffit, Unreal se charge du reste :

- **Modèles pleins** (arbres, buissons, rochers, souches) : le générateur leur ajoute deux LOD réduits
  automatiquement (case `bLODs` de la recette).
- **Modèles fins** (herbe, palmes, fougères, fleurs) : la réduction les ferait disparaître. Ils restent en pleine
  définition, mais ils sont légers et masqués au-delà de leur `CullDistance`.
- **Nanite** : il remplacerait les LOD pour les modèles pleins. Unreal 5.9 propose aussi un mode « Voxelize » qui
  garde le volume du feuillage au loin. Il n'est pas activé ici : nos modèles comptent 300 à 900 triangles, et le
  gain doit d'abord être mesuré (`evo.Visuals`, `stat unit`).
- **Arbres à feuilles** de la refonte : Nanite, avec un seul modèle par arbre ([décidé le 31/12/2026, après mesure](UNIVERS.md#mesure-v1)).

<a id="essai"></a>

## 6. L'essai des arbres à feuilles

Il prépare la [refonte de l'univers 3D](UNIVERS.md), section 8, qui dit [ce qu'il a mesuré](UNIVERS.md#mesure-v1). La flore du jeu n'en dépend pas.

| Où | Rôle |
|---|---|
| `Content/Art/DA_FoliageRecipes` | Une seconde série de recettes, avec les mêmes boutons et les mêmes graines que `DA_FloraRecipes`. **Material** y est rempli : les modèles portent de vraies feuilles et cette matière, et Nanite les allège |
| `Content/Foliage/SM_*` | Buissons, plaques d'herbe et de fleurs. Les arbres provisoires (`SM_Tree*`) ne servent plus : ils partiront quand les vrais seront dans le jeu |
| `Content/Foliage/DA_FloraLeafy` | Une copie de `DA_Flora` avec les [vrais arbres](UNIVERS.md#semer), une fois et demie plus grands et deux fois moins nombreux, une prairie dense, le vent de la simulation et des ombres figées |
| `Content/Foliage/M_Foliage`, `T_FoliagePaint` | Leur matière, et sa seule texture, peinte par le code |
| `Content/Foliage/MF_PlantWind`, `RT_PlantWind`, `MI_GrassWind`, `MI_VegetationWind` | Le [vent de la simulation](UNIVERS.md#vent) dans les matières |

Une recette y a quelques réglages de plus : **Leaves** (nombre de feuilles), **Leaf Size**, **Leaf Width**, **Sharp Leaves** (aiguilles à deux triangles).

Un type de flore a quatre réglages de plus, sans effet dans le jeu d'aujourd'hui : **Align To Ground** (couché sur la pente, jamais sur la plage ni sur la roche raide), **Lakeside** (seulement au bord d'un lac), **Wind Distance** (immobile
au-delà) et **Shadow Cache** (`Rigid` : l'ombre ne suit pas le vent). Un jeu de flore en a trois : **Wind Map**, **Largest Lake** et **Clear Around Camera**
(les arbres que la caméra traverse ne sont pas dessinés).

Ce qui s'accroche à une couronne (**Anchor** = `TreeCrown`, les fruits) pend aux *sockets* `Fruit_1`, `Fruit_2`... du modèle de l'arbre, et un animal s'y perche sur `Perch`. Un arbre qui n'en a pas, comme ceux du jeu d'aujourd'hui, garde un cercle
autour du sommet de sa couronne (**Anchor Spread**).

- `evo.FloraSet Leafy` montre l'essai dans la partie en cours, `evo.FloraSet` seul rend la flore du jeu.
- `Evolution.Performances.Arbres` mesure dans la même partie la flore du jeu et toutes celles de `Content/Foliage` ([mesurer](../PERFORMANCES.md#mesurer)). Pour en comparer une de plus, dupliquer `DA_FloraLeafy` dans ce dossier et
  changer ses réglages : la mesure la prend d'elle-même.

## 7. Vérifier

- **Un seul modèle.** La [scène d'essai](PASSAGE.md#scene) le montre comme le jeu, sans lancer de partie : trois lumières, trois vents.
- **À l'œil.** Lancer une partie, arrêter le temps, puis passer en mode photo (P) : l'interface disparaît. `evo.Camera <altitude> [latitude
  longitude]` pose la caméra, de l'orbite (2) au ras du sol (0,06), et `evo.Sun` met le soleil derrière elle. Regarder une forêt, une
  prairie, le sol de près et un rivage (vagues, remontée sur la plage, embruns).
- **Le coût.** Test `Evolution.Performances.Images` ([mesurer](../PERFORMANCES.md#mesurer)).
- **La vie.** Test `Evolution.Interface.Monde` : une partie affichée finit au même état qu'une partie sans affichage.
- `evo.Visuals` : instances par type de flore, éléments du tapis de sol par type (dont `ShoreSpray`) et coût de leurs
  mises à jour.
