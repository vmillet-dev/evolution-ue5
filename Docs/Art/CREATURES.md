# Créatures : pièces et allures faites dans Blender

Le jeu assemble chaque animal à partir de son plan du corps (`EvoSkeleton::Build`, voir
[PLANS_DU_CORPS.md](../PLANS_DU_CORPS.md)) : une colonne de perles (queue, tronc, cou), une tête, des pattes à deux os
terminées par un pied, et les organes accrochés à ces os (cornes, oreilles, carapace, nageoires...). Les longueurs
viennent des gènes, donc chaque animal a les siennes : on ne modélise pas une espèce, on modélise des **pièces** que le
jeu étire et pose. Blender sert à faire ces pièces et la marche ; tout le reste (pieds posés sur le relief, ondulation,
équilibre, broutage, nage, plané) reste calculé par le jeu, avec ses réglages dans l'apparence (§6). Un geste nouveau se
dessine en courbes dans l'éditeur, sans code (§7).

Ces pièces sont celles d'aujourd'hui. La [refonte de l'univers 3D](UNIVERS.md) les remplacera par une seule peau continue, faite elle
aussi dans Blender et [importée d'une autre façon](PASSAGE.md) ; les gestes et les réglages de cette page resteront.

![Les 13 pièces fournies, rendues dans Blender](Creatures/08_pieces_blender.png)

| Où | Rôle |
|---|---|
| `Tools/Art/Blender/creatures.blend` | L'atelier : les pièces (collection `Export`) et le rig de marche (`GaitRig`, action `Walk`). C'est ici qu'on travaille. |
| `Tools/Art/Blender/creature_pieces.py` | Modélise les pièces par défaut et reconstruit `creatures.blend` (à ne relancer que pour repartir de zéro). |
| `Tools/Art/Blender/creature_export.py` | Exporte les pièces et la marche pour Unreal. |
| `Tools/Art/Creatures/` | Fichiers d'échange, versionnés : `Meshes/*.obj`, `Gaits/*.json`, `manifest.json`. |
| `Content/Art/DA_CreatureArt` | Bouton **Import From Blender**. |
| `Content/Meshes/Creatures/SM_*` | Les pièces importées. |
| `Content/Data/Creatures/DA_Visuals_*` | Les apparences qui les utilisent : section *Skeleton* (pièces, proportions, allure) et liste *Parts* (organes). |
| `Content/Materials/M_CreatureSkin` | Le matériau de la peau. |

## 1. Le squelette du jeu et ses noms d'os

| Os | Pièce dessinée | Ce qui s'y accroche (champ `Parent` d'une pièce de *Parts*) |
|---|---|---|
| `trunk` | perles de la colonne (`Segment`) | `Body` : carapace, plaques, nageoires, griffes, membrane |
| `neck` | perles de la colonne (`Segment`) | — |
| `head` | `Head` | `Head` : yeux, oreilles, cornes, antennes, museau, bec |
| `tail` | perles de la colonne (`Segment`) | `Tail` |
| `leg_upper`, `leg_lower` | `Limb` (cuisse puis tibia) | — |
| `foot` | `Foot` | — |

Les pièces d'un même os sont posées dans la « boîte » de cet os : la tête mesure `HeadSize` (en épaisseurs de tronc),
fois les gènes de `HeadScale` ; un organe de la tête est placé par `Offset` en demi-tailles de cette boîte et mesure
`Size` fois cette boîte. Changer la forme d'une tête peut donc demander de recaler les yeux et les oreilles (voir §4).

## 2. Conventions de modélisation

Dans Blender : **X vers l'avant** (museau, orteils), **Z vers le haut**, Y vers la gauche, 1 unité = 1 mètre. L'export
convertit en repère Unreal (centimètres, Y vers la droite). Seules la rotation et l'échelle propres de l'objet comptent :
sa position est ignorée, on peut ranger les pièces où l'on veut dans la scène.

| Emplacement (`evo_slot`) | Boîte du maillage | Remarques | Budget |
|---|---|---|---|
| `Segment` | -0,5 à 0,5 m sur les trois axes | Perle de la colonne, dessinée des milliers de fois. Section ronde, flancs plats le long de X : des perles qui se chevauchent forment un corps lisse. | 400 triangles |
| `Limb` | -0,5 à 0,5 m | Os de patte, de l'articulation (côté -X, rayon 0,5) vers la suivante (+X) : c'est le maillage qui s'affine. | 500 |
| `Head` | -0,5 à 0,5 m | Museau vers +X. | 2 500 |
| `Foot` | -0,5 à 0,5 m | Orteils vers +X, semelle en bas (-Z) : la cheville est en haut de la boîte. | 1 000 |
| `Part:<nom>` (organe rond) | -0,5 à 0,5 m, `evo_extent` = `50 50 50` | Carapace, nageoires. | 2 600 |
| `Part:<nom>` (organe qui pousse) | z de 0 à 1 m, x et y de -0,5 à 0,5 m, `evo_extent` = `50 50 100` | Cornes, griffes, oreilles, antennes, plaques : la base à l'origine. Le jeu pointe l'axe Z de la pièce dans la direction `Direction` de la pièce et son X vers l'avant de l'animal. | 1 000 |

Le jeu étire chaque pièce pour remplir sa boîte : un museau plus long ou un crâne plus haut se dessinent dans la boîte,
pas en la dépassant. Les budgets sont des repères, pas des limites : la tête et les organes reçoivent deux LOD
automatiques ; les segments et les membres n'en ont pas (`evo_lods` = 0), sinon ils se facettent alors que l'animal
est encore grand à l'écran.

**Couleur des sommets**, attribut `Col` (peinture de sommets dans Blender) :

- **R** : 1 = peau, prend la couleur de la lignée ; 0 = kératine (sabot, griffe, bout de corne), une couleur sombre
  teintée de la lignée (`KeratinColor`, `KeratinTint` du matériau) ;
- **G** : occlusion, 1 = à découvert, plus sombre dans les creux (le script la calcule par lancer de rayons) ;
- B : libre.

Le ventre plus clair et le dos plus sombre ne se peignent pas : le matériau les calcule selon l'axe Z de chaque pièce.

**Propriétés personnalisées** de chaque objet de `Export` (panneau *Object > Custom Properties*) :

| Propriété | Exemple | Rôle |
|---|---|---|
| `evo_slot` | `Head`, `Part:Horns` | Où l'import met la pièce. |
| `evo_visuals` | `Herbivore Carnivore` | Apparences qui la reçoivent (`DA_Visuals_<nom>`). |
| `evo_extent` | `50 50 100` | Demi-taille de la boîte en centimètres (organes seulement). |
| `evo_lods` | `1` | 0 : pas de LOD automatiques. |

## 3. Modifier une pièce, pas à pas

1. Ouvrir `Tools/Art/Blender/creatures.blend` (Blender 4.2 ou plus récent).
2. Dans la collection `Export`, sélectionner la pièce, par exemple `CreatureHeadGrazer`.
3. La retoucher librement : mode Édition, Sculpture, modificateurs (ils sont appliqués à l'export, inutile de les
   valider). Garder la pièce dans sa boîte (voir §2) : activer *Object Properties > Viewport Display > Bounds* aide.
4. Si besoin, repeindre l'attribut `Col` en mode *Vertex Paint* (rouge = peau, noir = kératine).
5. Enregistrer le `.blend`.
6. Exporter : onglet *Scripting*, ouvrir `Tools/Art/Blender/creature_export.py`, **Run Script**. En ligne de
   commande (Blender fermé ou non) :

   ```powershell
   & "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background Tools\Art\Blender\creatures.blend --python Tools\Art\Blender\creature_export.py
   ```

   La console liste chaque pièce, son nombre de triangles et son emplacement.
7. Dans Unreal : ouvrir `Content/Art/DA_CreatureArt` et cliquer sur **Import From Blender**. La liste *Last Import*
   dit ce qui a été fait (maillage réécrit, emplacement rempli dans chaque apparence). Les maillages existants sont
   réécrits sur place, les références restent valides. Enregistrer les assets modifiés.
8. Vérifier en jeu : lancer une partie, puis `evo.Podium <corps>` dans la console. Un adulte prend un corps de référence et la caméra le suit.
9. Versionner ensemble : le `.blend`, `Tools/Art/Creatures/` et `Content/` (maillages, apparences).

Pour garder une pièce choisie à la main dans une
apparence, décocher `bAssignToVisualSets` dans `DA_CreatureArt` (l'import ne construit plus que les maillages) ou
retirer la pièce de la collection `Export`.

## 4. Ajouter une pièce, un organe ou une apparence

- **Une variante d'une pièce existante** (une autre tête, par exemple) : dupliquer l'objet dans `Export`, le renommer
  (`CreatureHeadBrowser`), le modifier et changer son `evo_visuals` vers l'apparence voulue. Un seul objet par
  emplacement et par apparence : sinon le dernier exporté (ordre alphabétique) l'emporte.
- **Un nouvel organe** : la règle du jeu est que chaque organe montre un gène ou un module. Ajouter d'abord la pièce
  dans la liste *Parts* de l'apparence (nom, `Parent` = `Head` / `Body` / `Tail`, `Offset`, `Direction`, `Size`, gène
  de visibilité ou module), puis créer l'objet Blender avec `evo_slot` = `Part:<nom>`.
- **Recaler les organes sur une nouvelle tête** : dans `DA_Visuals_*`, *Parts*, ajuster `Offset` (en demi-tailles de
  la boîte de la tête : X avant, Y côté, Z haut) et `Size` des yeux, oreilles, cornes, antennes. Les valeurs par défaut
  sont calées sur les têtes fournies.
- **Une nouvelle apparence** (un nouvel archétype) : créer `DA_Visuals_<Nom>` (dupliquer une apparence existante),
  puis ajouter `<Nom>` dans `evo_visuals` des pièces qui la concernent.

Autre voie, sans script : importer un FBX dans le Content Browser et le choisir à la main dans l'apparence (champs
`BeadMesh`, `LimbMesh`, `HeadMesh`, `FootMesh` de *Skeleton*, ou `Mesh` et `MeshExtent` d'une pièce). Les conventions
de boîte restent les mêmes.

## 5. La marche faite dans Blender

L'objet `GaitRig` marche sur place, une patte suffit : le jeu rejoue la même courbe sur toutes les pattes avec le
décalage de l'allure (trot à deux paires, tripode à trois, vague à quatre, pas alternés des bipèdes). L'action `Walk`
couvre **un cycle de pas sur les images 0 à 48** (propriété `frames`). La patte mesure 1 m.

| Os et canal | Courbe du jeu | Unité |
|---|---|---|
| `foot`, Location Y | `FootForward` : pied en avant (+) ou en arrière (-) de la hanche | divisé par la propriété `stride` du rig : de +0,5 à -0,5 foulée |
| `foot`, Location Z | `FootLift` : hauteur du pied | longueurs de patte |
| `trunk`, Location Z | `BodyBob` : montée du tronc | longueurs de patte (doublée chez les bipèdes) |
| `trunk`, Rotation Y | `BodyRoll` : roulis (positif : le dos part à droite) | degrés |
| `head`, Rotation X | `HeadPitch` : hochement (positif : vers le haut) | degrés |
| `tail`, Rotation Z | `TailYaw` : balancement (positif : à droite) | divisé par `tail_swing` (le `TailSwing` de l'apparence) |

Ce que le jeu ajoute de lui-même : les courbes sont multipliées par l'allure (rien à l'arrêt), le pied posé suit le
relief, le chaloupé des bipèdes mal équilibrés par leur queue s'ajoute au roulis, et la queue garde un léger
balancement au repos.

**Règle des pieds posés.** Tant que `FootLift` vaut 0, le pied doit reculer d'exactement une foulée (de +0,5 à -0,5)
pendant la part du cycle indiquée par la propriété `stance` du rig (0,6 par défaut : le pied reste posé 60 % du
cycle). Le jeu fait avancer le corps de la même distance pendant ce temps : si les deux ne collent pas, les pieds
glissent. L'export prévient quand `stance` ne correspond pas aux images où le pied est au sol, et l'import règle
`StanceRatio` de l'apparence sur cette valeur.

Pas à pas :

1. Dans `creatures.blend`, sélectionner `GaitRig`, passer en mode *Pose*.
2. Ouvrir le *Graph Editor* et modifier les clés des canaux du tableau (lecture en boucle : `Espace`).
3. Si la durée du pied au sol change, mettre à jour la propriété `stance` du rig.
4. Exporter (`creature_export.py`), puis **Import From Blender** dans `DA_CreatureArt` : les courbes arrivent dans
   *Skeleton > Gait* des apparences de `evo_visuals` du rig.

Pour revenir au mouvement calculé par le code, vider les courbes de *Skeleton > Gait* (une courbe sans clé laisse la
formule du jeu). La marche fournie reproduit exactement ces formules, avec un léger hochement de tête.

## 6. Ce qui reste réglable dans l'apparence

Section *Proportions* de `DA_Visuals_*` : `BodyRadius` est **la taille de tous les animaux**, en part de l'écart entre deux cases, et `SizeScaleRange`
l'écart entre la plus petite et la plus grande espèce. Un adulte ordinaire fait environ le tiers d'un arbre, [choix du propriétaire](UNIVERS.md)
(section 7) : `Evolution.Rapide.Dessin` refuse toute autre échelle, que l'on touche aux animaux ou aux arbres. Des animaux plus petits font plus de pas
pour la même distance.

Section *Skeleton* de `DA_Visuals_*` (`FEvoSkeletonLook`) :

- *Proportions* : `GirthScale`, `LegScale`, `HeadSize`, `TrunkDepth` (section plus haute que large), `LeglessDepth`
  (corps sans pattes aplatis), `ChestSwell` et `BellySag` (poitrail, ventre qui pend puis remonte vers les hanches),
  `ThighScale`, `ShinScale`, `Haunches` (croupe et épaules qui relient les cuisses au tronc), `FootSize`, `NeckRadius`,
  `TailRadius` ;
- *Detail* : `BeadSpacing` (près de la caméra : perles serrées), `FarBeadSpacing`, `DetailDistance` ;
- *Gait* : `StanceRatio`, `StrideScale`, `StepHeight`, `FootRoll` (orteils qui piquent en avançant),
  `HeadStabilisation` (tête qui reste droite quand le tronc suit une pente), `UndulationAmplitude`,
  `UndulationWavelength`, `BipedPitch`, `BipedSway`, `TailSwing`, `Gait` (courbes de Blender) ;
- *Motion* : comment l'animal passe d'une chose à l'autre et ce que son corps garde de son mouvement (0 seconde : d'un coup) ;
  - *Passing* : temps pour partir et s'arrêter (`WalkSeconds`), baisser et relever le cou (`EatSeconds`), lever la tête à une
    alerte (`AlertSeconds`), se mettre à flotter (`SwimSeconds`), bouger un bras ou s'agripper à un tronc (`LimbSeconds`),
    reposer un pied resté en l'air à l'arrêt (`SettleSeconds`) ;
  - *Weight* : retard du corps sur sa place (`MoveSeconds`) et sur son cap (`TurnSeconds`), vitesse maximale d'un virage
    (`MaxTurnRate`), temps du tronc et de la queue pour passer une marche du terrain (`ReliefSeconds`, la moitié pour un ventre posé au sol)
    et arrondi de ses arêtes (`ReliefReach`), museau qui se lève au départ et plonge à l'arrêt (`StartPitch`), dos penché dans le virage (`TurnLean`),
    tête qui tourne avant le corps (`HeadLead`), queue qui tourne après lui (`TailDrag`, `TailRate`, `TailDamping`), pliure la
    plus forte (`MaxBend`) ;
