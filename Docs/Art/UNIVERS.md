# Refonte de l'univers 3D

Écrit le 23/12/2026. **Statut : choix faits par le propriétaire (section 7), plan à jour, lots à faire en section 9.
Depuis le 26/12/2026 : Blender produit les modèles 3D, des pièces d'animaux sans limite de nombre et des arbres entiers. Unreal assemble les animaux et sème les arbres. On mesure avant de modeler.**

Demande : garder le côté jouet, les couleurs vives et l'eau en dégradé ; une nature plus détaillée, texturée et luxuriante ; de belles lumières ; des animaux texturés, détaillés, cohérents avec le monde, toujours générés.

![La rive de référence, direction « vivante »](Univers/rive_vivante.jpg)

Toutes les images viennent de Blender (Cycles, calcul lent). Elles fixent une intention, pas un rendu Unreal garanti.

## 1. Ouvrir dans Blender, refaire ou modifier

Quatre fichiers à ouvrir dans Blender 5.3 (`Tools/Art/Blender/univers`, Git LFS, 129 Mo en tout). Ils s'ouvrent sur la caméra, en aperçu des matériaux ; F12 lance le
rendu final.

| Fichier | Contenu |
|---|---|
| `modeles.blend` | Les 30 modèles rangés par taille et 15 animaux, chacun avec son nom. Les animaux y ont encore leurs anciennes têtes |
| `rive.blend` | La rive de référence, direction « vivante », de jour |
| `planete.blend` | La planète vue de l'orbite (sol quatre fois plus léger que sur la planche) |
| `biomes.blend` | Les huit biomes, une scène chacun : la liste des scènes est en haut à droite de la fenêtre |

Dans les scènes, l'herbe, les fleurs et les arbres sont des copies semées. Pour en retoucher un, cocher la collection « Modèles semés » dans la liste à droite : les originaux
sont alignés derrière la caméra, et toute retouche change toutes leurs copies. Aucune image externe : toutes les matières sont calculées.

**Ces quatre fichiers sont des maquettes, fabriquées par les scripts.** Relancer un script avec `SAVE=` sur le même nom écrase les retouches faites à la main : enregistrer sa version sous un autre nom.
Les modèles du jeu auront leurs propres fichiers, dans `Tools/Art/Blender/animaux` et `Tools/Art/Blender/arbres` (sections 4 et 8), qu'aucun script n'écrase.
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
| `evo_pieces.py`, `scene_pieces.py` | Les pièces d'animaux à raccords communs et leur assemblage, de zéro à huit paires de membres (section 4) : `CHECK=45` contrôle ; `WHO=` un nom de `LIST=1` avec `OUT=` dessine, `BY=piece` en couleurs de pièces ; `WHO=any PAIRS=8 SEED=3` dessine un corps au hasard |
| `evo_skin.py`, `scene_skin.py` | Les os des animaux, et la peau d'un seul tenant essayée avant les pièces (section 4) : `CHECK=1` la mesure, `OUT=` la dessine |
| `evo_heads.py`, `scene_beasts.py` | Les têtes plus mignonnes et le pelage fin des animaux réalistes (section 4) : `WHO=` un nom de `LIST=1`, `VIEW=face` de près, `OLD=1` avec l'ancienne tête |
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
perd aucun travail, et les feuilles s'ajoutent ensuite de près. Depuis, le propriétaire a choisi de garder les feuilles jusqu'à la vue d'orbite (section 8).

L'idée de la direction « vivante » : **une seule écriture**. Une feuille, un brin, une touffe de poils et une écaille sont la même petite pièce pleine et
pliée. Le végétal et l'animal se répondent, et rien n'a besoin d'image transparente.

Planches à comparer, même terrain et même caméra : [vivante](Univers/rive_vivante.jpg), [peinte](Univers/rive_peinte.jpg), [sauvage](Univers/rive_sauvage.jpg) ; puis
[heure dorée](Univers/lumiere_doree.jpg), [nuit](Univers/lumiere_nuit.jpg), [brume](Univers/lumiere_brume.jpg), [hiver](Univers/lumiere_hiver.jpg). À d'autres hauteurs :
[planète](Univers/planete.jpg), [mi-hauteur](Univers/mi_hauteur.jpg), [au ras du troupeau](Univers/rive_de_pres.jpg). Le même arbre avec ses feuilles et en version peinte,
à trois tailles : [arbre_pres_et_loin](Univers/arbre_pres_et_loin.jpg). À la taille d'un arbre vu à mi-hauteur, les deux ne se distinguent plus.

![Trente modèles, tous générés](Univers/elements.jpg)

## 4. Les animaux : des pièces libres, une seule peau

> **Règles du propriétaire (23 et 26/12/2026).**
> 1. Un animal a une peau continue. On ne voit plus aucune forme posée sur une autre.
> 2. Tous ses composants en font partie : tête, pattes, mains, griffes, nageoires, ailes, cornes, carapace.
> 3. Ses gènes le génèrent : jamais un modèle unique, jamais un modèle par espèce.
> 4. Les modèles 3D sont faits dans Blender. Unreal s'en sert pour assembler l'animal selon ses gènes. Aucun export ni import à la main.
> 5. **Le nombre de pièces n'est pas limité**, et la peau recouvre bien l'animal, quelles que soient ses pièces.
> 6. **Les animaux sont réalistes, avec des têtes mignonnes.** Une seule direction pour tous, pas de dessin animé. **L'étrange vient de l'évolution**, jamais d'un modèle fait exprès.
> 7. **La refonte ne retire aucune variante.** Tout ce que les gènes savent faire doit se voir : de zéro à huit paires de membres, chacune patte, bras, aile ou nageoire, avec ou sans griffes, doigts et pouce.

**État : le principe marche dans Blender, avec 29 pièces provisoires et de vrais os, de zéro à huit paires de membres. Rien n'est encore dans le jeu, et le coût n'est pas mesuré.** Dans le jeu, les animaux sont encore des perles et des pièces posées.

### Une seule direction : des animaux réalistes, avec des têtes mignonnes

Décision du propriétaire (26/12/2026) : l'aspect réaliste reste, avec une vraie anatomie, un vrai pelage, de vraies écailles. **Les têtes deviennent plus mignonnes**, chez tous les animaux et tout au long de la partie. Pas de
dessin animé : ce n'est pas un jeu pour enfants.

![Six animaux réalistes, avec leurs nouvelles têtes](Univers/mignons.jpg)

**Planche validée par le propriétaire : c'est la référence pour toutes les têtes.** [La même bête avec son ancienne tête et la nouvelle](Univers/tete_douce.jpg). Le modèle à suivre est un vrai jeune animal : faon, girafon, chouette, triton, jeune reptile.

