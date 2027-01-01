# Flore, sol et eau : comment ça marche et comment les modifier

Tout se règle dans l'éditeur, avec un Data Asset et quatre matériaux. Le code C++ place les plantes, mais aucun modèle ni réglage n'y est écrit en dur.

| Où | Rôle | Qui le lit |
|---|---|---|
| `Content/Meshes/Trees/SM_*` | Les arbres, [faits dans Blender](PASSAGE.md#arbres) : `SM_Oak`, `SM_Oak_2`... | `DA_Flora` |
| `Content/Meshes/Decor/SM_*` | Tout le reste, [fait dans Blender](PASSAGE.md#decors) : petites plantes, pierres, fonds marins, aliments entiers et mangés, plantes du joueur, os et insectes. `SM_Bush`, `SM_Bush_2`... | `DA_Flora` |
| `Content/Meshes/SM_CloudPuff`, `SM_SprayPuff`, `_1`, `_2` | Le nuage et les embruns | `BP_Planet`, `DA_Flora` |
| `Content/Data/DA_Flora` | Ce que le jeu affiche : types de plantes, variantes, tailles, densités, biomes, tapis de sol | `UEvoVegetationComponent`, `UEvoGroundCoverComponent` (sur `BP_Planet`) |
| `M_Foliage`, `M_Terrain`, `M_Water`, `M_Spray` | Couleurs, vent, détail du sol de près, eau et vagues, embruns | Instances de matériaux ou valeurs par défaut |

## 1. Les modèles

**Tous les modèles viennent de Blender**, par [une seule commande](PASSAGE.md#decors). Pour changer une plante, retoucher son `.blend` ; pour en ajouter une forme, la modeler à côté, puis la choisir dans `DA_Flora`, dans le champ **Mesh** ou **Variants** du type.

Quatre modèles restent d'un ancien générateur, retiré le 1/1/2027 : le nuage et les trois bouffées d'embruns. Ce sont des assets comme les autres, à remplacer depuis Blender le jour où ils doivent changer. `Tools/Art/Blender/flora.blend` garde l'archive des anciens modèles.

### Couleur des sommets

La commande l'écrit, `M_Foliage` la lit :

- **R** : 1 sur une feuille, qui prend la couleur du lieu ; 0 ailleurs.
- **G** : ce qu'on y voit du ciel (1 = à découvert, 0 = caché).
- **B** : sur une feuille, sa nuance à elle, et 0 sur le volume caché dans la couronne ; sur le bois, sa sorte :
  - 0 : écorce (`TrunkColor`) ;
  - 0,42 : bois mort ;
  - 0,5 : écorce claire (`PaleBarkColor` : bouleau).
- **A** : poids du vent (0 = rigide, 1 = bout de brin ou de feuille qui bouge pleinement).

Une face qui garde [sa matière de Blender](PASSAGE.md#decors) ne lit que G et A.

## 2. Ce que le jeu affiche : `DA_Flora`

### Plantes des cases (`Types`)

Chaque case de la planète a quelques emplacements par étage (`SlotsPerLayer` : 10 arbres, 4 arbustes, 12 au sol,
3 rochers...). Un emplacement affiche le type de son étage le mieux adapté à la case (poids par biome, température).
Il pousse et dépérit avec la simulation : couvert forestier pour les arbres, herbe pour les plantes, stock pour les
nourritures. Par type :

- **Mesh** et **Variants** : chaque emplacement tire l'un de ces modèles. **Eaten** : les mêmes une fois mangés, pour [un aliment](#reste).
- **Size**, **SizeJitter** : hauteur, en fraction de la taille d'une case.
- **WidthJitter** : largeur relative tirée par plante (individus élancés ou étalés).
- **SizeFromGrowth** : arbres plus petits là où le couvert est faible, grands dans les vieilles forêts.
- **Density**, **BiomeWeights**, **TemperatureRange**, **CullDistance** : présence et distance d'affichage. Les poids sont des parts d'emplacements : sous un total de 1, le reste demeure vide. Une forêt doit avoir des arbres pour un total de 1 à
  chaque température de 0 à 40 °C, saules non compris : l'éditeur refuse la flore sinon. [Le climat de chaque arbre](UNIVERS.md#semer).
- **Own Slots** : des emplacements à elle seule dans chaque case, en plus de ceux de son étage. Ainsi les récifs sont denses sans prendre la place des rochers marins.
- **Lakeside** : seulement sur un lac ou à son bord, une eau fermée de **Largest Lake** cases au plus. **Depth Range** : la profondeur du fond où pousse une plante marine.
- **Reef**, pour un corail : jamais dans un lac, et toujours sous la surface. Là où la mer est basse, il reste petit. Ce qui se mange ou se plante au fond de l'eau y reste de même, sans rien cocher, et pousse aussi dans les lacs.
- **Align To Ground** : couché sur la pente, jamais sur la plage ni sur la roche raide. Sur une bosse, il s'y enfonce : ce qui est large, une nappe de fleurs par exemple, y flotterait. À laisser à 0 pour un aliment ou une plantation : on ne les verrait plus sur ces pentes et ces plages.
- **Wind Distance** : immobile au-delà. **Shadow Cache** : avec `Rigid`, l'ombre ne suit pas le vent.

<a id="modeles-de-blender"></a>

**Un modèle venu de Blender** a déjà [ses couleurs et son vent](PASSAGE.md#decors). **Material** reste vide, et trois réglages comptent :

- **Mesh Height** : sa hauteur dans Blender, en centimètres. À `Size` × 450, il garde dans le jeu sa taille de Blender.
- **Tint** : la couleur que prend ce qui est vert en lui. `Leaves` pour presque tout, même une fleur ou une pierre moussue : ses feuilles et sa mousse suivent le lieu. `Fixed`, avec la couleur de **Lush Leaf Color**, pour une plante qui reste
  verte en plein désert ; une autre couleur la reteint.
- **Wind Distance** : 1 pour une plante que le vent ne bouge jamais, comme un cactus à épines.

<a id="reste"></a>

**Un aliment montre ce qu'il en reste.** Il a deux modèles par forme : l'entier dans **Mesh** et **Variants**, le même une fois mangé dans **Eaten**, dans le même ordre, et **Food Display** sur `Ripeness`. Ses plantes se
tiennent partout où la case peut en porter, et il y en a autant d'entières qu'il reste de stock : une sur deux dans une case à moitié mangée, aucune dans une case vide, toutes quand elle a repoussé. Rien d'autre à régler.

- **Une plante mangée attend un peu avant de redevenir entière** : un cinquième de ce que la case peut porter. Sans cela, elle [clignoterait sous un troupeau](UNIVERS.md#mesure-v5).
- **Ce que le joueur plante commence à 10 % de ce que la case peut porter.** Le modèle mangé est donc aussi celui d'un jeune plant : petit et terne, jamais mort.
- **Une carcasse n'a pas de modèle mangé** : rien ne la fait repousser. Sur `Stock`, il y en a moins quand le stock baisse : le squelette le suit, et les os épars, plus nombreux (**Density**), restent jusqu'au bout.
- `Evolution.Environnement.Aliments` remplit et vide chaque aliment, dans la flore du jeu et dans chaque [essai](#essai), et compte ce qui s'en voit.

<a id="nuages"></a>

**Un nuage d'insectes** (**Particles**) suit le stock d'un aliment : moins il en reste, moins il y en a. Un modèle par nuage. Venu de Blender, il garde ses couleurs : **Material** reste vide, et **Mesh Size** est sa largeur dans Blender, en centimètres.
**Size** est sa largeur dans le jeu, en fraction d'une case, et **Height** le tient au-dessus de l'herbe, qui le cacherait.

Deux réglages valent pour toute la flore : **Wind Map**, la texture où s'écrit [le vent de la simulation](UNIVERS.md#vent), et **Clear Around Camera**, sous laquelle les arbres que la caméra traverse ne sont pas dessinés.

Ce qui s'accroche à une couronne (**Anchor** = `TreeCrown`, les fruits) pend aux *sockets* `Fruit_1`, `Fruit_2`... du modèle de l'arbre, et un animal s'y perche sur `Perch`. Un modèle qui n'en a pas garde un cercle autour du sommet de sa
couronne (**Anchor Spread**). **Fruit**, sur un arbre, dit lequel : le fruit de son essence, choisi parmi les modèles du type qui pend aux couronnes. Vide, il porte n'importe lequel.

**La prairie se voit aussi de mi-hauteur**, plus haut que le tapis ci-dessous : des plaques d'herbe de 2,4 m (`MeadowPatch`), qui s'arrêtent à la neige, et des nappes de fleurs de 2 m, d'une ou deux espèces, propres à la plaine et à la côte (`FlowerPatch`), à
la forêt (`WoodFlowerPatch`), à la toundra et à la montagne (`ColdFlowerPatch`).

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
| **MaxGroundCoverItems** | Plafond d'éléments affichés. Au-delà, tout s'éclaircit d'autant, et une prairie mangée montre autant d'herbe qu'une pleine : l'éditeur refuse une flore dont l'herbe l'atteint près du sol |

## 3. Matériaux

- **M_Foliage** : tout ce qui vient de Blender. Vraies feuilles, ombre entre les bouquets, vent dans la branche et dans la feuille. Avec `FromBlender`, que coche la commande, couleur, relief et éclat viennent de Blender, et seul ce qui est vert prend
  la couleur du lieu : le calcul est dans le nœud « Colours of Blender », et `LushColor` y répète **Lush Leaf Color**. `MI_FoliageCherry` l'accorde au rose du cerisier.
- **MF_PlantWind** : le vent de la case, que lit `M_Foliage`.
- **T_FoliagePaint** : des coups de pinceau, que `M_Foliage` pose sur les feuilles et les écorces.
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

## 4. Niveaux de détail (LOD)

Un seul modèle par plante suffit, Nanite se charge du reste ([décidé pour les arbres le 31/12/2026, après mesure](UNIVERS.md#mesure-v1), et mesuré pour [les petites plantes](UNIVERS.md#mesure-v4) et [les aliments](UNIVERS.md#mesure-v5)).

<a id="essai"></a>

## 5. Comparer une autre flore à celle du jeu

Pour montrer des plantes avant de les mettre dans le jeu, comme aux lots V4 et V5 de la [refonte](UNIVERS.md) :

1. Dans l'éditeur, dupliquer `DA_Flora` dans `Content/Foliage`, sous un nom qui commence par `DA_Flora`, par exemple `DA_FloraEssai`, et y changer ce que l'on veut. La flore du jeu n'en dépend pas.
2. `evo.FloraSet Essai` la montre dans la partie en cours, `evo.FloraSet` seul rend celle du jeu. Seul l'affichage change.
3. `Evolution.Performances.Arbres` mesure la flore du jeu et, dans la même partie, toutes celles de `Content/Foliage` ([mesurer](../PERFORMANCES.md#mesurer)).
4. Une fois l'essai validé, recopier ses lignes dans `DA_Flora`, puis le supprimer.

## 6. Vérifier

- **Un seul modèle.** La [scène d'essai](PASSAGE.md#scene) le montre comme le jeu, sans lancer de partie : trois lumières, trois vents.
- **À l'œil.** Lancer une partie, arrêter le temps, puis passer en mode photo (P) : l'interface disparaît. `evo.Camera <altitude> [latitude
  longitude]` pose la caméra, de l'orbite (2) au ras du sol (0,06), et `evo.Sun` met le soleil derrière elle. Regarder une forêt, une
  prairie, le sol de près et un rivage (vagues, remontée sur la plage, embruns).
- **Le coût.** Test `Evolution.Performances.Images` ([mesurer](../PERFORMANCES.md#mesurer)).
- **La vie.** Test `Evolution.Interface.Monde` : une partie affichée finit au même état qu'une partie sans affichage.
- `evo.Visuals` : instances par type de flore, éléments du tapis de sol par type (dont `ShoreSpray`) et coût de leurs
  mises à jour.
