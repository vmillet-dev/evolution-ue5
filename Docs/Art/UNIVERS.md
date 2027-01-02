# Refonte de l'univers 3D

**Statut au 1/1/2027 : direction artistique et plan choisis par le propriétaire (section 7), lots à faire en section 9.** Le jeu a déjà les animations des corps, [les vrais arbres, avec leur vent](#semer), [les petites plantes, les pierres et les fonds marins](#aucune-plante-du-jeu-ne-disparaît), et [ce qui se mange et ce que le joueur plante](#ce-que-les-animaux-mangent), tous validés.
Un essai se montre à la demande, les animaux en une seule peau. Tout est mesuré ([arbres](#mesure-v3), [petites plantes](#mesure-v4), [aliments](#mesure-v5), [animaux](#mesure-a1)), et le propriétaire a choisi : Nanite
allège les modèles, avec 10 000 triangles au plus par arbre et 40 000 par pièce d'animal. Ils passent de Blender à Unreal [en une seule commande](PASSAGE.md), tous de la même façon.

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
| Le sol n'a pas de matière | Aucune texture : un bruit calculé dans `M_Terrain` |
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

**État : la direction est choisie et dessinée sur seize espèces. 35 pièces provisoires, couvertes de leurs mèches, habillent déjà les animaux du jeu en une seule peau, avec tous leurs gestes : c'est un essai, éteint par défaut
(`evo.WholeSkin 1` le montre). 2 000 animaux ainsi habillés tiennent 144 images par seconde en moyenne ([mesure](#mesure-a1)).** Dans le jeu, les animaux sont encore des perles et des pièces posées.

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
| Yeux, oreilles, museaux, antennes | 8 emplacements sur la tête ; le travail sur les [sens](../MONDE.md#perception) doit en faire varier le nombre et la place | [Huit places sur la tête](#places-de-la-tete), de chaque côté et au milieu. Une paire d'oreilles est à la première ; les autres attendent leurs pièces et leurs gènes |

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
- **Ces places ne coûtent rien aux animaux ordinaires.** Un quadrupède en a douze de vides : 23 morceaux à dessiner avec ses bouchons, 11 sans. La commande ferme d'avance celles du quadrupède, sans rien modeler de plus
  ([d'autres dispositions](PASSAGE.md#pieces) s'ajoutent à une liste) : 0,5 ms de moins par image. Les autres corps gardent le tronc ouvert et ses bouchons.
- **Rien à souder.** Les deux bords d'un raccord suivent les mêmes os avec les mêmes poids : ils arrivent au même point dans toutes les postures. Unreal dessine les pièces côte à côte, et on ne voit qu'une peau.
- **Chaque bord continue un peu sous la pièce voisine**, de 6 cm sur le corps de repos, à la couleur de la peau. Nanite allège chaque pièce de son côté : sans ce débord, une ligne s'ouvrirait entre deux.
- **Chaque pièce porte ses mèches**, modelées avec elle. Celles d'un bord recouvrent la pièce voisine : le raccord disparaît sous le pelage.
- **Couleur et motif se calculent d'après la place sur le corps, jamais d'après la pièce** : ils traversent les raccords sans coupure.
- **Un membre qui pousse naît tout petit sur le flanc**, à l'intérieur de son raccord, puis ses os le font grandir.
- **La chair a un raccord, la corne est plantée.** Cornes, griffes, sabots, plaques et carapace sortent d'un bourrelet de peau. Dans l'essai, nageoires et ailes sont encore plantées : leur donner un raccord.

<a id="places-de-la-tete"></a>

### Les places de la tête

![Le gabarit : les places des membres sur le tronc, celles des sens sur la tête](Univers/gabarit.jpg)

Oreille, antenne, œil de plus : ce qui perçoit pousse sur la tête, et les gènes en permettent huit, n'importe où. Le tronc a ses places au même endroit pour tous. Une tête ne le peut pas, puisque sa forme est libre : **chaque tête dit
où sont les siennes.**

- **Une place est un os posé sur la peau**, du côté gauche, l'axe vers le dehors, aussi long qu'elle est large : `sense_1_0` à `sense_1_7`. On fait glisser l'os, la place suit. La droite est son miroir, et la commande en tire une autre
  au milieu, pour un organe seul.
- **La tête se modèle fermée.** Là où une pièce vient se poser, la commande ouvre la peau et la coud à un cinquième raccord : un anneau de 18 sommets, le même pour toutes les têtes. Une place vide n'a donc rien à boucher.
- **La même oreille va à toutes les places de toutes les têtes**, à la taille de la place.
- **Unreal reçoit ces places comme des points d'attache** (*sockets*) : le jeu les lit sur le modèle, sans liste à tenir.
- **Une combinaison de places ouvertes est un modèle de plus**, [fait d'avance](PASSAGE.md#places) : une paire d'oreilles pour l'instant. Sur une tête qui n'a pas la sienne, l'oreille est plantée dans la peau fermée.
- **La mâchoire et les quatre paupières ont leurs os.** Le jeu les tient immobiles : leurs gestes viendront au lot A4.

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
10. **Aucun bord ouvert ne veut pas dire aucun trou** : un membre naissant avait creusé un cratère que ce contrôle ne voyait pas. Mesurer aussi la peau qui se voit à l'envers, et regarder l'image. Cette mesure a trouvé au lot A2 trois
    défauts cachés sous les mèches : des cuisses retournées comme un gant à la nage, un grand disque derrière un corps sans pattes ni queue, des doigts à l'envers en vol plané.
11. **Une racine immobile, tous les os accrochés dessous.** Un animal garde sa place dans le dessin de la foule d'une image à l'autre ; une place rendue reste cachée une image avant de resservir.
12. **Un doigt ne suit que sa main**, même à hauteur de la cheville, tout près de la jambe. Mêlé aux deux, il se retourne dès que le poignet plie.

- **À surveiller** : un pli doux derrière la tête quand le cou est très court ; une aisselle un peu creuse quand un bras se lève haut ; entre deux paires très serrées, les cuisses se touchent au lieu de se fondre l'une dans l'autre.
- **La lumière sur une peau très étirée** : la direction de la surface donnée par les os s'écarte de la vraie quand ils étirent beaucoup une pièce. D'après
  [le support d'Epic](https://forums.unrealengine.com/t/pose-asset-does-not-seem-to-affect-world-normals/2659398), Unreal ne la recalcule pas par défaut, et la recalculer pièce par pièce ferait une ligne aux raccords. Regardé de
  près au lot A1, sans aucune mèche, sur un corps bas, un long cou et huit paires : la peau reste lisse et bien éclairée. Rien à corriger.
- **Pas essayés** : les gestes de la mâchoire et des paupières dans le jeu, la membrane de plané sur les pièces.

### Les mèches dans Unreal

En service dans l'essai, sur 2 000 animaux et dans tous leurs gestes. Les données exactes sont dans le [guide du passage](PASSAGE.md#sommets).

| Point | Façon de faire | Pourquoi |
|---|---|---|
| Forme | De petits solides opaques, modelés avec leur pièce : 10 à 14 triangles par mèche dans l'essai. Pièce et mèches : un seul modèle, une seule matière | Rien de transparent, et les mèches se dessinent en même temps que la peau |
| Mouvement | **Une mèche entière suit les os de la peau à sa racine.** Elle est redessinée d'avance, à l'envers de ce que lui feront les os d'un quadrupède ordinaire : ils lui rendent la forme modelée | Le tronc du mannequin, avec ses huit places, est long : un quadrupède ordinaire le serre deux à cinq fois plus en longueur qu'en épaisseur, et amincit sa queue de moitié. Sans cette avance, la moitié des mèches se déformeraient 1,3 à 2,0 fois |
| Couleur | **Une mèche, une couleur** : lue à la place de sa racine sur le corps | Le motif se découpe mèche par mèche, net de près, sans bavure |
| Corps court ou long | La commande fait trois versions de chaque tronc : toutes les mèches, une sur deux, une sur quatre. Le jeu prend celle qui va avec la longueur du corps | Sinon, un corps court porte quatre fois trop de mèches |
| Distance | **Nanite les allège**, en gardant la surface qu'elles couvrent (*Preserve Area*) | À la mesure, il bat nos niveaux de détail de 1 à 2 ms, sans rien à régler |

- **Au réglage de la planche de référence, un quadrupède porte environ 4 500 mèches.** Pour toute la foule, elles coûtent moins de 1 ms à mi-hauteur et rien de mesurable ailleurs : il n'y a pas à en retirer.
- **Dans Blender, une mèche reste une forme ordinaire** : on la voit, on la tire, on la retouche. C'est la commande qui la redessine au moment du passage.
- **Leur forme est juste sur un quadrupède, approchée ailleurs.** Sur un très long cou, elles s'étirent jusqu'à trois fois : prévoir au lot A4 une version « long cou » des têtes, comme les trois versions du tronc.
- **Le gène `Fur` et le pelage hérissé restent à faire (lot A5).** Une mèche repliée sur sa racine, que la matière dépliait, aurait permis de changer sa longueur en continu : essayée, puis écartée, car elle n'a plus de surface et Nanite
  la jette. Proposition : la commande fait trois longueurs de chaque pièce (ras, moyen, long) depuis un seul modèle ; 200 pièces différentes au lieu de 25 ne coûtent que 0,1 à 0,4 ms. Pour hérisser ou faire bouger au vent, pousser
  la pointe dans la matière (la place le long de la mèche y arrive) et mesurer ce déplacement.
- **À essayer ensuite** : deux formes par mèche, écaille et poil, choisies par le gène `Fur`. On verrait une lignée passer des écailles à la fourrure.

### Tous les composants

| Composant | Ce qui le pilote dans le jeu | Dans la peau | Essayé sur les pièces |
|---|---|---|---|
| Tronc, poitrail, ventre, bosse | `Size`, `BodyLength`, `ColdTolerance`, `LungCapacity`, `DroughtTolerance` | Chair, os de la colonne | Oui |
| Cou, queue, toupet | `NeckLength`, `TailLength`, module `Tail` | Chair, os de la colonne ; toupet en mèches | Oui |
| Tête : crâne, museau, mâchoire, joues, arcades, lèvres, narines | `Browsing`, `Insectivory`, `Lichenivory`, `Succulence`, régime | Chair ; os du crâne, du museau et de la mâchoire : la bouche s'ouvre | Oui, sans geste |
| Bec, crocs, truffe | `Granivory`, régime | Corne, peau mouillée | Oui, plantés |
| Yeux, paupières | `Vision` (taille), emplacements de sens du graphe | Œil dans son orbite, **pupille ronde** ; paupières à os, qui clignent | Oui, sans geste |
| Oreilles | `HeatTolerance`, emplacements de sens | Chair, creux en voile, deux os | Oui, avec leur raccord |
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
| Cou et tête | 7 pour le cou ; crâne, museau, mâchoire, yeux, quatre paupières ; un par place ouverte, et deux le long de ce qui s'y dresse : oreille, antenne, barbillon | Repère de la tête, places de la tête, gènes de la tête |
| Membre | Cuisse, jambe, canon, et les os du tronc autour de sa place | Articulations de la pose (`joints`), graphe du corps |
| Main ou pied | Paume, deux par doigt, une griffe par doigt, une palme entre deux doigts | Bout du membre, `Digits`, `Claw`, `Webbing` |
| Aile, nageoires, membrane de plané | Un par rayon | `Vane`, `Fins`, `Membrane` |
| Carapace, plaques | Quatre chacune, sur le dos | `Shell`, `Defense` |

- **Chaque pièce n'emporte que ses os.** Le nombre total d'os d'un animal n'est donc plus une limite, même à huit paires. D'après [Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-rendering-paths-in-unreal-engine),
  le chemin ordinaire accepte 256 os par section et huit os par sommet.
- **Un os présent dans deux pièces y reçoit la même valeur** : c'est ce qui tient les raccords fermés. Un membre posé à une autre place suit les os de cette place.
- **Une mèche n'a pas d'os à elle** : elle prend ceux de sa racine.
- Tous les os sont accrochés à une racine immobile : l'échelle de l'un n'en touche aucun autre.
- Au loin, doigts, griffes et palmes suivent la paume.

### De Blender à l'écran

| Étape | Où | Rôle |
|---|---|---|
| Gabarit | `Tools/Art/Blender/animaux/gabarit.blend`, refait au lot A2 | Le mannequin, ses os et ses cinq raccords verrouillés. On n'y touche plus une fois la première tête validée. Un os peut s'y ajouter plus tard sans refaire une pièce : chacune n'emporte que les siens |
| Pièces | `Tools/Art/Blender/animaux/`, un fichier par famille : `tetes.blend`, `troncs.blend`… Provisoires jusqu'au lot A3 | Autant de pièces qu'on veut, chacune avec ses mèches. Aucun script ne réécrit une pièce, car le propriétaire a pu la retoucher |
| Contrôle et passage | [Une seule commande](PASSAGE.md), en service | Refuse une pièce qui ouvrirait la peau et dit pourquoi, prépare ses mèches et ses bords, ferme d'avance des places vides, fait le côté droit, puis met les modèles à jour dans Unreal |
| Choix des pièces | `DA_CreatureParts`, à créer | Quelle pièce pour quel gène, quel niveau, quel régime. Ajouter une tête : une pièce dans Blender et une ligne ici, sans code |
| Os, à chaque image | `EvoSkinPose`, sans rendu, en service dans l'essai | Transpose `bones` (`evo_skin.py`), `joints` (`evo_look.py`) et `sit` (`evo_pieces.py`) : traduit la pose d'`EvoSkeleton::Build` et le phénotype en os. Tous les gestes restent : marche, nage, vol, broutage, prise, lutte. Vérifiable sans affichage |
| Dessin | `FEvoSkinCrowd`, en service dans l'essai | Toute la foule : un composant d'Unreal par modèle, et ce que porte chaque animal. Tronc, tête, pattes et pieds y suivent encore l'espèce, au hasard : les gènes les choisiront au lot A4 |
| Matière | `M_CreatureHide`, provisoire : couleurs simples, deux faces partout. À finir au lot A5 | Chair, mèche, corne, œil, voile, lus dans les coordonnées de texture. Motif d'après la place sur le mannequin : U de la queue au nez, V autour du corps, bord sous le ventre |
| Comparaison | Variable `evo.WholeSkin`, éteinte par défaut | Les anciennes pièces ou la peau dans la même partie. L'essai n'a encore ni cornes, ni carapace, ni nageoires, ni nourriture portée, et un animal qui meurt s'efface en anciennes pièces |

**Pourquoi côte à côte et non soudées ?** Confirmé par la mesure du lot A1 : souder un quadrupède en un seul modèle fait gagner 0,6 ms au mieux.

| Façon | Ce qui se passe quand on ajoute des pièces |
|---|---|
| **Côte à côte** (retenue) | Un modèle de plus, partagé par tous les animaux qui le portent. Rien à préparer à la naissance. En échange, une vingtaine de morceaux de chair à dessiner par animal, 35 à huit paires ; aujourd'hui, la colonne seule en demande déjà une trentaine de près |
| Soudées en une peau par combinaison : [Mutable](https://dev.epicgames.com/documentation/unreal-engine/mutable-skeletal-mesh-generation-in-unreal-engine) ou [*Skeletal Mesh Merge*](https://dev.epicgames.com/documentation/en-us/unreal-engine/working-with-modular-characters-in-unreal-engine) | Avec beaucoup de pièces, presque chaque animal devient une combinaison à lui seul : autant de modèles que d'animaux, et plus rien n'est partagé. À garder en secours pour les quelques animaux les plus proches |
| Une peau unique, pièces repliées | Chaque pièce alourdit tous les animaux |

Epic suit le même principe pour ses foules d'humains : [une collection de pièces](https://dev.epicgames.com/documentation/metahuman/metahuman-collections-in-unreal-engine), partagées et assemblées en jeu. Cet outil est expérimental et pensé pour les
MetaHumans, et sa page ne dit pas si les pièces y sont soudées : on en reprend l'idée, pas l'outil.

- **Dessiner la foule.** [`UInstancedSkinnedMeshComponent`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UInstancedSkinnedMeshComponent?lang=en-US) dessine beaucoup de corps à os d'un coup. Le jeu
  lui donne ses propres os avec [`UAnimRuntimeTransformProviderData`](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UAnimRuntimeTransformProviderDat-) : `AllocateTrack` pour un animal,
  `UpdateTrack` à chaque image, puis `MarkTransformProviderDirty` ; la pose précédente s'y donne aussi. Couleur et motif passent par les données par instance.
- **Ce que la documentation ne dit pas, appris au lot A1 :**
  - **La couleur de chaque animal arrive à la matière** si *Used with Instanced Skinned Mesh* y est coché, et si le composant annonce ses nombres (`SetNumCustomDataFloats`).
  - **Nanite jette les couleurs de sommets d'un modèle à os.** Tout ce que lit la matière passe par les coordonnées de texture.
  - **Nanite prend les limites d'une pièce sur sa forme au repos**, et ignore celles qu'on lui donne : une tête disparaissait quand sa place de repos, onze mètres plus loin, sortait de l'image. `EvoMannequin::SetLimits` lui donne celles
    de l'animal entier par la seule voie qui marche, l'extension des limites, au moment de s'en servir : enregistrée dans l'asset, Unreal la borne.
  - Au loin, Unreal remet les os au repos : `SetAnimationMinScreenSize(-1)` l'évite.
  - La place d'un animal dans la foule, qui décide de ce qui se voit, ne bouge que par bonds. Ses os font le reste du chemin.
- **Ne jamais laisser Unreal recalculer les normales et les tangentes** : chaque pièce les calculerait sans connaître sa voisine, et une ligne apparaîtrait au raccord. Les réglages d'import les gardent.
- **Ce que la pose donne.** `FEvoSkeletonPose` contient la colonne (`SpineFirst`, `SpineNum` : place, épaisseur et hauteur de chaque section), la racine, l'articulation et le bout de chaque membre (`Marks`), et le
  repère de la tête. Il manque les doigts et le jarret. Les animations posent le corps en couches (`EvoSkeletonLayers.h`) : la peau lit la pose finie, donc les ressorts, les pas et les gestes la suivent sans rien de plus.
- **Une peau continue existe déjà, pour les portraits de l'interface** : `EvoStillBody` fond les volumes d'un corps immobile. Elle reste en place en attendant, mais ne sert pas de base : les modèles viennent de Blender.
- **La même peau partout.** Une fois la nouvelle peau choisie, les portraits la prennent aussi (`MakeStill`). Sinon l'animal de la fiche ne ressemblerait plus à celui du monde.

<a id="mesure-a1"></a>

### La mesure du 31/12/2026

![Le même troupeau : les animaux du jeu à gauche, l'essai à droite](Univers/essai_animaux.jpg)

> **Décidé par le propriétaire le 31/12/2026 : Nanite, des pièces côte à côte, toutes leurs mèches, et [40 000 triangles au plus par pièce](#6-budget-et-ordre).** Les places vides du quadrupède sont fermées d'avance.

Temps moyen par image, en millisecondes, avec les arbres de l'essai. Le repère est **6,94**.

| Vue | Aucun animal | Animaux du jeu | **Une seule peau** | Reste sous le repère |
|---|---|---|---|---|
| Planète | 4,7 (4,4 à 4,9) | 5,9 (5,7 à 6,0) | **6,5** (6,5 à 6,7) | 0,4 |
| Troupeau à mi-hauteur | 5,0 (4,6 à 5,4) | 5,7 (5,6 à 5,7) | **6,3** (6,3 à 6,3) | 0,6 |
| Troupeau de près | 4,5 (4,2 à 4,8) | 5,0 (4,6 à 5,4) | **4,8** (4,7 à 5,0) | 2,1 |

Moyenne de quatre passages, en deux séries avec fenêtre et sans autre programme lourd. Entre parenthèses, le plus court et le plus long : c'est la part du hasard, jusqu'à 0,8 ms.

**Remesuré le 1/1/2027**, avec la flore et le monde d'aujourd'hui, quatre passages sans fenêtre : une seule peau coûte **7,4** depuis l'orbite, **6,9** à mi-hauteur et **5,7** de près ; les animaux du jeu 6,2, 6,3 et 5,6 ; aucun animal 4,6, 5,4 et 4,7.
**Depuis l'orbite, le repère n'est plus tenu** : à reprendre avant d'allumer la peau dans le jeu (lot A6). La cause n'est pas cherchée ; les plantes du lot V4 coûtent autant que [les anciennes](#mesure-v4).

**Un défaut reste à corriger (lot A6) : vu de l'orbite, une petite saccade une à trois fois par seconde.** Une image sur cent y dépasse 20 ms, contre 8 pour les animaux du jeu ; la moyenne ne le montre pas. Cause trouvée : les os de toute
la foule partent vers la carte graphique en un seul envoi par image, et la réserve d'Unreal, faite de blocs de 32 Mo, se vide et se recrée sans cesse. Avec des blocs de 128 Mo (`d3d12.UploadHeap.BigBlock.PoolSize=134217728`, essayé au
lancement, sur cinq secondes de trace) : aucune image longue sur 795, contre 6 et 14 dans deux traces sans ce réglage.

**Ce qui a été essayé**, dans d'autres séries, sans fenêtre, avec un code d'essai retiré depuis. Moyenne de l'aller et du retour, de huit passages pour la version retenue. D'un passage à l'autre, le même cas varie de 0,5 ms, et une fois de 1,5 : un écart plus petit ne veut rien dire.

| Essai | Planète | Mi-hauteur | Près | Ce qu'on en retient |
|---|---|---|---|---|
| **Version retenue** | **6,1** | **6,5** | **4,7** | |
| Nos quatre niveaux de détail, mèches repliées | 8,2 | 8,8 | 6,6 | **Dépasse le repère.** Écarté : 1 à 2 ms de plus que Nanite à pièces égales |
| Places vides bouchées, sans rien fermer d'avance | 7,1 | 6,6 | 5,2 | Fermer d'avance celles du quadrupède |
| Quadrupède soudé en un seul modèle | 5,8 | 5,9 | 4,7 | Trop peu pour un modèle par combinaison de pièces |
| Peau seule, sans aucune mèche | 5,9 | 5,7 | 5,3 | Les mèches coûtent peu : on les garde toutes |
| Moitié moins de triangles et de mèches | 6,1 | 6,0 | 5,1 | Alléger ne rapporte presque rien |
| Quatre fois plus de triangles | 6,2 | 6,3 | 5,2 | Il reste de la place pour de belles pièces |
| 25, puis 100, puis 200 pièces différentes | 5,9 · 6,0 · 6,3 | 6,5 · 6,1 · 6,5 | 4,7 · 5,1 · 5,1 | Le nombre de pièces reste libre |
| Sans ombre portée | 6,0 | 5,8 | 4,9 | Les ombres coûtent 0,3 à 0,5 ms sur la carte graphique : on les garde |
| Matière à une seule face | 6,0 | 6,5 | 5,1 | La seconde face ne coûte rien de mesurable |
| Les 2 000 animaux avec **huit paires** | **10,0** | **8,5** | 5,5 | **Dépasse** : voir plus bas |

- **Ce n'est plus la carte graphique qui limite, c'est le processeur** : il calcule les os de chaque pièce de chaque animal. Vu de l'orbite, son travail passe de 3,9 à 5,7 ms par image. Plus un animal porte de pièces, plus il coûte.
- **Une planète où les 2 000 animaux auraient huit paires tomberait à 100 images par seconde** vue de l'orbite. Les animaux du jeu y sont déjà à 6,8 ms. Après quinze minutes de partie libre, 86 % des animaux ont deux paires, et trois
  sur 2 000 en ont quatre. S'il faut un jour gagner de la place, commencer par **ne pas recalculer à chaque image les os des animaux lointains** (lot A6), qui ne font que quelques points à l'écran.
- **Les raccords, regardés dans le jeu** : de près, à mi-distance et en marche ; avec leurs mèches sur les seize corps du podium, et sans aucune mèche sur quatre d'entre eux. Aucune ligne. À un grossissement que le jeu n'atteint
  pas, quelques fentes de moins d'un millimètre sur la peau nue.

**Comment c'est mesuré.** `Evolution.Performances.Animaux`, dans le jeu ([commande](../TESTS.md#ligne)) : 1600 × 900, RTX 5070 Ti, 2 000 animaux, l'herbe et les bois au plus haut, comme pour les arbres. Dans chaque vue, les versions se suivent, à l'aller
puis au retour. Ces temps comprennent ceux de l'éditeur. Ni le paquet livré ni une carte graphique plus modeste n'ont été mesurés.

**Regarder l'essai** : `.\Tools\Models.ps1` une fois, puis dans une partie `evo.WholeSkin 1`. `evo.Podium 8` donne huit paires à un animal, `evo.Podium 9` un long cou.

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
  raccords restent fermés à toutes les places et dans toutes les poses, et que chaque bord continue sous la pièce voisine. `Evolution.Creatures.Poses` vérifie les os de la peau sur cinq cents corps extrêmes.
- **Cent animaux au hasard**, de zéro à huit paires de membres, habillés par le jeu avec les pièces importées, dans sept gestes, bouche plus ou moins ouverte et paupières plus ou moins fermées (`Evolution.Creatures.Poses`). Le
  2/1/2027 : aucun bord ouvert, 0,0003 cm d'écart au plus aux raccords, 0,35 % de peau vue à l'envers au pire (2 % permis), 0,05 % de la peau à couvrir loin d'une mèche (1 % permis). Ce test se tait si les pièces n'ont pas été importées.
- À écrire, le test `Evolution.Creatures.Peau` : pour chaque ligne du tableau, pousser le gène du minimum au maximum. La peau doit changer au bon endroit, sans trou, sans triangle retourné, sans partie
  détachée. Même chose pour chaque ligne du tableau des variantes. Repères de l'essai : 3 à 10 % d'écart moyen, moins de 2 % de surface retournée.
- Les seize corps du podium (`Evolution.Creatures.Demarches` et `.Passages`), les corps au hasard de `Evolution.Creatures.Poses`, et `Evolution.Interface.Monde` : le rendu ne touche
  jamais la simulation.
- Coût à 2 000 animaux (`Evolution.Performances.Images`) : 144 images par seconde.
- À regarder de près dans Unreal : les raccords, sous une lumière rasante ; base de la queue, cou et tête, épaules et hanches ; corps très longs, queue presque nulle, membre qui pousse ; mèches d'un quadrupède très court
  et d'un corps à huit paires. **Et le regard : toutes les pupilles rondes.**

## 5. La nature, biome par biome

> **Règles du propriétaire (23 et 27/12/2026).**
> 1. Le monde s'enrichit autant que les animaux : arbres, herbes, fleurs, pierres, glace, fonds marins, dans **chaque** biome.
> 2. On garde le côté jouet, les couleurs vives et l'eau en dégradé. Vraies feuilles, arbres plus grands, nuit lumineuse.
> 3. Les modèles sont faits dans Blender, Unreal les sème (section 8). Aucun export ni import à la main.

**État au 1/1/2027 : arbres, petites plantes, pierres et fonds marins sont dans le jeu. Restent ce qui se mange, ce que le joueur plante, le sol, l'eau et la lumière.** Les images de cette section sont la référence : pour chaque biome fini, mettre une capture du jeu à côté de la sienne.
Leur densité d'herbe et de fleurs tient à 144 images par seconde : le jeu l'atteint ([mesure](#mesure-v4)), là où l'herbe est haute. Dans une partie ordinaire, les animaux en laissent bien moins.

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

- **Dans le jeu, validé par le propriétaire le 1/1/2027** : [deux modèles par plante](FLORE.md#reste), l'entier et le même mangé. Dans une case à moitié mangée, une plante sur deux montre le second. Ce que le joueur plante pour abriter ou soigner n'est mangé par personne :

  | Dans le jeu | Modèles, chacun entier et mangé |
  |---|---|
  | Graines | Blé, plumets crème, millet orange |
  | Fruits | Un par essence : pommes du chêne, baies bleues du bouleau, du saule et du cerisier, gousses de l'arbre parasol, dattes du palmier, cônes des sapins |
  | Feuilles | Trois touffes de jeunes tiges : claires, rondes, cuivrées |
  | Tubercules | Patates rousses, patates violettes, racines orange |
  | Algues | Trois nappes de petits lobes, serrées, sans la fleur ni la grande feuille d'un nénuphar |
  | Laminaires | À lames, en bouquet, à grande feuille. Toujours sous l'eau, et jusque dans les eaux basses |
  | Champignons, plantés | Entonnoirs orange, dorés ou corail ; ceux du décor ont un chapeau rond |
  | Lichen, planté | Coussins presque blancs entre des pierres vert clair ; les pierres à lichen du décor sont jaunes, sans coussins |
  | Cactus juteux, planté | Trois groupes de boules couronnées de fleurs ; ceux du décor sont hauts ou plats |
  | Fourré, planté | Trois dômes sombres et serrés, des ronces épineuses qui en sortent, des baies rouges |
  | Saule nain, planté | Deux dômes roux à chatons crème, bien plus hauts que le petit saule roux du décor |
  | Herbe qui soigne, plantée | Trois touffes mauves sur un pied argenté ; les fleurs font des étages séparés, ceux d'un lupin se touchent |
  | Récif, planté | Trois rochers clairs couverts d'un bouquet de coraux de toutes les couleurs ; dans la nature, chaque corail pousse seul |
  | Carcasses | Deux squelettes ; trois jonchées d'os et des champignons pâles, qui restent quand le squelette est parti |
  | Insectes | Papillons de nuit dans le sous-bois, moucherons au-dessus de l'eau, mouches sur une carcasse : un corps sombre, des ailes claires |

- **Une carcasse reste sobre** : des os clairs, jamais de sang.

![La même case pleine, à moitié mangée, vide, puis repoussée, dans le vrai jeu : le blé, les pommes, le cactus juteux](Univers/aliments_reste.jpg)

![Les huit milieux, avec ce que le joueur peut y planter, pleins puis mangés](Univers/aliments_milieux.jpg)

**Un récif planté se voit mal de haut** : l'eau mange ses couleurs, et il se distingue alors mal des récifs naturels. À reprendre avec elle (lot M2).

### Aucune plante du jeu ne disparaît

Tout ce que sème `DA_Flora` garde sa place, son rôle et ses réglages (biomes, températures, quantité). Seul le modèle change. Deux exceptions : les arbres ont [chacun leur climat](#semer), et les coraux sont bien plus nombreux, à la demande du propriétaire.

| Dans le jeu | Nouveau modèle | Où il en est |
|---|---|---|
| `PineTree`, `FirTree` | Sapin, sapin élancé | Dans le jeu |
| `RoundTree` | Chêne ; cerisier par endroits | Dans le jeu |
| `BroadTree` | Arbre parasol | Dans le jeu |
| `BirchTree`, `PalmTree`, `DeadTree` | Bouleau, palmier, arbre mort | Dans le jeu |
| Nouveau | Saule, au bord de l'eau douce | Dans le jeu |
| `Bush` | Buisson fleuri ; petits saules roux et bruyère dans le froid | Dans le jeu : trois formes de chaque. Au-dessous de 5 °C, `RedWillow` et `Heather` prennent la place du buisson fleuri, à quantité égale |
| `Shrub` | Buisson sec | Dans le jeu : trois formes. Au désert, il prend aussi la place du buisson fleuri |
| `Cactus` | Cactus, figuier de Barbarie, agave | Dans le jeu : trois formes de chaque (`PricklyPear`, `Agave`). Aucun n'est rond : c'est la forme du cactus juteux, que le joueur plante |
| `Fern`, `ForestFerns` | Fougère | Dans le jeu : trois formes |
| `Grass`, `MeadowGrass`, `DryGrass`, `DryTufts` | Herbe et herbe sèche, colorées par le sol comme aujourd'hui | Dans le jeu : trois formes de chaque |
| `Flowers`, `Wildflowers`, `Clover` | Six fleurs, petites fleurs, trèfle | Dans le jeu : deux formes de chaque fleur et du trèfle, petites fleurs de quatre couleurs. `Flowers` se partage entre plaine et côte, forêt (`WoodFlowers`) et toundra (`ColdFlowers`) |
| `LeafLitter`, `Deadwood`, `Mushrooms` | Feuilles mortes, bois mort et souche, champignons | Dans le jeu : trois formes de chaque, et deux souches. Les troncs se couchent sur la pente |
| `Reeds` | Massettes ; nénuphars en plus | Dans le jeu : trois formes de chaque. Les nénuphars (`WaterLily`) flottent sur les lacs seulement, de 4 à 40 °C |
| `Rock`, `Pebbles`, `Stones`, `SeaRock` | Rocher moussu, à lichen, gris, rouge ou marin selon le biome ; colonne de grès au désert, bloc de glace sur la glace ; cailloux | Dans le jeu : trois formes de chaque, quatre blocs de glace. La quantité de chaque biome se partage entre ses pierres (`Rock`, `GreyRock`, `ShoreRock`, `LichenRock`, `RedRock`, `Sandstone`, `IceBlock`) |
| `Coral` | Coraux en corne, en table et en cerveau, éponge, anémone, gorgone | Dans le jeu : trois formes et trois couleurs de chacun. Les coraux (`Coral`) veulent une eau à 10 °C au moins ; éponges, anémones et gorgones (`SeaGarden`) vivent aussi en eau froide. En mer seulement, près des côtes, [bien plus nombreux](#recifs) |
| Aliments | Tableau précédent | [Dans le jeu](#ce-que-les-animaux-mangent) |
| Planté par le joueur : `ThicketBush`, `HealingHerb`, `DwarfWillow`, `PlantedReef` | Fourré épineux, herbe qui soigne, saule nain, récif. **À reconnaître d'un coup d'œil, car ce sont ses choix** : plus hauts et plus serrés que les plantes du décor qui leur ressemblent | [Dans le jeu](#ce-que-les-animaux-mangent) : trois formes de chaque, deux pour le saule nain |
| `Seedlings` | Jeune pousse, feuillue ou à aiguilles selon le climat | Dans le jeu : deux formes de chaque. À aiguilles au-dessous de 8 °C (`FirSeedlings`) |
| Effets : `FireEmbers`, `CosmicSparkles`, `ShoreSpray`, nuages | Gardés, accordés aux nouvelles couleurs | |

### Le sol, l'eau, l'air

| Élément | Dans Unreal | Où intervenir |
|---|---|---|
| Vent | Direction et force lues dans la simulation, case par case ; léger, dans l'arbre et dans chaque feuille, seulement où on le voit (section 8) | `M_Foliage`, `UEvoVegetationComponent` |
| Mi-hauteur | Un étage de plus par case : plaques d'herbe, de fleurs et de cailloux, visibles jusqu'à 60 m environ (un rayon) | `UEvoVegetationComponent`, `DA_Flora` |
| Sol | Textures d'herbe, de terre, de sable, de roche et de neige à la place d'une partie du bruit calculé ; sentiers là où passent les troupeaux | `M_Terrain` |
| Eau | Garder le dégradé et les vagues ; ajouter filets de lumière et reflets. Essayer le matériau Single Layer Water. À corriger : vu du ras de l'eau, ce qui dépasse derrière l'horizon fait des taches blanches sur la mer (vu le 1/1/2027) | `M_Water`, `DA_Flora` (source `Shore`) |
| Lumière | Soleil, ciel et brume de couleurs opposées, feuilles qui laissent passer la lumière. Pas de rebond ([décision du 22/12/2026](../PERFORMANCES.md#decisions)) | `AEvoSkyEnvironment`, matériaux |
| Nuages | Plus petits et doux, pour ne plus cacher le sol | `M_Cloud`, `UEvoCloudLayerComponent` |
| Neige, glace, brume | La simulation a déjà le froid, les saisons et la météo : les montrer sur les feuilles, l'eau et l'air | [Champs du monde](../MONDE.md) |

### Ce que propose Unreal 5.9, et ce qu'on en prend

D'après la documentation d'Epic, lue le 23/12/2026 :

| Outil | Ce que dit la documentation | Proposition |
|---|---|---|
| [Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US) (déjà actives) | Sans Nanite, la géométrie y coûte bien plus cher ; Nanite est conseillé même pour les petits maillages. Des niveaux de détail y sont alors indispensables. Un matériau qui déplace les sommets fait recalculer les ombres à chaque image ; une distance d'arrêt existe, et un réglage qui fige les ombres | Nanite pour les arbres, vent coupé au loin, ombres figées (section 8) |
| [Nanite Foliage](https://dev.epicgames.com/documentation/unreal-engine/nanite-foliage?lang=en-US) | Expérimental. Feuilles à transparence déconseillées. Ses voxels écrasent l'alpha des couleurs de sommets | Pas les voxels, trop récents. **Nanite ordinaire pour les arbres** (section 8), avec des feuilles pleines |
| [Procedural Vegetation Editor](https://dev.epicgames.com/documentation/unreal-engine/procedural-vegetation-editor-in-unreal-engine?lang=en-US) | Expérimental, avec de gros changements possibles d'une version à l'autre : les plantes faites en 5.7 ne s'ouvrent pas en 5.8 | Non, trop changeant. Les arbres viennent de Blender |
| [Local Fog Volumes](https://dev.epicgames.com/documentation/unreal-engine/local-fog-volumes-in-unreal-engine?lang=en-US) | Sphères de brume, 32 par vue au départ, coût proche de celui d'une lumière dynamique, sans ombre. Sur un matériau transparent, calcul par sommet seulement | Oui, posées par le champ de brume de la simulation. Vérifier le raccord avec l'eau |
| [Single Layer Water](https://dev.epicgames.com/documentation/unreal-engine/single-layer-water-shading-model-in-unreal-engine?lang=en-US) | Diffusion, absorption, reflets, réfraction et ombres ; pas les filets de lumière | Un essai face à `M_Water` |
| [Instanced Skinned Mesh](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UInstancedSkinnedMeshComponent?lang=en-US) | Données par instance ; le jeu peut fournir ses propres os. Rien sur le coût. Un utilisateur signale en 5.7 que la matière ignore ces données (section 4) | Oui, pour toutes les pièces d'animaux : [confirmé au lot A1](#mesure-a1) |
| [Mutable](https://dev.epicgames.com/documentation/unreal-engine/mutable-skeletal-mesh-generation-in-unreal-engine) | Compose des personnages, animaux compris, dans l'éditeur ou en jeu. Sorti de bêta en 5.9 ([notes de version](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes?lang=en-US)) | En secours seulement : une peau par combinaison ne se partage plus quand il y a beaucoup de pièces (section 4) |
| [Nanite Assemblies](https://dev.epicgames.com/documentation/unreal-engine/nanite-assemblies?lang=en-US) | Un feuillage composé de pièces. Les outils qui aident à en créer sont expérimentaux | Non : nos arbres sont entiers |
| [MegaLights](https://dev.epicgames.com/documentation/unreal-engine/megalights-in-unreal-engine?lang=en-US) | Demande le lancer de rayons matériel, éteint dans ce projet | Non |

## 6. Budget et ordre

**Une seule règle : 144 images par seconde avec 2 000 animaux** (6,94 ms par image). Aucun nombre de triangles n'est imposé d'avance, ni pour un animal, ni pour un arbre.

Le budget d'un modèle se fixe **après la mesure et avant de modeler** : le découvrir à la fin obligerait à refaire les pièces. L'agent qui mesure le propose, avec ses chiffres.

- **Un arbre** : 10 000 triangles, décidé par le propriétaire le 31/12/2026 après la [mesure](#mesure-v1). À revoir si les animaux ont besoin de cette place.
- **Une petite plante, une pierre** : 10 000 triangles au plus pour un buisson, 2 000 pour une pierre, 1 000 pour une fleur, 400 pour une touffe d'herbe, validé par le propriétaire le 1/1/2027 après la [mesure](#mesure-v4). Une colonne de grès en a 6 000, de son choix : à 2 000, ses facettes se font des ombres cassées, vues de très près sous un soleil bas.
- **Une pièce d'animal** : 40 000 triangles au plus telle qu'on la modèle, mèches comprises, et 100 000 pour un quadrupède entier, décidé par le propriétaire le 31/12/2026 après la [mesure](#mesure-a1). Les pièces provisoires en ont 500 à 37 000, et le
  quadrupède 84 000 ; quatre fois plus tenait encore. **Garder toutes les mèches de la planche de référence**, environ 4 500 par quadrupède. Le vrai plafond est le nombre de morceaux par animal, donc le calcul de ses os.

- **Un aliment, une plante du joueur** : validé par le propriétaire le 1/1/2027 après la [mesure](#mesure-v5). 2 500 triangles au plus pour un aliment (un pied de blé en a 2 270, un bouquet de pommes 902), 5 000 pour une plante du joueur (le cactus juteux en a 2 699),
  10 000 pour un fourré ou un saule nain, comme un buisson. Le même modèle mangé en a moins.

Les autres nombres de triangles donnés dans cette note décrivent des essais, pas des limites.

Repère à ×1 avec 2 000 animaux en 1600 × 900, RTX 5070 Ti : 3,6 à 3,9 ms par image ([état mesuré](../PERFORMANCES.md#etat)), dont 2,8 ms de carte graphique
le 22/12/2026.

L'ordre des lots est en section 9.

Règles qui ne bougent pas : le rendu ne touche jamais la simulation (`Evolution.Interface.Monde`), tout reste réglable dans des Data Assets, chaque gène reste visible.

## 7. Décisions du propriétaire (du 23/12/2026 au 1/1/2027)

| Question | Choix |
|---|---|
| Direction du monde | **Vivante de près, peinte au loin**. Avec Nanite (31/12/2026), les arbres gardent leurs feuilles jusqu'à l'orbite, sans volume peint |
| **Direction des animaux** | **« Grandes mèches »**, pour la beauté et pour les performances. La même pour tous les animaux. Référence : `Univers/grandes_meches.jpg` (section 4) |
| Yeux | **Pupilles rondes chez tous les animaux** : autrement, ils font peur |
| Marques peintes (« totem ») | **Refusées** après essai |
| Allure | **Réaliste et adulte, regard doux.** Pas de dessin animé, pas de peluche : ce n'est pas un jeu pour enfants |
| Couleurs des animaux | **Pigments naturels** : la teinte de la lignée choisit la famille de couleurs |
| Motifs | **Signature de lignée** : hérités, sans effet sur la survie |
| Animations des corps | **Validées** le 30/12/2026, sur des films du jeu, et allumées ([comment elles marchent](../PLANS_DU_CORPS.md#mouvement)) |
| Animaux étranges | **L'évolution s'en charge** : aucun modèle fait exprès pour être « wtf » |
| Animaux | **Une seule peau continue, tous les composants dedans** : aucune couture visible, aucune forme posée sur une autre, jamais un modèle unique (section 4) |
| Pièces d'animaux | **Pas de limite de nombre**, et la peau recouvre bien l'animal. D'où les raccords communs. **Posées côte à côte, avec toutes leurs mèches, et allégées au loin par Nanite** (31/12/2026), comme les arbres (section 4) |
| Variantes des animaux | **La refonte n'en retire aucune** : de zéro à huit paires de membres, pattes, bras, ailes ou nageoires, avec ou sans griffes, doigts et pouce (section 4) |
| Modèles 3D | **Faits dans Blender.** Unreal assemble les animaux selon leurs gènes et sème les arbres. Aucun export ni import à la main. **Tous traités de la même façon**, sans avoir à savoir si c'est un décor ou non (1/1/2027) : [fait le même jour](PASSAGE.md#decors) |
| Arbres | **Des arbres entiers**, plusieurs par essence, avec de **vraies feuilles**. **Nanite les allège au loin** (31/12/2026) : un seul modèle par arbre et aucun niveau de détail fait par nous, car c'est au moteur de s'en charger. À temps égal, le plus simple à maintenir l'emporte (section 8) |
| Nature | **Aussi riche que les animaux, dans chacun des huit biomes** : arbres, herbes, fleurs, pierres, fonds marins, plantes à manger (section 5) |
| Arbres modelés | **Tous validés le 31/12/2026**, sur des images du jeu : [quatre arbres pour chacune des neuf essences](#variantes), et un grand chêne en plus pour la canopée |
| Arbres dans le jeu | **Oui, avec leur vent** (31/12/2026), à la place de ceux du générateur, retirés à sa demande le 1/1/2027 (section 8) |
| Petites plantes, pierres et fonds marins | **Tous validés le 1/1/2027**, d'abord l'allure sur un buisson, un coquelicot et une pierre, puis toutes les familles. **Dans le jeu**, à la place de celles du générateur, retirées |
| Ce qu'il reste à manger | **Deux modèles par plante, l'entier et le mangé** (1/1/2027) : dans une case à moitié mangée, une plante sur deux montre le second ([comment](FLORE.md#reste)). Tous les aliments et toutes les plantes du joueur sont [dans le jeu](#ce-que-les-animaux-mangent), à la place de ceux du générateur, retiré |
| Ombre des plantations | **Allumée** (1/1/2027) pour les fourrés et les saules nains, malgré [ce qu'elle coûte](#mesure-v5) quand il y en a partout |
| Coraux | **Bien plus nombreux** (1/1/2027), pour s'approcher de l'image de l'océan ([combien et où](#recifs)) |
| Taille des arbres | **Plus grands** : environ une fois et demie par rapport aux animaux. **Des arbres plus hauts que les autres pour les canopées** (31/12/2026) : dans une même essence, les hauteurs ne sont plus toutes égales |
| Taille des animaux | **65 % de ce qu'elle était** (1/1/2027), choisie sur des images du jeu à quatre tailles. Un adulte ordinaire fait 77 cm de haut, tête levée, et 1,27 m de long : environ le tiers d'un arbre, au lieu de la moitié. L'écart entre petites et grandes espèces n'a pas bougé ([le réglage](CREATURES.md#6-ce-qui-reste-réglable-dans-lapparence)) |
| Vent | **Direction et force issues des variables de l'environnement**, jamais un effet à part. Léger dans les feuilles (section 8) |
| Nuit | **Lumineuse** : fleurs, champignons, lucioles |
| Ordre | **Mesurer avec des formes provisoires, puis modeler** (section 9). Première étape après l'essai : arbres et mi-hauteur |
| Budget de triangles | **Fixé par la mesure**, avant de modeler (section 6). Un arbre : **10 000** (31/12/2026), à revoir plus tard s'il le faut. Une pièce d'animal : **40 000**, mèches comprises, et **100 000** pour un quadrupède entier (31/12/2026). Un buisson : **10 000**, une pierre : **2 000**, une colonne de grès : **6 000**, une fleur : **1 000**, une touffe d'herbe : **400** (1/1/2027). Un aliment : **2 500**, une plante du joueur : **5 000**, un fourré ou un saule nain : **10 000** (1/1/2027) |
| C++ et outils d'Unreal | **Le C++ garde le cœur et la logique. Pour le reste, les outils fournis par Unreal**, plus faciles à maintenir (section 9) |

## 8. Les arbres : vraies feuilles et vent léger

![Volumes peints dès 50 m, ou feuilles jusqu'à l'orbite](Univers/feuilles_au_loin.jpg)

Dessiné hors d'Unreal, avec le vrai générateur et le vrai code de la matière. À droite, l'arbre garde ses feuilles partout : c'est ce que fait Nanite.

### Des arbres entiers, faits dans Blender

Décision du 26/12/2026 : des arbres complets, et non des morceaux à assembler.

- **Dans Blender** (`Tools/Art/Blender/arbres/`, un fichier par essence) : 4 à 6 arbres complets par essence, puis buissons, touffes, fleurs, pierres et coraux (listes de la section 5).
  On retouche l'arbre entier, tel qu'on le verra dans le jeu, et aucun script ne le réécrit.
- **Un arbre, c'est son bois, une feuille, et la place de chacune de ses feuilles.** Retoucher la feuille change tout l'arbre.
- **Dans Unreal** : à chaque emplacement, le jeu choisit un des arbres de l'essence, le tourne, et varie sa taille, sa largeur et sa teinte. Il sait déjà le faire (`Variants`, `WidthJitter`, `SizeFromGrowth` dans `DA_Flora`).
  Un arbre de plus : un modèle de plus, sans code.
- **Passage de l'un à l'autre** : [la même commande](PASSAGE.md#arbres) que pour les animaux.

<a id="premier-arbre"></a>

### Le premier arbre : un chêne, validé

![En haut le chêne des maquettes et le nouveau, dans Blender ; au milieu la forêt des maquettes et celle du jeu ; en bas le nouveau chêne dans le jeu, de près et à mi-hauteur](Univers/chene.jpg)

`chene.blend`, fait et **validé par le propriétaire le 31/12/2026** : c'est le modèle à suivre pour les autres arbres. 9 996 triangles, dont 1 449 feuilles de six triangles et 1 172 triangles de bois. Regardé dans le vrai jeu à la place de `BroadTree`, dans une copie de la flore qui n'est pas gardée.

**Ce qui sert aux arbres suivants :**

- **Douze bouquets au plus, inégaux, rangés en dôme.** La commande n'en reconnaît pas davantage pour bâtir son volume caché. Une couronne en cloche ou à étages le laisse percer.
- **Les feuilles sur les bouquets, pas dans les creux** : c'est l'ombre entre deux masses qui dessine l'arbre de loin. Ne garnir que les creux larges.
- **Une feuille ovale à pointe, pliée, de 7 % de la hauteur.** À six triangles, elle laisse de quoi couvrir la couronne. Essayées et laissées : des lobes de vrai chêne, qui font déchiré, et des rosettes, qui font des fleurs.
- **Des branches qui montent jusque dans leurs bouquets**, sinon on voit des moignons d'en bas. Un pied évasé : le jeu enfonce l'arbre de 5 % dans le sol.
- **Vérifié à l'image** : par vent ordinaire, les 165 morceaux de feuillage comparés vont tous dans le sens du vent ; sans vent, aucun ne bouge.

**Ce qui le sépare encore des maquettes** : le vert du jeu, plus franc, qui est aussi celui du sol (lot M1), et la lumière dorée avec sa brume (lot M2).

<a id="essences"></a>

### Un arbre de chaque essence, validé

![Dans Blender, la maquette à gauche et le nouvel arbre à droite : cerisier, bouleau, saule, arbre parasol, sapin, sapin élancé, palmier, arbre mort](Univers/essences.jpg)

![Les mêmes dans le jeu, puis les chênes 2, 3 et 4, et la forêt vue de haut](Univers/essences_jeu.jpg)

Faits le 31/12/2026 sur le modèle du chêne : trois autres chênes et un arbre pour chacune des huit autres essences. **Validés par le propriétaire** le même jour, sur ces images : ce sont les modèles à suivre pour les variantes, 4 à 6 arbres par essence. Regardés dans le vrai jeu de près, de
haut et depuis l'orbite, dans une copie de la flore qui n'est pas gardée. Le vent est vérifié à l'image sur les trois feuillages nouveaux, le rideau, les palmes et les étages : par vent ordinaire, 561 des 635 morceaux d'image comparés avancent dans
le sens de la flèche, 4 à contresens, et les autres, troncs et décor compris, d'un pixel au plus.

| Arbre | Triangles | Ce qui le fait reconnaître |
|---|---|---|
| Chêne 2, 3, 4 | 9 934, 9 990, 9 994 | Un bras bas qui porte sa propre masse ; deux troncs en V et deux dômes ; un tronc penché, la couronne qui file |
| Cerisier | 8 979 | Tronc court qui s'ouvre en vase, nuages de pétales |
| Bouleau | 9 970 | Deux fûts blancs à marques noires, dégagés sur un tiers de la hauteur, une frange qui retombe |
| Saule | 9 950 | Un dôme, et un rideau de rameaux à travers lequel on voit le tronc |
| Arbre parasol | 9 994 | Des branches en baleines, une couronne plate |
| Sapin, sapin élancé | 9 780, 8 593 | Étages de branches qui retombent, trouées sombres entre elles |
| Palmier | 6 882 | Fût penché, 19 palmes, des noix sous la couronne |
| Arbre mort | 4 540 | Gros fût argenté au sommet éclaté, branches nues |

**Ce qu'ils ont appris**, en plus du chêne :

- **La feuille peut être un rameau entier ou une palme.** Le vent porte une feuille d'un bloc et ne bat que de 2 cm à son bout : une grande pièce ne se déforme pas.
- **Des feuilles libres** ([la règle](PASSAGE.md#arbres)) pour tout ce qui pend devant le vide, et pour celles que l'on pose dans un creux : sinon, elles repoussent le volume caché, qui perce ailleurs.
- **Un sapin** : un rang de rameaux courts près du tronc porte un volume étroit et sombre ; les branches pendent librement devant.
- **Un saule** : 170 rameaux bien répartis suffisent à porter un dôme plein, sans creux. Ses feuilles sont alternées ; deux par deux, elles dessinent des pointes de flèche.
- **Un pétale** : trois triangles, un bout large. Deux fois plus de pétales qu'avec une feuille pliée, et de vraies grappes de près.
- **Un arbre mort** : planter ses branches dans le fût. Reliées au squelette, elles l'étranglent. Seules les racines y sont reliées.
- **Un tronc que l'on veut voir doit être haut** : dans le jeu, l'herbe et le sol en cachent le bas.

<a id="variantes"></a>

### Quatre arbres par essence, validés

![Quatre arbres par essence, dans Blender : sapin, sapin élancé, bouleau, arbre parasol, palmier, cerisier, saule, arbre mort. À gauche, le premier, validé](Univers/variantes.jpg)

![Les mêmes dans le jeu, sur un pré ; en bas, le grand chêne, la canopée, la forêt vue de haut et la planète](Univers/variantes_jeu.jpg)

Faits le 31/12/2026 sur le modèle des premiers arbres, et **validés par le propriétaire** le même jour, avec un grand chêne en plus. Dans une essence, les arbres diffèrent par la forme (port, fourches, masses) ; changer seulement la graine ne fait pas une variante.
Le premier donne la hauteur ordinaire, et **l'un des quatre dépasse** : le plus souvent un long fût nu et une couronne de même taille, posée plus haut, donc sans une feuille de plus.

**Vérifié dans le vrai jeu** le 31/12/2026 : chaque arbre sous deux côtés au moins, de près, par-dessous et de haut, puis la forêt depuis l'orbite. Par vent ordinaire, à l'image, les morceaux de feuillage qui avancent dans son sens : 36 sur 40 pour le
sapin élancé 3, 141 sur 149 pour le bouleau 4, 124 sur 180 pour le parasol 3, 196 sur 204 pour le cerisier 2, 151 sur 174 pour le grand chêne ; 2 à 10 vont à contresens. Les performances restent à mesurer, au lot V3.

| Arbre | Triangles | Hauteur | Ce qui le distingue |
|---|---|---|---|
| Sapin 2 | 10 000 | ×1,3 | Un vieux : long fût nu, chicots et branches mortes, étages inégaux |
| Sapin 3 | 9 476 | ×1 | Battu par le vent : une jupe au ras du sol, puis des branches d'un seul côté |
| Sapin 4 | 9 984 | ×1 | Deux cimes, l'une plus basse que l'autre |
| Sapin élancé 2 | 8 564 | ×1,25 | Une colonne serrée, branches rabattues : la flèche de la canopée |
| Sapin élancé 3 | 8 552 | ×1 | Clairsemé : des étages espacés, le fût visible entre eux, une touffe serrée en haut |
| Sapin élancé 4 | 8 686 | ×1 | La cime penche |
| Bouleau 2 | 9 330 | ×1,3 | Un seul fût haut et fin, nu sur la moitié de sa hauteur, une couronne en fuseau |
| Bouleau 3 | 9 966 | ×1 | Trois fûts en bouquet, trois cimes à trois hauteurs |
| Bouleau 4 | 9 854 | ×1 | Penché, très pleureur : de longs rameaux jusqu'à mi-hauteur |
| Arbre parasol 2 | 9 958 | ×1,35 | Un long fût, un petit plateau à mi-hauteur, un grand au-dessus de tout |
| Arbre parasol 3 | 9 800 | ×1 | Couché par le vent, la couronne file d'un seul côté |
| Arbre parasol 4 | 9 960 | ×1 | Fourchu dès le bas, un plateau par fût, à deux hauteurs |
| Palmier 2 | 7 602 | ×1,35 | Droit et très haut, 21 palmes |
| Palmier 3 | 9 824 | ×1 | Deux fûts partis du même pied, l'un plus haut que l'autre |
| Palmier 4 | 7 046 | ×1 | Presque couché, puis il se redresse vers la lumière |
| Cerisier 2 | 8 937 | ×1 | Un vieux : gros tronc couché, la couronne file d'un côté |
| Cerisier 3 | 9 473 | ×1 | Deux troncs partis du sol, deux nuages qui se touchent |
| Cerisier 4 | 9 594 | ×1,3 | Dressé, des nuages en étages avec des jours sombres entre eux |
| Saule 2 | 9 940 | ×1 | Penché vers l'eau, le rideau y descend presque jusqu'au sol, court de l'autre côté |
| Saule 3 | 9 948 | ×1 | Deux gros troncs, deux dômes qui se touchent |
| Saule 4 | 9 928 | ×1,3 | Un dôme tout en haut, trois cascades en dessous, un rideau court |
| Arbre mort 2 | 4 870 | ×1,25 | Un géant fourchu : un fût cassé net, l'autre qui finit en branches |
| Arbre mort 3 | 4 272 | ×1 | Penché, ses branches d'un seul côté, des chicots de l'autre |
| Arbre mort 4 | 2 928 | ×1 | Le plus abîmé : un gros fût brisé, un seul gros bras qui remonte, des moignons |
| Chêne 5, en plus | 9 946 | ×1,3 | Le grand de la canopée : un long fût nu, un bras bas, la couronne des autres posée plus haut |

**Ce qu'ils ont appris** :

- **Le volume caché d'un sapin se tient dans la partie droite du fût.** Il est bombé partout : entre deux cimes ou le long d'une cime couchée, il coupe en ligne droite et se voit. Là-haut, des feuilles libres suffisent.
- **Un arbre clairsemé garde un petit volume caché dans sa partie la plus serrée.** Si toutes ses feuilles sont libres, la commande le prend pour une grande couronne pleine, et ses étages du bas sortent presque noirs.
- **Un arbre très étroit, une colonne ou un cyprès**, garde un volume caché plus mince que les autres : la commande le rentre deux fois moins, autant de fois qu'il faut pour qu'il en reste.
- **Plusieurs couronnes doivent se toucher.** Entre trois cimes trop écartées, le volume caché se voit. Rapprochées, elles gardent leurs trois hauteurs et ferment le milieu. Pour deux plateaux vraiment séparés, seul le plus grand porte un volume : les feuilles de l'autre sont libres, et il reste assez dense.
- **Un pli profond entre deux bouquets se voit comme un trou** : la commande prend les feuilles du fond pour l'intérieur de l'arbre et les peint presque noires. Poser devant quelques feuilles libres, à la surface de la couronne : 27 ont suffi au bouleau 4.
  Le chercher en faisant tout le tour de l'arbre, car il ne se voit que d'un côté.
- **Des étages de fleurs se font avec des masses allongées**, deux bouquets inégaux côte à côte et aplatis. Un bouquet rond par étage fait des boules empilées.
- **Une grosse branche qui part bas étrangle le fût** si elle est reliée au squelette, comme sur un arbre mort. La planter dedans : une suite de points à part, qui commence au cœur du tronc.
- **Sur du bois mort**, une branche arrachée finit en éclat, pas en bouchon, et un gros bras sort du fût par une épaule plus large que lui.

<a id="semer"></a>

### Semés dans le jeu (lot V3)

Fait le 31/12/2026 dans `DA_Flora`, **avec l'accord du propriétaire**. Aucune plante ni aucun aliment n'a disparu : les 38 sortes dessinées avant, tapis du sol compris, le sont encore, plus le cerisier et le saule (comptées avec `evo.Visuals` sur la même planète).

- **Qui remplace qui** : le [tableau des plantes](#aucune-plante-du-jeu-ne-disparaît). Deux fois moins d'arbres qu'avant, une fois et demie plus grands.
- **Chaque arbre dans son climat**, comme sur les images des biomes. Avant, un chêne poussait jusqu'à 28 °C au milieu des palmiers, et un bouleau jusqu'à 22 °C. Demandé par le propriétaire le même jour ; il doit encore le voir.

  | Arbre | Température | Où il pousse surtout |
  |---|---|---|
  | Sapin élancé (`FirTree`) | jusqu'à 8 °C | Forêts froides, toundra, au pied des neiges |
  | Sapin (`PineTree`) | jusqu'à 12 °C | Forêts froides et fraîches, toundra |
  | Bouleau (`BirchTree`) | jusqu'à 15 °C | Forêts froides et fraîches |
  | Chêne (`RoundTree`) | 6 à 23 °C | Forêts tempérées, dont il est l'arbre principal |
  | Cerisier (`CherryTree`) | 7 à 21 °C | Forêts tempérées |
  | Saule (`WillowTree`) | 4 à 23 °C | Bord des lacs |
  | Arbre parasol (`BroadTree`) | 15 °C et plus | Isolé dans les plaines, ou en forêt chaude |
  | Palmier (`PalmTree`) | 22 °C et plus | Côtes et forêts chaudes |

- **De vraies forêts, pas un collier autour de l'eau.** Tous les bois se tenaient à une case de la mer ou d'un lac. Depuis le 1/1/2027, [il ne pleut plus partout pareil](../MONDE.md#climat) : des forêts couvrent des régions entières, d'autres côtes sont nues.

  ![Trois planètes ordinaires, avant et après : les bois autour de chaque lac, puis des forêts à l'intérieur des terres](Univers/monde_pluie.jpg)


- **Hauteurs** : `MeshHeight` reçoit la hauteur du premier arbre de l'essence. Le jeu divise tous ses modèles par ce nombre, et le grand dépasse. Tirés à parts égales, un arbre sur quatre ou cinq est un grand : regardé dans six biomes, la canopée
  a plusieurs étages sans devenir une forêt de géants. Pour en voir moins, répéter les autres modèles dans `Variants`.
- **Le cerisier** a un poids de 0,12 en forêt contre 0,3 à 0,9 pour les autres, et presque rien ailleurs : quelques taches roses. Son rose vient de la flore, et `MI_FoliageCherry` accorde l'ombre et la lumière de `M_Foliage`, réglées pour du vert.
- **Le saule** ne pousse qu'au bord d'un lac : case **Lakeside** du type. Un lac est une eau fermée de 60 cases au plus (**Largest Lake**), la mer est bien plus grande.
- **Les teintes** : `M_Foliage` est accordée à la flore d'avant, mesurée dans la [scène d'essai](PASSAGE.md#scene) sous la même lumière. Le vert, le sec, le froid et le chaud sont à trois degrés de teinte au plus de ceux de l'ancienne matière, au
  lieu de six. Ils restent un peu plus sombres, à cause de l'ombre entre les feuilles.
- **Les fruits pendent au bout des feuilles, et un grimpeur se tient dans la couronne**, quels que soient le port et la hauteur de l'arbre : la commande des modèles pose [ces places](PASSAGE.md#arbres) sur chacun. Ils sont aussi une fois et demie plus gros,
  comme les arbres.
- **La caméra ne traverse plus les couronnes.** Avec des arbres plus grands, elle finissait dans les feuilles dès qu'elle descendait dans un bois. Les arbres à moins de 1,2 m d'elle s'effacent
  (**Clear Around Camera**), et ceux qui cachent un animal suivi s'écartent selon leur largeur. Vue de plus haut, une canopée cache le sol : c'est voulu.
- **Sans Nanite** (`r.Nanite 0`), Unreal affiche son modèle de secours : mêmes arbres, mêmes feuilles. Seules les marques noires des bouleaux disparaissent.

![À gauche la flore d'avant, à droite les vrais arbres : un bois et son lac, la forêt vue de haut, des saules au bord de l'eau, la planète](Univers/arbres_semes.jpg)

<a id="mesure-v3"></a>

**Mesuré le 31/12/2026**, avec 2 000 animaux, comme [les formes provisoires](#mesure-v1), dans le pire des cas : herbe au plus haut, forêt pleine. Temps moyen par image, en millisecondes, moyenne de deux passages ; le repère est **6,94**.

| Vue | Flore d'avant | **Vrais arbres** | Écart | Hasard | 99 % sous |
|---|---|---|---|---|---|
| Orbite | 5,53 | **5,53** | 0,00 | 0,07 | 6,86 |
| Forêt à mi-hauteur | 5,51 | **5,66** | +0,15 | 0,08 | 7,16 |
| Forêt de près | 5,11 | **5,22** | +0,11 | 0,08 | 6,57 |
| Prairie à mi-hauteur | 5,10 | **5,85** | +0,75 | 0,10 | 6,61 |
| Prairie de près | 4,67 | **4,79** | +0,12 | 0,06 | 6,13 |
| Forêt, la caméra avance | 5,29 | **6,05** | +0,76 | 0,15 | 8,04 |
| Prairie, la caméra avance | 4,71 | **4,90** | +0,19 | 0,03 | 6,55 |

**Le repère est tenu dans toutes les vues** : 6,05 ms au plus en moyenne. Une image sur cent dépasse 8,04 ms au pire, quand la caméra avance. Les 0,75 ms de la prairie à mi-hauteur sont ceux de la prairie dense, déjà vus avec les formes provisoires. Ni le paquet livré, ni une carte graphique plus
modeste n'ont été mesurés. Remesuré le même jour dans `DA_Flora`, une fois les arbres dans le jeu : 5,90 ms au plus en moyenne, sans fenêtre.

### Un seul modèle par arbre, Nanite l'allège au loin

> **Décidé par le propriétaire le 31/12/2026 : Nanite, et 10 000 triangles par arbre.** Nos niveaux de détail, faits d'avance, coûtaient le même temps mais demandaient un script à entretenir.

On ne modèle que l'arbre complet, et Unreal n'en reçoit qu'un modèle. Plus il s'éloigne, moins Nanite lui affiche de triangles, sans distance à régler. Le chêne (9 832) et le sapin (5 610) des maquettes entrent tels quels.

- **La commande s'en charge** : l'import coche Nanite, et met `ShapePreservation` sur *Preserve Area*, sinon la couronne s'éclaircit au loin. Pas *Voxelize* : expérimental, il écrase la souplesse au vent, rangée dans l'alpha des sommets.
- **Alléger plus tard sans retoucher l'arbre** : `KeepPercentTriangles`, dans les réglages Nanite du modèle. Ce choix reste d'un passage à l'autre.
- **Une seule matière**, `M_Foliage`, avec le vent.
- **Les plaques d'herbe et de fleurs** passent aussi par Nanite, au même prix qu'avant.

### Les bonnes pratiques retenues

Source : [Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US), sauf mention contraire.

1. **Des feuilles pleines et opaques**, jamais d'image découpée par transparence.
2. **Un volume caché léger** : 130 triangles, rentré de 2,5 unités sous les feuilles, sinon ses arêtes percent.
3. **Un mouvement calculé par la carte graphique** avec ce que portent déjà les sommets : souplesse dans l'alpha, décalage tiré du ton de la feuille, battement autour de son pied. Une seule
   lecture de texture : le vent de la case.
4. **Du vent seulement où on le voit.** Au-delà de 50 m, le balancement fait 1 à 3 pixels. Sa force baisse avec la distance, puis il s'arrête à 55 m (`Wind Distance`), sans saut.
5. **Des ombres figées.** Un sommet déplacé fait redessiner son ombre à chaque image. `ShadowCacheInvalidationBehavior = Rigid` l'évite : l'ombre ne suit pas le battement des feuilles.
6. **Pas d'ombre portée pour l'herbe, les plaques et les fleurs** : les ombres de contact suffisent.

<a id="vent"></a>

### Le vent vient de la simulation

La direction et la force du vent des feuilles sont celles de l'environnement (règle du propriétaire, 23/12/2026). **En service dans le jeu** depuis le 31/12/2026, pour toutes les plantes.

- **Source.** `UEvoSimulation::GetWind(Cell)` : un vecteur par case, direction et vitesse en cases par seconde. C'est déjà lui qui porte les planés, les odeurs et les feux. Il dépend des bandes de vent,
  de la saison, des tourbillons, du relief et de l'outil « Vent » du joueur.
- **Chemin.** `FEvoPlantWind` (dans `UEvoVegetationComponent`) le suit et l'écrit dans `RT_PlantWind`, une petite texture d'un point par case, seulement quand il change. Chaque plante y lit sa case : son
  numéro est le quatrième nombre de ses données par instance. Rien n'est donc renvoyé arbre par arbre quand le vent tourne.
- **Matière.** Une fonction, `MF_PlantWind`, que lit `M_Foliage`, la matière de toutes les plantes. Vérifié à l'image dans une prairie :
  0,2 % des points changent sans vent, 4 % par fort vent.
- **Allumer.** Remplir **Wind Map** dans un jeu de flore. Vide, rien n'est calculé et les plantes ne bougent plus.
- **Ce qu'on voit.** Par temps calme, les feuilles bougent à peine. Quand le vent monte, elles battent plus et l'arbre penche sous le vent. Les rafales courent sur la forêt dans le sens du vent. Force pleine à
  0,45 case par seconde, comme les flèches de la carte du vent (`FullSpeed`). Déplacement borné à 8 unités (`WindReach`).
- **Rythme.** Direction et force glissent vers leur nouvelle valeur en une seconde réelle environ. Le battement reste en temps réel, même à ×100.
- **Un seul vent** pour les arbres, l'herbe, les plaques et les fleurs. La pluie et l'orage (`Rain`, `Storm`) pourront ensuite renforcer les rafales.
- **Lecture seule.** L'affichage ne change jamais la simulation (`Evolution.Interface.Monde`).
- **Vérifié le 31/12/2026**, à l'image, en forêt à 10 m de haut : entre le calme et un vent de 80 % de la pleine force, les 285 morceaux de feuillage comparés se déplacent tous dans le sens de la flèche, de 6 à 8 pixels ; de 2 à
  3 pixels par vent ordinaire (27 %) ; aucun d'un pixel sans vent. L'outil « Vent » mis à zéro calme la forêt en moins de trois secondes : l'image bouge alors quatre fois moins que par vent ordinaire.
  Même résultat avec les arbres Nanite : 266 morceaux sur 267 suivent la flèche par fort vent, aucun ne bouge sans vent. Les tests `Evolution.Environnement.VentDesPlantes` et `Evolution.Interface.Monde` tiennent la force, le sens, la douceur, la case lue et ce que reçoit la carte graphique.

<a id="mesure-v1"></a>

### La mesure du 31/12/2026

![À gauche la flore du jeu, à droite l'essai, photographié avant de passer à Nanite : forêt de près et à mi-hauteur, prairie à mi-hauteur, orbite](Univers/essai_arbres.jpg)

Temps moyen par image, en millisecondes. Le repère est **6,94**. « Hasard » : le plus grand écart entre deux passages d'une même flore dans cette vue ; une différence plus petite ne veut rien dire.
« Nos niveaux » : quatre versions de chaque arbre faites d'avance par le code (5 500, 1 000, 600 puis 200 triangles), retirées depuis. « Sans vent » et « Ombres mobiles » sont mesurés avec elles.

| Vue | Flore du jeu | **Nos niveaux** | Nanite | Sans vent | Ombres mobiles | Hasard |
|---|---|---|---|---|---|---|
| Orbite | 5,61 | 5,61 | 5,70 | 5,52 | 5,60 | 0,25 |
| Forêt à mi-hauteur | 5,18 | 5,32 | 5,43 | 5,26 | 5,31 | 0,31 |
| Forêt de près | 4,83 | 5,15 | 5,10 | 5,06 | 5,15 | 0,28 |
| Prairie à mi-hauteur | 5,16 | 5,93 | 6,07 | 5,96 | 5,92 | 0,39 |
| Prairie de près | 4,43 | 4,52 | 4,52 | 4,49 | 4,56 | 0,38 |
| Forêt, la caméra avance | 4,95 | 5,62 | 5,78 | 5,76 | 5,81 | 0,86 |
| Prairie, la caméra avance | 4,56 | 4,85 | 4,96 | 4,87 | 4,87 | 0,29 |

- **À arbres égaux, Nanite et nos niveaux coûtent le même temps** : de −0,05 à +0,11 ms dans les trois vues, moins que le hasard.
- **La prairie dense coûte 0,8 ms à mi-hauteur**, le plus gros poste de l'essai, et presque rien de près, où le tapis d'herbe existait déjà.
- **Le vent coûte moins de 0,1 ms**, des ombres qui le suivent 0,2 au plus.

**Le prix des triangles.** Mêmes arbres, avec plus de feuilles. Le nombre est celui d'un grand feuillu, de près.

| Vue | Nos niveaux, 5 500 | Nos niveaux, 10 600 | Nos niveaux, 18 300 | Nanite, 5 500 | Nanite, 10 600 | Nanite, 18 300 |
|---|---|---|---|---|---|---|
| Orbite | 5,61 | 5,70 | 5,62 | 5,70 | 5,99 | 6,34 |
| Forêt à mi-hauteur | 5,32 | 5,29 | 5,22 | 5,43 | 5,73 | 6,01 |
| Forêt de près | 5,15 | 5,59 | 6,43 | 5,10 | 5,19 | 5,47 |
| Prairie à mi-hauteur | 5,93 | 5,95 | 6,05 | 6,07 | 6,08 | 6,24 |
| Prairie de près | 4,52 | 4,56 | 4,41 | 4,52 | 4,59 | 4,41 |
| Forêt, la caméra avance | 5,62 | 6,70 | 7,40 | 5,78 | 5,98 | 6,55 |
| Prairie, la caméra avance | 4,85 | 4,97 | 4,99 | 4,96 | 4,96 | 4,90 |

- **À 10 600 triangles, Nanite reste sous 6,1 ms partout**, et régulier : 5,9 à 6,0 ms à chaque passage en forêt, la caméra avançant. C'est 0,2 à 1,0 ms de plus que la flore du jeu.
- **L'essai d'aujourd'hui**, à 10 000 triangles, fait 5,74 ms depuis l'orbite, 5,47 et 4,76 en forêt, et 6,05 au plus, dans la prairie à mi-hauteur.
- **Alléger ne rapporte presque rien** : descendre à 5 500 triangles rend 0,3 ms au plus. Même 18 300 tiennent, à 6,6 ms au plus.
- **Nos niveaux, eux, devenaient irréguliers** : à 10 600 triangles, un passage donnait 6,0 ms et un autre 7,6.
- **À l'œil, 5 500 et 10 600 triangles se ressemblent** : les feuilles sont seulement plus serrées.

**Comment c'est mesuré.** `Evolution.Performances.Arbres`, dans le jeu ([commande](../TESTS.md#ligne)), ordinateur libre, 1600 × 900, RTX 5070 Ti, 2 000 animaux, quatre secondes par vue après trois de mise en place. Dans
chaque vue, toutes les flores se suivent, à l'aller puis au retour. Moyenne de quatre passages, de deux pour les 18 300 triangles.

- **C'est le pire des cas** : avant chaque vue, le test fait pousser l'herbe partout au plus haut et une forêt pleine autour du plus grand bois. Dans une partie ordinaire, les 2 000 animaux ont presque tout brouté : l'herbe y reste en moyenne
  entre 5 et 17 % de son maximum, et la prairie des images ne se voit que par endroits.
- **Densité de fleurs** : jusqu'à 13 par mètre carré au plus vert, contre 10 au premier plan de l'image de la plaine (comptées dans `scene_close.py`).
- **Limites** : ces temps comprennent ceux de l'éditeur, comme les autres mesures faites par les tests. Ni le paquet livré ni une carte graphique plus modeste n'ont été mesurés.

**Voir la même planète que la mesure** : `evo.PlantGrowthScale 8`, `evo.NewGame 8919 free`, `evo.Skip 5`, puis une forêt, `evo.Podium 10 0.1 forest`. [Montrer une autre flore](FLORE.md#essai) que celle du jeu.

<a id="mesure-v4"></a>

### Petites plantes et pierres : ce qu'elles coûtent

Mesuré le 1/1/2027 comme les arbres, dans une même partie : la flore du jeu, puis l'essai avec des buissons, des fleurs, des pierres et de l'herbe de plus en plus détaillés, tous allégés par Nanite.

| Triangles | Buisson | Pierre | Fleur | Touffe d'herbe | Herbe du tapis | Plaque d'herbe | Nappe de fleurs |
|---|---|---|---|---|---|---|---|
| Simple | 4 886 | 900 | 291 | 200 | 110 | 1 200 | 2 328 |
| Double | 9 750 | 1 800 | 567 | 400 | 220 | 2 400 | 4 536 |
| Quadruple | 18 758 | 3 600 | 984 | 800 | 440 | 4 800 | 7 872 |

Millisecondes par image, 6,94 au plus. « Hasard » est l'écart entre deux passages de la même flore.

| Vue | Flore du jeu | Simple | Double | Quadruple | Hasard |
|---|---|---|---|---|---|
| Orbite | 6,19 | 6,05 | 5,96 | 5,99 | 0,11 |
| Forêt à mi-hauteur | 6,05 | 6,13 | 6,12 | 6,15 | 0,12 |
| Forêt de près | 5,67 | 5,70 | 5,70 | 5,71 | 0,09 |
| Prairie à mi-hauteur | 5,70 | 5,35 | 5,36 | 5,59 | 0,22 |
| Prairie de près | 5,37 | 5,48 | 5,50 | 5,56 | 0,22 |
| Forêt, la caméra avance | 5,86 | 5,80 | 5,81 | 5,85 | 0,18 |
| Prairie, la caméra avance | 5,58 | 5,69 | 5,67 | 5,67 | 0,05 |

- **Les triangles ne se sentent pas.** Du simple au double, aucune différence au-delà du hasard. Du simple au quadruple, 0,24 ms au plus, dans une seule vue.
- **À l'œil**, du simple au quadruple, les formes se ressemblent. Ce qui compte est l'image posée dessus et l'ombre entre les feuilles.
- **Le [budget](#6-budget-et-ordre) s'arrête donc au double.** Il reste de la place pour les animaux.
- **Limites** : deux passages par vue, sans fenêtre, avec des formes provisoires, toutes faites dans Blender, herbe comprise. Les familles à venir ajouteront des images et des matières : à mesurer à nouveau quand elles seront semées.

**Les modèles finis, famille par famille.** L'essai tout entier, mesuré de la même façon à chaque livraison, en millisecondes :

| Essai | Pire des sept vues | Moyenne des sept | Prairie à mi-hauteur | Une image sur cent y dépasse |
|---|---|---|---|---|
| Avant ce lot | 6,41 | 5,77 | 6,41 | 42 à 44 |
| Avec un buisson, un coquelicot et une pierre | 6,40 | 5,78 | 6,40 | 42 à 44 |
| Puis l'herbe | 6,00 | 5,61 | 5,30 | 7,2 |
| Puis les fleurs | 6,10 | 5,75 | 5,46 | 7,4 |
| Puis arbustes, sous-bois, cactus et pierres | 6,06 | 5,60 | 5,22 | 7,2 |
| **Tout, rivage et fonds marins compris** | **6,10** | **5,56** | **5,14** | **6,7** |
| *La flore du jeu d'alors, dans la même mesure* | *6,07* | *5,60* | *5,73* | *26,5* |
| **Dans le jeu**, récifs et grès à 6 000 triangles compris | **6,12** | **5,71** | **5,28** | **7,3** |
| *L'ancienne flore, en alternance avec la nouvelle une heure plus tôt (6,07 et 5,67 alors)* | *5,95* | *5,71* | *5,95* | *27,0* |

**L'herbe du générateur donnait des saccades**, que la moyenne ne montre pas : une image sur cent à plus de 17 ms au-dessus d'une prairie vue de mi-hauteur. Avec celle de Blender, le jeu ne les a plus.

**Vérifié sur une même planète**, l'ancienne flore puis celle du jeu (`evo.Visuals`) : aucune plante ni aucun aliment ne manque, et les quantités sont les mêmes, au hasard du tirage près : 1 192 et 1 219 pierres, 2 823 et 2 783 buissons, 181 et 192 cactus,
1 303 et 1 311 fruits, 565 et 580 varechs, 7 538 et 7 530 épis. Les fleurs isolées passent de 1 194 à 1 336, avec celles de la toundra.

<a id="recifs"></a>

**Les récifs.** Le propriétaire a demandé plus de coraux le 1/1/2027. Sur cette planète, il y en avait une quarantaine au départ, certains dans des lacs, et plus aucun au bout de dix minutes : le climat du bac à sable y refroidit de 14 °C, et ils demandaient 16 °C.

- **1 707 au départ, 761 après le refroidissement.** Chaque case de mer claire en porte quinze : dix coraux au-dessus de 10 °C, cinq éponges, anémones ou gorgones au-dessus de −2 °C.
- **Près des côtes et des îles**, sur un fond de 1,60 m au plus, pour que la mer garde son dégradé au large. Semés jusqu'à 1,90 m, ils mouchetaient toute la mer, vue de l'orbite.
- **Toujours sous l'eau**, et jamais dans un lac (**Reef**), où poussent les nénuphars. Là où la mer est basse, un corail reste petit. Le test `Evolution.Interface.Monde` y veille.
- **L'eau les teinte de vert dès un mètre de fond.** Leurs couleurs ne se voient qu'au bord, en attendant l'eau claire du lot M2.

<a id="mesure-v5"></a>

### Aliments et plantes du joueur : ce qu'ils coûtent

Mesuré le 1/1/2027 comme les petites plantes : la flore du jeu, la même avec ses anciens cactus partout, puis l'essai avec un blé, des pommes et un cactus juteux de plus en plus détaillés. Le cactus y couvre toutes les terres, comme si le joueur en
avait planté partout : trois par case.

| Triangles | Pied de blé | Bouquet de pommes | Cactus juteux |
|---|---|---|---|
| Simple | 1 795 | 316 | 1 671 |
| Double | 2 270 | 682 | 2 699 |
| Quadruple | 4 540 | 1 606 | 7 035 |

Millisecondes par image, 6,94 au plus. « Hasard » est l'écart entre deux passages de la même flore.

| Vue | Flore du jeu | Anciens cactus partout | Simple | Double | Quadruple | Hasard |
|---|---|---|---|---|---|---|
| Orbite | 6,02 | 6,03 | 5,96 | 5,94 | 5,97 | 0,10 |
| Forêt à mi-hauteur | 6,22 | 6,25 | 6,30 | 6,24 | 6,29 | 0,08 |
| Forêt de près | 5,71 | 5,71 | 5,62 | 5,62 | 5,63 | 0,26 |
| Prairie à mi-hauteur | 5,62 | 5,54 | 5,54 | 5,55 | 5,62 | 0,07 |
| Prairie de près | 5,55 | 5,83 | 5,79 | 5,75 | 5,66 | 0,28 |
| Forêt, la caméra avance | 5,86 | 5,89 | 5,94 | 5,82 | 5,79 | 0,35 |
| Prairie, la caméra avance | 5,72 | 5,76 | 5,68 | 5,68 | 5,71 | 0,13 |

- **Là encore, les triangles ne se sentent pas** : 5,80 à 5,86 ms en moyenne quel que soit le détail, 6,30 au pire. Le [budget](#6-budget-et-ordre) s'arrête au double : il reste de la place pour les animaux.
- **Ce qui compte pour l'œil est ailleurs.** Un pied de blé clairsemé disparaissait dans l'herbe, vu de mi-hauteur. Une gerbe serrée et claire s'y voit.
- **L'essai définitif, face au jeu** : 5,65 ms en moyenne contre 5,67, et 6,09 au pire contre 6,06. Les trois aliments ne coûtent rien de plus que ceux d'aujourd'hui.
- **Limites** : deux passages par vue, sans fenêtre, une seule carte graphique.

**L'essai complet**, passé depuis dans le jeu, avec tous les aliments et toutes les plantations : dans une partie ordinaire, puis avec les sept plantations partout où leur climat le permet, ce qu'un joueur ne fera guère.

| Vue | Jeu | Essai | Jeu, tout planté | Essai, tout planté | Le même, sans l'ombre des fourrés et des saules nains |
|---|---|---|---|---|---|
| Orbite | 6,04 | 5,96 | 6,05 | 5,91 | 5,92 |
| Forêt à mi-hauteur | 6,07 | 6,05 | 6,13 | 6,76 | 6,28 |
| Forêt de près | 5,58 | 5,62 | 5,62 | 5,63 | 5,59 |
| Prairie à mi-hauteur | 5,17 | 5,22 | 5,24 | 5,83 | 5,30 |
| Prairie de près | 5,11 | 5,18 | 5,17 | 5,21 | 5,26 |
| Forêt, la caméra avance | 5,79 | 5,90 | 5,80 | 6,11 | 5,79 |
| Prairie, la caméra avance | 5,33 | 5,41 | 5,39 | 5,53 | 5,49 |

- **Dans une partie ordinaire, l'essai ne coûte rien de plus** : 5,62 ms en moyenne contre 5,58, et 6,05 au pire contre 6,07. Une fois dans le jeu, anciens modèles retirés : 5,59 ms en moyenne, 6,00 au pire.
- **L'ombre des fourrés et des saules nains se paie quand il y en a partout**, environ 10 000 plantes : 0,5 ms de plus à mi-hauteur, et une image sur cent à 26 ms au-dessus d'une prairie. Le propriétaire les veut (section 7), le jeu d'aujourd'hui n'en a pas.
  La moyenne reste sous 6,94 ms, mais il n'y aurait alors que 0,2 ms pour les animaux : à reprendre avec eux (A6) si un monde très planté saccade.

**Une plante ne clignote pas sous un troupeau.** Sous 2 000 animaux, le stock d'une case monte et descend sans cesse : 150 plantes sur 1 770 passaient quatre fois ou plus d'entières à mangées en huit secondes, jusqu'à quinze fois pour une seule. Une plante mangée attend donc qu'il revienne
un cinquième de plus de son aliment (`RegrownMargin`) : une seule change encore quatre fois. Dans une partie ordinaire, aucune ne le faisait.

<a id="reste-arbres"></a>

### Ce qui reste pour les vrais arbres

- **Leur vent s'arrête trop près de la caméra.** Filmé le 1/1/2027 sur un chêne du jeu, par grand vent : un tiers de l'image bouge à 6 et à 10 m, un sixième à 14 m, plus rien à 22 m. Il devait faiblir entre 30 et 48 m. `MF_PlantWind` compte la distance
  en hauteurs d'un modèle de 100 unités, la taille de ceux du générateur, alors qu'un arbre de Blender en fait 300 à 400. Une ligne de cette fonction à changer, aucun arbre à retoucher. *À corriger plus tard, décidé par le propriétaire le 1/1/2027.*

## 9. Reprendre ce travail

Une session par lot, dans l'ordre de chaque série. Les séries V et A touchent des fichiers différents : deux sessions peuvent avancer en même temps. La série M vient après V.

**On mesure avant de modeler** : V1 avant V2, A1 avant A2. Une session sans Unreal prépare le lot de mesure et laisse une seule commande à lancer sur le PC ; elle ne passe pas aux modèles finis.

| Fait | Lot | Contenu | Unreal nécessaire |
|---|---|---|---|
| [x] | P1 | Les animations des corps : regardées en mouvement dans le jeu, corrigées, mesurées, et validées par le propriétaire le 30/12/2026 ([comment elles marchent, ce qui les contrôle](../PLANS_DU_CORPS.md#mouvement)) | Oui |
| [x] | B1 | Le passage de Blender à Unreal en une seule commande, fait le 30/12/2026 avec les 35 pièces provisoires, leurs mèches repliées sur leur racine, et un chêne : retouche, relance sans changement et refus vérifiés, un animal au repos identique des deux côtés. Étendu le même jour à [n'importe quel décor](PASSAGE.md#decors), avec ses matières et ses images : les 48 modèles des maquettes y passent sans aucun réglage ([le guide](PASSAGE.md)) | Oui |
| [x] | V1 | **Mesurer les arbres et la prairie** avec des formes provisoires, fait le 31/12/2026 : vent de la simulation, ombres figées, et une prairie aussi dense que l'image de la plaine là où l'herbe est haute. [Mesures](#mesure-v1), puis choix du propriétaire : **Nanite, 10 000 triangles par arbre**. Nos niveaux de détail sont retirés de la commande et de l'essai, passé depuis dans le jeu (V3 et V4) | Oui |
| [x] | V2 | **Modeler les arbres dans Blender**, 10 000 triangles au plus chacun, fait et validé par le propriétaire le 31/12/2026 : [quatre arbres pour chacune des neuf essences](#variantes), et un grand chêne en plus pour la canopée | Non |
| [x] | V3 | **Semer les vrais arbres**, fait et validé par le propriétaire le 31/12/2026 : [la scène d'essai](PASSAGE.md#scene), où un modèle de Blender se voit comme dans le jeu, puis [les arbres et leur vent dans la flore du jeu](#semer), mesurés et [vérifiés](FLORE.md#6-vérifier). Chaque arbre a ensuite reçu [son climat](#semer), que le propriétaire doit encore voir. Les formes provisoires, les anciens arbres du générateur et leurs recettes sont retirés | Oui |
| [x] | V4 | **Les petites plantes, les pierres et les fonds marins**, modelés dans Blender, un fichier par famille, puis semés dans le jeu, fait et validé par le propriétaire le 1/1/2027 : [un seul chemin pour tous les modèles](PASSAGE.md#decors), 129 modèles dans leur [budget](#6-budget-et-ordre), [mesurés](#mesure-v4), [chacun à la place de l'ancien](#aucune-plante-du-jeu-ne-disparaît), et des [récifs](#recifs). Les anciens modèles du générateur, leurs recettes, leur code et l'essai sont retirés | Oui |
| [x] | V5 | **Les plantes à manger et celles que le joueur plante**, fait et validé par le propriétaire le 1/1/2027 : [trois formes de chaque, entières et mangées](#ce-que-les-animaux-mangent), branchées sur [le stock de la case](FLORE.md#reste), et [mesurées](#mesure-v5). Les anciens modèles, leurs recettes et le générateur entier sont retirés : tout vient de Blender, sauf le nuage et les embruns | Oui |
| [x] | A1 | **Mesurer les animaux** avec les pièces provisoires, fait le 31/12/2026. La couleur de chaque animal arrive à la matière. Les animaux du jeu portent une seule peau, avec tous leurs gestes, à 2 000 et avec les arbres de l'essai. [Mesures](#mesure-a1) : Nanite l'emporte sur nos quatre niveaux de détail, retirés de la commande ; pièces côte à côte, mèches entières, places vides du quadrupède fermées d'avance. Éteint dans le jeu, `evo.WholeSkin 1` le montre. **Ce choix et le [budget d'une pièce](#6-budget-et-ordre) sont validés par le propriétaire** | Oui |
| [ ] | A2 | **Dans Blender** : le gabarit, avec ses huit places de membre par côté, des places sur la tête pour les sens, et ses raccords verrouillés. Puis une seule tête finie, avec ses mèches, comme la planche de référence de la section 4 : partir de `HEADS` (`evo_look.py`), la poser sur le raccord de la nuque, la montrer au propriétaire avant de continuer. *En cours : la taille des animaux est choisie et dans le jeu (1/1/2027, section 7) ; le [gabarit](#places-de-la-tete) est refait et [contrôlé sur cent animaux](#contrôles) (2/1/2027). Reste la tête* | Oui |
| [ ] | A3 | **Modeler les pièces dans Blender**, une famille par session et par fichier, sans limite de nombre, chacune avec ses mèches. Pattes et griffes d'abord, les plus courantes. Contrôle des raccords, assemblage d'au moins six animaux différents, images à l'appui | Non |
| [ ] | A4 | **Dans Unreal** : les gènes choisissent les pièces, de zéro à huit paires, et **chaque ligne du tableau des variantes (section 4) se voit** ; `MaxStubs` porté à 8 ; gestes, proportions, membres qui poussent ; éteint par défaut ; le test `Evolution.Creatures.Peau` pousse chaque gène à ses deux extrêmes, puisque l'étrange vient de là | Oui |
| [ ] | A5 | Pigments, motif de lignée découpé mèche par mèche, longueur des mèches selon `Fur`, plumes et écailles ; corne, voile, œil à pupille ronde ; pelage hérissé au froid | Oui |
| [ ] | A6 | Foule, os au loin, ombres et coût ; puis la peau par défaut et le retrait des anciennes pièces ; les portraits de l'interface prennent la même peau | Oui |
| [ ] | M1 | Sol de chaque biome : textures, sentiers, tapis de mi-hauteur | Oui |
| [ ] | M2 | Lumière, ciel, eau | Oui |
| [ ] | M3 | **Les huit biomes un par un** : mélange des plantes, couleurs du sol, pierres, eau, air, jusqu'à ressembler à l'image du biome (section 5). Envoyer au propriétaire la capture du jeu et l'image côte à côte. Puis saisons, météo et nuit | Oui |

**Si une mesure dépasse 6,94 ms par image**, gagner d'abord sur les os au loin et les ombres. Jamais sur le nombre de pièces ni sur les vraies feuilles sans l'accord du propriétaire.

**Pour la suite des animaux (A2 à A6).**

- **Modeler une seule version de chaque pièce**, complète, avec toutes ses mèches, [40 000 triangles au plus](#6-budget-et-ordre) : Nanite et la commande font le reste.
- **Une mèche est redessinée pour un quadrupède ordinaire.** Si le gabarit ou les proportions de cet animal changent (`WHO` dans `passage/animal.py`), relancer la commande suffit.
- **Au lot A4**, le choix des pièces selon les gènes remplace celui de `FEvoSkinCrowd::Dress`, qui suit l'espèce. Prévoir une version « long cou » des têtes, et ajouter à **Closed Trunks** les dispositions de pattes devenues courantes.
- **Au lot A5**, la longueur du poil (`Fur`) : trois longueurs par pièce, faites par la commande. Voir [les mèches](#les-mèches-dans-unreal). Les pointes des mèches doivent suivre le pigment de l'animal : encore crème pour
  tous, elles tirent vers le vert sous le ciel et cachent sa teinte.
- **Au lot A6**, supprimer la [saccade vue de l'orbite](#mesure-a1), et gagner sur le processeur : os des animaux lointains recalculés moins souvent, doigts et griffes confondus avec la paume. Depuis le lot A2, ses oreilles ajoutent deux
  pièces à chaque animal : 13 pour un quadrupède au lieu de 11.

**Au début.** Lire `CLAUDE.md`, cette section, puis seulement la section du lot : 4 pour A, 8 pour V, 5 pour M, et [le guide du passage](PASSAGE.md) pour tout modèle.

**Pendant.**

- Les modèles se font dans Blender, jamais par du code d'Unreal ; seules les formes provisoires des mesures font exception. Le fichier `.blend` est la source : aucun script ne réécrit un modèle qui existe.
- **Le C++ garde le cœur et la logique** : simulation, gènes, règles, choix des pièces d'après les gènes. **Pour le reste, prendre les outils fournis par Unreal** plutôt que d'écrire les nôtres : import, matières, dessin des
  foules, os, vent, allègement au loin, réglages dans des assets. Si l'un d'eux ne suffit pas, dire pourquoi en une phrase.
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
- **Mèches repliées sur leur racine et quatre niveaux de détail faits par nous**, pour les pièces d'animaux : essayés, mesurés et retirés le 31/12/2026. Nanite jette une mèche repliée, qui n'a plus de surface, et va plus vite que nos niveaux.
- **Un tronc couvert de longues lames** a d'abord été pris pour un défaut de Nanite. C'était notre calcul : à la racine de la queue, la colonne recule un peu, et tout le tronc se retrouvait écrasé sur un point. Un défaut qui va et vient
  à l'image se cherche dans les nombres (`Evolution.Creatures.Poses`).