| Sur la tête | À éviter |
|---|---|
| Front rond, museau court, joues pleines | Tête énorme, corps de peluche |
| Yeux tournés vers l'avant, sombres et humides, pupille large, qui regardent vraiment quelque chose | Yeux géants, reflets dessinés, contours maquillés, joues roses, longs cils |
| Paupières douces, aucun sourcil froncé | Regard méchant, vide ou écarquillé |
| Poil court et fin sur la face, plus long aux joues et au cou | Grosses touffes en éclats |
| Petite truffe humide, coins des lèvres un peu relevés | Sourire dessiné |

- **C'est du visuel seulement** : la simulation ne change pas.
- **Chaque gène de la tête reste lisible** : bec, crocs, museau allongé, cornes, taille des yeux (`Vision`). Chasseur, mangeur de graines ou nageur, tous suivent les mêmes règles.
- Pigments naturels.
- Une tête tient en une vingtaine de nombres (`FACES` dans `evo_heads.py`) : de quoi régler vite une allure avant de modeler les pièces.

**L'étrange, c'est l'évolution qui l'apporte** (décision du propriétaire, 26/12/2026). Aucun modèle n'est fait exprès pour être bizarre : les têtes restent mignonnes partout, et ce sont les gènes qui étirent, raccourcissent ou
multiplient le reste. Cette planche, dessinée avant ce choix, donne une idée d'où cela peut mener :

![Six animaux étranges, dans la même lumière](Univers/wtf.jpg)

- **Ce que cela demande aux pièces** : rester belles et fermées aux extrêmes des gènes, de zéro à huit paires de membres, avec le cou, le tronc, la queue et les pattes les plus courts comme les plus longs (`evo.TestSkin`, lot A4).
- **Jusqu'où vont les gènes aujourd'hui** : huit paires de membres ; un cou de 2,6 largeurs de corps, la moitié de celui de la planche ; des pattes de 2,2, moins de la moitié. Aller plus loin, c'est élargir ces bornes (`BodyPlan`
  dans `UEvoGenomeConfig`) : un choix de jeu, avec ses avantages et ses coûts à mesurer, à part de cette refonte.
- **Pas prévus** : yeux sur tiges, trompe géante, seconde tête. Aucun gène n'y mène.

Ces images sont une intention. Le pelage y compte jusqu'à 190 000 mèches par animal, bien trop pour le jeu : la version de près sera allégée et mesurée (lot A5), et au loin le pelage est dans la matière.

### Toutes les variantes du jeu restent possibles

Règle du propriétaire (26/12/2026) : la refonte change l'allure des animaux, **jamais le nombre de formes que l'évolution peut atteindre**. Ce que les gènes permettent aujourd'hui, relevé dans le code :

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
| Yeux, oreilles, museaux, antennes | 8 emplacements sur la tête, pas encore dessinés ; la phase 7 doit en faire varier le nombre et la place | Des places sur la tête, comme sur le tronc : à prévoir dans le gabarit (lot A2), **pas encore essayé** |

- **Où lire ces limites** : `EvoCapAppendagePairs`, `EvoCapDigits` et `EvoCapSenseSlots` dans `EvoTypes.h`, `FEvoAppendageGene` dans `EvoBodyGraph.h`. Le module `Legs`, lui, s'arrête à 4 :
  il ne décrit que les corps dont la structure n'a jamais muté. Dès la première mutation de structure, c'est le graphe du corps qui compte.
- **Une limite d'aujourd'hui à ne pas recopier** : le dessin actuel montre au plus quatre des paires qui ne portent pas, bras, ailes ou bourgeons (`FEvoBodyPlan::MaxStubs`). La peau les montre toutes : passer cette limite à 8 au lot A4.
- **Griffe et doigt sont deux choses.** Une griffe pousse sur n'importe quel bout de membre ; une main, c'est trois doigts au moins et un pouce. Au lot 7D-1, aucune main n'était apparue en 30 minutes dans les parties ordinaires :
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
- **Couleur et motif se calculent d'après la place sur le corps, jamais d'après la pièce** : ils traversent les raccords sans coupure.
- **Un membre qui pousse naît tout petit sur le flanc**, à l'intérieur de son raccord, puis ses os le font grandir.
- **La chair a un raccord, la corne est plantée.** Cornes, griffes, sabots, plaques et carapace sortent d'un bourrelet de peau. Dans l'essai, oreilles, nageoires et ailes sont encore plantées : leur donner un raccord.

### L'essai

Fait hors d'Unreal le 26/12/2026, avec les limites d'un vrai maillage à os : huit os par sommet au plus, des poids fixes, et rien d'autre que les os pour bouger la peau.

| Mesure | Résultat |
|---|---|
| Pièces | 29 : 5 troncs, 5 queues, 6 têtes de la planche validée, 4 membres, 8 mains et pieds, 1 bouchon. 5 à 24 os chacune |
| Assemblages possibles | 150 000 à deux paires de membres, 160 000 milliards à huit, sans compter les proportions, les griffes, les pouces, les palmes ni la place des membres |
| 180 animaux tirés au hasard, 20 pour chaque nombre de paires de 0 à 8, dans toutes les postures | Aucun bord ouvert, aucun écart aux raccords. La peau y plie moins qu'ailleurs : 3 degrés d'un triangle à l'autre, contre 3 à 9 |
| Écart moyen avec une peau faite exprès pour chaque corps | 2 à 10 % du rayon du corps jusqu'à trois paires, 6 à 13 % au-delà ; environ 1 % de surface retournée au plus |
| Paire de pattes à 4, 15, 35 et 60 % de sa taille | 5 % d'écart moyen, sans trou |
| Pièces abîmées exprès : un sommet déplacé, un trou, une queue trop courte | Refusées toutes les trois, avec la raison |

**Dans `Tools/Art/Blender/univers`** : `evo_pieces.py` fait le mannequin, les raccords et les pièces, refuse celles qui ne vont pas (`lock`), donne leur place aux membres (`sit`) et assemble (`assemble`). Une ligne de plus dans
ses listes donne une pièce de plus. `scene_pieces.py` contrôle (`CHECK=45`, une minute) et dessine (`OUT=`, `BY=piece`).

**Avant cela, une peau d'un seul tenant** (`evo_skin.py`, 23/12/2026) : les six corps [de cette image](Univers/une_peau.jpg) portent exactement les mêmes sommets. Elle a donné les os et la plupart des règles ci-dessous. Mais chaque nouvelle
forme y alourdit tous les animaux : elle ne sert plus que de point de départ, et peut-être de version lointaine.

Règles à garder pour les pièces et leurs os :

1. **Un raccord se place où la forme est simple.** Sur un tiers du rayon du corps, de chaque côté, la pièce garde la forme et les poids du mannequin : la colonne seule, ou le tibia seul à la cheville.
2. **Le mannequin a une grosse tête et de grosses mains** : le modèle y gagne du détail, et les os les ramènent à leur taille.
3. **Ses membres sont à mi-chemin entre pendants et levés**, pour servir autant à marcher qu'à grimper ou à voler.
4. **Les os du tronc suivent les membres** : une place occupée est là où son membre commence, aussi large que lui ; les places vides se partagent le reste.
5. **Colonne : toujours 12 os pour la queue, 17 pour le tronc (deux par place de membre), 7 pour le cou.** Trois os voisins se partagent chaque point. Celle du jeu recule un peu à la base de la queue : sauter ces points.
   Dans un virage serré, chaque os suit la direction moyenne sur une épaisseur de corps.
