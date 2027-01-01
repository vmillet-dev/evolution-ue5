# De Blender à Unreal

Tous les modèles de la [refonte 3D](UNIVERS.md) se font dans Blender : animaux, arbres, et n'importe quel décor avec ses textures. **Une seule commande les contrôle et les met à jour dans Unreal**, sans
rien exporter ni importer à la main. Les fichiers `.blend` sont la source : la commande les lit et ne les réécrit jamais.

**État au 31/12/2026 : la commande est en service. Les 35 pièces d'animaux et les trois exemples de décor sont des formes provisoires. Les arbres sont des modèles finis, validés par le propriétaire : [quatre par essence](UNIVERS.md#variantes), et un grand chêne en plus. Ce sont [les arbres du jeu](UNIVERS.md#semer) depuis le 31/12/2026.**

[Retoucher](#retoucher) · [Le voir comme dans le jeu](#scene) · [Un décor](#decors) · [Une pièce d'animal](#pieces) · [Un arbre](#arbres) · [Un modèle refusé](#refus) · [Au loin](#niveaux) · [Dans Unreal](#unreal) ·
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
| `animaux/queues.blend`, `tetes.blend` | 5 queues, 12 têtes | `SK_Tail_*`, `SK_Head_*` |
| `animaux/membres.blend`, `pieds.blend` | 4 membres, 8 mains et pieds | `SK_Limb_*`, `SK_End_*`, un par côté |
| `animaux/bouchons.blend` | 1 bouchon, pour une place de membre vide | `SK_Cap_*`, trois par côté |
| `animaux/gabarit.blend` | Le corps de repos, ses os, ses raccords. **Ne pas y toucher** : toutes les pièces sont faites dessus | `SK_Mannequin`, et le squelette commun à toutes les pièces |
| `arbres/chene.blend`, `chenes.blend`, `chenes_hauts.blend` | Le premier chêne ; trois autres ; un grand, pour la canopée | `SM_Oak` ; `SM_Oak_2`, `_3`, `_4` ; `SM_Oak_5` |
| `arbres/sapins.blend`, `sapins_elances.blend`, `bouleaux.blend`, `parasols.blend`, `palmiers.blend`, `cerisiers.blend`, `saules.blend`, `arbres_morts.blend` | Quatre arbres chacun | `SM_Fir`, `SM_SlimFir`, `SM_Birch`, `SM_Parasol`, `SM_Palm`, `SM_Cherry`, `SM_Willow`, `SM_DeadTree` ; puis `_2`, `_3`, `_4` |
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

**C'est le jeu que l'on voit** : son ciel, son soleil, le sol d'une prairie, ses matières. Les autres plantes n'y sont pas (**Show Preview Plants**, décoché sur la planète de cette carte). Une plante que la flore sème y a la taille, la couleur et la matière qu'elle a dans le jeu. Un modèle qui n'y est pas encore garde sa taille, et ses feuilles
le vert ordinaire.

- Si le niveau ouvert n'est pas enregistré, Unreal demande d'abord quoi en faire. En quittant la scène, répondre non : elle n'a rien à garder.
- **De quoi elle est faite** : la planète et le ciel du jeu, et un seul Blueprint, `BP_ModelStage`, qui tourne le soleil, pose le modèle et lit la flore nommée dans **Flora**. Une lumière ou un vent de plus : une ligne dans `E_StageLight` ou
  `E_StageWind`, et sa valeur dans ce Blueprint. **Stage**, dans `DA_BlenderModels`, dit quelle carte ouvrir ; vide, aucune ne s'ouvre.
- **Hors du jeu, personne ne dit à une feuille sa couleur ni son vent.** Elle prend ceux que `M_Foliage` et `MF_PlantWind` donnent par défaut, dans la scène comme dans l'aperçu et la vignette d'un modèle. Un nombre négatif, à la place du numéro de la
  case, est la force du vent.

<a id="decors"></a>

## Faire un décor

Une pierre, un corail, une fleur, une lampe : **tout objet passe de la même façon, avec ses matières et ses images**. Une nouvelle famille ne se déclare nulle part, ni dans l'outil ni dans Unreal.

1. Dans Blender, ouvrir `Tools/Art/Blender/decors/exemples.blend`, l'enregistrer sous un autre nom dans le même dossier (*File > Save As*), et y effacer les trois exemples. Un fichier par famille est commode, pas obligatoire.
2. Modeler dans la collection « Décor ». **Un objet donne un modèle**, avec ce qui lui est attaché (Ctrl+P). Unreal reçoit `SM_` et son nom. On range comme on veut dans des sous-collections.
3. Enregistrer, puis **Tools > Update From Blender**.

L'objet arrive tel qu'on le voit : modificateurs, rotation et taille compris. Sa place dans la scène ne compte pas. Son origine est le point qui touchera le sol.

![Les 48 modèles des maquettes, sans aucun réglage : Blender en haut, Unreal en bas](Univers/passage_decors.jpg)

### Lui donner une texture

1. Sélectionner l'objet, puis l'onglet *Material* (la sphère, à droite) et *New*.
2. À côté de *Base Color*, cliquer le point jaune, choisir *Image Texture*, puis *Open* et l'image.
3. L'image est absente ou étirée : la dérouler sur l'objet. Mode Édition (Tab), tout sélectionner (A), menu *UV > Smart UV Project*.
4. *File > External Data > Pack Resources* range l'image dans le fichier, qui se suffit alors à lui-même.

Le même point jaune sert pour *Roughness* (mat ou brillant), *Metallic* et *Emission* (l'objet éclaire). Pour le relief : *Normal*, puis *Normal Map*, avec une image réglée sur *Non-Color*.

**Les autres matières passent aussi** : bruit, dégradés, mélanges, projections, couleurs peintes sur les sommets. Unreal ne sait pas les calculer, alors la commande les peint sur l'objet, dans ses propres images. Rien à faire de
plus : `Exemple_Calcule` en est une. Ces images sont limitées à 2 048 pixels de côté : sur un objet de plus de quatre mètres environ, préférer une image qui se répète, posée comme ci-dessus.

| Unreal montre | Unreal ne montre pas, et la commande le dit (« À SAVOIR ») |
|---|---|
| Couleur, éclat, rugosité, métal, relief, lumière propre, trous d'une image | Verre, vernis, velours, lumière à travers une feuille ou sous une surface |

### Le retoucher

- **Forme, couleur ou image : enregistrer et relancer.** Seul ce qui a changé est refait. Une image gardée à côté du fichier est suivie aussi : la retoucher dans un autre logiciel suffit.
- **Ce que l'on choisit dans Unreal sur le modèle reste** : une autre matière, Nanite, un groupe de niveaux de détail. Les matières `M_` et les images `T_` venues de Blender, elles, sont réécrites : pour en faire une
  variante dans Unreal, la dupliquer dans un autre dossier.
- **Les noms relient tout.** Renommer un objet donne un nouveau modèle. Renommer une matière fait oublier celle que l'on avait choisie à sa place dans Unreal.

### Le mettre dans le jeu

Dans `DA_Flora`, le choisir comme **Mesh** ou **Variants** d'un type ([guide de la flore](FLORE.md#3-ce-que-le-jeu-affiche--da_flora)), donner sa hauteur en centimètres dans **MeshHeight** et laisser **Material** vide : le modèle garde les
siennes. Il ne suit alors ni le vent ni les teintes que le jeu donne aux plantes.

<a id="pieces"></a>

## Modeler une pièce d'animal

Les règles de la peau sont dans [UNIVERS.md, section 4](UNIVERS.md#des-pièces-libres-des-raccords-communs). En pratique :

- **Une pièce est un objet de la collection « Pièces »**, avec son squelette. X vers le museau, Z vers le haut. On la range où l'on veut dans la scène, sans la tourner ni l'agrandir.
- **Une pièce de plus** : dupliquer un objet et son squelette, changer le nom, retoucher. Le nom commence par la famille ; Unreal reçoit `SK_` et ce nom.
- **Ne pas bouger le bord ouvert.** C'est le raccord avec la pièce voisine, et il est contrôlé au dixième de millimètre. Pour l'oublier : en mode Édition, Alt+clic sur le bord, puis H.
- **Huit os par sommet au plus**, pris parmi ceux du gabarit. Les os eux-mêmes ne se déplacent pas.
- **40 000 triangles au plus**, mèches comprises ([budget](UNIVERS.md#6-budget-et-ordre)).
- Les modificateurs sont appliqués par la commande, sans toucher au fichier.

| Famille | Elle finit à | La commande en tire |
|---|---|---|
| `Trunk_` | Croupe, nuque et seize flancs | Toutes les mèches, une sur deux (`_Half`), une sur quatre (`_Quarter`) : le jeu choisit selon la longueur du corps. Puis les trois mêmes, places vides fermées d'avance (`_At16`) |
| `Tail_` | Croupe | Un modèle |
| `Head_` | Nuque | Un modèle |
| `Limb_` | Flanc et cheville, du côté gauche | Le côté gauche (`_L`), et le droit en miroir (`_R`) |
| `End_`, main ou pied | Cheville, du côté gauche | Les deux côtés |
| `Cap_`, bouchon | Flanc, du côté gauche | Les deux côtés, trois modèles chacun |

**Fermer d'avance d'autres troncs.** `_At16` porte des pattes aux places 1 et 6, comptées de 0 à l'arrière à 7 devant : c'est un quadrupède ordinaire. Pour une autre disposition courante, ajouter ses places à **Closed Trunks** dans
`DA_BlenderModels`, `146` par exemple, et relancer la commande. Le jeu s'en sert dès que le modèle existe. Sinon il porte le tronc ouvert et ses bouchons, comme avant.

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

- **Un arbre est un objet de la collection « Arbres »** : son bois. Sous lui, un nuage de points donne la place de ses feuilles, un point par feuille. Déplacer, copier ou supprimer un point
  déplace, ajoute ou retire une feuille. Chaque point garde sa rotation (`tourne`) et sa taille (`taille`).
- **Le bois est un squelette** : des points reliés, que le modificateur « Peau » (*Skin*) habille. En mode Édition, déplacer un point (G) plie la branche, Ctrl+A change son épaisseur, E en fait pousser une.
- **La feuille est un seul objet**, dans la collection « Feuilles ». La retoucher change tout l'arbre. Elle part de son origine et pousse vers X, sa face du dessus vers Z. Ce peut être une feuille, un pétale, un rameau entier (saule, sapins) ou
  toute une palme : le vent les porte d'un bloc.
- **Les feuilles libres.** Sous les feuilles, la commande glisse un volume caché qui ferme la couronne. Il boucherait le rideau d'un saule et l'espace entre deux palmes. Ranger alors ces feuilles dans un second nuage de points, dont le nom
  contient « libres » : `Willow (feuilles libres)`. Rien ne ferme la vue entre elles. **Le nom suffit**, dans un sens comme dans l'autre, et la commande dit combien elle en a trouvé (`320 feuilles dont 150 libres`). Un palmier n'a que des feuilles libres ; un saule, un sapin et un cerisier ont les deux.
- **Les marques noires du bouleau** viennent du modificateur « Marques » de son bois : « Quantité » en met plus ou moins, « Jusqu'à » dit jusqu'à quelle hauteur. Elles suivent le tronc que l'on plie.
- **Matières du bois** : Écorce, Écorce claire, Bois mort ou Tige. Elles donnent les [couleurs de sommets de la flore](FLORE.md#couleur-des-sommets).
- **10 000 triangles au plus**, feuilles comprises ([budget](UNIVERS.md#mesure-v1)). Unreal n'en reçoit qu'un modèle, que Nanite allège au loin. La commande y ajoute un volume caché de 130 triangles, rentré de
  3 % de la hauteur sous les feuilles, qui ferme le feuillage. Il n'est pas dans le fichier : dans Blender, on voit donc des jours que le jeu n'a pas. La [scène d'essai](#scene) montre l'arbre avec lui.
- **La commande dit au jeu où pendent les fruits et où se perche un animal** : huit places au bout des feuilles, sur le pourtour de la couronne, et une près de son sommet. Ce sont des *sockets* du modèle, `Fruit_1` à `Fruit_8` et `Perch`,
  recalculés à chaque passage. Rien à faire dans Blender. Un arbre mort n'a que `Perch`.
- **Une belle couronne** : [ce que le chêne a appris](UNIVERS.md#premier-arbre), puis [ce que les autres essences ont appris](UNIVERS.md#essences).
- **Trop lourd un jour ?** Baisser `KeepPercentTriangles` dans les réglages Nanite du modèle, sans retoucher l'arbre. Ce choix reste d'un passage à l'autre.
- **Un arbre de plus de la même essence** : dans son fichier, copier l'arbre et ses points (Maj+D), le poser à côté, puis renommer l'arbre. Unreal reçoit `SM_` et ce nom. **Sa hauteur compte** : un arbre modelé plus haut que le premier dépasse aussi les autres dans le jeu, qui varie ensuite la taille de chacun.
  Une autre essence : copier le fichier sous un autre nom.
- **Un arbre avec ses propres textures** se range pour l'instant dans `decors`, comme [n'importe quel objet](#decors) : y déplacer son fichier suffit, feuilles semées comprises. Dans `arbres`, la commande lui donne les couleurs et le vent du jeu, et le dit si elle
  laisse des images de côté. Le relier aux deux est prévu, voir ci-dessous.

<a id="un-seul-chemin"></a>

### Un seul chemin pour tous les modèles (voulu, pas encore écrit)

Demande du propriétaire, le 1/1/2027 : ne plus avoir à savoir si un modèle est un décor ou non. Aujourd'hui, c'est son dossier qui décide, et chacun n'a que la moitié :

| Rangé dans | Ses images | Le vent et les teintes du jeu |
|---|---|---|
| `arbres` | Perdues | Oui |
| `decors` | Gardées | Non |

À la fin, un modèle arrive avec ses images où qu'il soit rangé, et suit le vent et les teintes du jeu quand la flore le sème. Les pièces d'animaux gardent leur chemin : elles doivent se raccorder entre elles. C'est le début du lot V4 ([les lots](UNIVERS.md#9-reprendre-ce-travail)). Ce qui suit en est une moitié, pour un arbre.

<a id="arbre-texture"></a>

### Garder ses textures avec le vent (prévu, pas encore écrit)

Un arbre n'a qu'un modèle, donc aucune version légère à habiller. Il reste dans `arbres`, dont la commande écrit ce que lit le vent, et y reçoit en plus l'habillage des décors.
Pour qui modèle, rien à faire de plus : une image branchée sur *Base Color* suffira, comme pour un décor.

| Où | Ce qu'il faudra écrire |
|---|---|
| `evo_tree.py` | Habiller le bois et la feuille comme deux décors : `evo_decor.py` sait déjà lire une matière et peindre celles qu'Unreal ne calcule pas. Garder les UV de Blender dans un premier jeu, et la place le long de la feuille, que lit le vent, dans un second : `evo_fbx.py` en accepte déjà plusieurs |
| `M_Foliage` | Une case à cocher : couleur, relief et rugosité viennent des images de l'arbre au lieu des couleurs du jeu. Le vent ne change pas |
| `EvoBlenderModels.cpp` | `Wear` fait déjà une instance de matière avec les images de Blender : lui donner `M_Foliage` pour un arbre au lieu de `M_Decor` |

Une même petite image habille toutes les feuilles d'un arbre. **Reste à décider** : la teinte que le jeu donne aux
feuilles (sécheresse, froid, variété) doit-elle encore jouer sur une image ? Proposition : oui, en la multipliant, pour qu'une saison ou une sécheresse se lise toujours.

**Le chemin des décors ne suffit pas, même avec Nanite** : il transmet la forme et les images, mais pas ce que la matière lit pour le vent et les teintes, la souplesse et le ton de chaque feuille, rangés dans les
couleurs de sommets.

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
| « ne touche pas la peau » | Rapprocher le pied de la mèche : il doit être à moins de 3 cm de la peau |
| « matière inconnue » | Choisir une matière du fichier |
| « ses faces sont à l'envers » | *Mesh > Normals > Recalculate Outside* |
| « L'objet est tourné ou agrandi » | Ctrl+A, *Rotation & Scale* |
| « famille inconnue » | Commencer le nom par une famille du tableau plus haut |
| « donnent le même modèle » | Sortir la copie du dossier, ou renommer l'objet |
| « l'image … est introuvable, ou ne se lit pas » | *File > External Data > Find Missing Files*, puis *Pack Resources* |
| « Blender s'est arrêté sur lui » | Le détail est dans `Saved/Logs/Tools/models.log`. Souvent, un modificateur ou un nœud qui ne calcule rien |
| « il n'a aucune face » | L'objet est vide : lui donner une forme, ou l'effacer |
| « le fichier n'a pas de collection « Décor » » | La créer dans la liste à droite, et y glisser les objets |

<a id="niveaux"></a>

## Au loin

**Les pièces d'animaux et les arbres n'ont qu'un modèle, que Nanite allège** : on ne modèle que la version complète ([pour les animaux](UNIVERS.md#mesure-a1), [pour les arbres](UNIVERS.md#mesure-v1)).

**Un décor n'a rien au départ.** Dans Unreal, ouvrir le modèle et cocher Nanite, ou choisir un *LOD Group* (`LargeProp` par exemple) : Unreal fait le reste, et le refait après chaque retouche. Ce choix se règle d'avance pour les
prochains modèles dans `IP_Decor`.

<a id="unreal"></a>

## Dans Unreal

| Asset | Rôle |
|---|---|
| `Content/Art/DA_BlenderModels` | Dossiers, troncs fermés d'avance (`ClosedTrunks`), finesse des images peintes (`PictureDetail`, 512 pixels par mètre) et taille de la plus grande (`LargestPicture`, 2048), bouton **Update From Blender**, carte à ouvrir ensuite (`Stage`) |
| `Content/Tests/L_ModelStage`, `BP_ModelStage` | La [scène d'essai](#scene). Ni livrée ni traduite, comme tout ce dossier |
| `Content/Art/IP_AnimalPiece`, `IP_Tree`, `IP_Decor` | Les réglages d'import d'Unreal (*Interchange Pipeline*) : normales, tangentes et poids gardés tels quels, Nanite, collisions. Les changer refait les modèles au passage suivant. Pour une pièce d'animal, c'est la commande qui coche Nanite : l'import ne sait le faire que pour un modèle sans os |
| `Content/Materials/M_CreatureHide` | La matière provisoire des animaux : des couleurs simples, et celle du pelage de chaque animal dans une foule. Couleurs et motifs du jeu : lot A5 |
| `Content/Materials/M_Decor` | La matière de tous les décors : couleur, éclat, rugosité, métal, relief, lumière propre, et la lumière du ciel comme les autres matières de la planète. L'améliorer les améliore tous |
| `Content/Meshes/Animals`, `Content/Meshes/Trees` | Les modèles. Ne pas les retoucher dans Unreal : la commande les réécrit. Seuls restent la matière et les réglages Nanite choisis sur un modèle |
| `Content/Meshes/Decor` | Les décors, et un dossier par fichier de Blender pour ses matières (`M_`, dérivées de `M_Decor`) et ses images (`T_`) |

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

- **Le débord.** Chaque raccord se prolonge d'une bande de peau de 6 cm, 3 à la cheville, qui passe sous la pièce voisine, avec les os, la normale et la couleur du raccord (`margin`).
- **Une normale est déplacée par Unreal comme un point**, ce qui est faux dès que les os étirent la peau. Pour les mèches, la commande en tient compte d'avance. Sur la peau nue, l'écart ne se voit pas ([regardé de près](UNIVERS.md#lessai)).
- **Un arbre** suit la [convention de la flore](FLORE.md#couleur-des-sommets), avec les UV de `M_Foliage`.
- **Os** : les noms d'`evo_skin.py`, un membre portant toujours le numéro 0. Tous sont accrochés à `root`, immobile, l'axe X le long de l'os. Blender compte Y vers la gauche en mètres, Unreal vers la droite en centimètres.

<a id="fonctionnement"></a>

## Comment elle marche

**FBX pour les animaux et les arbres** : d'un FBX, Unreal 5.9 lit les huit os par sommet ; d'un glTF, quatre seulement. **glTF pour les décors** : l'exporteur de Blender donne toujours le même
fichier pour le même objet, et retourne bien un objet en miroir. Leurs images passent à part : retoucher une texture ne refait pas le modèle.

1. `Tools/Models.ps1` lance Unreal sans fenêtre, ou demande à l'éditeur ouvert de s'en charger.
2. [`UEvoBlenderModels`](../../Source/evolutionEditor/Private/EvoBlenderModels.h) ouvre chaque fichier changé dans un Blender sans fenêtre, quatre à la fois au plus.
3. `passage.py` contrôle, prépare les mèches et les bords, ferme des troncs, fait le côté droit, peint les matières des décors, puis écrit un fichier par modèle et par image dans `Intermediate/Models`. Un même modèle donne toujours le même
   fichier, à l'octet près.
4. L'import d'Unreal (*Interchange*) reprend les fichiers qui ont changé. Un asset garde l'empreinte du fichier dont il vient : c'est ce qui permet de ne rien toucher quand rien n'a changé.

| `Tools/Art/Blender/passage` | Rôle |
|---|---|
| `passage.py` | Lancé par la commande : lit un fichier, écrit les modèles et le compte rendu |
| `evo_decor.py` | Décors : tout objet, ses matières, ses images. Aucune famille n'y est nommée |
| `evo_piece.py`, `evo_guide.py` | Pièces d'animaux : contrôle, mèches, débord, troncs fermés, miroir ; le gabarit |
| `evo_tree.py` | Arbres |
| `evo_fbx.py` | L'export de Blender, puis nos tangentes à la place des siennes |
| `first.py` | La première version des fichiers `.blend`, faite une fois depuis les essais. Ne réécrit jamais un fichier présent |
| `animal.py` | Dit ce que les os d'un quadrupède ordinaire font à chaque pièce : ses mèches sont redessinées pour lui. Assemble aussi un animal au repos, pour le comparer à celui d'Unreal |

- **Blender** : le plus récent installé, sauf si la variable d'environnement `BLENDER` en donne un autre.
- **En cas de panne** : `Saved/Logs/Tools/models.log`. Pour refaire un modèle de force, le supprimer dans Unreal et relancer la commande ; pour les matières et les images d'un décor, supprimer le dossier de son fichier.

<a id="verifier"></a>

## Vérifier

`Evolution.Modeles` ([lancer les tests](../TESTS.md#lancer)) joue la commande sur des copies : os, poids, normales et tangentes gardés, mèches à leur forme une fois portées, raccords fermés à chaque place et débord sous la voisine,
troncs fermés d'avance, couleur de chaque animal dans une foule, côté droit en miroir, retouche, relance sans changement, réglages et refus. Des objets de familles inconnues y passent aussi : chaque point doit montrer dans Unreal la couleur qu'il a dans Blender. **Après un changement de version de Blender ou d'Unreal, le lancer suffit** : il dit ce qui a bougé. L'animal assemblé y est comparé à celui de Blender, point par point. Quand la carte graphique est disponible, ses deux images sont dans `Saved/Automation/Modeles/animal`. `Evolution.Modeles.Scene` ouvre la [scène d'essai](#scene) : taille, couleur et matière du jeu, lumières, vents, cadrage.
