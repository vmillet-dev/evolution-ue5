# Refonte de l'univers 3D

**Statut au 31/12/2026 : direction artistique et plan choisis par le propriétaire (section 7), lots à faire en section 9.** Dans le jeu, il y a pour l'instant les
animations des corps, validées, et un essai des arbres et de la prairie que l'on montre à la demande. Il est mesuré : [le choix et le budget proposés](#mesure-v1) attendent l'accord du propriétaire.
Les modèles passent de Blender à Unreal [en une seule commande](PASSAGE.md).

- Blender produit les modèles 3D : des pièces d'animaux sans limite de nombre, et des arbres entiers. Unreal assemble les animaux selon leurs gènes et sème les arbres.
- **La direction des animaux est « grandes mèches »** (section 4) : un pelage sculpté, de la même écriture que les feuilles, et des pupilles rondes pour tous.
- **La nature devient aussi riche que les animaux** (section 5) : 48 modèles de plantes, de pierres et de fonds marins, douze aliments montrés pleins et mangés, une image de référence pour chacun des huit biomes.
- On mesure avant de modeler.

Demande : garder le côté jouet, les couleurs vives et l'eau en dégradé ; une nature plus détaillée, texturée et luxuriante ; de belles lumières ; des animaux texturés, détaillés, cohérents avec le monde, toujours générés.

![La rive de référence, avec son troupeau](Univers/rive_vivante.jpg)

Toutes les images viennent de Blender (Cycles, calcul lent). Elles fixent une intention, pas un rendu Unreal garanti.

## 1. Ouvrir dans Blender, refaire ou modifier

Quatre fichiers à ouvrir dans Blender 5.3 (`Tools/Art/Blender/univers`, Git LFS), faits avec la 5.3.1. Ils s'ouvrent sur la caméra, en aperçu des matériaux ; F12 lance le rendu final.

| Fichier | Contenu |
|---|---|
| `modeles.blend` | Les 48 modèles de la nature, les 12 aliments pleins et mangés, et 16 animaux, chacun avec son nom |
| `rive.blend` | La rive de référence, de jour. Les portraits d'animaux y sont pris |
| `planete.blend` | La planète vue de l'orbite (une autre géographie que la planche, sol quatre fois plus léger) |
| `biomes.blend` | Une case de chaque biome, une scène chacune : la liste des scènes est en haut à droite de la fenêtre |

Les biomes à hauteur d'animal (section 5) ne sont pas gardés en `.blend`, trop lourds : `scene_close.py BIOME=forest SAVE=foret.blend` en fait un à ouvrir.

Dans les scènes, l'herbe, les fleurs et les arbres sont des copies semées. Pour en retoucher un, cocher la collection « Modèles semés » dans la liste à droite : les originaux
sont alignés derrière la caméra, et toute retouche change toutes leurs copies. Aucune image externe : toutes les matières sont calculées.

**Ces quatre fichiers sont des maquettes, fabriquées par les scripts.** Les refaire écrase les retouches faites à la main : enregistrer sa version sous un autre nom.
Les modèles du jeu ont leurs propres fichiers, dans `Tools/Art/Blender/animaux`, `arbres` et `decors`, qu'aucun script n'écrase : [les retoucher](PASSAGE.md).
Chaque appel est à graine : même commande, même image.

