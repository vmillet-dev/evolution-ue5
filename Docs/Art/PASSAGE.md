# De Blender à Unreal

Tous les modèles de la [refonte 3D](UNIVERS.md) se font dans Blender : animaux, arbres, petites plantes, pierres, et n'importe quel objet avec ses textures. **Une seule commande les contrôle et les met à jour dans
Unreal**, sans rien exporter ni importer à la main. Les fichiers `.blend` sont la source : la commande les lit et ne les réécrit jamais.

**État au 1/1/2027 : la commande est en service, et [un arbre, une fleur ou une pierre y passent de la même façon](#decors).** Les 37 pièces d'animaux et les trois exemples sont des formes provisoires. Les arbres sont des
modèles finis, validés par le propriétaire : [quatre par essence](UNIVERS.md#variantes), et un grand chêne en plus. Ce sont [les arbres du jeu](UNIVERS.md#semer). Les petites plantes, les pierres et les fonds marins du jeu
en viennent aussi, depuis le 1/1/2027.

[Retoucher](#retoucher) · [Le voir comme dans le jeu](#scene) · [Une plante, une pierre, un objet](#decors) · [Une pièce d'animal](#pieces) · [Un arbre](#arbres) · [Un modèle refusé](#refus) · [Au loin](#niveaux) · [Dans Unreal](#unreal) ·
[Ce que porte un sommet](#sommets) · [Comment elle marche](#fonctionnement) · [Vérifier](#verifier)

![Le même animal et le même chêne, Blender à gauche, Unreal à droite](Univers/passage.jpg)

<a id="retoucher"></a>

## Retoucher un modèle

1. Ouvrir son fichier dans Blender 5.3, le retoucher, l'enregistrer.
2. Dans Unreal, menu **Tools > Update From Blender**. Une notification dit ce qui a été mis à jour, ou refusé et pourquoi.
3. **Le modèle apparaît dans la [scène d'essai](#scene)**, sous le ciel du jeu.

Sans ouvrir Unreal, la même chose depuis la racine du projet :

```powershell
.\Tools\Models.ps1
```

| Fichier de `Tools/Art/Blender` | Contenu | Modèles dans Unreal |
|---|---|---|
| `animaux/troncs.blend` | 5 troncs | `SK_Trunk_*`, six par tronc |
| `animaux/queues.blend` | 5 queues | `SK_Tail_*` |
| `animaux/tetes.blend`, `sens.blend` | 12 têtes, 2 oreilles | `SK_Head_*`, deux par tête : fermée, puis ouverte pour ses oreilles (`_At0`) ; `SK_Sense_*`, un par côté |
| `animaux/membres.blend`, `pieds.blend` | 4 membres, 8 mains et pieds | `SK_Limb_*`, `SK_End_*`, un par côté |
| `animaux/bouchons.blend` | 1 bouchon, pour une place de membre vide | `SK_Cap_*`, trois par côté |
| `animaux/gabarit.blend` | Le corps de repos, ses os, ses raccords. **Ne pas y toucher** : toutes les pièces sont faites dessus | `SK_Mannequin`, et le squelette commun à toutes les pièces |
| `arbres/chene.blend`, `chenes.blend`, `chenes_hauts.blend` | Le premier chêne ; trois autres ; un grand, pour la canopée | `SM_Oak` ; `SM_Oak_2`, `_3`, `_4` ; `SM_Oak_5` |
| `arbres/sapins.blend`, `sapins_elances.blend`, `bouleaux.blend`, `parasols.blend`, `palmiers.blend`, `cerisiers.blend`, `saules.blend`, `arbres_morts.blend` | Quatre arbres chacun | `SM_Fir`, `SM_SlimFir`, `SM_Birch`, `SM_Parasol`, `SM_Palm`, `SM_Cherry`, `SM_Willow`, `SM_DeadTree` ; puis `_2`, `_3`, `_4` |
| `decors/buissons.blend`, `fleurs.blend`, `pierres.blend` | Un modèle chacun, les trois premiers : buisson fleuri, coquelicot, pierre moussue | `SM_Bush`, `SM_Poppy`, `SM_MossyRock` |
| `decors/herbes.blend` | Herbe et herbe sèche : trois touffes, trois brins de tapis et trois plaques de 2,4 m ; trois touffes sèches et trois petites | `SM_Grass`, `SM_MeadowGrass`, `SM_MeadowPatch`, `SM_DryGrass`, `SM_DryTuft` ; puis `_2`, `_3` |
| `decors/fleurs_des_champs.blend` | Un second coquelicot, deux marguerites, lupins, campanules, tulipes, linaigrettes et trèfles, quatre petites fleurs, et huit nappes de 2 m faites de ces fleurs | `SM_Daisy`, `SM_Lupin`, `SM_Bellflower`, `SM_Tulip`, `SM_Cottongrass`, `SM_TinyFlowers`, `SM_Clover`... ; `SM_DaisyPatch` et les autres nappes |
| `decors/arbustes.blend` | Deux autres buissons fleuris ; buisson sec, petit saule roux et bruyère, trois formes de chaque | `SM_Bush_2`, `_3` ; `SM_DryBush`, `SM_RedWillow`, `SM_Heather`, puis `_2`, `_3` |
| `decors/sous_bois.blend` | Trois fougères, deux jeunes pousses feuillues et deux à aiguilles, trois pieds de champignons, trois tas de feuilles mortes, trois troncs couchés et deux souches | `SM_Fern`, `SM_Sapling`, `SM_FirSapling`, `SM_Mushroom`, `SM_Litter`, `SM_Deadwood`, `SM_Stump` |
| `decors/cactus.blend` | Trois cactus, trois figuiers de Barbarie, trois agaves | `SM_Cactus`, `SM_PricklyPear`, `SM_Agave` |
| `decors/roches.blend` | Deux autres pierres moussues ; pierres à lichen, grises, rouges et marines, colonnes de grès et tas de cailloux, trois de chaque ; quatre blocs de glace | `SM_MossyRock_2`, `_3` ; `SM_LichenRock`, `SM_GreyRock`, `SM_RedRock`, `SM_SeaRock`, `SM_Sandstone`, `SM_Pebbles`, `SM_IceBlock` |
| `decors/rivage.blend` | Trois touffes de massettes, trois groupes de nénuphars | `SM_Reeds`, `SM_WaterLily` |
| `decors/fonds_marins.blend` | Coraux en corne, en table et en cerveau, éponges, anémones et gorgones, trois de chaque | `SM_StaghornCoral`, `SM_TableCoral`, `SM_BrainCoral`, `SM_Sponge`, `SM_Anemone`, `SM_SeaFan` |
| `decors/graines.blend`, `fruits.blend`, `cactus_juteux.blend` | Un aliment chacun, entier puis mangé : blé, pommes, cactus juteux | `SM_Wheat`, `SM_Apples`, `SM_JuicyCactus` ; puis les mêmes noms avec `_Eaten` |
| `decors/graines_sauvages.blend` | Plumets crème et millet orange, entiers puis mangés | `SM_Plume`, `SM_Millet` ; puis `_Eaten` |
| `decors/fruits_des_arbres.blend` | Baies, gousses, dattes et cônes, [un fruit par essence](FLORE.md#2-ce-que-le-jeu-affiche--da_flora), entiers puis mangés | `SM_Berries`, `SM_Pods`, `SM_Dates`, `SM_Cones` ; puis `_Eaten` |
| `decors/feuilles_a_brouter.blend`, `tubercules.blend` | Trois touffes de jeunes tiges ; patates rousses, patates violettes et racines orange. Entières puis mangées | `SM_Browse`, `SM_Tuber` ; puis `_Eaten` |
| `decors/algues.blend` | Trois nappes d'algues et trois laminaires, entières puis mangées | `SM_Algae`, `SM_Kelp` ; puis `_Eaten` |
| `decors/plantations.blend` | Ce que le joueur plante pour nourrir : trois groupes de champignons en entonnoir, trois de lichen, deux autres cactus juteux. Entiers, puis mangés ou encore jeunes | `SM_Chanterelle`, `SM_Lichen`, `SM_JuicyCactus_2`, `_3` ; puis `_Eaten` |
| `decors/abris_et_soins.blend` | Ce que le joueur plante pour abriter et soigner : trois fourrés épineux, deux saules nains, trois herbes qui soignent, trois récifs | `SM_Thicket`, `SM_DwarfWillow`, `SM_HealingHerb`, `SM_PlantedReef` |
| `decors/restes.blend` | Ce que laisse une carcasse : deux squelettes, trois jonchées d'os, deux groupes de champignons pâles | `SM_Skeleton`, `SM_Bones`, `SM_PaleFungi` |
| `decors/insectes.blend` | Un papillon de nuit du sous-bois, un moucheron des essaims, une mouche des carcasses. [Le jeu en fait des nuages](FLORE.md#nuages) | `SM_Insect`, `SM_Midge`, `SM_Fly` |
| `decors/exemples.blend` | Trois exemples : une image, une matière calculée, une matière qui éclaire | `SM_Exemple_*` |

- **Lancée avec l'éditeur ouvert, la commande lui confie le travail**, et le modèle change sous vos yeux. Pendant une partie jouée dans l'éditeur, elle attend qu'elle finisse, et le menu est grisé.
- `Content/Art/DA_BlenderModels` garde les réglages, le même bouton et la liste complète du dernier passage.
- **Seul ce qui a changé est refait.** Tout refaire prend une bonne minute. Relancer sans rien changer prend dix secondes et ne touche à aucun fichier.
- **Blender aussi peut rester ouvert**, mais la commande lit le fichier enregistré, pas la fenêtre. Ce qui est masqué ou resté en mode Édition passe quand même.
- **Une copie de sauvegarde se range ailleurs** : deux fichiers du même dossier qui donnent le même modèle sont refusés tous les deux.
- **Renommer ou supprimer un modèle dans Blender** ne supprime pas l'ancien dans Unreal : l'y supprimer à la main.
- Après une récupération du projet, lancer la commande une fois : elle fabrique les pièces d'animaux, qui [ne sont pas dans Git](#unreal). Compter trois à quatre minutes, le temps qu'Unreal découvre le projet.

<a id="scene"></a>

## Le voir comme dans le jeu

![La scène d'essai ouverte sur le grand chêne, ses choix à droite ; en dessous, un saule à midi, au soleil bas et la nuit, et une tête d'animal](Univers/scene_essai.jpg)

La **scène d'essai** s'ouvre toute seule sur le modèle que l'on vient de mettre à jour : arbre, décor ou pièce d'animal. Rien à préparer. Ses choix sont à droite, dans le panneau *Details* :

- **Light**, la lumière : midi (*Noon*), soleil bas (*Low Sun*) ou nuit (*Night*).
- **Wind**, le vent : nul (*Calm*), ordinaire (*Ordinary*) ou fort (*Strong*).
- **Model**, un autre modèle à regarder ; **Piece** pour une pièce d'animal.

La touche G cache le contour orange, Alt + clic gauche tourne autour du modèle, la molette avance. Pour y revenir sans rien mettre à jour, ouvrir `Content/Tests/L_ModelStage`, et cliquer `ModelStage` dans la liste des acteurs.

**C'est le jeu que l'on voit** : son ciel, son soleil, le sol d'une prairie, ses matières. Les autres plantes n'y sont pas (**Show Preview Plants**, décoché sur la planète de cette carte). Une plante que la flore sème y a la taille, la couleur, la matière et le vent qu'elle a dans le jeu. Un modèle qui n'y est pas encore
garde sa taille, et ses feuilles le vert ordinaire.

- Si le niveau ouvert n'est pas enregistré, Unreal demande d'abord quoi en faire. En quittant la scène, répondre non : elle n'a rien à garder.
- **De quoi elle est faite** : la planète et le ciel du jeu, et un seul Blueprint, `BP_ModelStage`, qui tourne le soleil, pose le modèle et lit la flore nommée dans **Flora**. Une lumière ou un vent de plus : une ligne dans `E_StageLight` ou
  `E_StageWind`, et sa valeur dans ce Blueprint. **Stage**, dans `DA_BlenderModels`, dit quelle carte ouvrir ; vide, aucune ne s'ouvre.
- **Hors du jeu, personne ne dit à une feuille sa couleur ni son vent.** Elle prend ceux que `M_Foliage` et `MF_PlantWind` donnent par défaut, dans la scène comme dans l'aperçu et la vignette d'un modèle. Un nombre négatif, à la place du numéro de la
  case, est la force du vent.

<a id="decors"></a>

## Faire une plante, une pierre, un objet

**Tout passe de la même façon, avec ses matières et ses images** : un arbre, une fleur, une pierre, une lampe. Une nouvelle famille ne se déclare nulle part, ni dans l'outil ni dans Unreal. `arbres` et `decors` ne sont que deux dossiers
pour ranger les fichiers.

1. Dans Blender, ouvrir `Tools/Art/Blender/decors/exemples.blend`, l'enregistrer sous un autre nom dans le même dossier (*File > Save As*), et y effacer les trois exemples. Un fichier par famille est commode, pas obligatoire.
2. Modeler dans la collection « Décor ». **Un objet donne un modèle**, avec ce qui lui est attaché (Ctrl+P). Unreal reçoit `SM_` et son nom. On range comme on veut dans des sous-collections.
3. Enregistrer, puis **Tools > Update From Blender**.

L'objet arrive tel qu'on le voit : modificateurs, rotation et taille compris. Sa place dans la scène ne compte pas. Son origine est le point qui touchera le sol.

### Ce que le jeu en fait

Rien à régler : la forme et les couleurs suffisent.

| | Dans le jeu |
|---|---|
| **Le vent** | Une feuille ou un pétale, une face mince dont on voit le bord, cède au vent : rien au ras du sol, tout à partir de 30 cm. Une forme fermée, comme une pierre, ne bouge pas, même si son dessous est resté ouvert |
| **Le lieu** | Ce qui est vert jaunit au sec et fonce au froid, comme les autres plantes. Un pétale, une écorce ou une pierre gardent leur couleur |
| **Les couleurs du jeu** | Une matière nommée **Écorce**, **Écorce claire**, **Bois mort**, **Feuille** ou **Fleur**, au singulier ou au pluriel et sans image, prend celles du jeu au lieu de celles de Blender. Les arbres s'en servent. Tout autre nom garde ce que l'on voit dans Blender |
| **Au loin** | Nanite allège le modèle, et ses feuilles couvrent toujours autant |

**Une plante touffue**, comme le buisson, sème ses feuilles [comme un arbre](#arbres) : un point par feuille, sous l'objet. Un autre semis, des fleurs par exemple, arrive tel quel.

**Un aliment** est fait de deux objets : l'entier, puis le même une fois mangé, `Wheat` et `Wheat_Eaten` par exemple, sur la même origine et à la même échelle. Un fruit pend par le haut : son attache est à la même hauteur dans les deux.
Il reste à les choisir [dans la flore](FLORE.md#reste), qui passe de l'un à l'autre.

Une plante qui ne doit pas bouger, ou rester verte en plein désert, se dit [dans la flore](FLORE.md#modeles-de-blender), pas dans Blender.

![Les 48 modèles des maquettes, sans aucun réglage, le 30/12/2026 : Blender en haut, Unreal en bas](Univers/passage_decors.jpg)

### Lui donner une texture

1. Sélectionner l'objet, puis l'onglet *Material* (la sphère, à droite) et *New*.
2. À côté de *Base Color*, cliquer le point jaune, choisir *Image Texture*, puis *Open* et l'image.
3. L'image est absente ou étirée : la dérouler sur l'objet. Mode Édition (Tab), tout sélectionner (A), menu *UV > Smart UV Project*.
4. *File > External Data > Pack Resources* range l'image dans le fichier, qui se suffit alors à lui-même.

Le même point jaune sert pour *Roughness* (mat ou brillant), *Metallic* et *Emission* (l'objet éclaire). Pour le relief : *Normal*, puis *Normal Map*, avec une image réglée sur *Non-Color*.

**Les autres matières passent aussi** : bruit, dégradés, mélanges, projections, couleurs peintes sur les sommets. Unreal ne sait pas les calculer, alors la commande les peint sur l'objet, dans ses propres images. Rien à faire de
plus : `Exemple_Calcule` en est une. Ces images ont 256 pixels par mètre et 2 048 de côté au plus : sur un objet de plus de huit mètres environ, préférer une image qui se répète, posée comme ci-dessus.

| Unreal montre | Unreal ne montre pas, et la commande le dit (« À SAVOIR ») |
|---|---|
| Couleur, éclat, rugosité, métal, relief, lumière propre, trous d'une image | Verre, vernis, velours, lumière à travers une feuille ou sous une surface |

### Le retoucher

- **Forme, couleur ou image : enregistrer et relancer.** Seul ce qui a changé est refait. Une image gardée à côté du fichier est suivie aussi : la retoucher dans un autre logiciel suffit.
- **Ce que l'on choisit dans Unreal sur le modèle reste** : une autre matière, Nanite, un groupe de niveaux de détail. Les matières `M_` et les images `T_` venues de Blender, elles, sont réécrites : pour en faire une
  variante dans Unreal, la dupliquer dans un autre dossier.
- **Les noms relient tout.** Renommer un objet donne un nouveau modèle. Renommer une matière fait oublier celle que l'on avait choisie à sa place dans Unreal.

### Le mettre dans le jeu

Dans `DA_Flora`, le choisir comme **Mesh** ou **Variants** d'un type ([guide de la flore](FLORE.md#2-ce-que-le-jeu-affiche--da_flora)), donner sa hauteur en centimètres dans **MeshHeight** et laisser **Material** vide : le modèle garde les
siennes, avec le vent et la couleur du lieu.

<a id="pieces"></a>

## Modeler une pièce d'animal

Les règles de la peau sont dans [UNIVERS.md, section 4](UNIVERS.md#des-pièces-libres-des-raccords-communs). En pratique :

- **Une pièce est un objet de la collection « Pièces »**, avec son squelette. X vers le museau, Z vers le haut. On la range où l'on veut dans la scène, sans la tourner ni l'agrandir.
- **Une pièce de plus** : dupliquer un objet et son squelette, changer le nom, retoucher. Le nom commence par la famille ; Unreal reçoit `SK_` et ce nom.
- **Ne pas bouger le bord ouvert.** C'est le raccord avec la pièce voisine, et il est contrôlé au dixième de millimètre. Pour l'oublier : en mode Édition, Alt+clic sur le bord, puis H.
- **Huit os par sommet au plus**, pris parmi ceux du gabarit. Les os eux-mêmes ne se déplacent pas, sauf [les places d'une tête](#places).
- **40 000 triangles au plus**, mèches comprises ([budget](UNIVERS.md#6-budget-et-ordre)).
- Les modificateurs sont appliqués par la commande, sans toucher au fichier.

| Famille | Elle finit à | La commande en tire |
|---|---|---|
| `Trunk_` | Croupe, nuque et seize flancs | Toutes les mèches, une sur deux (`_Half`), une sur quatre (`_Quarter`) : le jeu choisit selon la longueur du corps. Puis les trois mêmes, places vides fermées d'avance (`_At16`) |
| `Tail_` | Croupe | Un modèle |
| `Head_` | Nuque | La tête fermée, et la même [ouverte là où une oreille se pose](#places) (`_At0`) |
| `Sense_`, oreille | Une place de la tête, du côté gauche | Les deux côtés |
| `Limb_` | Flanc et cheville, du côté gauche | Le côté gauche (`_L`), et le droit en miroir (`_R`) |
| `End_`, main ou pied | Cheville, du côté gauche | Les deux côtés |
| `Cap_`, bouchon | Flanc, du côté gauche | Les deux côtés, trois modèles chacun |

**Fermer d'avance d'autres troncs.** `_At16` porte des pattes aux places 1 et 6, comptées de 0 à l'arrière à 7 devant : c'est un quadrupède ordinaire. Pour une autre disposition courante, ajouter ses places à **Closed Trunks** dans
`DA_BlenderModels`, `146` par exemple, et relancer la commande. Le jeu s'en sert dès que le modèle existe. Sinon il porte le tronc ouvert et ses bouchons, comme avant.

<a id="places"></a>

**Les places d'une tête.** Une oreille, une antenne ou un œil de plus se posent sur la tête aux os `sense_1_0` à `sense_1_7`, du côté gauche ([pourquoi](UNIVERS.md#places-de-la-tete)).

- **Modeler la tête fermée**, sans rien prévoir : la commande ouvre la peau et la coud à l'oreille.
- **Déplacer une place** : sélectionner le squelette, mode Édition, faire glisser l'os sur la peau. Sa longueur donne la largeur de la place, son axe X montre le museau. Supprimer l'os supprime la place.
- L'oreille d'un animal va à la place 0. Les autres sont, dans l'ordre : front, tempe, gorge, sommet, dessus du museau, côté du museau, menton.
- **Faire une oreille** : partir de celles de `sens.blend`. Elle est faite à la place 0 du corps de repos ; son bord ouvert, 18 sommets, ne bouge pas.
- **Ouvrir d'autres places** : ajouter leurs numéros à **Open Heads** dans `DA_BlenderModels`, `01` par exemple pour des oreilles et des antennes, et relancer la commande. Chaque entrée fait une version de plus de chaque tête.

La matière d'une face dit ce qu'elle est. Les couleurs vues dans Blender ne servent qu'à travailler : celles du jeu sont dans Unreal.

| Matière | Faces |
|---|---|
| Peau | La chair : une seule surface, ouverte seulement à ses raccords |
| Mèches | Chaque mèche est une petite forme séparée. On la tire, on la copie, on la supprime. Son pied touche la peau |
| Corne | Griffes, sabots, cornes, bec, plaques |
| Œil | Un globe centré sur son os. La pupille est dessinée par la matière du jeu |
| Voile | Oreilles, ailes, nageoires, palmes |
| Truffe | Peau mouillée |

<a id="arbres"></a>

## Modeler un arbre

- **Un arbre est un objet de la collection « Arbres »** (« Décor » va aussi) : son bois. Sous lui, un nuage de points nommé « … (feuilles) » donne la place de ses feuilles, un point par feuille. Déplacer, copier ou supprimer un point
  déplace, ajoute ou retire une feuille. Chaque point garde sa rotation (`tourne`) et sa taille (`taille`).
- **Le bois est un squelette** : des points reliés, que le modificateur « Peau » (*Skin*) habille. En mode Édition, déplacer un point (G) plie la branche, Ctrl+A change son épaisseur, E en fait pousser une.
- **La feuille est un seul objet**, dans la collection « Feuilles ». La retoucher change tout l'arbre. Elle part de son origine et pousse vers X, sa face du dessus vers Z. Ce peut être une feuille, un pétale, un rameau entier (saule, sapins) ou
  toute une palme : le vent les porte d'un bloc.
- **Les feuilles libres.** Sous les feuilles, la commande glisse un volume caché qui ferme la couronne. Il boucherait le rideau d'un saule et l'espace entre deux palmes. Ranger alors ces feuilles dans un second nuage de points, dont le nom
  contient « libres » : `Willow (feuilles libres)`. Rien ne ferme la vue entre elles. **Le nom suffit**, dans un sens comme dans l'autre, et la commande dit combien elle en a trouvé (`320 feuilles dont 150 libres`). Un palmier n'a que des feuilles libres ; un saule, un sapin et un cerisier ont les deux.
- **Les marques noires du bouleau** viennent du modificateur « Marques » de son bois : « Quantité » en met plus ou moins, « Jusqu'à » dit jusqu'à quelle hauteur. Elles suivent le tronc que l'on plie.
- **Matières** : Écorce, Écorce claire ou Bois mort pour le bois, Feuille ou Fleur pour le feuillage : ce sont [les couleurs du jeu](#decors). **Pour lui donner ses propres textures**, y brancher une image [comme sur n'importe quel objet](#decors). L'arbre
  garde son vent et sa couronne, et le vert de l'image suit la couleur du lieu.
- **10 000 triangles au plus**, feuilles comprises ([budget](UNIVERS.md#mesure-v1)). Unreal n'en reçoit qu'un modèle, que Nanite allège au loin. La commande y ajoute un volume caché de 130 triangles, de la couleur des feuilles, rentré de
  3 % de la hauteur sous les feuilles, qui ferme le feuillage. Il n'est pas dans le fichier : dans Blender, on voit donc des jours que le jeu n'a pas. La [scène d'essai](#scene) montre l'arbre avec lui.
- **La commande dit au jeu où pendent les fruits et où se perche un animal** : huit places au bout des feuilles, sur le pourtour de la couronne, et une près de son sommet. Ce sont des *sockets* du modèle, `Fruit_1` à `Fruit_8` et `Perch`,
  recalculés à chaque passage. Rien à faire dans Blender. Un arbre mort n'a que `Perch`.
- **Une belle couronne** : [ce que le chêne a appris](UNIVERS.md#premier-arbre), puis [ce que les autres essences ont appris](UNIVERS.md#essences).
- **Trop lourd un jour ?** Baisser `KeepPercentTriangles` dans les réglages Nanite du modèle, sans retoucher l'arbre. Ce choix reste d'un passage à l'autre.
- **Un arbre de plus de la même essence** : dans son fichier, copier l'arbre et ses points (Maj+D), le poser à côté, puis renommer l'arbre. Unreal reçoit `SM_` et ce nom. **Sa hauteur compte** : un arbre modelé plus haut que le premier dépasse aussi les autres dans le jeu, qui varie ensuite la taille de chacun.
  Une autre essence : copier le fichier sous un autre nom.

<a id="refus"></a>

## Un modèle refusé

La commande dit lequel, où et pourquoi. L'ancien modèle reste dans Unreal, et les autres passent quand même.

```
REFUSÉ   Limb_Spur (membres.blend)
         - raccord « cheville » : 2 sommets sur 26 ne sont pas à leur place, le plus loin de 0.30 cm, vers x 0.48, y 1.21, z -1.31.
         Unreal garde l'ancien modèle.
```

Ces coordonnées se lisent en mode Édition : panneau N, onglet *Item*, bouton *Local*.

| La commande dit | Que faire dans Blender |
|---|---|
| Des sommets d'un raccord « ne sont pas à leur place » | Annuler (Ctrl+Z). Trop tard : ajouter ce raccord depuis `gabarit.blend` (*File > Append > Object*) et aimanter chaque sommet dessus (*Snap > Vertex*) |
| « des sommets de trop sur son bord » | Le bord a été subdivisé : dissoudre les sommets ajoutés |
| « la peau est ouverte ailleurs qu'à ses raccords » | *Select > All by Trait > Non Manifold* montre le trou : le fermer (F) |
| « sa peau est en 2 morceaux séparés », « plus de deux faces » | Supprimer le morceau perdu ou la face en trop |
| « plus de huit os » | *Weights > Limit Total*, à 8 |
| « ne suit aucun os » | Lui donner un poids, ou *Weights > Transfer Weights* depuis une pièce voisine |
| « l'os … a bougé », « os inconnu du gabarit » | Reprendre le squelette d'une autre pièce de la famille |
| « la place … est à … cm de la peau », « est sur une arête » | Ramener l'os `sense_1_…` sur la peau, là où elle est à peu près plate, ou le raccourcir |
| « la peau ne s'ouvre pas », « deux places s'y touchent » | Écarter ces places l'une de l'autre, de l'œil ou de la bouche, ou les rétrécir |
| « ne touche pas la peau » | Rapprocher le pied de la mèche : il doit être à moins de 3 cm de la peau |
| « matière inconnue » | Choisir une matière du fichier |
| « ses faces sont à l'envers » | *Mesh > Normals > Recalculate Outside* |
| « L'objet est tourné ou agrandi » | Ctrl+A, *Rotation & Scale* |
| « famille inconnue » | Commencer le nom par une famille du tableau plus haut |
| « donnent le même modèle » | Sortir la copie du dossier, ou renommer l'objet |
| « l'image … est introuvable, ou ne se lit pas » | *File > External Data > Find Missing Files*, puis *Pack Resources* |
| « Blender s'est arrêté sur lui » | Le détail est dans `Saved/Logs/Tools/models.log`. Souvent, un modificateur ou un nœud qui ne calcule rien |
| « sa feuille ne part pas de son origine vers X » | Dans la feuille que l'on sème : son pied sur l'origine de l'objet, sa pointe vers X |
| « il n'a aucune face » | L'objet est vide : lui donner une forme, ou l'effacer |
| « le fichier n'a pas de collection « Décor » » | La créer dans la liste à droite, et y glisser les objets |

<a id="niveaux"></a>

## Au loin

**Un modèle n'a qu'une version, que Nanite allège** : on ne modèle que la complète. C'est mesuré [pour les animaux](UNIVERS.md#mesure-a1), [pour les arbres](UNIVERS.md#mesure-v1) et [pour les petites plantes et les pierres](UNIVERS.md#mesure-v4).

<a id="unreal"></a>

## Dans Unreal

| Asset | Rôle |
|---|---|
| `Content/Art/DA_BlenderModels` | Dossiers, troncs fermés d'avance (`ClosedTrunks`), têtes ouvertes d'avance (`OpenHeads`), finesse des images peintes (`PictureDetail`, 256 pixels par mètre) et taille de la plus grande (`LargestPicture`, 2048), bouton **Update From Blender**, carte à ouvrir ensuite (`Stage`) |
| `Content/Tests/L_ModelStage`, `BP_ModelStage` | La [scène d'essai](#scene). Ni livrée ni traduite, comme tout ce dossier |
| `Content/Art/IP_AnimalPiece`, `IP_Tree` | Les réglages d'import d'Unreal (*Interchange Pipeline*) : normales, tangentes et poids gardés tels quels, points d'attache, Nanite, collisions. Les changer refait les modèles au passage suivant. `IP_Tree` sert à tout ce qui n'est pas un animal. Pour une pièce d'animal, c'est la commande qui coche Nanite : l'import ne sait le faire que pour un modèle sans os |
| `Content/Materials/M_CreatureHide` | La matière provisoire des animaux : des couleurs simples, et celle du pelage de chaque animal dans une foule. Couleurs et motifs du jeu : lot A5 |
| `Content/Foliage/M_Foliage` | La matière de tout le reste : les couleurs du jeu, ou celles de Blender (`FromBlender`) avec leurs images, le vent, et la lumière du ciel comme les autres matières de la planète. L'améliorer les améliore tous |
| `Content/Meshes/Animals`, `Content/Meshes/Trees` | Les modèles. Ne pas les retoucher dans Unreal : la commande les réécrit. Seuls restent la matière et les réglages Nanite choisis sur un modèle |
| `Content/Meshes/Decor` | Les autres modèles, et un dossier par fichier de Blender pour ses matières (`M_`, dérivées de `M_Foliage`) et ses images (`T_`) |

- **Les pièces d'animaux ne sont pas dans Git** : 220 Mo de formes provisoires, que la commande refait en une bonne minute. Seuls y sont le corps de repos et son squelette, dont dépendent les réglages d'import. Quand les
  vraies pièces arrivent (lot A3), retirer la ligne de `.gitignore`.
- **Les limites d'une pièce sont fausses sur un animal.** Unreal les calcule à sa place sur le corps de repos, jusqu'à une dizaine de mètres de là où l'animal la porte, et cesse alors de la dessiner. Avant de la montrer, lui donner
  celles d'un animal entier : `EvoMannequin::SetLimits`.

<a id="sommets"></a>

## Ce que porte un sommet

Pour qui écrit une matière ou un composant. **Nanite jette les couleurs de sommets d'un modèle à os** : tout est dans les coordonnées de texture.

| Donnée | Peau, corne, œil, voile, truffe | Mèche |
|---|---|---|
| Place | La sienne | La sienne, redessinée d'avance pour les os d'un quadrupède ordinaire : ils lui rendent la forme modelée |
| Os et poids | Les siens | Ceux de la peau à sa racine : elle reste d'un bloc |
| Normale, tangente | Les siennes ; la tangente va vers le museau | Les siennes, redessinées de même |
| UV0 | Place sur le corps de repos. U : 0 au bout de la queue, 1 au museau. V : 0,5 sur le dos, 0 et 1 sous le ventre ; sur un membre, il continue avec la distance au corps | Celle de sa racine : une mèche, une couleur |
| UV1.x | Matière, en cinquièmes : peau 0, corne 0,4, œil 0,6, voile 0,8, truffe 1 | 0,2 |
| UV1.y | 0 | 0 à la racine, 1 au bout |
| UV2.x | À quel point le pelage couvre cet endroit | Un nombre tiré pour chaque mèche |
| UV2.y | 0 | 0 au milieu de sa largeur, 1 aux bords |
| UV3 | Œil : place vue de face, 0 au centre de la pupille, 1 au bord. Sinon 0 | 0 |

- **Le débord.** Chaque raccord se prolonge d'une bande de peau de 6 cm, 3 à la cheville, qui passe sous la pièce voisine, avec les os, la normale et la couleur du raccord (`margin`). Celle d'une oreille plonge tout droit dans la tête, comme
  une racine : l'oreille ne connaît pas la tête qui la porte, et ne doit ressortir de la peau d'aucune.
- **Une normale est déplacée par Unreal comme un point**, ce qui est faux dès que les os étirent la peau. Pour les mèches, la commande en tient compte d'avance. Sur la peau nue, l'écart ne se voit pas ([regardé de près](UNIVERS.md#lessai)).
- **Tout ce qui n'est pas un animal** suit la [convention de la flore](FLORE.md#couleur-des-sommets). UV0 pose l'image de Blender. Sur une feuille semée qui en porte une, UV1 dit la place en travers et le long de la feuille, que lit le vent.
- **Os** : les noms d'`evo_skin.py`, un membre portant toujours le numéro 0. Tous sont accrochés à `root`, immobile, l'axe X le long de l'os. Les places d'une tête sont des points d'attache du même nom, `sense_1_0` à gauche, `sense_-1_0` à droite, `sense_0_0` au milieu ; leur échelle dit la taille de la place. Blender compte Y vers la gauche en mètres, Unreal vers la droite en centimètres.

<a id="fonctionnement"></a>

## Comment elle marche

**Un FBX par modèle** : d'un FBX, Unreal 5.9 lit les huit os par sommet d'un animal ; d'un glTF, quatre seulement. Les images passent à part : retoucher une texture ne refait pas le modèle.

1. `Tools/Models.ps1` lance Unreal sans fenêtre, ou demande à l'éditeur ouvert de s'en charger.
2. [`UEvoBlenderModels`](../../Source/evolutionEditor/Private/EvoBlenderModels.h) ouvre chaque fichier changé dans un Blender sans fenêtre, quatre à la fois au plus.
3. `passage.py` contrôle, prépare les mèches et les bords, ferme des troncs, fait le côté droit, peint les matières qu'Unreal ne calcule pas, puis écrit un fichier par modèle et par image dans `Intermediate/Models`. Un même modèle donne toujours le même
   fichier, à l'octet près.
4. L'import d'Unreal (*Interchange*) reprend les fichiers qui ont changé. Un asset garde l'empreinte du fichier dont il vient : c'est ce qui permet de ne rien toucher quand rien n'a changé.

| `Tools/Art/Blender/passage` | Rôle |
|---|---|
| `passage.py` | Lancé par la commande : lit un fichier, écrit les modèles et le compte rendu |
| `evo_piece.py`, `evo_guide.py` | Pièces d'animaux : contrôle, mèches, débord, troncs fermés, têtes ouvertes, miroir ; le gabarit |
| `evo_model.py` | Tout le reste, d'un arbre à une pierre : formes, feuilles semées, couronne, ce que lit le vent. Aucune famille n'y est nommée |
| `evo_wear.py` | Leurs matières et leurs images. Ce qu'Unreal sait lire passe tel quel, Blender peint le reste |
| `evo_fbx.py` | L'export de Blender, puis nos tangentes à la place des siennes |
| `first.py` | La première version des fichiers `.blend`, faite une fois depuis les essais. Ne réécrit jamais un fichier présent |
| `animal.py` | Dit ce que les os d'un quadrupède ordinaire font à chaque pièce : ses mèches sont redessinées pour lui. Assemble aussi un animal au repos, pour le comparer à celui d'Unreal |

- **Blender** : le plus récent installé, sauf si la variable d'environnement `BLENDER` en donne un autre.
- **En cas de panne** : `Saved/Logs/Tools/models.log`. Pour refaire un modèle de force, le supprimer dans Unreal et relancer la commande ; pour ses matières et ses images, supprimer le dossier de son fichier.

<a id="verifier"></a>

## Vérifier

`Evolution.Modeles` ([lancer les tests](../TESTS.md#lancer)) joue la commande sur des copies : os, poids, normales et tangentes gardés, mèches à leur forme une fois portées, raccords fermés à chaque place et débord sous la voisine,
troncs fermés d'avance, places des têtes déplacées ou mal posées, couleur de chaque animal dans une foule, côté droit en miroir, retouche, relance sans changement, réglages et refus. Des objets de familles inconnues y passent aussi : chaque point doit montrer dans Unreal la couleur qu'il a dans Blender, une feuille cède au vent et une forme fermée n'y bouge pas, et seul ce qui est vert prend la couleur du lieu. **Après un changement de version de Blender ou d'Unreal, le lancer suffit** : il dit ce qui a bougé. L'animal assemblé y est comparé à celui de Blender, point par point. Quand la carte graphique est disponible, ses deux images sont dans `Saved/Automation/Modeles/animal`. `Evolution.Modeles.Scene` ouvre la [scène d'essai](#scene) : taille, couleur, matière et vent du jeu, lumières, cadrage.