6. **La tête ne tient que ce qui est devant la nuque ; les os du cou se partagent le cou visible.** S'il n'en reste presque rien, ils s'épaississent. Sinon, la peau fait une collerette.
7. **Un os de membre tourne au plus court** depuis un membre qui pend. Calculé sur un axe fixe, un bras se vrille en passant à l'horizontale.
8. **Un voile tient à des rayons** : un os par rayon, posé sur le membre ou sur le dos, aussi long que le voile. Longueur nulle, plus de voile.
9. **Aucun bord ouvert ne veut pas dire aucun trou** : un membre naissant avait creusé un cratère que ce contrôle ne voyait pas. Mesurer aussi la surface retournée, et regarder l'image.
10. **Le pelage se fait avec sa pièce et suit les mêmes os.** Dans l'essai, des poils plantés après coup sur la peau étirée passaient dessous : des bandes nues traversaient le dos.

- **À surveiller** : un pli doux derrière la tête quand le cou est très court ; une aisselle un peu creuse quand un bras se lève haut ; entre deux paires très serrées, les cuisses se touchent au lieu de se fondre l'une dans l'autre.
- **La lumière sur une peau très étirée**, à regarder au lot A1 : les os étirent les pièces, et la direction de la surface qu'ils donnent s'écarte alors de la vraie, de 9 degrés en moyenne sur le tronc de l'essai, 12 si l'étirement
  n'est pas compensé. D'après [le support d'Epic](https://forums.unrealengine.com/t/pose-asset-does-not-seem-to-affect-world-normals/2659398), Unreal ne la recalcule pas par défaut, et la recalculer pièce par pièce ferait une ligne aux raccords.
- **Pas essayés** : mâchoire qui s'ouvre, paupières, lèvres, antennes, barbillons, toupet, membrane de plané, pelage modelé avec les pièces, places pour les sens sur la tête. Et tout ce qui demande Unreal : coût, allègement, lumière.

### Tous les composants

| Composant | Ce qui le pilote dans le jeu | Dans la peau | Essayé |
|---|---|---|---|
| Tronc, poitrail, ventre, bosse | `Size`, `BodyLength`, `ColdTolerance`, `LungCapacity`, `DroughtTolerance` | Chair, os de la colonne | Oui |
| Cou, queue, toupet | `NeckLength`, `TailLength`, module `Tail` | Chair, os de la colonne | Oui, sauf le toupet |
| Tête : crâne, museau, mâchoire, joues, arcades, lèvres, narines | `Browsing`, `Insectivory`, `Lichenivory`, `Succulence`, régime | Chair ; os du crâne, du museau et de la mâchoire : la bouche s'ouvre | Oui, bouche fermée |
| Bec, crocs | `Granivory`, régime | Corne | Oui, plantés |
| Yeux, paupières | `Vision`, emplacements de sens du graphe, régime pour la pupille | Œil dans son orbite ; paupières à os, qui clignent | Œil oui, paupières non |
| Oreilles | `HeatTolerance`, emplacements de sens | Voile épais, deux os | Oui, raccord à faire |
| Antennes, barbillons | module `Sensors`, `Fungivory` | Tiges fines de chair | Non |
| Cornes | module `Horns` | Corne, base fondue dans le crâne | Oui |
| Épaules, hanches, pattes, bras | graphe du corps, jusqu'à huit paires (`Position`, `Growth`, `Robustness`), `Proportions` ; module `Legs` tant que la structure n'a pas muté | Chair ; deux os et une cheville par membre | Oui |
| Pieds, sabots, coussinets | bout du membre à zéro doigt | Chair et corne | Oui |
| Mains, doigts, pouce | `Digits` (0 à 5), `Opposition`, `Dexterity` | Une pièce par nombre de doigts et par forme ; doigts articulés, le pouce se tourne par degrés | Oui |
| Griffes | `Claw` de chaque membre, module `Claws` | Corne au bout de chaque doigt, de rien à très longue, sur toutes les mains et tous les pieds | Oui |
| Ailes | `Vane` de chaque paire, identité `Wing` | Voile du membre au flanc, qui se plie | Oui, raccord à faire |
| Membrane de plané | module `Membrane` | Voile entre pattes avant et arrière | Non |
| Nageoires, palmes | module `Fins`, `Webbing` de chaque membre, identité `Fin` | Voile à rayons : dos, queue, entre les doigts | Oui, raccord à faire |
| Carapace | module `Shell` | Corne, bord fondu dans la peau | Oui, bord à fondre |
| Plaques du dos | `Defense` | Corne, deux rangées | Oui |
| Poils, écailles, peau humide | `Fur`, nageoires | Deuxième couche de la même peau, pliée par les mêmes os, de près seulement | Non |
| Pelage hérissé, extrémités rougies | trait `Regulation` | Matière | Non |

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
| Membre | Cuisse, jambe, et les os du tronc autour de sa place | Articulations de la pose, graphe du corps |
| Main ou pied | Paume, deux par doigt, une griffe par doigt, une palme entre deux doigts | Bout du membre, `Digits`, `Claw`, `Webbing` |
| Aile, nageoires, membrane de plané | Un par rayon | `Vane`, `Fins`, `Membrane` |
| Carapace, plaques | Quatre chacune, sur le dos | `Shell`, `Defense` |

- **Chaque pièce n'emporte que ses os.** Le nombre total d'os d'un animal n'est donc plus une limite, même à huit paires. D'après [Epic](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-rendering-paths-in-unreal-engine),
  le chemin ordinaire accepte 256 os par section et huit os par sommet.
- **Un os présent dans deux pièces y reçoit la même valeur** : c'est ce qui tient les raccords fermés.
- Tous les os sont accrochés à une racine immobile : l'échelle de l'un n'en touche aucun autre.
- Au loin, doigts, griffes et palmes suivent la paume.

### De Blender à l'écran

| Étape | Où | Rôle |
|---|---|---|
| Gabarit | `Tools/Art/Blender/animaux/gabarit.blend`, à créer | Le mannequin, ses os et les raccords verrouillés, à chaque niveau de détail. On n'y touche plus une fois validé |
| Pièces | `Tools/Art/Blender/animaux/`, un fichier par famille : `tetes.blend`, `troncs.blend`… | Autant de pièces qu'on veut. La première version peut venir d'`evo_pieces.py` ; ensuite, aucun script ne réécrit une pièce, car le propriétaire a pu la retoucher |
| Contrôle | Début de la commande | Refuse une pièce dont le raccord a bougé et dit lequel (`lock`) : on ne peut pas casser la peau en retouchant |
| Passage | La même commande, une seule | Exporte depuis Blender et importe dans Unreal, sans rien faire à la main. Même chemin que les pièces d'aujourd'hui (`creature_export.py`, `UEvoCreatureArt`), avec un format qui garde les os et les poids : FBX ou glTF. Fait aussi le côté droit, en miroir |
| Choix des pièces | `DA_CreatureParts`, à créer | Quelle pièce pour quel gène, quel niveau, quel régime. Ajouter une tête : une pièce dans Blender et une ligne ici, sans code |
| Os, à chaque image | `EvoSkinPose`, sans rendu | Transpose `bones` (`evo_skin.py`) et `sit` (`evo_pieces.py`) : traduit la pose d'`EvoSkeleton::Build` et le phénotype en os. Tous les gestes restent : marche, nage, vol, broutage, prise, lutte. Vérifiable sans affichage |
| Dessin | `UEvoSkinCrowdComponent` | Toute la foule : un composant d'Unreal par pièce et par niveau de détail |
| Matière | `M_CreatureHide`, et sa variante à deux faces pour les voiles | Chair, corne, œil, voile, lus dans la couleur des sommets. Motif d'après la place sur le mannequin : U de la queue au nez, V autour du corps, bord sous le ventre |
| Comparaison | `evo.WholeSkin 0\|1` | Les anciennes pièces ou la peau dans la même partie, éteinte par défaut |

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
  `UpdateTrack` à chaque image, puis `SubmitChanges` ; la pose précédente s'y donne aussi. Couleur et motif passent par les données par instance. **La documentation ne dit rien du coût ni des limites : à
  mesurer au lot A1.** En secours : `UPoseableMeshComponent` pour les quelques dizaines d'animaux les plus proches, pièces actuelles au-delà.
- **C'est l'animal qui change de niveau de détail, jamais une pièce seule**, sinon une fente s'ouvre. Chaque niveau a ses propres raccords dans le gabarit. La page d'Epic ne montre aucun réglage du niveau par instance :
  le jeu choisit, en rangeant l'animal dans les composants de son niveau. Cible pour l'animal entier : 10 000 à 16 000 triangles de près, puis environ 4 000, 1 000 et 250. L'animal suivi reçoit en plus ses poils ou ses écailles.
- **Importer les normales et les tangentes, ne jamais laisser Unreal les recalculer** : chaque pièce les calculerait sans connaître sa voisine, et une ligne apparaîtrait au raccord.
- **Ce que la pose donne.** `FEvoSkeletonPose` contient la colonne (`SpineFirst`, `SpineNum` : place, épaisseur et hauteur de chaque section), la racine, l'articulation et le bout de chaque membre (`Marks`), et le
  repère de la tête. Il manque les doigts. Les animations, fusionnées ici le 23/12/2026, posent le corps en couches (`EvoSkeletonLayers.h`) : la peau lit la pose finie, donc les ressorts, les pas et les gestes la
  suivent sans rien de plus.
- **Une peau continue existe déjà, pour les portraits de l'interface** : `EvoStillBody` fond les volumes d'un corps immobile. Elle reste en place en attendant, mais ne sert pas de base : les modèles viennent de Blender.
- **La même peau partout.** Une fois la nouvelle peau choisie, les portraits la prennent aussi (`MakeStill`). Sinon l'animal de la fiche ne ressemblerait plus à celui du monde.

### L'ancien essai

Une première peau du tronc, faite sur la branche d'animation, en a été retirée le 23/12/2026, avant sa fusion ici : `evo.BodySkin`, `EvoSkin` et `M_CreatureSkinOnBones` n'existent plus. Elle reste lisible dans le commit `07083bc`.
**Elle n'a jamais été compilée avec Unreal** : la lire comme un brouillon.

| À reprendre | À laisser |
|---|---|
| `EvoSkin::PoseBones` : os réguliers, points qui reculent sautés, direction moyenne dans les virages (règle 5) | Un simple tube pour le tronc, le cou et la queue |
| Une racine immobile, tous les os accrochés dessous | `EvoCreatureSkinBuilder.cpp` : un maillage à os fabriqué par du code. L'import d'Unreal le fait |
| | Un composant par animal, limité aux plus proches |
| Un animal garde sa place d'une image à l'autre ; une place rendue reste cachée une image avant de resservir | La tête, les pattes et les organes dessinés à part, posés sur le corps |

### Couleurs, motifs et pelage

| Gène | Ce qu'on voit |
|---|---|
| Teinte de la lignée | Une famille de pigments naturels (dix familles autour du cercle) au lieu d'une couleur brute |
| `Pigment` | Du pâle au sombre |
| `Fur` | Longueur et densité des touffes, plus longues au cou. Proche de 0 : écailles, ou peau lisse et humide avec des nageoires. Sans nouveau gène |
| Régime | Museau, bec, crocs. Pupille large et ronde chez tous, pour un regard doux |
| **Nouveau** : motif de lignée | Taches, rosettes, rayures, plaques, selle : un marqueur neutre, hérité et muté comme la teinte. Aucun effet sur la survie |

Un motif est une planche commune en niveaux de gris, lue en U et V. Données à passer par animal : pelage, motif, ventre, genre et échelle du motif, contraste, longueur du
poil, écailles, humidité, graine. Un motif qui camoufle vraiment serait un autre gène, avec un avantage et un coût mesurés (`evo.TestTradeoffs`) : à décider plus tard.

Planches d'avant les nouvelles têtes, à regarder pour le pelage, les couleurs et les corps seulement : [seize traits sur le même corps](Univers/genes.jpg), [des os à la peau](Univers/os_a_la_peau.jpg), [six têtes](Univers/tetes.jpg),
[complet et allégé](Univers/animal_allege.jpg).

![Un seul générateur, douze corps](Univers/famille.jpg)

### Contrôles

- Dans Blender, au début de chaque passage : chaque pièce finit exactement par ses raccords, sans autre bord ouvert, avec huit os par sommet au plus ; sinon elle est refusée. Puis cent animaux au hasard, assemblés avec toutes
  les pièces, de zéro à huit paires : aucun bord ouvert, aucun écart, 1 % de surface retournée au plus.
- À écrire, `evo.TestSkin` : pour chaque ligne du tableau, pousser le gène du minimum au maximum. La peau doit changer au bon endroit, sans trou, sans triangle retourné, sans partie
  détachée. Même chose pour chaque ligne du tableau des variantes. Repères de l'essai : 2 à 13 % d'écart moyen, 1 % de surface retournée au plus.
- Les seize corps de `evo.TestGaits`, les corps au hasard de `evo.GalleryExtremes`, et `evo.TestCamera` : le rendu ne touche jamais la simulation.
- Coût à 2 000 animaux (`evo.FrameCost`) : pas plus cher qu'aujourd'hui.
- À regarder de près dans Unreal : les quatre raccords, sous une lumière rasante ; base de la queue, cou et tête, épaules et hanches ; corps très longs, queue presque nulle, membre qui pousse.

## 5. Le monde, élément par élément

| Élément | Dans Unreal | Où intervenir |
|---|---|---|
| Arbres, buissons | Arbres entiers faits dans Blender, plusieurs par essence ; Unreal les sème, varie taille et teinte ; vraies feuilles jusqu'à la vue d'orbite, avec nos propres niveaux de détail (section 8) | `Tools/Art/Blender/arbres`, `DA_Flora` |
| Vent | Direction et force lues dans la simulation, case par case ; léger, dans l'arbre et dans chaque feuille, seulement où on le voit (section 8) | `M_Foliage`, `M_Vegetation`, `M_Grass`, `UEvoVegetationComponent` |
| Mi-hauteur | Un étage de plus par case : plaques d'herbe, de fleurs et de cailloux, visibles jusqu'à 60 m environ (un rayon) | `UEvoVegetationComponent`, `DA_Flora` |
| Sol | Textures d'herbe, de terre, de sable, de roche et de neige à la place d'une partie du bruit calculé ; sentiers là où passent les troupeaux | `M_Terrain` |
| Eau | Garder le dégradé et les vagues ; ajouter filets de lumière, reflets, roseaux, nénuphars. Essayer le matériau Single Layer Water | `M_Water`, `DA_Flora` (source `Shore`) |
| Lumière | Soleil, ciel et brume de couleurs opposées, feuilles qui laissent passer la lumière. Pas de rebond (décision du 22/12/2026) | `AEvoSkyEnvironment`, matériaux |
| Nuages | Plus petits et doux, pour ne plus cacher le sol | `M_Cloud`, `UEvoCloudLayerComponent` |
| Neige, glace, brume | La simulation a déjà le froid, les saisons et la météo : les montrer sur les feuilles, l'eau et l'air | Champs de la phase 7E |
| Biomes | Modèles propres : grès et cactus, séracs, saules nains, récif, palmiers | Nouveaux modèles dans Blender, puis `DA_Flora` |

![Les huit biomes](Univers/biomes.jpg)

### Ce que propose Unreal 5.9, et ce qu'on en prend

D'après la documentation d'Epic, lue le 23/12/2026 :

| Outil | Ce que dit la documentation | Proposition |
|---|---|---|
| [Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US) (déjà actives) | Sans Nanite, la géométrie y coûte bien plus cher ; Nanite est conseillé même pour les petits maillages. Des niveaux de détail y sont alors indispensables. Un matériau qui déplace les sommets fait recalculer les ombres à chaque image ; une distance d'arrêt existe, et un réglage qui fige les ombres | Nos propres niveaux de détail, Nanite mesuré à côté, vent coupé au loin, ombres figées (section 8) |
| [Nanite Foliage](https://dev.epicgames.com/documentation/unreal-engine/nanite-foliage?lang=en-US) | Expérimental. Feuilles à transparence déconseillées. Ses voxels écrasent l'alpha des couleurs de sommets | Pas les voxels, trop récents. Nanite ordinaire est mesuré dans l'essai (section 8). Des feuilles pleines dans tous les cas |
| [Procedural Vegetation Editor](https://dev.epicgames.com/documentation/unreal-engine/procedural-vegetation-editor-in-unreal-engine?lang=en-US) | Expérimental, avec de gros changements possibles d'une version à l'autre : les plantes faites en 5.7 ne s'ouvrent pas en 5.8 | Non, trop changeant. Les arbres viennent de Blender |
| [Local Fog Volumes](https://dev.epicgames.com/documentation/unreal-engine/local-fog-volumes-in-unreal-engine?lang=en-US) | Sphères de brume, 32 par vue au départ, coût proche de celui d'une lumière dynamique, sans ombre. Sur un matériau transparent, calcul par sommet seulement | Oui, posées par le champ de brume de la simulation. Vérifier le raccord avec l'eau |
| [Single Layer Water](https://dev.epicgames.com/documentation/unreal-engine/single-layer-water-shading-model-in-unreal-engine?lang=en-US) | Diffusion, absorption, reflets, réfraction et ombres ; pas les filets de lumière | Un essai face à `M_Water` |
| [Instanced Skinned Mesh](https://dev.epicgames.com/documentation/unreal-engine/API/Runtime/Engine/UInstancedSkinnedMeshComponent?lang=en-US) | Données par instance ; le jeu peut fournir ses propres os. Rien sur le coût | Oui, pour toutes les pièces d'animaux, si le lot A1 le confirme |
| [Mutable](https://dev.epicgames.com/documentation/unreal-engine/mutable-skeletal-mesh-generation-in-unreal-engine) | Compose des personnages, animaux compris, dans l'éditeur ou en jeu. Sorti de bêta en 5.9 ([notes de version](https://dev.epicgames.com/documentation/unreal-engine/unreal-engine-5-9-release-notes?lang=en-US)) | En secours seulement : une peau par combinaison ne se partage plus quand il y a beaucoup de pièces (section 4) |
| [Nanite Assemblies](https://dev.epicgames.com/documentation/unreal-engine/nanite-assemblies?lang=en-US) | Un feuillage composé de pièces. Les outils qui aident à en créer sont expérimentaux | Non : nos arbres sont entiers |
| [MegaLights](https://dev.epicgames.com/documentation/unreal-engine/megalights-in-unreal-engine?lang=en-US) | Demande le lancer de rayons matériel, éteint dans ce projet | Non |

## 6. Budget et ordre

Repère : 6,94 ms par image (144 images/s). Mesuré le 22/12/2026 avec 2 000 animaux en 1600 × 900, RTX 5070 Ti : 2,8 ms de carte graphique, 3,6 à 4,2 ms par image.
**Aucun coût de cette proposition n'est mesuré** : Unreal n'était pas disponible dans la session qui l'a écrite.

L'ordre des lots est en section 9.

Règles qui ne bougent pas : le rendu ne touche jamais la simulation (`evo.TestCamera`), tout reste réglable dans des Data Assets, chaque gène reste visible.

## 7. Décisions du propriétaire (23 et 26/12/2026)

| Question | Choix |
|---|---|
| Direction | **Vivante de près, peinte au loin**. Précisé ensuite : le volume peint ne sert que depuis l'orbite |
| Couleurs des animaux | **Pigments naturels** : la teinte de la lignée choisit la famille de couleurs |
| Motifs | **Signature de lignée** : hérités, sans effet sur la survie |
| Taille des arbres | **Plus grands** : environ une fois et demie par rapport aux animaux |
| Nuit | **Lumineuse** : fleurs, champignons, lucioles |
| Première étape après l'essai | **Arbres et mi-hauteur** |
| Arbres | **Vraies feuilles**, avec nos propres niveaux de détail plutôt que la réduction automatique d'Unreal. **Nanite est essayé à côté** (section 8) |
| Vent | **Direction et force issues des variables de l'environnement**, jamais un effet à part. Léger dans les feuilles (section 8) |
| Animaux | **Une seule peau continue, tous les composants dedans** : aucune couture visible, aucune forme posée sur une autre, jamais un modèle unique (section 4) |
| Modèles 3D | **Faits dans Blender.** Unreal assemble les animaux selon leurs gènes et sème les arbres. Aucun export ni import à la main. Décision du 26/12/2026, à la place de « Unreal fabrique tout » (sections 4 et 8) |
| Allure des animaux | **Réalistes, avec des têtes plus mignonnes**, chez tous et tout au long de la partie. Pas de dessin animé : ce n'est pas un jeu pour enfants. Référence validée : `Univers/mignons.jpg` (26/12/2026, section 4) |
| Animaux étranges | **L'évolution s'en charge** : aucun modèle fait exprès pour être « wtf » (26/12/2026, section 4) |
| Pièces d'animaux | **Pas de limite de nombre**, et la peau recouvre bien l'animal. D'où les raccords communs (26/12/2026, section 4) |
| Variantes des animaux | **La refonte n'en retire aucune** : de zéro à huit paires de membres, pattes, bras, ailes ou nageoires, avec ou sans griffes, doigts et pouce (26/12/2026, section 4) |
| Arbres dans Blender | **Des arbres entiers**, plusieurs par essence, et non des morceaux à assembler (26/12/2026, section 8) |
| Ordre | **Mesurer avec des formes provisoires, puis modeler** (26/12/2026, section 9) |
| C++ et outils d'Unreal | **Le C++ garde le cœur et la logique. Pour le reste, les outils fournis par Unreal**, plus faciles à maintenir (26/12/2026, section 9) |

## 8. Les arbres : vraies feuilles et vent léger

![Volumes peints dès 50 m, ou feuilles jusqu'à l'orbite](Univers/feuilles_au_loin.jpg)

Dessiné hors d'Unreal, avec le vrai générateur et le vrai code de la matière. À droite, l'arbre garde ses feuilles partout, avec 6 % de triangles en moins dans cette vue et 17 % en moins à
mi-hauteur (36 m). Le gain vient du volume caché sous les feuilles : on peut l'alléger beaucoup, car on ne le voit plus.

### Des arbres entiers, faits dans Blender

Décision du 26/12/2026 : des arbres complets, et non des morceaux à assembler.

- **Dans Blender** (`Tools/Art/Blender/arbres/`, un fichier par essence, à créer) : 4 à 6 arbres complets par essence, puis buissons, touffes, fleurs et rochers. La première version vient d'`evo_flora.py` ; ensuite, on
  retouche l'arbre entier, tel qu'on le verra dans le jeu, et aucun script ne le réécrit.
- **Un arbre, c'est son bois, une feuille, et la place de chacune de ses feuilles.** Retoucher la feuille change tout l'arbre.
- **Dans Unreal** : à chaque emplacement, le jeu choisit un des arbres de l'essence, le tourne, et varie sa taille, sa largeur et sa teinte. Il sait déjà le faire (`Variants`, `WidthJitter`, `SizeFromGrowth` dans `DA_Flora`).
  Un arbre de plus : un modèle de plus, sans code.
- **Passage de l'un à l'autre** : la même commande que pour les animaux.

### Quatre niveaux de détail, faits par la commande

On ne modèle que l'arbre complet. La commande en tire les autres niveaux : elle garde les premières feuilles, plus grandes, puis passe au volume peint.

| Niveau | Distance | Feuilles | Triangles : feuillus | Conifères | Vent |
|---|---|---|---|---|---|
| 0 | Moins de 20 m | Toutes | 4 500 à 5 500 | 1 900 à 2 200 | L'arbre se balance, chaque feuille bat |
| 1 | 20 à 50 m | 42 %, 1,45 fois plus grandes | 800 à 1 070 | 880 à 1 010 | L'arbre se balance, le battement s'éteint |
| 2 | 50 à 130 m | 17 %, 2,25 fois plus grandes | 440 à 640 | 460 à 510 | Aucun |
| 3 | Vue d'orbite | Volume peint, réduit de moitié | 160 à 240 | 230 à 420 | Aucun |

Les triangles sont ceux de l'essai actuel, dont les arbres sont calculés par du code. **La mesure du lot V1 fixe le vrai budget, avant tout modèle fini.** Les distances valent pour un arbre moyen de 2,3 m ; ce sont des tailles à l'écran
dans les réglages (`LevelScreens`). Depuis l'orbite, une feuille mesure 2 à 3 pixels.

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
8. **À essayer si les ombres pèsent encore** : sortir la géométrie sans Nanite des pages grossières (`r.Shadow.Virtual.NonNanite.IncludeInCoarsePages 0`, nom donné par un forum).

### Le vent vient de la simulation

La direction et la force du vent des feuilles sont celles de l'environnement (règle du propriétaire, 23/12/2026).

- **Source.** `UEvoSimulationSubsystem::GetWind(Cell)` : un vecteur par case, direction et vitesse en cases par seconde. C'est déjà lui qui porte les planés, les odeurs et les feux. Il dépend des bandes de vent,
  de la saison, des tourbillons, du relief et de l'outil « Vent » du joueur. Aujourd'hui, `M_Vegetation`, `M_Grass` et `M_Foliage` s'agitent toujours de la même façon, sans lien avec ce vent : à remplacer.
- **Chemin.** Une petite texture, un point par case (64 × 41), réécrite seulement quand le champ change (`GetFieldStep(EEvoWorldField::Wind)`). Chaque plante y lit sa case : son numéro va dans le quatrième
  nombre de ses données par instance, qui vaut toujours 1 aujourd'hui. Rien n'est donc renvoyé arbre par arbre quand le vent tourne.
- **Ce qu'on voit.** Par temps calme, les feuilles bougent à peine. Quand le vent monte, elles battent plus et l'arbre penche sous le vent. Les rafales courent sur la forêt dans le sens du vent. Force pleine à
  0,45 case par seconde, comme les flèches de la carte du vent (`FullSpeed`). Déplacement borné à 8 unités.
- **Rythme.** Direction et force glissent vers leur nouvelle valeur en une seconde réelle environ. Le battement reste en temps réel, même à ×100.
- **Un seul vent** pour les arbres, l'herbe, les plaques et les fleurs. La pluie et l'orage (`Rain`, `Storm`) pourront ensuite renforcer les rafales.
- **Lecture seule.** L'affichage ne change jamais la simulation (`evo.TestCamera`).
- **À vérifier.** Les arbres penchent comme les flèches de la carte. L'outil « Vent » se voit dans les feuilles. Sans vent (`evo.Config Fields.Wind.BeltSpeed 0`, puis `ReturnSpeed` et `SwirlSpeed`), elles sont presque immobiles.

### Nanite, essayé à côté

D'après [Nanite Foliage](https://dev.epicgames.com/documentation/unreal-engine/nanite-foliage?lang=en-US) et
[Virtual Shadow Maps](https://dev.epicgames.com/documentation/unreal-engine/virtual-shadow-maps-in-unreal-engine?lang=en-US) :

| | Nanite | Nos niveaux |
|---|---|---|
| Ombres | Son point fort : les ombres virtuelles sont conçues pour lui, et bien plus chères sans lui | Il faut des niveaux légers et des ombres figées |
| Vent | Son point faible : d'après Epic, les sommets déplacés lui conviennent mal. Même remède que pour nous : vent coupé à 50 m, ombres figées | Une matière sans vent pour les niveaux lointains |
| Feuilles séparées | D'après Epic, des feuillages faits de triangles se simplifient mal au loin ; ses voxels y répondent, mais ils sont expérimentaux | Moins de feuilles, plus grandes : la couronne reste pleine |
| Travail | Un seul modèle par arbre, aucun changement de niveau à cacher | Quatre niveaux, faits par la commande |

Ce n'est donc pas une mauvaise idée, c'est une question de mesure. **Nos niveaux restent le choix de départ ; Nanite les remplace s'il est plus rapide à image égale** dans les trois vues. Mêmes arbres,
même vent, mêmes ombres figées des deux côtés, sinon la comparaison ne vaut rien.

### Mesurer d'abord, avec l'essai déjà écrit

Ses arbres sont calculés par du code : des formes provisoires, qui suffisent pour connaître le prix des feuilles, du vent et des ombres. **On l'adapte, on le lance, et seulement ensuite on modèle les vrais arbres**, dans le budget
trouvé.

`Tools\FoliageTrial.ps1` compile le projet, fabrique les modèles, mesure cinq fois trois vues à 2 000 animaux, prend vingt captures et affiche un tableau. Le jeu n'en dépend pas : tout est dans `Content/Foliage`, que Git
ignore, et se montre avec `evo.FloraSet`. Il date d'avant les choix ci-dessus : inutile de le lancer sans l'adapter.

À changer (lot V1) :

- `EvoFloraGenerator::BuildLevels` : les quatre niveaux du tableau, le volume caché léger. `DA_FoliageRecipes` : mêmes seuils à l'écran, 0,24, 0,095 et 0,036.
- Deux matières par modèle : `M_Foliage` avec vent, puis la même sans déplacement. `UEvoVegetationComponent` ne pose aujourd'hui que la première.
- Le vent lu dans la simulation, comme décrit plus haut.
- Les ombres figées, en réglage du type de flore.
- Les jeux à comparer : `Leafy` (tout ce qui précède), `Nanite` (toutes les feuilles, mêmes vent et ombres), `LeafyStill` (sans vent, pour connaître son coût) et `LeafyLive` (ombres qui suivent le vent, pour connaître le leur). Retirer seulement `Painted`.
- Les deux scripts `foliage_*.txt` et le tableau de `FoliageTrial.ps1`.

Au lot V3, les arbres de Blender remplacent ces formes provisoires. La matière, le vent, les réglages et les scripts de mesure restent ; le calcul des formes disparaît.

Déjà en place et gardé : arbres une fois et demie plus grands et deux fois moins nombreux, huit plaques d'herbe et deux de fleurs par case, couchées sur la pente, visibles jusqu'à 90 m. Réglages sans code :
`DA_FoliageRecipes` (nombre, longueur, largeur des feuilles, graines) puis *Generate Meshes* ; `M_Foliage` (ombre, lumière, chaleur, mousse, lumière à travers les feuilles, vent).
[Aperçu de cet essai](Univers/essai_arbres.jpg).

**Vérifié sans Unreal.** Les 84 modèles actuels du jeu sortent identiques, au bit près, de l'ancien et du nouveau générateur : à garder. La matière compile. L'étape de fabrication tourne avec des classes de
remplacement. **Pas vérifié** : la compilation avec le moteur, le coût, l'image dans le jeu.

**Lire le résultat.** Le repère est 6,94 ms par image dans les trois vues. Au-dessus, baisser le nombre de feuilles du niveau 0 ou relever les seuils, jamais supprimer les feuilles sans l'accord du propriétaire.

## 9. Reprendre ce travail

Une session par lot, dans l'ordre de chaque série. Après B1, les séries V et A touchent des fichiers différents : deux sessions peuvent avancer en même temps.

**On mesure avant de modeler** (décision du 26/12/2026) : V1 avant V2, A1 avant A2. Une session sans Unreal prépare le lot de mesure et laisse une seule commande à lancer sur le PC ; elle ne passe pas aux modèles finis.

| Fait | Lot | Contenu | Unreal nécessaire |
|---|---|---|---|
| [ ] | P1 | Compiler la branche fusionnée, puis vérifier les animations et les portraits (« Premier passage sur le PC », plus bas). À faire avant toute mesure | Oui |
| [ ] | B1 | Le passage de Blender à Unreal en une seule commande, essayé avec un arbre d'`evo_flora.py` et les 29 pièces provisoires d'`evo_pieces.py`. Un modèle retouché dans Blender arrive dans le jeu avec cette seule commande, rien n'écrase la retouche, et une pièce dont le raccord a bougé est refusée | Oui |
| [ ] | V1 | **Mesurer les arbres** avec des formes provisoires : adapter l'essai existant à la section 8 (quatre niveaux, vent de la simulation, ombres figées, Nanite à côté), le lancer, choisir entre nos niveaux et Nanite, fixer le budget de triangles | Oui |
| [ ] | V2 | **Modeler les arbres dans Blender**, dans ce budget. D'abord un seul arbre fini, montré au propriétaire. Puis 4 à 6 par essence, buissons, touffes, fleurs | Non |
| [ ] | V3 | **Les semer dans le jeu** à la place des formes provisoires : tailles, teintes, vent. Captures au propriétaire, puis flore du jeu (`beauty.txt`, `render_check.txt`, `frames_quick.txt`) | Oui |
| [ ] | A1 | **Mesurer les animaux** avec les pièces provisoires : 2 000 animaux, les trois vues, 25 puis 100 puis 200 pièces différentes ; une foule ordinaire, puis une foule à huit paires ; places vides bouchées ou fermées d'avance ; pièces côte à côte contre peau soudée ; os, niveaux de détail, ombres, couleur par animal. Vérifier de près qu'aucune ligne n'apparaît aux raccords, ni ombre fausse sur une peau très étirée. Fixer le budget d'une pièce | Oui |
| [ ] | A2 | **Dans Blender** : le gabarit, avec ses huit places de membre par côté, des places sur la tête pour les sens, et ses raccords verrouillés à chaque niveau. Puis une seule tête finie, réaliste et mignonne comme la planche validée de la section 4 : partir de `FACES` (`evo_heads.py`), la poser sur le raccord de la nuque, la montrer au propriétaire avant de continuer | Non |
| [ ] | A3 | **Modeler les pièces dans Blender**, une famille par session et par fichier, sans limite de nombre. Pattes et griffes d'abord, les plus courantes. Contrôle des raccords, assemblage d'au moins six animaux différents, images à l'appui | Non |
| [ ] | A4 | **Dans Unreal** : les gènes choisissent les pièces, de zéro à huit paires, et **chaque ligne du tableau des variantes (section 4) se voit** ; `MaxStubs` porté à 8 ; gestes, proportions, membres qui poussent ; éteint par défaut ; `evo.TestSkin` pousse chaque gène à ses deux extrêmes, puisque l'étrange vient de là | Oui |
| [ ] | A5 | Pigments, motif de lignée, corne, voile, œil ; puis poils et écailles de près | Oui |
| [ ] | A6 | Foule, niveaux de détail, ombres et coût ; puis la peau par défaut et le retrait des anciennes pièces ; les portraits de l'interface prennent la même peau | Oui |
| [ ] | M1 | Sol : textures, sentiers, tapis de mi-hauteur ; rochers et plantes basses faits dans Blender | Oui |
| [ ] | M2 | Lumière, ciel, eau | Oui |
| [ ] | M3 | Biomes un par un, avec leurs modèles faits dans Blender, puis saisons, météo et nuit | Oui |

**Si une mesure dépasse 6,94 ms par image**, gagner d'abord sur les niveaux de détail, les os au loin et les ombres. Jamais sur le nombre de pièces ni sur les vraies feuilles sans l'accord du propriétaire.

### Premier passage sur le PC (lot P1)

La branche contient depuis le 23/12/2026 l'interface terminée (`main`) et les animations de `claude/charming-newton-tbynam`. **Ces animations n'ont jamais été compilées avec Unreal ni vues en jeu.** Éditeur fermé, rien
d'autre sur la machine :

```powershell
.\Tools\Build.ps1
foreach ($s in "gaits", "motion_views", "podium_gestures", "camera_check", "frames_motion") { .\Tools\RunGame.ps1 -Offscreen -Script "Tools\Scripts\$s.txt" }
.\Tools\CaptureUI.ps1 -Checks interface_large
```

Les résultats sont dans `Saved\Logs\Tools`, les images dans `Saved\Screenshots\WindowsEditor\Evolution`.

| Contrôle | Ce qu'on attend |
|---|---|
| `gaits` | Toutes les lignes PASSED, y compris les « passing » : rien ne sursaute quand l'animal part, tourne, s'arrête, mange ou s'alarme. Ensuite, `Saved\Gaits\gaits.csv` remplace la référence `Tools\Fixtures\Witness\7C\gaits.csv` : les pas de rattrapage ont changé |
| `motion_views` | Contours nets sur les images `_on`, baveux sur les `_off` ; des flèches seulement sur `_arrows_on` |
| `podium_gestures` | Mains, bras et ailes bougent sans à-coup |
| `camera_check` | PASSED : le rendu ne touche pas la simulation |
| `frames_motion` | Coût des ressorts et du mouvement des pièces, à 2 000 animaux, orbite, mi-hauteur et sol. À noter dans le journal |
| `interface_large` | Portraits inchangés. Hors d'Unreal, ils sont identiques au bit près sur 16 000 corps |
| À l'œil, en jeu | Suivre un quadrupède, un bipède, un serpent et un nageur qui entre dans l'eau : départ, virage (la tête d'abord, la queue ensuite), arrêt, repas, alarme, mort. `evo.EasedPoses 0` remontre l'ancien mouvement |

Déjà vérifié hors d'Unreal : une pose ne diffère de celle de `main` que pendant un départ, un arrêt ou une entrée dans l'eau.

**Au début.** Lire `CLAUDE.md`, cette section, puis seulement la section du lot : 4 pour B1 et A, 8 pour V, 5 pour M.

**Pendant.**

- Les modèles se font dans Blender, jamais par du code d'Unreal ; seules les formes provisoires des mesures font exception. Le fichier `.blend` est la source : aucun script ne réécrit un modèle qui existe.
- **Le C++ garde le cœur et la logique** : simulation, gènes, règles, choix des pièces d'après les gènes. **Pour le reste, prendre les outils fournis par Unreal** plutôt que d'écrire les nôtres : import, matières, dessin des
  foules, os, vent, passage d'un niveau de détail à l'autre (avec nos propres modèles), réglages dans des assets. C'est plus facile à maintenir (propriétaire, 26/12/2026). Si l'un d'eux ne suffit pas, dire pourquoi en une phrase.
- Travailler et pousser sur `claude/dreamy-rubin-0thzgd`. Lire les autres branches si besoin, ne pas les modifier ni les fusionner sans accord.
- Tout reste éteint par défaut tant que le propriétaire n'a pas vu le résultat et choisi. Lui envoyer des images.
- Si Blender manque sur la machine, l'installer.
- Sans Unreal : vérifier ce qui peut l'être (formes, calculs, code de la matière), dire ce qui ne l'est pas, et laisser une seule commande à lancer sur le PC.
- Ne pas revenir sur la section 7. Un obstacle qui l'oblige se signale au propriétaire avant de coder autre chose.

**À la fin.** Cocher le lot s'il est compilé et vérifié, sinon noter « en cours : … ». Compléter les notes ci-dessous, le journal et la roadmap, puis commiter et pousser.

### Notes pour la suite

- 26/12/2026, décision : **la refonte ne retire aucune variante**. Le plan parlait de quatre paires de pattes au plus : une erreur, lue dans l'ancien module `Legs` ; les gènes en permettent huit, chacune libre. L'essai de pièces s'y
  arrêtait aussi. Il est refait de zéro à huit paires, avec les têtes validées, des griffes sur n'importe quel membre et des ailes sur n'importe quelle paire. Le tableau des variantes (section 4) sert de liste de contrôle au lot A4.
- 26/12/2026, décision : des animaux réalistes avec des têtes plus mignonnes, une seule direction. Elle remplace « mignons ou wtf » de la note suivante. Un premier exemple, trop jouet (yeux géants, joues roses), a été refusé net.
  Deux séries réalistes de six animaux ont suivi. **La mignonne est validée. Pour le « wtf », l'évolution fera le travail** : rien à modeler exprès.
- 26/12/2026, plus tard : le propriétaire trouve que les animaux manquent d'identité et les veut soit mignons, soit « wtf ». Inscrit en section 4 et au lot A2. Les mesures (P1, B1, V1, A1) n'en dépendent pas ; aucune image refaite.
- 26/12/2026, le soir : trois décisions du propriétaire, des arbres entiers, mesurer avant de modeler, aucune limite au nombre de pièces d'animaux. Pour la troisième, des raccords communs, essayés dans Blender avec 25 pièces
  provisoires (`evo_pieces.py`). Lots V et A refaits et renumérotés. Aucun code du jeu changé.
- 26/12/2026 : décision du propriétaire, Blender produit les modèles 3D et Unreal les assemble, animaux et arbres. Lots V et A refaits et renumérotés, lot B1 ajouté. Aucun code changé. La peau complète essayée le 23/12
  devient la solution de repli, et son code le point de départ des pièces.
- 23/12/2026 : la branche d'animation et `main` (interface terminée) sont fusionnées ici. L'animation reste à vérifier sur le PC : lot P1.
- 23/12/2026 : plan mis à jour, aucun code changé. Un arbre moyen occupe 0,13 de l'écran à mi-hauteur (36 m) et 0,036 depuis l'orbite : le commentaire de `LevelScreens` dans `EvoFloraRecipes.h` donne des valeurs un
  peu trop fortes.