| Fichier | Rôle |
|---|---|
| `boards.py` | **Refaire une planche de cette note** : `python boards.py genes` dessine ses images puis la compose ; `python boards.py` donne la liste ; `python boards.py files` refait les fichiers `.blend` |
| `evo_look.py` | **La direction choisie** : têtes (`HEADS`), articulations, mèches, plumes et écailles (`coat_rules`), couleurs (`natural`), motifs (`pattern`), organes, yeux |
| `evo_animals.py` | Les corps du jeu d'après leurs gènes, avec les formules de `Tools/Art/Blender/body_plans.py`, qui recopient celles du C++ : changer les deux ensemble. Les pigments, les 16 espèces des images |
| `evo_pieces.py`, `scene_pieces.py` | Les pièces à raccords communs, leurs mèches et leur assemblage, de zéro à huit paires de membres : `CHECK=45` contrôle ; `WHO=` un nom de `LIST=1` avec `OUT=` dessine, `BY=piece` en couleurs de pièces ; `WHO=any PAIRS=8 SEED=3` dessine un corps au hasard |
| `evo_skin.py` | Les os des animaux, et ce qui tient sur la peau : griffes, sabots, palmes, ailes, nageoires, carapace |
| `scene_look.py`, `evo_stage.py` | Un animal sur la rive : `WHO=` une espèce, `SHOT=face` pour sa tête |
| `scene_animals.py` | `BOARD=family\|genes\|steps\|budget` |
| `evo_flora.py`, `evo_food.py` | Arbres, fleurs, rochers, coraux ; ce que les animaux mangent, plein ou mangé (`left`), et les petites plantes du sol |
| `evo_world.py`, `evo_kit.py` | Relief, sol, eau, semis ; boîte à outils (maillages, matières, rendu) |
| `scene_shore.py` | La rive : `STYLE=living\|painted`, `LIGHT=day\|gold\|night\|mist\|winter`, `VIEW=wide\|close` |
| `scene_planet.py` | La planète : `VIEW=orbit\|mid`, `SEED=n`, `MAPS=1` (planche de 18 géographies) |
| `scene_close.py` | **Un biome à hauteur d'animal** : `BIOME=forest`, `plain`, `desert`, `coast`, `ocean`, `tundra`, `ice` ou `mountain` |
| `scene_biomes.py` | Une case par biome : `BIOME=forest`, `plain`, `desert`, `coast`, `ocean`, `tundra`, `ice`, `mountain`, ou `all` |
| `scene_elements.py` | Le catalogue, un modèle par image ; `BOARD=food` pour les aliments ; `BOARD=distance` compare un arbre à feuilles et sa version peinte |
| `mcp_run.py`, `headless.py` | Lancer un fichier dans le Blender ouvert (serveur MCP de Blender Lab) ou dans un Blender sans fenêtre |

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --python Tools\Art\Blender\univers\headless.py -- scene_look.py WHO=soloudor OUT=C:\temp\brouteur.png
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --python Tools\Art\Blender\univers\headless.py -- scene_pieces.py CHECK=45
$env:BLENDER = "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe"; py Tools\Art\Blender\univers\boards.py tetes
```

`SAVE=fichier.blend` enregistre la scène. `WIDTH`, `HEIGHT`, `SAMPLES` et `STEP` (finesse des corps) règlent le temps de calcul.

## 2. Ce qui manque au rendu actuel

| Constat | Cause dans le projet |
|---|---|
| Rien n'a de matière | Aucune texture dans le décor : couleurs de sommets et bruit calculé dans les matériaux (`M_Vegetation`, `M_Terrain`) |
| Un arbre est un ballon | Une couronne est un seul volume simplifié (300 à 900 triangles, `EvoFloraGenerator.cpp`) |
| Le sol paraît nu à mi-hauteur | Le tapis dense d'herbe et de fleurs s'arrête à `GroundCoverMaxAltitude` = 0,32 rayon, soit 19 m. Au-dessus, il ne reste que des touffes isolées (12 emplacements par case, jusqu'à 70 m) |
| Animaux sans lien avec le monde | Une teinte pastel par lignée, aucun motif ; un corps en perles dont les anneaux se voient de près |
| Arbres et animaux semblent posés | De près, il y a déjà des fougères et des feuilles mortes sous les arbres ; il manque la mousse, et des sentiers là où passent les troupeaux |

## 3. La direction : vivante de près, peinte au loin

Les volumes sont les mêmes à toutes les distances. Ce qui change, c'est l'endroit où se trouve le détail : dans la forme de près, dans la couleur au loin.

| | De près | De très loin |
|---|---|---|
| Arbre | 840 feuilles pleines sur des volumes ronds | Volume lisse, feuilles peintes, depuis l'orbite seulement (section 8) |
| Animal | Mèches, plumes ou écailles pleines sur une seule peau (section 4) | La peau seule, mèches peintes |
| Herbe, fleurs | Brins et pétales pleins | La couleur du sol |

L'idée : **une seule écriture**. Une feuille, un brin, une mèche de poils, une plume et une écaille sont la même petite pièce pleine et
pliée. Le végétal et l'animal se répondent, et rien n'a besoin d'image transparente.

Même terrain, même caméra : [de près](Univers/rive_vivante.jpg), [peinte](Univers/rive_peinte.jpg) ; puis
[heure dorée](Univers/lumiere_doree.jpg), [nuit](Univers/lumiere_nuit.jpg), [brume](Univers/lumiere_brume.jpg), [hiver](Univers/lumiere_hiver.jpg). À d'autres hauteurs :
[planète](Univers/planete.jpg), [mi-hauteur](Univers/mi_hauteur.jpg), [au ras du troupeau](Univers/rive_de_pres.jpg). Le même arbre avec ses feuilles et en version peinte,
à trois tailles : [arbre_pres_et_loin](Univers/arbre_pres_et_loin.jpg). À la taille d'un arbre vu à mi-hauteur, les deux ne se distinguent plus.

Le catalogue des plantes et l'image de chaque biome sont en section 5.

## 4. Les animaux : grandes mèches, pièces libres, une seule peau

> **Règles du propriétaire (du 23 au 27/12/2026).**
> 1. Un animal a une peau continue. On ne voit plus aucune forme posée sur une autre.
> 2. Tous ses composants en font partie : tête, pattes, mains, griffes, nageoires, ailes, cornes, carapace.
> 3. Ses gènes le génèrent : jamais un modèle unique, jamais un modèle par espèce.
> 4. Les modèles 3D sont faits dans Blender. Unreal s'en sert pour assembler l'animal selon ses gènes. Aucun export ni import à la main.
> 5. **Le nombre de pièces n'est pas limité**, et la peau recouvre bien l'animal, quelles que soient ses pièces.
> 6. **Une seule direction artistique pour tous : « grandes mèches ».** Animaux adultes, anatomie réaliste, regard doux, **pupilles rondes chez tous**. Pas de dessin animé, pas de marques peintes. **L'étrange vient de
>    l'évolution**, jamais d'un modèle fait exprès.
> 7. **La refonte ne retire aucune variante.** Tout ce que les gènes savent faire doit se voir : de zéro à huit paires de membres, chacune patte, bras, aile ou nageoire, avec ou sans griffes, doigts et pouce.

**État : la direction est choisie et dessinée sur seize espèces. Les pièces marchent dans Blender : 35 pièces provisoires couvertes de leurs mèches, portées par de vrais os, de zéro à huit paires de membres. Elles passent dans
Unreal, où un animal au repos est le même que dans Blender. Rien n'est encore dans le jeu, et le coût n'est pas mesuré.** Dans le jeu, les animaux sont encore des perles et des pièces posées.

### La direction : grandes mèches

![Huit animaux dans la direction choisie](Univers/grandes_meches.jpg)

**C'est la planche de référence.** Les têtes de près : [une par mode de vie](Univers/tetes.jpg). Un troupeau de douze espèces : [la famille](Univers/famille.jpg).

| | À suivre | À éviter |
|---|---|---|
| Pelage | De grandes mèches pleines et pointues, pliées au milieu, comme taillées au couteau. Sombres à la racine, claires au bout | Poils fins, images transparentes, touffes en désordre |
| Longueur | Longues au cou, au poitrail et sous le ventre ; moyennes sur le dos ; courtes sur les pattes ; toutes petites et serrées sur la tête | La même longueur partout |
| Visage | Museau lisse au bout clair, truffe mouillée. Une touche claire au-dessus et au-dessous de l'œil, un bord sombre | Mèches qui tombent devant les yeux |
| Yeux | **Pupille ronde et large chez tous**, iris calme, paupières ouvertes, un vrai reflet du ciel | Pupille fendue ou en barre, sourcil froncé, yeux géants, reflet dessiné |
| Corps | Adulte, avec de vraies articulations : cuisse, jambe, canon | Peluche, grosse tête, jouet |
| Couleurs | Pigments naturels. Le motif est celui de la lignée, découpé mèche par mèche | **Marques peintes, symboles** (essayés, refusés) |

**Une même petite pièce pour tout le pelage.** Seuls sa taille, son bout et sa pose changent :

| Pelage | La pièce |
|---|---|
| Fourrure | Pointue, un peu relevée, trois fois plus longue que l'écart entre deux mèches, et jusqu'à cinq au cou. Sa longueur suit le gène `Fur` |
| Poil ras | Courte et couchée ; une crinière sur la nuque |
| Plumes | Large, bout rond, bien peignée |
| Écailles | Large, couchée, une crête sur le dos ; ventre lisse |
| Peau humide | Aucune : peau lisse, nageoires et branchies |
| Toupet, éventail de la queue, crête, plaques du dos | La même pièce, en plus grand |

L'écart entre deux mèches vaut 0,23 rayon du corps sur le tronc, 0,30 au cou, 0,19 à 0,12 sur les pattes. Tous les réglages sont dans `coat_rules` (`evo_look.py`).

**Une tête par mode de vie.** Herbe, feuilles, chasse, insectes, graines, nage, grimpe, grand froid, carapace, corps sans pattes : la tête suit les gènes, comme aujourd'hui. Une tête tient en quelques dizaines de nombres
(`HEADS`) : de quoi régler vite une allure avant de modeler les pièces.

**Chaque gène reste visible** : [un seul corps, un gène à la fois](Univers/genes.jpg).

**L'étrange, c'est l'évolution qui l'apporte.** Les pièces doivent donc rester belles et fermées aux extrêmes des gènes, de zéro à huit paires de membres, avec le cou, le tronc, la queue et les pattes les plus courts comme les plus
longs (test `Evolution.Creatures.Peau`, à écrire au lot A4). Aller plus loin que les bornes d'aujourd'hui (`BodyPlan` dans `UEvoGenomeConfig` : un cou de 2,6 largeurs de corps, des pattes de 2,2) serait un choix de jeu, à part de cette refonte.

### Toutes les variantes du jeu restent possibles

La refonte change l'allure des animaux, **jamais le nombre de formes que l'évolution peut atteindre**. Ce que les gènes permettent aujourd'hui, relevé dans le code :

| Variante | Ce que le jeu permet | Comment les pièces la montrent |
|---|---|---|
| Paires de membres | De 0 à 8 | Huit places de chaque côté du tronc |
| Rôle de chaque paire | Patte, bras, aile ou nageoire, chacune à part | N'importe quelle pièce de membre, à n'importe quelle place |
| Place | Presque partout le long du tronc ; deux paires peuvent pousser au même endroit | Les os du tronc suivent les membres ; deux paires au même endroit se rangent côte à côte |
| Croissance et épaisseur | Du bourgeon au membre entier, du fin au massif | Os du membre |
| Griffes | De rien à très longues, sur n'importe quel membre | Un os par griffe : aucune pièce de plus |
| Doigts, pouce, palmes | 0 à 5 doigts ; pouce et palmes par degrés | Une pièce par nombre de doigts ; pouce et palmes par les os |
| Voile d'aile | Par degrés, sur n'importe quelle paire | Voile à rayons, du membre au flanc |
| Tronc, cou, queue, pattes | 1 à 5 ; 0,15 à 2,6 ; 0,3 à 3,2 ; 0,35 à 2,2 largeurs de corps | Os de la colonne et des membres |
| Cornes, carapace, plaques, bosse, nageoires, antennes, membrane de plané | Modules et gènes du tableau des composants, plus bas | Une famille de pièces chacun |
| Yeux, oreilles, museaux, antennes | 8 emplacements sur la tête, pas encore dessinés ; le travail sur les [sens](../MONDE.md#perception) doit en faire varier le nombre et la place | Des places sur la tête, comme sur le tronc : à prévoir dans le gabarit (lot A2), **pas encore essayé** |

- **Où lire ces limites** : `EvoCapAppendagePairs`, `EvoCapDigits` et `EvoCapSenseSlots` dans `EvoTypes.h`, `FEvoAppendageGene` dans `EvoBodyGraph.h`. Le module `Legs`, lui, s'arrête à 4 :
  il ne décrit que les corps dont la structure n'a jamais muté. Dès la première mutation de structure, c'est le graphe du corps qui compte.
- **Une limite d'aujourd'hui à ne pas recopier** : le dessin actuel montre au plus quatre des paires qui ne portent pas, bras, ailes ou bourgeons (`FEvoBodyPlan::MaxStubs`). La peau les montre toutes : passer cette limite à 8 au lot A4.
- **Griffe et doigt sont deux choses.** Une griffe pousse sur n'importe quel bout de membre ; une main, c'est trois doigts au moins et un pouce. En 30 minutes de parties ordinaires, aucune main n'est apparue :
  soigner d'abord les pattes et leurs griffes, puis les mains.

### Des pièces libres, des raccords communs

![Six animaux faits avec les mêmes pièces, de zéro à huit paires de membres](Univers/pieces.jpg)

C'est le principe des briques de construction : la forme est libre, le tenon est toujours le même.

- **Un seul mannequin.** Toutes les pièces sont modelées sur le même corps de repos, droit et régulier. Les os donnent ensuite à chaque animal ses vraies tailles.
- **Quatre raccords, donnés et verrouillés** : croupe (tronc et queue), nuque (tronc et tête), flanc (tronc et membre), cheville (membre et main ou pied). Un raccord est un anneau de sommets. Toute pièce qui s'y
  termine en reprend les places, les normales et les poids.
- **Une pièce va donc avec toutes les autres sans les connaître.** Une tête de plus, c'est un modèle de plus, et rien d'autre à refaire.
- **Huit places pour les membres de chaque côté du tronc**, autant que les gènes permettent de paires. Le même membre va à toutes les places ; la droite est le miroir de la gauche. Une place vide reçoit un bouchon.
  Un même tronc sert donc de zéro à huit paires.
- **Ces places ne doivent rien coûter aux animaux ordinaires.** Un quadrupède en a douze de vides : 23 morceaux de chair à dessiner avec ses bouchons, 11 sans. La commande peut fermer d'avance celles des dispositions les plus
  courantes, sans rien modeler de plus. À choisir après la mesure (lot A1).
- **Rien à souder.** Les deux bords d'un raccord suivent les mêmes os avec les mêmes poids : ils arrivent au même point dans toutes les postures. Unreal dessine les pièces côte à côte, et on ne voit qu'une peau.
- **Chaque pièce porte ses mèches**, modelées avec elle. Celles d'un bord recouvrent la pièce voisine : le raccord disparaît sous le pelage.
- **Couleur et motif se calculent d'après la place sur le corps, jamais d'après la pièce** : ils traversent les raccords sans coupure.
- **Un membre qui pousse naît tout petit sur le flanc**, à l'intérieur de son raccord, puis ses os le font grandir.
- **La chair a un raccord, la corne est plantée.** Cornes, griffes, sabots, plaques et carapace sortent d'un bourrelet de peau. Dans l'essai, oreilles, nageoires et ailes sont encore plantées : leur donner un raccord.

### L'essai

Fait hors d'Unreal les 26 et 27/12/2026, avec les limites d'un vrai maillage à os : huit os par sommet au plus, des poids fixes, et rien d'autre que les os pour bouger la peau.

| Mesure | Résultat |
|---|---|
| Pièces | 35 : 5 troncs, 5 queues, 12 têtes de la direction choisie, 4 membres, 8 mains et pieds, 1 bouchon. 5 à 24 os chacune |
| 180 animaux tirés au hasard, 20 pour chaque nombre de paires de 0 à 8, dans toutes les postures | Aucun bord ouvert, aucun écart aux raccords. La peau y plie moins qu'ailleurs : 2 à 4 degrés d'un triangle à l'autre, contre 3 à 8 |
| Écart moyen avec une peau faite exprès pour chaque corps | 3 à 7 % du rayon du corps jusqu'à trois paires, 7 à 10 % au-delà ; 1,6 % de surface retournée au plus |
| Paire de pattes à 4, 15, 35 et 60 % de sa taille | 7 à 16 % d'écart moyen, sans trou |
| Pelage | Environ 4 700 mèches à deux paires, 10 200 à huit, au réglage de la planche de référence. 1 % de la peau est mal couverte, surtout sur les pattes très longues : la commande pourra y ajouter des mèches |
| Pièces abîmées exprès : un sommet déplacé, un trou, une queue trop courte | Refusées toutes les trois, avec la raison |

**Dans `Tools/Art/Blender/univers`** : `evo_pieces.py` fait le mannequin, les raccords et les pièces, refuse celles qui ne vont pas (`lock`), donne leur place aux membres (`sit`), assemble (`assemble`) et pose les mèches (`plant`,
`fleece`). Une ligne de plus dans ses listes donne une pièce de plus. `scene_pieces.py` contrôle (`CHECK=45`) et dessine (`OUT=`, `BY=piece`).

Règles à garder pour les pièces et leurs os :

1. **Un raccord se place où la forme est simple.** Sur un tiers du rayon du corps, de chaque côté, la pièce garde la forme et les poids du mannequin : la colonne seule, ou le canon seul à la cheville.
2. **Le mannequin a les proportions d'un animal ordinaire, tête comprise.** Des os qui rétrécissent beaucoup une pièce faussent la direction de la peau, et les mèches passent dessous : dans l'essai, une tête deux fois trop
   grosse laissait une bande nue à la nuque. Pour un visage plus fin, affiner le modèle, ne pas l'agrandir. Seules les mains, sans mèches, sont plus grosses.
3. **Ses membres sont à mi-chemin entre pendants et levés**, pour servir autant à marcher qu'à grimper ou à voler.
4. **Les os du tronc suivent les membres** : une place occupée est là où son membre commence, aussi large que lui ; les places vides se partagent le reste.
5. **Colonne : toujours 12 os pour la queue, 17 pour le tronc (deux par place de membre), 7 pour le cou.** Trois os voisins se partagent chaque point. Celle du jeu recule un peu à la base de la queue : sauter ces points.
   Dans un virage serré, chaque os suit la direction moyenne sur une épaisseur de corps.
6. **La tête ne tient que ce qui est devant la nuque ; les os du cou se partagent le cou visible.** S'il n'en reste presque rien, ils s'épaississent. Sinon, la peau fait une collerette.
7. **Un os de membre tourne au plus court** depuis un membre qui pend. Calculé sur un axe fixe, un bras se vrille en passant à l'horizontale.
8. **Une patte qui porte a trois os** : cuisse, jambe, canon. Le jeu ne donne que la hanche, le genou et le pied ; le jarret, ou le poignet devant, se place à partir d'eux (`joints`). Un bras ou une aile reste droit.
9. **Un voile tient à des rayons** : un os par rayon, posé sur le membre ou sur le dos, aussi long que le voile. Longueur nulle, plus de voile.
10. **Aucun bord ouvert ne veut pas dire aucun trou** : un membre naissant avait creusé un cratère que ce contrôle ne voyait pas. Mesurer aussi la surface retournée, et regarder l'image.
11. **Une racine immobile, tous les os accrochés dessous.** Un animal garde sa place dans le dessin de la foule d'une image à l'autre ; une place rendue reste cachée une image avant de resservir.

- **À surveiller** : un pli doux derrière la tête quand le cou est très court ; une aisselle un peu creuse quand un bras se lève haut ; entre deux paires très serrées, les cuisses se touchent au lieu de se fondre l'une dans l'autre.
- **La lumière sur une peau très étirée**, à regarder au lot A1 : la direction de la surface donnée par les os s'écarte de la vraie quand ils étirent beaucoup une pièce. D'après
  [le support d'Epic](https://forums.unrealengine.com/t/pose-asset-does-not-seem-to-affect-world-normals/2659398), Unreal ne la recalcule pas par défaut, et la recalculer pièce par pièce ferait une ligne aux raccords. Sous les
  mèches, cela se voit peu ; sur une peau lisse, regarder de près.
- **Pas essayés** : mâchoire qui s'ouvre, paupières, lèvres, membrane de plané sur les pièces, places pour les sens sur la tête. Et tout ce qui demande Unreal : coût, allègement, lumière.

### Les mèches dans Unreal

Essayé dans Blender, puis dans Unreal sur un animal au repos : chaque mèche s'y déplie à sa place, au millimètre près. **Pas encore essayé : une foule, le mouvement, le gène `Fur`.** Les données exactes sont dans le
[guide du passage](PASSAGE.md#sommets).

| Point | Façon de faire | Pourquoi |
|---|---|---|
| Forme | De petits solides opaques, modelés avec leur pièce : 10 à 14 triangles par mèche dans l'essai. Pièce et mèches : un seul modèle, une seule matière | Rien de transparent, et les mèches se dessinent en même temps que la peau |
| Mouvement | **La racine suit les os, la mèche garde sa forme.** Tous les sommets d'une mèche sont posés sur sa racine, avec les os de la peau à cet endroit et deux directions couchées dans la peau. Leur vraie place est un décalage rangé dans deux jeux d'UV (pleine précision) ; la matière l'ajoute | Le tronc du mannequin, avec ses huit places, est long : un quadrupède ordinaire le serre deux à cinq fois plus en longueur qu'en épaisseur. Emportées entières par les os, la moitié des mèches se déformeraient 1,3 à 2,0 fois, et jusqu'à 11 |
| Taille | Le décalage est multiplié par la taille de l'animal et par son gène `Fur` | La même pièce sert du ras au long |
| Vie | Même calcul pour hérisser le pelage au froid (`FEvoRegulationLook`) et le faire bouger un peu au vent | Aucun os de plus |
| Couleur | **Une mèche, une couleur** : lue à la place de sa racine sur le corps | Le motif se découpe mèche par mèche, net de près, sans bavure |
| Lumière | La direction de chaque sommet de la mèche modelée, rangée dans un jeu d'UV | La mèche prend la lumière comme dans Blender |
| Corps court ou long | La commande fait trois versions de chaque tronc : toutes les mèches, une sur deux, une sur quatre. Le jeu prend celle qui va avec la longueur du corps | Sinon, un corps court porte quatre fois trop de mèches |
| Distance | De moins en moins de mèches, faites par la commande : d'abord moins nombreuses et plus larges ; puis seulement celles de la silhouette (cou, dos, queue), les autres peintes dans la couleur et la normale ; enfin toutes peintes | C'est la silhouette qu'on reconnaît de loin. Même principe que les feuilles des arbres |

- **Au réglage de la planche de référence, un quadrupède porte environ 4 500 mèches, soit 63 000 triangles** : bien pour un animal vu de tout près, sans doute trop pour une foule. Le bon nombre à chaque distance sort du lot A1.
  Trois versions plus légères, à 20 800, 6 400 et 2 600 triangles, dessinées comme exemples :

![Le même animal, de plus en plus léger](Univers/animal_allege.jpg)

- **Dans Blender, une mèche reste une forme ordinaire** : on la voit, on la tire, on la retouche. C'est la commande qui la replie sur sa racine au moment du passage.
- **Le décalage** : [`VertexNormalWS` et `VertexTangentWS`](https://dev.epicgames.com/documentation/en-us/unreal-engine/coordinates-material-expressions-in-unreal-engine) donnent les deux directions dans le monde, pour
  *World Position Offset* : vérifié sur un corps à os (`M_CreatureHide`). La commande ajoute la longueur des mèches aux limites de chaque pièce, mais [ces limites sont à refaire sur l'animal](PASSAGE.md#unreal).
- **À vérifier en tout premier au lot A1 : les données par animal arrivent-elles à la matière ?** Couleur, motif, taille et longueur du poil en dépendent. [Un utilisateur](https://forums.unrealengine.com/t/instancedskinnedmesh-material-ignoring-custom-values-per-instance-ue5-7/2688439)
  signale en 5.7 que la matière du composant de foule les ignore, même avec l'option « Used with Instanced Static Meshes » ; aucune solution confirmée. L'essayer avec deux animaux de couleurs différentes, avant
  tout autre travail. Si rien n'arrive, trouver une autre voie avant d'aller plus loin : un composant par famille de couleurs, ou une texture de données.
- **En secours** : des mèches portées entières par les os, sans calcul dans la matière. Plus simple, mais elles s'étirent avec la peau.
- **À essayer ensuite** : deux formes par mèche, écaille et poil, mélangées par le gène `Fur`. On verrait une lignée passer des écailles à la fourrure.

### Tous les composants

| Composant | Ce qui le pilote dans le jeu | Dans la peau | Essayé sur les pièces |
|---|---|---|---|
| Tronc, poitrail, ventre, bosse | `Size`, `BodyLength`, `ColdTolerance`, `LungCapacity`, `DroughtTolerance` | Chair, os de la colonne | Oui |
| Cou, queue, toupet | `NeckLength`, `TailLength`, module `Tail` | Chair, os de la colonne ; toupet en mèches | Oui |
| Tête : crâne, museau, mâchoire, joues, arcades, lèvres, narines | `Browsing`, `Insectivory`, `Lichenivory`, `Succulence`, régime | Chair ; os du crâne, du museau et de la mâchoire : la bouche s'ouvre | Oui, bouche fermée |
| Bec, crocs, truffe | `Granivory`, régime | Corne, peau mouillée | Oui, plantés |
| Yeux, paupières | `Vision` (taille), emplacements de sens du graphe | Œil dans son orbite, **pupille ronde** ; paupières à os, qui clignent | Œil oui, paupières non |
| Oreilles | `HeatTolerance`, emplacements de sens | Voile épais, deux os | Oui, raccord à faire |
| Antennes, barbillons, branchies | module `Sensors`, `Fungivory`, `Fins` | Tiges fines de chair, petites mèches | Dessinés sur les espèces, pas en pièces |
| Cornes | module `Horns` | Corne, base cachée par les mèches ; quatre formes | Oui, plantées |
| Épaules, hanches, pattes, bras | graphe du corps, jusqu'à huit paires (`Position`, `Growth`, `Robustness`), `Proportions` ; module `Legs` tant que la structure n'a pas muté | Chair ; trois os et une cheville par membre | Oui |
| Pieds, sabots, coussinets | bout du membre à zéro doigt | Chair et corne | Oui |
| Mains, doigts, pouce | `Digits` (0 à 5), `Opposition`, `Dexterity` | Une pièce par nombre de doigts et par forme ; doigts articulés, le pouce se tourne par degrés | Oui |
| Griffes | `Claw` de chaque membre, module `Claws` | Corne au bout de chaque doigt, de rien à très longue, sur toutes les mains et tous les pieds | Oui |
| Ailes | `Vane` de chaque paire, identité `Wing` | Voile du membre au flanc, qui se plie | Oui, raccord à faire |
| Membrane de plané | module `Membrane` | Voile entre pattes avant et arrière | Dessinée sur les espèces, pas en pièce |
| Nageoires, palmes | module `Fins`, `Webbing` de chaque membre, identité `Fin` | Voile à rayons : dos, queue, entre les doigts | Oui, raccord à faire |
| Carapace | module `Shell` | Corne, bord fondu dans la peau | Oui, bord à fondre |
| Plaques du dos | `Defense` | Corne, deux rangées, en grandes mèches | Oui |
| Mèches, plumes, écailles | `Fur`, régime, nageoires | Pièces pleines plantées dans la peau de leur pièce, racine sur ses os | Oui |
| Pelage hérissé, extrémités rougies | trait `Regulation` | Décalage des mèches, matière | Non |

- Chaque ligne est une famille de pièces à faire dans Blender, avec autant de formes qu'on veut.
- Seules choses hors de la peau : ce que l'animal porte (nourriture, petit) et les particules.
- La corne sort d'un bourrelet de chair. Un voile est cousu à la peau sur tout son bord. Aucun jour, rien qui flotte ou s'enfonce.
- Tout gène visible aujourd'hui le reste. Un nouveau gène du corps ajoute une ligne à ce tableau, et ses pièces.

### Les os

| Pièce | Ses os | Ce qui les place |
|---|---|---|
| Tronc | 17, et les plus proches du cou et de la queue | Courbe de la colonne, épaisseur, hauteur de la section, bosse, place des membres |
| Queue | 12 | Courbe de la colonne |
| Cou et tête | 7 pour le cou ; crâne, museau, mâchoire, yeux, quatre paupières, deux par oreille, antennes, barbillons | Repère de la tête, gènes de la tête |
| Membre | Cuisse, jambe, canon, et les os du tronc autour de sa place | Articulations de la pose (`joints`), graphe du corps |
| Main ou pied | Paume, deux par doigt, une griffe par doigt, une palme entre deux doigts | Bout du membre, `Digits`, `Claw`, `Webbing` |
| Aile, nageoires, membrane de plané | Un par rayon | `Vane`, `Fins`, `Membrane` |
| Carapace, plaques | Quatre chacune, sur le dos | `Shell`, `Defense` |

- **Chaque pièce n'emporte que ses os.** Le nombre total d'os d'un animal n'est donc plus une limite, même à huit paires. D'après [Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-rendering-paths-in-unreal-engine),
  le chemin ordinaire accepte 256 os par section et huit os par sommet.
- **Un os présent dans deux pièces y reçoit la même valeur** : c'est ce qui tient les raccords fermés.
- **Une mèche n'a pas d'os à elle** : elle prend ceux de sa racine.
- Tous les os sont accrochés à une racine immobile : l'échelle de l'un n'en touche aucun autre.
- Au loin, doigts, griffes et palmes suivent la paume.

### De Blender à l'écran

| Étape | Où | Rôle |
|---|---|---|
| Gabarit | `Tools/Art/Blender/animaux/gabarit.blend` : provisoire, à refaire au lot A2 | Le mannequin, ses os et les raccords verrouillés, à chaque niveau de détail. On n'y touche plus une fois validé |
| Pièces | `Tools/Art/Blender/animaux/`, un fichier par famille : `tetes.blend`, `troncs.blend`… Provisoires jusqu'au lot A3 | Autant de pièces qu'on veut, chacune avec ses mèches. Aucun script ne réécrit une pièce, car le propriétaire a pu la retoucher |
| Contrôle et passage | [Une seule commande](PASSAGE.md), en service | Refuse une pièce qui ouvrirait la peau et dit pourquoi, replie les mèches sur leur racine, fait les niveaux de détail et le côté droit, puis met les modèles à jour dans Unreal |
| Choix des pièces | `DA_CreatureParts`, à créer | Quelle pièce pour quel gène, quel niveau, quel régime. Ajouter une tête : une pièce dans Blender et une ligne ici, sans code |
| Os, à chaque image | `EvoSkinPose`, sans rendu | Transpose `bones` (`evo_skin.py`), `joints` (`evo_look.py`) et `sit` (`evo_pieces.py`) : traduit la pose d'`EvoSkeleton::Build` et le phénotype en os. Tous les gestes restent : marche, nage, vol, broutage, prise, lutte. Vérifiable sans affichage |
| Dessin | `UEvoSkinCrowdComponent` | Toute la foule : un composant d'Unreal par pièce et par niveau de détail |
| Matière | `M_CreatureHide`, provisoire : déplie les mèches, couleurs simples, deux faces partout. À finir au lot A5 | Chair, mèche, corne, œil, voile, lus dans la couleur des sommets. Motif d'après la place sur le mannequin : U de la queue au nez, V autour du corps, bord sous le ventre |
| Comparaison | Variable `evo.WholeSkin`, à créer | Les anciennes pièces ou la peau dans la même partie, éteinte par défaut |

**Pourquoi côte à côte et non soudées ?** À confirmer par la mesure du lot A1 :

| Façon | Ce qui se passe quand on ajoute des pièces |
|---|---|
| **Côte à côte** (retenue) | Un modèle de plus, partagé par tous les animaux qui le portent. Rien à préparer à la naissance. En échange, une vingtaine de morceaux de chair à dessiner par animal, 35 à huit paires ; aujourd'hui, la colonne seule en demande déjà une trentaine de près |
| Soudées en une peau par combinaison : [Mutable](https://dev.epicgames.com/documentation/unreal-engine/mutable-skeletal-mesh-generation-in-unreal-engine) ou [*Skeletal Mesh Merge*](https://dev.epicgames.com/documentation/en-us/unreal-engine/working-with-modular-characters-in-unreal-engine) | Avec beaucoup de pièces, presque chaque animal devient une combinaison à lui seul : autant de modèles que d'animaux, et plus rien n'est partagé. À garder en secours pour les quelques animaux les plus proches |
| Une peau unique, pièces repliées | Chaque pièce alourdit tous les animaux |

Epic suit le même principe pour ses foules d'humains : [une collection de pièces](https://dev.epicgames.com/documentation/metahuman/metahuman-collections-in-unreal-engine), partagées et assemblées en jeu. Cet outil est expérimental et pensé pour les
MetaHumans, et sa page ne dit pas si les pièces y sont soudées : on en reprend l'idée, pas l'outil.

- **Dessiner la foule.** [`UInstancedSkinnedMeshComponent`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UInstancedSkinnedMeshComponent?lang=en-US) dessine beaucoup de corps à os d'un coup. Le jeu
  lui donne ses propres os avec [`UAnimRuntimeTransformProviderData`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UAnimRuntimeTransformProviderDat-) : `AllocateTrack` pour un animal,
  `UpdateTrack` à chaque image, puis `SubmitChanges` ; la pose précédente s'y donne aussi. Couleur, motif, taille et longueur du poil passent par les données par instance (voir la mise en garde plus haut).
  **La documentation ne dit rien du coût ni des limites : à mesurer au lot A1.** En secours : `UPoseableMeshComponent` pour les quelques dizaines d'animaux les plus proches, pièces actuelles au-delà.
- **C'est l'animal qui change de niveau de détail, jamais une pièce seule**, sinon une fente s'ouvre. Chaque niveau a ses propres raccords dans le gabarit. La page d'Epic ne montre aucun réglage du niveau par instance :
  le jeu choisit, en rangeant l'animal dans les composants de son niveau.
- **Aucun nombre de triangles n'est fixé d'avance.** C'est la mesure du lot A1 qui donne le budget d'un animal, avant de modeler les vraies pièces (section 6).
- **Ne jamais laisser Unreal recalculer les normales et les tangentes** : chaque pièce les calculerait sans connaître sa voisine, et une ligne apparaîtrait au raccord. Les réglages d'import les gardent.
- **Ce que la pose donne.** `FEvoSkeletonPose` contient la colonne (`SpineFirst`, `SpineNum` : place, épaisseur et hauteur de chaque section), la racine, l'articulation et le bout de chaque membre (`Marks`), et le
  repère de la tête. Il manque les doigts et le jarret. Les animations posent le corps en couches (`EvoSkeletonLayers.h`) : la peau lit la pose finie, donc les ressorts, les pas et les gestes la suivent sans rien de plus.
- **Une peau continue existe déjà, pour les portraits de l'interface** : `EvoStillBody` fond les volumes d'un corps immobile. Elle reste en place en attendant, mais ne sert pas de base : les modèles viennent de Blender.
- **La même peau partout.** Une fois la nouvelle peau choisie, les portraits la prennent aussi (`MakeStill`). Sinon l'animal de la fiche ne ressemblerait plus à celui du monde.

### Couleurs et motifs

![Des os à l'animal](Univers/os_a_la_peau.jpg)

| Gène | Ce qu'on voit |
|---|---|
| Teinte de la lignée | Une famille de pigments naturels (dix familles autour du cercle) au lieu d'une couleur brute |
| `Pigment` | Du pâle au sombre |
| `Fur` | Longueur des mèches. Proche de 0 : écailles, ou peau lisse et humide avec des nageoires. Sans nouveau gène |
| Régime | La tête : museau, bec, crocs |
| `Vision` | La taille des yeux. La pupille reste ronde |
| **Nouveau** : motif de lignée | Taches, rosettes, rayures, plaques, selle : un marqueur neutre, hérité et muté comme la teinte. Aucun effet sur la survie |

- Un motif est une planche commune en niveaux de gris, lue en U et V. Il court sur le tronc, les hanches et les épaules, et laisse le ventre clair.
- Données à passer par animal : pelage, motif, ventre, genre et échelle du motif, contraste, longueur du poil, écailles, humidité, taille, graine.
- Un motif qui camoufle vraiment serait un autre gène, avec un avantage et un coût mesurés (`Evolution.Genetique.Heredite`, puis `Evolution.Experiences.Avantage`) : à décider plus tard.

### Contrôles

- En service, au début de chaque passage : chaque pièce finit exactement par ses raccords, sans autre bord ouvert, avec huit os par sommet au plus ; sinon elle est refusée. `Evolution.Modeles` vérifie dans Unreal que les
  raccords restent fermés à chaque niveau de détail, à toutes les places et dans toutes les poses.
- À reprendre au lot A2 sur les vraies pièces (`scene_pieces.py` le fait sur celles de l'essai) : cent animaux au hasard, assemblés avec toutes les pièces, de zéro à huit paires. Aucun bord ouvert, aucun écart, 2 % de surface
  retournée au plus, aucune plaque de peau nue.
- À écrire, le test `Evolution.Creatures.Peau` : pour chaque ligne du tableau, pousser le gène du minimum au maximum. La peau doit changer au bon endroit, sans trou, sans triangle retourné, sans partie
  détachée. Même chose pour chaque ligne du tableau des variantes. Repères de l'essai : 3 à 10 % d'écart moyen, moins de 2 % de surface retournée.
- Les seize corps du podium (`Evolution.Creatures.Demarches` et `.Passages`), les corps au hasard de `Evolution.Creatures.Poses`, et `Evolution.Interface.Monde` : le rendu ne touche
  jamais la simulation.
- Coût à 2 000 animaux (`Evolution.Performances.Images`) : 144 images par seconde.
- À regarder de près dans Unreal : les quatre raccords, sous une lumière rasante ; base de la queue, cou et tête, épaules et hanches ; corps très longs, queue presque nulle, membre qui pousse ; mèches d'un quadrupède très court
  et d'un corps à huit paires. **Et le regard : toutes les pupilles rondes.**

## 5. La nature, biome par biome

> **Règles du propriétaire (23 et 27/12/2026).**
> 1. Le monde s'enrichit autant que les animaux : arbres, herbes, fleurs, pierres, glace, fonds marins, dans **chaque** biome.
> 2. On garde le côté jouet, les couleurs vives et l'eau en dégradé. Vraies feuilles, arbres plus grands, nuit lumineuse.
> 3. Les modèles sont faits dans Blender, Unreal les sème (section 8). Aucun export ni import à la main.

**État : tout est dessiné dans Blender, rien n'est dans le jeu.** Les images de cette section sont la référence : pour chaque biome fini, mettre une capture du jeu à côté de la sienne.
Leur densité d'herbe et de fleurs tient à 144 images par seconde : l'essai l'atteint ([mesure](#mesure-v1)), là où l'herbe est haute. Dans une partie ordinaire, les animaux en laissent bien moins.

### Les modèles

![Arbres, buissons et pierres](Univers/arbres.jpg)

![Herbes, fleurs et fonds marins](Univers/petites_plantes.jpg)

- **Une seule écriture** : une feuille, un pétale, un brin et une fronde sont la même petite pièce pleine et pliée que les mèches des animaux. Aucune image transparente.
- Ces 48 modèles donnent la liste et l'allure, pas un nombre : 4 à 6 arbres entiers par essence, 2 ou 3 formes par petite plante. Les scènes y ajoutent bancs de poissons, étoiles de mer, sable, dunes, neige, mares et nuages.
- Une plante se reconnaît de loin à sa silhouette et à sa couleur : rose, le cerisier ; roux, le saule nain ; violet, l'herbe qui soigne.

### Les huit biomes

Ce sont ceux du jeu (`EEvoBiome`). Une case de chacun, vue de haut : [biomes](Univers/biomes.jpg). Les voici à hauteur d'animal, avec leurs plantes, leur sol, leur lumière et ce qui s'y mange.

**Certaines plantes n'existent que là où le joueur les plante** : champignons à manger, lichen, cactus juteux, fourrés, herbes qui soignent, saules nains, récifs (`bPlanted`, `LandFeatures`). Les images les montrent pour donner leur
allure ; le jeu ne doit pas en semer de lui-même.

#### Forêt

![La forêt](Univers/biome_foret.jpg)

- **Arbres** : chêne, sapin, bouleau, cerisier en fleur. Des troncs épais tout près, des couronnes qui se touchent, des fruits accrochés dessous.
- **Au sol** : fougères, jeunes pousses, fourrés, bois mort et souche moussus, champignons rouges et orange, feuilles mortes, nappes de campanules et de lupins violets.
- **Sol** : terre brune et mousse sous les arbres, sentier clair là où passent les troupeaux, rochers moussus.
- **À manger** : fruits, feuilles à brouter, un peu d'herbe. Planté : champignons.
- **Air** : lumière dorée par trouées, brume verte entre les troncs.

#### Plaine

![La plaine](Univers/biome_plaine.jpg)

- **Arbres** : de grands arbres parasols isolés, un bois au loin.
- **Au sol** : herbe haute qui cache les pattes ; toutes les fleurs, par nappes d'une ou deux espèces ; trèfle, petites fleurs, herbe qui soigne ; buissons fleuris et fourrés.
- **Sol** : vert vif, sentiers de terre, quelques rochers moussus.
- **À manger** : herbe, champs dorés de graines, tubercules.
- **Air** : grand ciel, nuages ronds, collines douces.

#### Désert

![Le désert](Univers/biome_desert.jpg)

- **Arbres** : presque aucun, un arbre mort. Les colonnes et les murailles de grès tiennent la place des arbres.
- **Au sol** : cactus à côtes, figuiers de Barbarie, agaves, buissons secs, touffes d'herbe jaune très espacées.
- **Sol** : dunes de sable doré, plaques orangées, gravier, rochers rouges.
- **À manger** : presque rien, un peu d'herbe sèche et de graines. Planté : cactus juteux.
- **Air** : soleil chaud et bas, ciel turquoise, horizon pêche.

#### Côte

![La côte](Univers/biome_cote.jpg)

- **Arbres** : palmiers penchés vers l'eau, jusque sur les îles.
- **Au sol** : buissons d'hibiscus, fleurs orange et roses, herbe qui s'arrête au sable.
- **Sol** : sable clair, sable mouillé, écume, étoiles de mer, galets, bois flotté, gros rochers dans l'eau.
- **Eau** : transparente au bord, turquoise puis bleu-vert ; le récif se devine au fond.
- **À manger** : herbe et feuilles à terre ; laminaires et algues dans l'eau.
- **Air** : lumière franche, îles à l'horizon.

#### Océan

![Le fond de l'océan](Univers/biome_ocean.jpg)

- **Fond** : coraux en corne, en table et en cerveau, éponges, gorgones, anémones, groupés sur des bosses ; du sable clair entre elles.
- **Laminaires** en forêts qui ferment la vue sur les côtés.
- **Sol** : sable crème, filets de lumière, rochers couverts d'algues.
- **À manger** : laminaires, et nappes d'algues à la surface. Planté : récif, qui abrite.
- **Air** : bleu-vert qui s'épaissit avec la distance, rayons de lumière, bulles, bancs de petits poissons (décor).

#### Toundra

![La toundra](Univers/biome_toundra.jpg)

- **Arbres** : sapins élancés, espacés ; un arbre mort argenté.
- **Au sol** : petits saules roux, bruyère pourpre, coussins de mousse jaune, linaigrettes blanches, campanules.
- **Sol** : tapis rouge et or, plaques de neige, petites mares sombres, rochers à lichen jaune.
- **À manger** : herbe rase. Planté : lichen, et saules nains plus hauts, qui abritent.
- **Air** : soleil bas, ciel rosé, montagnes pâles au loin.

#### Glace

![La glace](Univers/biome_glace.jpg)

- **Aucune plante** : les blocs de glace font les volumes, des aiguilles aux gros dômes, blancs dessus, bleus dans l'épaisseur.
- **Sol** : neige lisse aux creux bleutés, lagune sombre avec sa glace cassée et ses icebergs.
- **À manger** : rien, sauf du lichen planté, sur les rochers noirs qui percent la neige.
- **Air** : ombres longues et bleues, air très clair.

#### Montagne

![La montagne](Univers/biome_montagne.jpg)

- **Arbres** : sapins sur les pentes, un arbre mort.
- **Au sol** : prairie courte, gentianes bleues, marguerites, fleurs orange, bruyère, petites fleurs en coussins.
- **Sol** : replats de roche fendue où montent les animaux, rochers gris moussus, petit lac, parois grises, neige en haut.
- **À manger** : herbe. Planté : lichen sur les hauteurs.
- **Air** : ciel net, nuages accrochés aux sommets.

### Ce que les animaux mangent

![Ce que les animaux mangent, plein puis mangé](Univers/a_manger.jpg)

Le joueur doit voir ce qui reste à manger dans une case. **Le nouvel habillage ne doit jamais perdre ce signe.**

| Aliment | Type dans `DA_Flora` | Où | Plein | Mangé |
|---|---|---|---|---|
| Herbe | `Grass`, et le tapis `MeadowGrass` | Au sol | Haute et serrée | Rase, la terre se voit |
| Fruits | `Fruit` | Sous les couronnes | Pommes, grappes ou gousses, selon l'essence | Les queues vides |
| Feuilles | `Browse` | Sous les arbres | Jeunes tiges couvertes de feuilles claires | Tiges nues, quelques feuilles au pied |
| Graines | `GrainEars` | Terres sèches | Épis dorés, plumets crème, grappes de grains orange | Paille courbée |
| Tubercules | `TuberPlant` | Sols fertiles | Grandes feuilles, racines rousses qui affleurent | Trou, mottes, feuilles jaunes couchées |
| Champignons (plantés) | `MushroomPatch` | Ombre humide | Groupe d'entonnoirs orange | Pieds coupés |
| Lichen (planté) | `LichenCrust` | Froid, hauteurs | Coussins gris-vert entre des pierres vertes | Pierres nues |
| Cactus juteux (plantés) | `JuicyCactus` | Chaud et sec | Boules vertes couronnées de fleurs | Boules ridées, ternes |
| Algues | `AlgaeMat` | À la surface de l'eau | Nappe serrée de petits lobes | Quelques lobes épars |
| Laminaires | `Kelp` | Fonds peu profonds | Hautes et vertes | Courtes et pâles |
| Insectes | effets `UndergrowthInsects`, `FlyingSwarms` | Herbe, zones humides | Nuage de petits corps sombres | Rien |
| Carcasses | `Remains`, puis `Fungi`, et les mouches `CarrionFlies` | Où un animal est mort | Squelette | Os épars, champignons pâles |

- **Aujourd'hui**, certains aliments montrent plus ou moins de plantes selon le stock (`FoodDisplay` = `Stock`), les autres changent de couleur et de taille (`Ripeness`, `DepletedColor`, `DepletedScale`).
- **Proposition** : deux modèles pour ces derniers, plein et mangé. Dans une case à moitié mangée, une plante sur deux montre le second. Il suffit d'un champ de plus dans `FEvoFloraType` et d'un choix par emplacement dans `UEvoVegetationComponent`.
- **Une carcasse reste sobre** : des os clairs, jamais de sang.

### Aucune plante du jeu ne disparaît

Tout ce que sème `DA_Flora` aujourd'hui garde sa place, son rôle et ses réglages (biomes, températures, quantité). Seul le modèle change.

| Dans le jeu | Nouveau modèle |
|---|---|
| `PineTree`, `FirTree` | Sapin, sapin élancé |
| `RoundTree` | Chêne ; cerisier par endroits |
| `BroadTree` | Arbre parasol |
| `BirchTree`, `PalmTree`, `DeadTree` | Bouleau, palmier, arbre mort |
| Nouveau | Saule, au bord de l'eau douce |
| `Bush` | Buisson fleuri ; petits saules roux et bruyère dans le froid |
| `Shrub` | Buisson sec |
| `Cactus` | Cactus, figuier de Barbarie, agave |
| `Fern`, `ForestFerns` | Fougère |
| `Grass`, `MeadowGrass`, `DryGrass`, `DryTufts` | Herbe et herbe sèche, colorées par le sol comme aujourd'hui |
| `Flowers`, `Wildflowers`, `Clover` | Six fleurs, petites fleurs, trèfle |
| `LeafLitter`, `Deadwood`, `Mushrooms` | Feuilles mortes, bois mort et souche, champignons |
| `Reeds` | Massettes ; nénuphars en plus |
| `Rock`, `Pebbles`, `Stones`, `SeaRock` | Rocher moussu, à lichen, gris, rouge ou marin selon le biome ; colonne de grès au désert, bloc de glace sur la glace ; cailloux |
| `Coral` | Coraux en corne, en table et en cerveau, éponge, anémone, gorgone |
| Aliments | Tableau précédent |
| Planté par le joueur : `ThicketBush`, `HealingHerb`, `DwarfWillow`, `PlantedReef` | Fourré épineux, herbe qui soigne, saule nain, récif. **À reconnaître d'un coup d'œil, car ce sont ses choix** : plus hauts et plus serrés que les plantes du décor qui leur ressemblent |
| `Seedlings` | Jeune pousse, feuillue ou à aiguilles selon le climat |
| Effets : `FireEmbers`, `CosmicSparkles`, `ShoreSpray`, nuages | Gardés, accordés aux nouvelles couleurs |

### Le sol, l'eau, l'air

| Élément | Dans Unreal | Où intervenir |
|---|---|---|
| Vent | Direction et force lues dans la simulation, case par case ; léger, dans l'arbre et dans chaque feuille, seulement où on le voit (section 8) | `M_Foliage`, `M_Vegetation`, `M_Grass`, `UEvoVegetationComponent` |
| Mi-hauteur | Un étage de plus par case : plaques d'herbe, de fleurs et de cailloux, visibles jusqu'à 60 m environ (un rayon) | `UEvoVegetationComponent`, `DA_Flora` |
| Sol | Textures d'herbe, de terre, de sable, de roche et de neige à la place d'une partie du bruit calculé ; sentiers là où passent les troupeaux | `M_Terrain` |
| Eau | Garder le dégradé et les vagues ; ajouter filets de lumière, reflets, roseaux, nénuphars. Essayer le matériau Single Layer Water | `M_Water`, `DA_Flora` (source `Shore`) |
| Lumière | Soleil, ciel et brume de couleurs opposées, feuilles qui laissent passer la lumière. Pas de rebond ([décision du 22/12/2026](../PERFORMANCES.md#decisions)) | `AEvoSkyEnvironment`, matériaux |
| Nuages | Plus petits et doux, pour ne plus cacher le sol | `M_Cloud`, `UEvoCloudLayerComponent` |
| Neige, glace, brume | La simulation a déjà le froid, les saisons et la météo : les montrer sur les feuilles, l'eau et l'air | [Champs du monde](../MONDE.md) |

### Ce que propose Unreal 5.9, et ce qu'on en prend

D'après la documentation d'Epic, lue le 23/12/2026 :

| Outil | Ce que dit la documentation | Proposition |
|---|---|---|
| [Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US) (déjà actives) | Sans Nanite, la géométrie y coûte bien plus cher ; Nanite est conseillé même pour les petits maillages. Des niveaux de détail y sont alors indispensables. Un matériau qui déplace les sommets fait recalculer les ombres à chaque image ; une distance d'arrêt existe, et un réglage qui fige les ombres | Nos propres niveaux de détail, Nanite mesuré à côté, vent coupé au loin, ombres figées (section 8) |
| [Nanite Foliage](https://dev.epicgames.com/documentation/unreal-engine/nanite-foliage?lang=en-US) | Expérimental. Feuilles à transparence déconseillées. Ses voxels écrasent l'alpha des couleurs de sommets | Pas les voxels, trop récents. Nanite ordinaire est mesuré dans l'essai (section 8). Des feuilles pleines dans tous les cas |
| [Procedural Vegetation Editor](https://dev.epicgames.com/documentation/unreal-engine/procedural-vegetation-editor-in-unreal-engine?lang=en-US) | Expérimental, avec de gros changements possibles d'une version à l'autre : les plantes faites en 5.7 ne s'ouvrent pas en 5.8 | Non, trop changeant. Les arbres viennent de Blender |
| [Local Fog Volumes](https://dev.epicgames.com/documentation/unreal-engine/local-fog-volumes-in-unreal-engine?lang=en-US) | Sphères de brume, 32 par vue au départ, coût proche de celui d'une lumière dynamique, sans ombre. Sur un matériau transparent, calcul par sommet seulement | Oui, posées par le champ de brume de la simulation. Vérifier le raccord avec l'eau |
| [Single Layer Water](https://dev.epicgames.com/documentation/unreal-engine/single-layer-water-shading-model-in-unreal-engine?lang=en-US) | Diffusion, absorption, reflets, réfraction et ombres ; pas les filets de lumière | Un essai face à `M_Water` |
| [Instanced Skinned Mesh](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UInstancedSkinnedMeshComponent?lang=en-US) | Données par instance ; le jeu peut fournir ses propres os. Rien sur le coût. Un utilisateur signale en 5.7 que la matière ignore ces données (section 4) | Oui, pour toutes les pièces d'animaux, si le lot A1 le confirme |
| [Mutable](https://dev.epicgames.com/documentation/unreal-engine/mutable-skeletal-mesh-generation-in-unreal-engine) | Compose des personnages, animaux compris, dans l'éditeur ou en jeu. Sorti de bêta en 5.9 ([notes de version](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes?lang=en-US)) | En secours seulement : une peau par combinaison ne se partage plus quand il y a beaucoup de pièces (section 4) |
| [Nanite Assemblies](https://dev.epicgames.com/documentation/unreal-engine/nanite-assemblies?lang=en-US) | Un feuillage composé de pièces. Les outils qui aident à en créer sont expérimentaux | Non : nos arbres sont entiers |
| [MegaLights](https://dev.epicgames.com/documentation/unreal-engine/megalights-in-unreal-engine?lang=en-US) | Demande le lancer de rayons matériel, éteint dans ce projet | Non |

## 6. Budget et ordre

**Une seule règle : 144 images par seconde avec 2 000 animaux** (6,94 ms par image). Aucun nombre de triangles n'est imposé, ni pour un animal, ni pour un arbre.

Le budget d'un modèle se fixe **après la mesure et avant de modeler** : le découvrir à la fin obligerait à refaire les pièces. L'agent qui mesure le propose, avec ses chiffres.

- **Un arbre** : [proposé le 31/12/2026](#mesure-v1), à valider par le propriétaire.
- **Une pièce d'animal** : lot A1.

Les autres nombres de triangles donnés dans cette note décrivent des essais, pas des limites.

Repère à ×1 avec 2 000 animaux en 1600 × 900, RTX 5070 Ti : 3,6 à 3,9 ms par image ([état mesuré](../PERFORMANCES.md#etat)), dont 2,8 ms de carte graphique
le 22/12/2026.

L'ordre des lots est en section 9.

Règles qui ne bougent pas : le rendu ne touche jamais la simulation (`Evolution.Interface.Monde`), tout reste réglable dans des Data Assets, chaque gène reste visible.

## 7. Décisions du propriétaire (du 23 au 30/12/2026)

| Question | Choix |
|---|---|
| Direction du monde | **Vivante de près, peinte au loin**. Précisé ensuite : le volume peint ne sert que depuis l'orbite |
| **Direction des animaux** | **« Grandes mèches »**, pour la beauté et pour les performances. La même pour tous les animaux. Référence : `Univers/grandes_meches.jpg` (section 4) |
| Yeux | **Pupilles rondes chez tous les animaux** : autrement, ils font peur |
| Marques peintes (« totem ») | **Refusées** après essai |
| Allure | **Réaliste et adulte, regard doux.** Pas de dessin animé, pas de peluche : ce n'est pas un jeu pour enfants |
| Couleurs des animaux | **Pigments naturels** : la teinte de la lignée choisit la famille de couleurs |
| Motifs | **Signature de lignée** : hérités, sans effet sur la survie |
| Animations des corps | **Validées** le 30/12/2026, sur des films du jeu, et allumées ([comment elles marchent](../PLANS_DU_CORPS.md#mouvement)) |
| Animaux étranges | **L'évolution s'en charge** : aucun modèle fait exprès pour être « wtf » |
| Animaux | **Une seule peau continue, tous les composants dedans** : aucune couture visible, aucune forme posée sur une autre, jamais un modèle unique (section 4) |
| Pièces d'animaux | **Pas de limite de nombre**, et la peau recouvre bien l'animal. D'où les raccords communs (section 4) |
| Variantes des animaux | **La refonte n'en retire aucune** : de zéro à huit paires de membres, pattes, bras, ailes ou nageoires, avec ou sans griffes, doigts et pouce (section 4) |
| Modèles 3D | **Faits dans Blender.** Unreal assemble les animaux selon leurs gènes et sème les arbres. Aucun export ni import à la main |
| Arbres | **Des arbres entiers**, plusieurs par essence. **Vraies feuilles**, avec nos propres niveaux de détail plutôt que la réduction automatique d'Unreal. **Nanite est essayé à côté** (section 8) |
| Nature | **Aussi riche que les animaux, dans chacun des huit biomes** : arbres, herbes, fleurs, pierres, fonds marins, plantes à manger (section 5) |
| Taille des arbres | **Plus grands** : environ une fois et demie par rapport aux animaux |
| Vent | **Direction et force issues des variables de l'environnement**, jamais un effet à part. Léger dans les feuilles (section 8) |
| Nuit | **Lumineuse** : fleurs, champignons, lucioles |
| Ordre | **Mesurer avec des formes provisoires, puis modeler** (section 9). Première étape après l'essai : arbres et mi-hauteur |
| Budget de triangles | **Fixé par la mesure**, avant de modeler (section 6) |
| C++ et outils d'Unreal | **Le C++ garde le cœur et la logique. Pour le reste, les outils fournis par Unreal**, plus faciles à maintenir (section 9) |

## 8. Les arbres : vraies feuilles et vent léger

![Volumes peints dès 50 m, ou feuilles jusqu'à l'orbite](Univers/feuilles_au_loin.jpg)

Dessiné hors d'Unreal, avec le vrai générateur et le vrai code de la matière. À droite, l'arbre garde ses feuilles partout, avec 6 % de triangles en moins dans cette vue et 17 % en moins à
mi-hauteur (36 m). Le gain vient du volume caché sous les feuilles : on peut l'alléger beaucoup, car on ne le voit plus.

### Des arbres entiers, faits dans Blender

Décision du 26/12/2026 : des arbres complets, et non des morceaux à assembler.

- **Dans Blender** (`Tools/Art/Blender/arbres/`, un fichier par essence ; `chene.blend`, provisoire, est le premier) : 4 à 6 arbres complets par essence, puis buissons, touffes, fleurs, pierres et coraux (listes de la section 5).
  On retouche l'arbre entier, tel qu'on le verra dans le jeu, et aucun script ne le réécrit.
- **Un arbre, c'est son bois, une feuille, et la place de chacune de ses feuilles.** Retoucher la feuille change tout l'arbre.
- **Dans Unreal** : à chaque emplacement, le jeu choisit un des arbres de l'essence, le tourne, et varie sa taille, sa largeur et sa teinte. Il sait déjà le faire (`Variants`, `WidthJitter`, `SizeFromGrowth` dans `DA_Flora`).
  Un arbre de plus : un modèle de plus, sans code.
- **Passage de l'un à l'autre** : [la même commande](PASSAGE.md#arbres) que pour les animaux.

### Quatre niveaux de détail, faits par la commande

On ne modèle que l'arbre complet. La commande en tire les autres niveaux : elle garde les premières feuilles, plus grandes, puis passe au volume peint.

| Niveau | Distance | Feuilles | Triangles : feuillus | Conifères | Vent |
|---|---|---|---|---|---|
| 0 | Moins de 20 m | Toutes | 4 500 à 5 500 | 1 900 à 2 200 | L'arbre se balance, chaque feuille bat |
| 1 | 20 à 50 m | 42 %, 1,45 fois plus grandes | 800 à 1 070 | 880 à 1 010 | L'arbre se balance, le battement s'éteint |
| 2 | 50 à 95 m | 17 %, 2,25 fois plus grandes | 440 à 640 | 460 à 510 | Aucun |
| 3 | Plus loin, donc depuis l'orbite | Volume peint, réduit de moitié | 160 à 240 | 230 à 420 | Aucun |

Les triangles sont ceux de l'essai, dont les arbres sont calculés par du code ; [le budget proposé](#mesure-v1) en sort. Les distances valent pour un arbre moyen de 2,4 m ; un grand arbre garde ses feuilles une fois et demie plus loin.
Ce sont des tailles à l'écran, dans les réglages : `LevelScreens` pour l'essai (0,33, 0,13 et 0,07), [`DA_BlenderModels`](PASSAGE.md#niveaux) pour les arbres de Blender. Depuis l'orbite, une feuille mesure 2 à 3 pixels.

### Les bonnes pratiques retenues

Source : [Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US), sauf mention contraire.

1. **Des feuilles pleines et opaques**, jamais d'image découpée par transparence.
2. **Des feuilles posées une fois.** Chaque niveau garde les premières, à la même place et de la même couleur, seulement plus grandes : le changement se voit peu. La documentation ne
   décrit pas de fondu entre niveaux pour ce composant ; le niveau se choisit arbre par arbre sur la carte graphique (`bUseGpuLodSelection`).
3. **Un volume caché léger** : 130 triangles, rentré de 2,5 unités sous les feuilles, sinon ses arêtes percent.
4. **Un mouvement calculé par la carte graphique** avec ce que portent déjà les sommets : souplesse dans l'alpha, décalage tiré du ton de la feuille, battement autour de son pied. Une seule
   lecture de texture : le vent de la case.
5. **Du vent seulement où on le voit.** Au-delà de 50 m, le balancement fait 1 à 3 pixels. Les niveaux 2 et 3 ont donc une matière sans déplacement, comme le conseille Epic :
   « Use Mesh LODs to switch to materials that do not use WPO/PDO ». La force baisse avant la limite pour éviter un saut.
6. **Des ombres figées.** Un sommet déplacé fait redessiner son ombre à chaque image. `ShadowCacheInvalidationBehavior = Rigid` l'évite : l'ombre ne suit pas le battement des feuilles.
7. **Pas d'ombre portée pour l'herbe, les plaques et les fleurs** : les ombres de contact suffisent.
8. **En réserve si les ombres pèsent un jour** : sortir la géométrie sans Nanite des pages grossières (`r.Shadow.Virtual.NonNanite.IncludeInCoarsePages 0`). Inutile avec le budget proposé : la file des ombres ne déborde plus.

<a id="vent"></a>

### Le vent vient de la simulation

La direction et la force du vent des feuilles sont celles de l'environnement (règle du propriétaire, 23/12/2026). **En service dans l'essai, éteint dans le jeu.**

- **Source.** `UEvoSimulation::GetWind(Cell)` : un vecteur par case, direction et vitesse en cases par seconde. C'est déjà lui qui porte les planés, les odeurs et les feux. Il dépend des bandes de vent,
  de la saison, des tourbillons, du relief et de l'outil « Vent » du joueur.
- **Chemin.** `FEvoPlantWind` (dans `UEvoVegetationComponent`) le suit et l'écrit dans `RT_PlantWind`, une petite texture d'un point par case, seulement quand il change. Chaque plante y lit sa case : son
  numéro est le quatrième nombre de ses données par instance. Rien n'est donc renvoyé arbre par arbre quand le vent tourne.
- **Matières.** Une seule fonction, `MF_PlantWind`, pour les feuilles (`M_Foliage`), l'herbe (`M_Grass`) et les autres plantes (`M_Vegetation`). Ces deux dernières gardent leur balancement d'aujourd'hui,
  sans lien avec le vent : l'essai prend leurs instances `MI_GrassWind` et `MI_VegetationWind`, où **PlantWind** est coché. Au lot V3, cocher la case dans les matières elles-mêmes et retirer les deux instances.
- **Allumer.** Remplir **Wind Map** dans un jeu de flore. Vide, comme dans `DA_Flora`, rien n'est calculé.
- **Ce qu'on voit.** Par temps calme, les feuilles bougent à peine. Quand le vent monte, elles battent plus et l'arbre penche sous le vent. Les rafales courent sur la forêt dans le sens du vent. Force pleine à
  0,45 case par seconde, comme les flèches de la carte du vent (`FullSpeed`). Déplacement borné à 8 unités (`WindReach`).
- **Rythme.** Direction et force glissent vers leur nouvelle valeur en une seconde réelle environ. Le battement reste en temps réel, même à ×100.
- **Un seul vent** pour les arbres, l'herbe, les plaques et les fleurs. La pluie et l'orage (`Rain`, `Storm`) pourront ensuite renforcer les rafales.
- **Lecture seule.** L'affichage ne change jamais la simulation (`Evolution.Interface.Monde`).
- **Vérifié le 31/12/2026**, à l'image, en forêt à 10 m de haut : entre le calme et un vent de 80 % de la pleine force, les 285 morceaux de feuillage comparés se déplacent tous dans le sens de la flèche, de 6 à 8 pixels ; de 2 à
  3 pixels par vent ordinaire (27 %) ; aucun d'un pixel sans vent. L'outil « Vent » mis à zéro calme la forêt en moins de trois secondes : l'image bouge alors quatre fois moins que par vent ordinaire. Les tests `Evolution.Environnement.VentDesPlantes` et
  `Evolution.Interface.Monde` tiennent la force, le sens, la douceur, la case lue et ce que reçoit la carte graphique.

### Nanite, mesuré à côté

D'après [Nanite Foliage](https://dev.epicgames.com/documentation/unreal-engine/nanite-foliage?lang=en-US) et
[Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US) :

| | Nanite | Nos niveaux |
|---|---|---|
| Ombres | Son point fort : les ombres virtuelles sont conçues pour lui, et bien plus chères sans lui | Il faut des niveaux légers et des ombres figées |
| Vent | Son point faible : d'après Epic, les sommets déplacés lui conviennent mal. Même remède que pour nous : vent coupé à 50 m, ombres figées | Une matière sans vent pour les niveaux lointains |
| Feuilles séparées | D'après Epic, des feuillages faits de triangles se simplifient mal au loin ; ses voxels y répondent, mais ils sont expérimentaux. Dans l'essai, sans voxels et avec *Preserve Area*, ses couronnes restent pleines | Moins de feuilles, plus grandes : la couronne reste pleine, un peu grossière entre 50 et 95 m |
| Travail | Un seul modèle par arbre, aucun changement de niveau à cacher | Quatre niveaux, faits par la commande |

Nos niveaux étaient le choix de départ, et Nanite devait les remplacer s'il était plus rapide à image égale dans les trois vues. Mêmes arbres, même vent, mêmes ombres figées des deux côtés : il ne l'est pas.

<a id="mesure-v1"></a>

### La mesure du 31/12/2026

> **Proposé, à valider par le propriétaire.**
>
> 1. **Garder nos quatre niveaux** : avec les mêmes arbres, Nanite n'est pas plus rapide. L'écart, de −0,05 à +0,11 ms dans les trois vues, ne dépasse pas le hasard.
> 2. **Budget d'un arbre : 5 500 triangles de près, puis 1 000, 600 et 200.** Le sapin des maquettes (5 610) y entre ; leur chêne (9 832) est à alléger, ou demande Nanite, qui porte 10 600 triangles à 6,1 ms au plus dans
>    toutes les vues.

![À gauche la flore du jeu, à droite l'essai : forêt de près et à mi-hauteur, prairie à mi-hauteur, orbite](Univers/essai_arbres.jpg)

Temps moyen par image, en millisecondes. Le repère est **6,94**. « Hasard » : le plus grand écart entre deux passages d'une même flore dans cette vue ; une différence plus petite ne veut rien dire.

| Vue | Flore du jeu | **Nos niveaux** | Nanite | Sans vent | Ombres mobiles | Hasard |
|---|---|---|---|---|---|---|
| Orbite | 5,61 | 5,61 | 5,70 | 5,52 | 5,60 | 0,25 |
| Forêt à mi-hauteur | 5,18 | 5,32 | 5,43 | 5,26 | 5,31 | 0,31 |
| Forêt de près | 4,83 | 5,15 | 5,10 | 5,06 | 5,15 | 0,28 |
| Prairie à mi-hauteur | 5,16 | 5,93 | 6,07 | 5,96 | 5,92 | 0,39 |
| Prairie de près | 4,43 | 4,52 | 4,52 | 4,49 | 4,56 | 0,38 |
| Forêt, la caméra avance | 4,95 | 5,62 | 5,78 | 5,76 | 5,81 | 0,86 |
| Prairie, la caméra avance | 4,56 | 4,85 | 4,96 | 4,87 | 4,87 | 0,29 |

- **Au loin, les vraies feuilles ne coûtent presque rien** : 0,15 ms au plus depuis l'orbite et à mi-hauteur. Il y a deux fois moins d'arbres, et leurs versions lointaines sont plus légères que les modèles actuels. De près, 0,3 ms ;
  0,7 quand la caméra avance en forêt.
- **La prairie dense coûte 0,8 ms à mi-hauteur**, le plus gros poste de l'essai, et presque rien de près, où le tapis d'herbe existait déjà.
- **Le vent coûte moins de 0,1 ms**, des ombres qui le suivent 0,2 au plus.
- 95 % des images de l'essai passent aussi sous le repère, dans toutes les vues.

**Le prix des triangles.** Mêmes arbres, avec plus de feuilles au premier niveau et des versions lointaines inchangées. Le nombre est celui d'un grand feuillu.

| Vue | Essai : 5 500 | 10 600 de près | 18 300 de près | Nanite, 5 500 | Nanite, 10 600 | Nanite, 18 300 |
|---|---|---|---|---|---|---|
| Orbite | 5,61 | 5,70 | 5,62 | 5,70 | 5,99 | 6,34 |
| Forêt à mi-hauteur | 5,32 | 5,29 | 5,22 | 5,43 | 5,73 | 6,01 |
| Forêt de près | 5,15 | 5,59 | 6,43 | 5,10 | 5,19 | 5,47 |
| Prairie à mi-hauteur | 5,93 | 5,95 | 6,05 | 6,07 | 6,08 | 6,24 |
| Prairie de près | 4,52 | 4,56 | 4,41 | 4,52 | 4,59 | 4,41 |
| Forêt, la caméra avance | 5,62 | 6,70 | 7,40 | 5,78 | 5,98 | 6,55 |
| Prairie, la caméra avance | 4,85 | 4,97 | 4,99 | 4,96 | 4,96 | 4,90 |

- **Avec nos niveaux, un arbre riche pèse de près, et de façon irrégulière** : à 10 600 triangles, la caméra avançant en forêt, un passage donne 6,0 ms et un autre 7,6. Passer à la version légère dès 15 m n'en rend qu'un tiers.
- **Avec Nanite, il pèse surtout au loin**, mais reste régulier : 10 600 triangles y coûtent 0,4 ms de plus que l'essai depuis l'orbite et à mi-hauteur, et 6,0 ms à chaque passage en forêt.
- **À l'œil, 5 500 et 10 600 triangles se ressemblent** : autant de feuilles visibles, seulement plus serrées.
- **À mi-hauteur, ce sont les versions lointaines qui comptent** : deux à trois fois plus lourdes, elles y coûtent 0,9 ms.

**Comment c'est mesuré.** `Evolution.Performances.Arbres`, dans le jeu ([commande](../TESTS.md#ligne)), ordinateur libre, 1600 × 900, RTX 5070 Ti, 2 000 animaux, quatre secondes par vue après trois de mise en place. Dans
chaque vue, toutes les flores se suivent, à l'aller puis au retour. Moyenne de quatre passages, de deux pour les 18 300 triangles.

- **C'est le pire des cas** : avant chaque vue, le test fait pousser l'herbe partout au plus haut et une forêt pleine autour du plus grand bois. Dans une partie ordinaire, les 2 000 animaux ont presque tout brouté : l'herbe y reste en moyenne
  entre 5 et 17 % de son maximum, et la prairie des images ne se voit que par endroits.
- **Densité de fleurs** : jusqu'à 13 par mètre carré au plus vert, contre 10 au premier plan de l'image de la plaine (comptées dans `scene_close.py`).
- **Limites** : ces temps comprennent ceux de l'éditeur, comme les autres mesures faites par les tests. Ni le paquet livré ni une carte graphique plus modeste n'ont été mesurés.

**Regarder l'essai** : `evo.FloraSet Leafy` dans une partie, `evo.FloraSet` seul pour revenir. Même planète que la mesure : `evo.PlantGrowthScale 8`, `evo.NewGame 8919 free`, `evo.Skip 5`, puis une forêt, `evo.Podium 10 0.1 forest`.
[De quoi il est fait](FLORE.md#essai).

### Ce qui reste pour les vrais arbres (lots V2 et V3)

- **Avant de modeler**, mettre dans [`DA_BlenderModels`](PASSAGE.md#niveaux) (*Tree Levels*) les seuils de l'essai : 0,33, 0,13 et 0,07. Ceux d'aujourd'hui gardent chaque niveau 1,4 fois trop loin. Régler aussi les parts de
  feuilles et de bois pour tenir le budget : le chêne provisoire compte 7 082, 1 600, 702 et 314 triangles.
- **Le vent coupé au loin** : la commande donne une seule matière à un arbre ; ses deux derniers niveaux devront prendre `MI_FoliageStill`, comme dans l'essai (`Dress`, dans `EvoBlenderModels.cpp`).
- **Si le propriétaire préfère Nanite**, un arbre n'a plus qu'une version : cocher Nanite et *Preserve Area* sur le modèle, comme les `_Nanite` de l'essai.
- **Les textures de Blender avec le vent** : [prévu, pas écrit](PASSAGE.md#arbre-texture).
- **L'allure** : entre 50 et 95 m, les feuilles agrandies rendent la couronne un peu grossière ; et les feuilles tirent plus vers le jaune que la flore du jeu (`LeafBright` et `LeafWarm` dans `M_Foliage`).
- Les arbres de Blender remplacent alors ces formes provisoires. La matière, le vent, les réglages et la mesure restent ; le calcul des formes disparaît. Les 84 modèles actuels du jeu viennent du même générateur : à garder.

## 9. Reprendre ce travail

Une session par lot, dans l'ordre de chaque série. Les séries V et A touchent des fichiers différents : deux sessions peuvent avancer en même temps. La série M vient après V.

**On mesure avant de modeler** : V1 avant V2, A1 avant A2. Une session sans Unreal prépare le lot de mesure et laisse une seule commande à lancer sur le PC ; elle ne passe pas aux modèles finis.

| Fait | Lot | Contenu | Unreal nécessaire |
|---|---|---|---|
| [x] | P1 | Les animations des corps : regardées en mouvement dans le jeu, corrigées, mesurées, et validées par le propriétaire le 30/12/2026 ([comment elles marchent, ce qui les contrôle](../PLANS_DU_CORPS.md#mouvement)) | Oui |
| [x] | B1 | Le passage de Blender à Unreal en une seule commande, fait le 30/12/2026 avec les 35 pièces provisoires, leurs mèches repliées sur leur racine, et un chêne : retouche, relance sans changement et refus vérifiés, un animal au repos identique des deux côtés. Étendu le même jour à [n'importe quel décor](PASSAGE.md#decors), avec ses matières et ses images : les 48 modèles des maquettes y passent sans aucun réglage ([le guide](PASSAGE.md)) | Oui |
| [x] | V1 | **Mesurer les arbres et la prairie** avec des formes provisoires, fait le 31/12/2026 : quatre niveaux de détail, vent de la simulation, ombres figées, Nanite à côté, et une prairie aussi dense que l'image de la plaine là où l'herbe est haute. [Mesures, choix et budget proposés](#mesure-v1) : **le propriétaire les valide avant V2**. Éteint dans le jeu ; `evo.FloraSet Leafy` le montre | Oui |
| [ ] | V2 | **Modeler les arbres dans Blender**, dans ce budget. D'abord un seul arbre fini, montré au propriétaire. Puis 4 à 6 par essence : chêne, cerisier, sapin, sapin élancé, bouleau, saule, palmier, arbre parasol, arbre mort (planche `arbres.jpg`) | Non |
| [ ] | V3 | **Les semer dans le jeu** à la place des formes provisoires : tailles, teintes, vent. Captures au propriétaire, puis flore du jeu ([vérifier](FLORE.md#7-vérifier)) | Oui |
| [ ] | V4 | **Les petites plantes, les pierres et les fonds marins**, modelés dans Blender (`Tools/Art/Blender/decors/`, un fichier par famille : [aucun outil à écrire](PASSAGE.md#decors)) puis semés : le reste des planches `arbres.jpg` et `petites_plantes.jpg`, 2 ou 3 formes chacun, dans le budget de V1. Chaque ligne du tableau « Aucune plante du jeu ne disparaît » est cochée | Oui |
| [ ] | V5 | **Les plantes à manger et celles que le joueur plante** : modèles plein et mangé (planche `a_manger.jpg`), branchés sur le stock de la case. À vérifier : une case qu'on vide se voit, puis repousse (le stock d'une case : `evo.Cell`) | Oui |
| [ ] | A1 | **Mesurer les animaux** avec les pièces provisoires. D'abord : la couleur par animal arrive-t-elle à la matière ? Puis 2 000 animaux, les trois vues, 25 puis 100 puis 200 pièces différentes ; une foule ordinaire, puis une foule à huit paires ; **peau seule, puis avec ses mèches, repliées sur leur racine ou portées entières** ; places vides bouchées ou fermées d'avance ; pièces côte à côte contre peau soudée ; os, niveaux de détail, ombres. Vérifier de près qu'aucune ligne n'apparaît aux raccords, ni ombre fausse sur une peau très étirée. **Fixer le budget d'une pièce et le nombre de mèches**. Les pièces sont prêtes ([ce qu'il faut savoir](#pour-a1)) | Oui |
| [ ] | A2 | **Dans Blender** : le gabarit, avec ses huit places de membre par côté, des places sur la tête pour les sens, et ses raccords verrouillés à chaque niveau. Puis une seule tête finie, avec ses mèches, comme la planche de référence de la section 4 : partir de `HEADS` (`evo_look.py`), la poser sur le raccord de la nuque, la montrer au propriétaire avant de continuer | Non |
| [ ] | A3 | **Modeler les pièces dans Blender**, une famille par session et par fichier, sans limite de nombre, chacune avec ses mèches. Pattes et griffes d'abord, les plus courantes. Contrôle des raccords, assemblage d'au moins six animaux différents, images à l'appui | Non |
| [ ] | A4 | **Dans Unreal** : les gènes choisissent les pièces, de zéro à huit paires, et **chaque ligne du tableau des variantes (section 4) se voit** ; `MaxStubs` porté à 8 ; gestes, proportions, membres qui poussent ; éteint par défaut ; le test `Evolution.Creatures.Peau` pousse chaque gène à ses deux extrêmes, puisque l'étrange vient de là | Oui |
| [ ] | A5 | Pigments, motif de lignée découpé mèche par mèche, longueur des mèches selon `Fur`, plumes et écailles ; corne, voile, œil à pupille ronde ; pelage hérissé au froid | Oui |
| [ ] | A6 | Foule, niveaux de détail, ombres et coût ; puis la peau par défaut et le retrait des anciennes pièces ; les portraits de l'interface prennent la même peau | Oui |
| [ ] | M1 | Sol de chaque biome : textures, sentiers, tapis de mi-hauteur | Oui |
| [ ] | M2 | Lumière, ciel, eau | Oui |
| [ ] | M3 | **Les huit biomes un par un** : mélange des plantes, couleurs du sol, pierres, eau, air, jusqu'à ressembler à l'image du biome (section 5). Envoyer au propriétaire la capture du jeu et l'image côte à côte. Puis saisons, météo et nuit | Oui |

**Si une mesure dépasse 6,94 ms par image**, gagner d'abord sur les niveaux de détail, le nombre de mèches au loin, les os au loin et les ombres. Jamais sur le nombre de pièces ni sur les vraies feuilles sans l'accord du propriétaire.

<a id="pour-a1"></a>

**Pour mesurer les animaux (A1).** `.\Tools\Models.ps1` fabrique les 62 modèles de pièces dans `Content/Meshes/Animals`, avec leurs quatre niveaux ([réglages](PASSAGE.md#niveaux)).

- Un quadrupède en porte 23, dont douze bouchons, soit 82 272 triangles et 4 256 mèches de près. `worn` (`passage/animal.py`) donne ses pièces, et la place, le sens et l'échelle de chaque os : le modèle à suivre pour `EvoSkinPose`.
- **Donner au composant ses propres limites** : celles d'une pièce sont fausses sur un animal, et Unreal cesse de la dessiner ([pourquoi](PASSAGE.md#unreal)).
- **Le tronc est ce qui pèse au loin.** Ses seize flancs l'empêchent de s'alléger : 1 882 triangles au dernier niveau, un tiers de l'animal. Essayer les places fermées d'avance.
- La matière dessine les deux faces partout : il le faut pour les mèches, qui sont ouvertes, pas pour la peau. Mesurer ce que coûte la seconde.
- Peau nue très étirée : si l'ombre est fausse, essayer [deux directions couchées dans la peau](PASSAGE.md#sommets), comme pour les mèches.

**Au début.** Lire `CLAUDE.md`, cette section, puis seulement la section du lot : 4 pour A, 8 pour V, 5 pour M, et [le guide du passage](PASSAGE.md) pour tout modèle.

**Pendant.**

- Les modèles se font dans Blender, jamais par du code d'Unreal ; seules les formes provisoires des mesures font exception. Le fichier `.blend` est la source : aucun script ne réécrit un modèle qui existe.
- **Le C++ garde le cœur et la logique** : simulation, gènes, règles, choix des pièces d'après les gènes. **Pour le reste, prendre les outils fournis par Unreal** plutôt que d'écrire les nôtres : import, matières, dessin des
  foules, os, vent, passage d'un niveau de détail à l'autre (avec nos propres modèles), réglages dans des assets. Si l'un d'eux ne suffit pas, dire pourquoi en une phrase.
- Travailler et pousser sur `claude/refonte-3d`. Lire les autres branches si besoin, ne pas les modifier ni les fusionner sans accord.
- Tout reste éteint par défaut tant que le propriétaire n'a pas vu le résultat et choisi. Lui envoyer des images.
- **Regarder le résultat dans le jeu avant de conclure**, en mouvement et aux proportions du jeu ([filmer](../COMMANDES.md#filmer)). Au lot P1, tous les contrôles passaient alors que les animaux sautaient à l'image : ils menaient un
  corps à allure constante, sur un sol plat, devant un grand arbre. Un défaut vu à l'image reçoit son contrôle.
- Comparer chaque pièce aux planches de la section 4 avant de la montrer : mêmes mèches, même regard, pupilles rondes.
- Si Blender manque sur la machine, l'installer.
- Sans Unreal : vérifier ce qui peut l'être (formes, calculs, code de la matière), dire ce qui ne l'est pas, et laisser une seule commande à lancer sur le PC.
- Ne pas revenir sur la section 7. Un obstacle qui l'oblige se signale au propriétaire avant de coder autre chose.

**À la fin.** Cocher le lot s'il est compilé et vérifié, sinon noter « en cours : … » ici et dans la [feuille de route](../../ROADMAP.md#univers). Écrire dans ce guide ce qui sert à la suite, et dans le commit
ce qui a été vérifié et ce qui ne l'est pas. Commiter et pousser.

### Ce qui a déjà été essayé

- Avant « grandes mèches », dix directions ont été dessinées sur le même animal et dans le même décor. Refusés en chemin : l'animal jouet aux yeux géants, les animaux étranges faits exprès, les marques peintes, les
  pupilles fendues.
- Les premières planches de la nature montraient trente modèles et une seule image par biome, vue de haut ; elles oubliaient presque tous les aliments.
- Un premier essai de peau sur des os a été écrit dans Unreal, puis retiré le 23/12/2026 : la peau relève des modèles de cette refonte. Il se retrouve dans le commit `07083bc` (branche `claude/charming-newton-tbynam`).
- L'essai de pièces a donné trois erreurs à ne pas refaire : lire le nombre de pattes dans l'ancien module `Legs` (4) au lieu du graphe du corps (8) ; planter le pelage après coup, d'après la direction que donnent les os (il
  passe sous la peau étirée) ; se fier au seul contrôle des bords ouverts (un cratère n'en est pas un).
- **La taille d'un arbre à l'écran est, pour Unreal, celle de la diagonale de sa boîte**, pas de sa hauteur : 3,5 m pour un arbre de 2,4 m, soit 0,33 de l'écran à 20 m, 0,13 à 50 m et 0,05 depuis l'orbite. Calculés sur la
  hauteur, les premiers seuils gardaient chaque niveau 1,4 fois trop loin, et le volume peint ne servait presque jamais.
