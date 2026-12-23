# Refonte de l'univers 3D

Écrit le 23/12/2026. **Statut : choix faits par le propriétaire le 23/12/2026 (section 7), essai des arbres en préparation.** Demande : garder le côté jouet, les couleurs vives et l'eau en dégradé ; une nature plus détaillée, texturée et
luxuriante ; de belles lumières ; des animaux texturés, détaillés, cohérents avec le monde, toujours générés.

![La rive de référence, direction « vivante »](Univers/rive_vivante.jpg)

Toutes les images viennent de Blender (Cycles, calcul lent). Elles fixent une intention, pas un rendu Unreal garanti.

## 1. Ouvrir dans Blender, refaire ou modifier

Quatre fichiers à ouvrir dans Blender 5.3 (`Tools/Art/Blender/univers`, Git LFS, 129 Mo en tout). Ils s'ouvrent sur la caméra, en aperçu des matériaux ; F12 lance le
rendu final.

| Fichier | Contenu |
|---|---|
| `modeles.blend` | Les 30 modèles rangés par taille et 15 animaux, chacun avec son nom |
| `rive.blend` | La rive de référence, direction « vivante », de jour |
| `planete.blend` | La planète vue de l'orbite (sol quatre fois plus léger que sur la planche) |
| `biomes.blend` | Les huit biomes, une scène chacun : la liste des scènes est en haut à droite de la fenêtre |

Dans les scènes, l'herbe, les fleurs et les arbres sont des copies semées. Pour en retoucher un, cocher la collection « Modèles semés » dans la liste à droite : les originaux
sont alignés derrière la caméra, et toute retouche change toutes leurs copies. Aucune image externe : toutes les matières sont calculées.

**Ces fichiers sont fabriqués par les scripts.** Relancer un script avec `SAVE=` sur le même nom écrase les retouches faites à la main : enregistrer sa version sous un autre nom.
Chaque appel est à graine : même commande, même image.