- *Gestures* : les gestes que tous les corps ont, en chiffres : regard qui se promène, cou au repos, broutage (profondeur,
  grignotage, rythme), pente de la queue, endroits où va la main (au sol, au bout des branches, contre la poitrine, contre un
  rival), aile pliée et ouverte, palmes ;
- *Added Gestures* : vos gestes, en courbes (§7) ;
- *Color* : nuances du tronc, de la tête, des pattes, de la queue.

`M_CreatureSkin` : `KeratinColor`, `KeratinTint`, `BellyLight`, `BackShade`, `Occlusion`, `RimStrength`, `Roughness`,
`Specular`. Les perles de la colonne y sont ombrées comme un tube continu (donnée d'instance 4) avec la pente de leur
rayon (donnée 5) : c'est ce qui efface les anneaux là où elles se chevauchent.

## 7. Ajouter un geste sans code

Un geste est un petit jeu de courbes joué par-dessus la posture tant que l'animal fait quelque chose : secouer la tête, chasser
les mouches avec la queue, s'étirer. Rien à compiler.

1. Ouvrir `DA_Visuals_Herbivore` (ou une autre apparence), section *Skeleton > Gestures > Added Gestures*, ajouter une ligne et
   lui donner un nom.
2. Choisir quand il se joue (*Cue*) :

   | `Cue` | L'animal… |
   |---|---|
   | `Idle` | est debout, sans rien à faire |
   | `Walk`, `Eat`, `Swim`, `Glide` | marche, mange, nage, plane ou vole |
   | `Alert` | lève la tête après une attaque sur son groupe |
   | `Wrestle` | lutte avec un rival |
   | `Always` | fait n'importe quoi |

3. Donner sa durée (*Seconds*) et, s'il ne doit pas tourner en boucle, le temps entre deux départs (*Every*).
4. Dessiner seulement les courbes utiles, de 0 (début) à 1 (fin). Une courbe vide ne bouge rien. Hors boucle, commencer et finir à 0.

   | Courbe | Ce qu'elle bouge | Unité |
   |---|---|---|
   | `NeckPitch`, `NeckYaw` | le cou, vers le haut et vers la droite | degrés |
   | `HeadPitch` | la tête, museau vers le haut | degrés |
   | `TrunkPitch`, `TrunkRoll` | le tronc, museau vers le haut et dos vers la droite (les pieds restent posés) | degrés |
   | `TrunkLift` | la hauteur du tronc (négatif : il s'accroupit) | longueurs de patte |
   | `TailPitch`, `TailYaw` | le bout de la queue, vers le haut et vers la droite | degrés |

Exemple, une queue qui chasse les mouches : `Cue` = `Eat`, `Seconds` = 0,8, `Every` = 4, et une courbe `TailYaw` avec les clés
(0 ; 0), (0,25 ; 45), (0,6 ; -45), (1 ; 0). Chaque animal la joue à son propre moment. Les gestes ajoutés se jouent près de la
caméra seulement ; les corps sans pattes ignorent les courbes du tronc et `TailPitch`.

## 8. Repartir des pièces par défaut

```powershell
& "C:\Program Files\Blender Foundation\Blender 5.3\blender.exe" --background --factory-startup --python Tools\Art\Blender\creature_pieces.py
```

Attention : cette commande **réécrit** `creatures.blend` (sauvegarder d'abord ses retouches). Elle rend aussi un aperçu
de chaque pièce dans `Saved/CreaturePieces`. Les pièces y sont des formes paramétriques (unions douces d'ellipsoïdes
pour les têtes, les pieds et la carapace, tubes pour les membres, les cornes, les griffes et les antennes) : un point
de départ, pas une contrainte. Par le module MCP de Blender, le même script construit la scène `Creatures` à côté des
scènes ouvertes.

## 9. Vérifier

- `evo.Podium <corps> [altitude] [forest|shore]`, puis `evo.PodiumMove canopy|ground|branch|burrow|air|water|seabed` : chaque forme de
  corps, dans chaque couche. `evo.Podium` seul liste les corps. Regarder au moins un quadrupède (3), un bipède (4) et un serpent (0) partir,
  tourner, s'arrêter, manger.
- `evo.EasedPoses 0` montre les animaux sans leurs ressorts, `evo.PieceMotion 0` sans le mouvement de leurs pièces donné à l'anti-crénelage :
  leur contour bave alors dès qu'ils bougent. `show VisualizeMotionBlur` trace ce mouvement par des flèches ; sans lui, il n'y en a aucune.
- `evo.Visuals`, ligne « animals » : animaux dessinés, en détail, pièces de corps et temps de mise à jour.
- Les tests `Evolution.Creatures` : poses, gestes, démarches, passages d'une chose à l'autre et d'un milieu à l'autre sans à-coup ([seuils](../PLANS_DU_CORPS.md#mouvement)).
  `Evolution.Interface.Monde`, où une partie regardée de partout finit au même état que sans écran : le rendu ne touche jamais la simulation.
- Le coût des ressorts et du mouvement des pièces : `Evolution.Performances.Mouvement` ([mesurer](../PERFORMANCES.md#mesurer)).

## 10. Dépannage

| Symptôme | Cause probable |
|---|---|
| Une pièce garde l'ancienne forme (perle ronde) | Emplacement vide : maillage absent ou import non lancé. Lire *Last Import* de `DA_CreatureArt`. |
| « no visual set » dans *Last Import* | `evo_visuals` désigne une apparence qui n'existe pas (`DA_Visuals_<nom>`). |
| « has no part » | L'organe n'existe pas dans *Parts* de l'apparence : l'ajouter d'abord (§4). |
| Pièce trop grosse, décalée ou tordue | Elle dépasse sa boîte, ou sa rotation propre n'est pas nulle dans Blender. |
| Les pieds glissent | `stance` du rig ne correspond pas aux clés de `FootLift` (message de l'export). |
| Faces invisibles ou à l'envers | Normales retournées dans Blender (*Mesh > Normals > Recalculate Outside*). |