| Fichier | Rôle |
|---|---|
| `evo_kit.py` | Boîte à outils : maillages, matériaux écrits comme des formules, semis d'instances, champs de distance, ciel, rendu |
| `evo_flora.py` | Arbres, buissons, herbe, fleurs, champignons, rochers, cactus, coraux |
| `evo_world.py` | Relief, couches du sol, eau, règles de semis |
| `evo_animals.py` | Animaux : corps, peau, pigments, motifs, pelages, organes, yeux |
| `scene_shore.py` | La rive : `STYLE=living\|painted\|wild`, `LIGHT=day\|gold\|night\|mist\|winter`, `VIEW=wide\|close` |
| `scene_planet.py` | La planète : `VIEW=orbit\|mid`, `SEED=n`, `MAPS=1` (planche de 18 géographies) |
| `scene_biomes.py` | Une case par biome : `BIOME=forest`, `plain`, `desert`, `coast`, `ocean`, `tundra`, `ice`, `mountain` ; `BIOME=all` les réunit dans un fichier |
| `scene_animals.py` | `BOARD=family\|genes\|steps\|heads\|budget` |
| `scene_elements.py` | Le catalogue, un modèle par image ; `BOARD=distance` compare un arbre à feuilles et sa version peinte ; `BOARD=all SAVE=fichier.blend` réunit les 30 modèles et 15 animaux dans un seul fichier |
| `export_web.py` | Un modèle en JSON pour une page web |
| `mcp_run.py`, `headless.py` | Lancer un fichier dans le Blender ouvert (serveur MCP de Blender Lab) ou dans un Blender sans fenêtre |

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --python Tools\Art\Blender\univers\headless.py -- scene_shore.py OUT=C:\temp\rive.png
```

`SAVE=fichier.blend` enregistre la scène. `WIDTH`, `HEIGHT`, `SAMPLES` et `STEP` (finesse des corps) règlent le temps de calcul. Les quatre fichiers viennent de :

```powershell
$b = "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe"; $u = "Tools\Art\Blender\univers"
& $b --background --python $u\headless.py -- scene_elements.py BOARD=all STEP=0.05 SAMPLES=64 SAVE=$u\modeles.blend
& $b --background --python $u\headless.py -- scene_shore.py STEP=0.05 WIDTH=1600 HEIGHT=900 SAMPLES=64 SAVE=$u\rive.blend
& $b --background --python $u\headless.py -- scene_planet.py SEED=12 DETAIL=7 WIDTH=1600 HEIGHT=1000 SAMPLES=64 SAVE=$u\planete.blend
& $b --background --python $u\headless.py -- scene_biomes.py BIOME=all STEP=0.05 WIDTH=1000 HEIGHT=844 SAMPLES=64 SAVE=$u\biomes.blend
```

## 2. Ce qui manque au rendu actuel

| Constat | Cause dans le projet |
|---|---|
| Rien n'a de matière | Aucune texture dans le décor : couleurs de sommets et bruit calculé dans `EvoMaterialBuilder.cpp` |
| Un arbre est un ballon | Une couronne est un seul volume simplifié (300 à 900 triangles, `EvoFloraGenerator.cpp`) |
| Le sol paraît nu à mi-hauteur | Le tapis dense d'herbe et de fleurs s'arrête à `GroundCoverMaxAltitude` = 0,32 rayon, soit 19 m. Au-dessus, il ne reste que des touffes isolées (12 emplacements par case, jusqu'à 70 m) |
| Animaux sans lien avec le monde | Une teinte pastel par lignée, aucun motif ; un corps en perles dont les anneaux se voient de près |
| Arbres et animaux semblent posés | De près, il y a déjà des fougères et des feuilles mortes sous les arbres ; il manque la mousse, et des sentiers là où passent les troupeaux |

## 3. Trois directions

| | Peinte | Vivante (recommandée) | Sauvage |
|---|---|---|---|
| Couronne d'un arbre | Volume lisse, touches peintes | 840 feuilles pleines sur des volumes ronds | 2 500 feuilles deux fois plus petites |
| Triangles d'un arbre, au plus près | Comme aujourd'hui | Environ 10 000 | Environ 20 000 |
| Animaux | Peau lisse peinte | Touffes et écailles pleines | Poil fin, couleurs sourdes |
| Ce qu'on y perd | La richesse de près | Du temps de carte graphique, à mesurer | Le côté jouet |

**« Peinte » et « vivante » se complètent.** Les volumes sont les mêmes : la version peinte est la version lointaine de la vivante. Commencer par elle ne
perd aucun travail, et les feuilles s'ajoutent ensuite de près.

L'idée de la direction « vivante » : **une seule écriture**. Une feuille, un brin, une touffe de poils et une écaille sont la même petite pièce pleine et
pliée. Le végétal et l'animal se répondent, et rien n'a besoin d'image transparente.

Planches à comparer, même terrain et même caméra : [vivante](Univers/rive_vivante.jpg), [peinte](Univers/rive_peinte.jpg), [sauvage](Univers/rive_sauvage.jpg) ; puis
[heure dorée](Univers/lumiere_doree.jpg), [nuit](Univers/lumiere_nuit.jpg), [brume](Univers/lumiere_brume.jpg), [hiver](Univers/lumiere_hiver.jpg). À d'autres hauteurs :
[planète](Univers/planete.jpg), [mi-hauteur](Univers/mi_hauteur.jpg), [au ras du troupeau](Univers/rive_de_pres.jpg). Le même arbre avec ses feuilles et en version peinte,
à trois tailles : [arbre_pres_et_loin](Univers/arbre_pres_et_loin.jpg). À la taille d'un arbre vu à mi-hauteur, les deux ne se distinguent plus.

![Trente modèles, tous générés](Univers/elements.jpg)

## 4. Les animaux

> **Règles du propriétaire (23/12/2026).**
> 1. En jeu, un animal est généré : jamais un modèle unique, toujours un assemblage de pièces choisies et déformées par ses gènes. Les animaux de Blender montrent le
>    résultat visé. Ils ne s'importent pas tels quels.
> 2. Aucun export à la main. Blender donne la base des formes, Unreal fait le reste et doit arriver aux planches. Les quelques pièces de base voyagent par les scripts et
>    les fichiers du dépôt (`creature_export.py`, puis import automatique par `BuildContent.ps1`) ; assemblage, pelage, motifs, déclinaisons, arbres, feuilles et niveaux de
>    détail sont fabriqués par Unreal.

Ce qu'on tire des maquettes, et rien d'autre :

| De la maquette | En jeu |
|---|---|
| La peau continue d'un animal | La peau commune à tous les corps (essai de l'autre session), étirée par les os |
| Ses têtes, pattes, pieds, cornes, plaques, nageoires | Un jeu de **pièces** : une forme neutre par pièce, mise à l'échelle par les gènes comme aujourd'hui (`creatures.blend`, `creature_export.py`) |
| Ses couleurs et son motif | Une **règle** : une planche de motifs commune et quelques nombres par animal, calculés depuis la lignée |
| Son pelage et ses écailles | Une **couche** de touffes commune à tous, repliée ou allongée par les gènes |
| Son regard | Une pièce œil commune : pupille selon le régime, couleur selon la lignée |

À vérifier à chaque étape : une pièce doit tenir avec toutes les autres, sur les seize corps de `evo.TestGaits` et sur les corps tirés au hasard par `evo.GalleryExtremes`.

`evo_animals.py` lit les formules du plan du corps (`body_plans.py`, miroir du C++) et la pose de repos d'`EvoSkeleton::Build`, puis fabrique
une peau continue autour de ces os. Le générateur tient de zéro à quatre paires de pattes.

**Lien avec l'essai de peau** (branche `claude/charming-newton-tbynam`, commit `07083bc`, éteint par défaut : `evo.BodySkin 1`). Cet essai donne une
seule peau pour la queue, le tronc et le cou : un tube de 32 os que le jeu étire et gonfle. Ses coordonnées de texture sont déjà les bonnes :
U va de la queue au cou, V fait le tour du corps, couture sous le ventre. Les deux travaux s'emboîtent ainsi :

1. **Pigments et motifs** dans `M_CreatureSkinOnBones` : une planche de motifs en niveaux de gris (taches, rosettes, rayures, plaques) lue en U et V, plus les
   couleurs de la lignée. Peu de code, et visible dès que la peau est validée.
2. **Pelage et écailles** : une deuxième couche posée sur le même tube, pliée par les mêmes os, repliée par le matériau quand le gène vaut 0.
3. **Tête, pattes et pieds** : ils restent des pièces. Ils reçoivent les mêmes pigments par leurs données d'instance, et de nouveaux modèles faits
   avec `evo_animals.py`.
4. **Épaules et hanches** : à prendre dans la peau plus tard, comme le prévoit l'autre session. C'est ce que montrent les maquettes.

Données à passer par animal : pelage, motif, ventre, genre et échelle du motif, contraste, longueur du poil, écailles, humidité, graine.

| Gène ou structure | Ce qu'on voit |
|---|---|
| Teinte de la lignée | Une famille de pigments naturels (dix familles autour du cercle) au lieu d'une couleur brute |
| `Pigment` | Du pâle au sombre |
| `Fur` | Longueur et densité des touffes, plus longues au cou. Proche de 0 : écailles, ou peau lisse et humide avec des nageoires. Sans nouveau gène |
| `HeatTolerance`, `Vision`, `DroughtTolerance`, `Defense`, `LungCapacity` | Oreilles, yeux, bosse, plaques, poitrail |
| `Browsing`, `Insectivory`, `Granivory` | Tête longue, museau fin, bec |
| `Horns`, `Shell`, `Fins`, `Membrane`, `Claws`, `Sensors`, `Tail` | Les organes actuels, remodelés |
| Régime | Pupille fendue du chasseur, horizontale du brouteur |
| **Nouveau** : motif de lignée | Taches, rosettes, rayures, plaques, selle : un marqueur neutre, hérité et muté comme la teinte. Aucun effet sur la survie |

Planches : [seize traits sur le même corps](Univers/genes.jpg), [des os à la peau](Univers/os_a_la_peau.jpg), [six têtes](Univers/tetes.jpg).

Un motif qui camoufle vraiment serait un autre gène, avec un avantage et un coût mesurés (`evo.TestTradeoffs`) : à décider plus tard.

![Un seul générateur, douze corps](Univers/famille.jpg)

## 5. Le monde, élément par élément

| Élément | Dans Unreal | Où intervenir |
|---|---|---|
| Arbres, buissons | Volumes peints partout, feuilles pleines ajoutées de près ; un essai avec Nanite | `EvoFloraGenerator.cpp`, `DA_FloraRecipes` (nouvelle version des recettes par défaut) |
| Vent | Il passe par le déplacement des sommets, qui refait les ombres à chaque image : le couper au loin. Le poids du vent est dans l'alpha des sommets, que le mode Voxelize de Nanite écrase : le déplacer dans un UV | `M_Vegetation`, `M_Grass` |
| Mi-hauteur | Un étage de plus par case : plaques d'herbe, de fleurs et de cailloux, visibles jusqu'à 60 m environ (un rayon) | `UEvoVegetationComponent`, `DA_Flora` |
| Sol | Textures d'herbe, de terre, de sable, de roche et de neige à la place d'une partie du bruit calculé ; sentiers là où passent les troupeaux | `M_Terrain` |
| Eau | Garder le dégradé et les vagues ; ajouter filets de lumière, reflets, roseaux, nénuphars. Essayer le matériau Single Layer Water | `M_Water`, `DA_Flora` (source `Shore`) |
| Lumière | Soleil, ciel et brume de couleurs opposées, feuilles qui laissent passer la lumière. Pas de rebond (décision du 22/12/2026) | `AEvoSkyEnvironment`, matériaux |
| Nuages | Plus petits et doux, pour ne plus cacher le sol | `M_Cloud`, `UEvoCloudLayerComponent` |
| Neige, glace, brume | La simulation a déjà le froid, les saisons et la météo : les montrer sur les feuilles, l'eau et l'air | Champs de la phase 7E |
| Biomes | Modèles propres : grès et cactus, séracs, saules nains, récif, palmiers | Nouvelles recettes |

![Les huit biomes](Univers/biomes.jpg)

### Ce que propose Unreal 5.9, et ce qu'on en prend

D'après la documentation d'Epic, lue le 23/12/2026 :

| Outil | Ce que dit la documentation | Proposition |
|---|---|---|
| [Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US) (déjà actives) | Sans Nanite, la géométrie y coûte bien plus cher ; Nanite est conseillé même pour les petits maillages. Un matériau qui déplace les sommets fait recalculer les ombres à chaque image ; une distance d'arrêt existe | Couper le vent au loin. Mesurer Nanite dès l'essai |
| [Nanite Foliage](https://dev.epicgames.com/documentation/unreal-engine/nanite-foliage?lang=en-US) | Expérimental. Feuilles à transparence déconseillées. Ses voxels écrasent l'alpha des couleurs de sommets | Un essai, sans en dépendre. Des feuilles pleines dans tous les cas |
| [Procedural Vegetation Editor](https://dev.epicgames.com/documentation/unreal-engine/procedural-vegetation-editor-in-unreal-engine?lang=en-US) | Expérimental, avec de gros changements possibles d'une version à l'autre : les plantes faites en 5.7 ne s'ouvrent pas en 5.8 | Non. Le générateur du projet fait déjà ce travail |
| [Local Fog Volumes](https://dev.epicgames.com/documentation/unreal-engine/local-fog-volumes-in-unreal-engine?lang=en-US) | Sphères de brume, 32 par vue au départ, coût proche de celui d'une lumière dynamique, sans ombre. Sur un matériau transparent, calcul par sommet seulement | Oui, posées par le champ de brume de la simulation. Vérifier le raccord avec l'eau |
| [Single Layer Water](https://dev.epicgames.com/documentation/unreal-engine/single-layer-water-shading-model-in-unreal-engine?lang=en-US) | Diffusion, absorption, reflets, réfraction et ombres ; pas les filets de lumière | Un essai face à `M_Water` |
| [Instanced Skinned Mesh](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UInstancedSkinnedMeshComponent?lang=en-US) | Données par instance | Oui pour la foule, si l'essai de peau est retenu |
| [MegaLights](https://dev.epicgames.com/documentation/unreal-engine/megalights-in-unreal-engine?lang=en-US) | Demande le lancer de rayons matériel, éteint dans ce projet | Non |

## 6. Budget et ordre

Repère : 6,94 ms par image (144 images/s). Mesuré le 22/12/2026 avec 2 000 animaux en 1600 × 900, RTX 5070 Ti : 2,8 ms de carte graphique, 3,6 à 4,2 ms par image.
**Aucun coût de cette proposition n'est mesuré** : Unreal n'était pas disponible dans la session qui l'a écrite.

1. **Essai**, prêt à lancer : section 8. Les mêmes arbres avec leurs feuilles, peints, puis avec Nanite, plus une prairie à mi-hauteur, dans le monde de
   `frames_quick.txt`. Ensuite, régler la distance où les feuilles apparaissent.
2. **Arbres et buissons**, puis `beauty.txt`, `render_check.txt`, `frames_quick.txt`.
3. **Sol et mi-hauteur.**
4. **Lumière, ciel, eau.**
5. **Animaux**, une fois l'essai de peau compilé et vu en jeu. La maquette complète (40 000 à 95 000 triangles, plus les yeux) pour l'animal
   suivi, une version à 10 000 pour ses voisins, quelques centaines au loin. `build(..., budget=10000)` fabrique la version légère : [comparaison](Univers/animal_allege.jpg),
   65 000 triangles contre 11 500, mêmes formes et mêmes couleurs.
6. **Biomes**, un par un, puis saisons, météo et nuit.

Règles qui ne bougent pas : le rendu ne touche jamais la simulation (`evo.TestCamera`), tout reste réglable dans des Data Assets, chaque gène reste visible.

## 7. Décisions du propriétaire (23/12/2026)

| Question | Choix |
|---|---|
| Direction | **Vivante de près, peinte au loin** |
| Couleurs des animaux | **Pigments naturels** : la teinte de la lignée choisit la famille de couleurs |
| Motifs | **Signature de lignée** : hérités, sans effet sur la survie |
| Taille des arbres | **Plus grands** : environ une fois et demie par rapport aux animaux |
| Nuit | **Lumineuse** : fleurs, champignons, lucioles |
| Première étape après l'essai | **Arbres et mi-hauteur** |
| Animaux | Générés par assemblage de pièces, jamais un modèle unique (section 4) |
| Fabrication | Par Unreal, sans export à la main depuis Blender (section 4) |

## 8. L'essai des arbres et de la mi-hauteur (écrit le 23/12/2026, pas encore lancé dans Unreal)

![Aujourd'hui et l'essai](Univers/essai_arbres.jpg)

Image dessinée hors d'Unreal, avec les vrais modèles du générateur du jeu et le vrai code de la matière. La lumière et le sol y sont provisoires.

**Sur le PC, éditeur fermé, une seule commande :**

```powershell
.\Tools\FoliageTrial.ps1
```

Elle compile, fabrique les modèles, mesure cinq fois trois vues à 2 000 animaux, prend vingt captures et affiche un tableau (`Saved\FoliageTrial`).
Le jeu ne change pas : l'essai a ses propres modèles et ses propres jeux de flore dans `Content/Foliage`, que Git ignore. Pour s'y promener en
jouant, dans la console : `evo.FloraSet Leafy`, `Painted`, `Nanite`, puis `Current` pour revenir.

| Jeu de flore | Ce qu'on voit |
|---|---|
| `Current` | La flore du jeu, mesurée au début et à la fin : l'écart entre les deux donne la précision de la mesure |
| `Leafy` | Vraies feuilles de près (2 500 à 5 600 triangles par arbre), moins de feuilles et plus grandes à mi-distance (900 à 1 500), volume peint au loin (320 à 830, puis la moitié) |
| `Painted` | Le volume peint partout |
| `Nanite` | Toutes les feuilles, allégées par Nanite |

Dans les trois jeux d'essai : arbres une fois et demie plus grands et deux fois moins nombreux, huit plaques d'herbe et deux plaques de fleurs par case, couchées
sur la pente et visibles jusqu'à 90 m, vent arrêté au-delà de 45 m.

**Réglages, sans toucher au code.** `Content/Art/DA_FoliageRecipes` : nombre, longueur et largeur des feuilles, tailles à l'écran où l'on change de niveau
(`LevelScreens`), puis bouton *Generate Meshes*. `M_Foliage` : ombre, lumière et chaleur du feuillage, mousse, relief peint, lumière à travers les feuilles, vent.
Une nouvelle graine dans une recette donne un nouvel arbre.

**Vérifié sans Unreal.** Les 84 modèles actuels sortent identiques, au bit près, de l'ancien et du nouveau générateur. Le code de la matière compile et
dessine l'image ci-dessus. L'étape de fabrication tourne avec des classes de remplacement : 81 modèles, trois jeux de flore, `DA_Flora` intact. La pente des plaques est juste à un
demi-degré près. **Pas vérifié** : la compilation avec le moteur, le coût, l'image dans le jeu.

**Lire le résultat.** Le repère est 6,94 ms par image. Si `Leafy` reste en dessous dans les trois vues, il devient la flore du jeu. Sinon, baisser le nombre de feuilles
ou relever `LevelScreens`. `Nanite` ne vaut la peine que s'il est plus rapide que `Leafy`.
