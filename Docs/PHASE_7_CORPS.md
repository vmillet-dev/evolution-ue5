# Phase 7B — Le corps comme graphe héritable

Document de conception de la tranche 7B, tenu à jour lot par lot. Le lot 7B-1 (B1 et B2) est décrit ici. Les réglages
sont dans `DA_Genome > Body plan > Body Graph` (`FEvoBodyGraphTuning`). Le code se trouve dans
`Source/evolution/Genetics/EvoBodyGraph.*` et `EvoGenomeConfig.cpp`. Pour les anciennes formules, voir
[PLANS_DU_CORPS.md](PLANS_DU_CORPS.md).

## Trois étages

| Étage | Type | Durée de vie |
|---|---|---|
| Hérédité | `FEvoBodyGenome`, dans `FEvoGenome::BodyGraph` | Transmis aux petits, sauvegardé quand il est présent |
| Développement | `FEvoDevelopedBody`, dans `FEvoPhenotype::Developed` | Calculé à la naissance, au chargement et lors d'une édition de test. Jamais modifié pendant la vie |
| Synthèse | `FEvoBodyPlan`, dans `FEvoPhenotype::Body` | Ce que lisent la simulation, le rendu et l'inspecteur |

L'état du moment (couche, mouvement, etc.) reste sur `FEvoCreature`. Les verrous de pieds restent dans le rendu.

## Ce qui s'hérite

- **Axe** : jusqu'à 16 segments listés de la tête au bout de la queue, chacun dans une région (cou, tronc, queue) avec un
  poids. Une région garde la longueur que donnent les traits. Ses segments se la partagent selon leur poids : couper un
  segment en deux, à longueur totale égale, ne change ni le volume ni le centre de masse.
- **Paires d'appendices** : jusqu'à 8. Chacune a une clé, un segment d'ancrage, une position le long de ce segment, une
  identité (patte, bras, aile, nageoire, aucune), une identité ancestrale, une croissance (0 à 1), une robustesse (0 à 1,
  0,5 neutre), une origine et le porteur d'origine.
- **Tête** : jusqu'à 8 emplacements sensoriels (yeux, oreilles, museau, antennes), pairs ou sur la ligne médiane. Ils sont
  préparés pour la 7F et n'ont aucun effet en 7B.
- **Clés** : une clé ne se renumérote jamais. Une clé de segment porte sa région. Une nouvelle paire prend la première clé
  libre. Une paire perdue garde sa clé et son identité ancestrale : elle est **dormante** et pourra se réexprimer.
- **Absent par défaut** : un génome sans graphe (version 0) représente le corps que décrivent les modules `Legs`, `Tail`
  et `Sensors`. `ConvertBodyGenome` reconstruit ce graphe sans aucun tirage :
  - un cou, un tronc, une queue si le module `Tail` est présent ;
  - les paires adultes aux places de l'ancien squelette (de +0,34 à −0,34 longueur de tronc, une paire seule au bassin
    à −0,34) ;
  - yeux, oreilles, museau, et antennes avec `Sensors`.

  Un ancien serpent ne reçoit ni paire dormante ni histoire inventée. Tant qu'aucun changement de structure n'a touché une
  lignée, son génome n'a pas de graphe : la v12 et le banc ne changent pas.
- **Une seule autorité** : une fois le graphe présent, il décide seul des appendices. Le module `Legs` devient sa
  projection : paires porteuses arrondies, saturées à 4. Le tirage `Legs ±1` est encore fait, pour garder la suite
  aléatoire, mais il n'agit plus. Les mutations de structure arrivent en 7B-2.

## Le développement

Dans l'ordre :

1. **Masse** : chaque région garde l'ancien volume (tronc `0,78 × L^0,65`, cou, queue, tête).
2. **Membres** : pour une croissance `g` et une robustesse `r`, on a :
   - longueur `L·g` ;
   - section `g × (1 + 0,6 (r − 0,5))` ;
   - volume ∝ longueur × section².

   Le centre de masse est la moyenne des volumes pondérée par leur position le long de l'axe.
3. **Contact** : il vaut `min(1, longueur / (0,3 × épaisseur du tronc))`. Un membre trop court ne touche pas le sol depuis
   un ventre posé. Seules les pattes cherchent le sol.
4. **Force contre charge** :
   - force d'une paire = `puissance × section² × contact`, avec une puissance de `0,7 + 0,6 × locomotion` (avant toute
     pénalité) ;
   - charge = masse relative bornée comme `MassScale` × `(1 + 0,4 × écart de taille)` ;
   - une paire commence à porter à partir de 45 % de la force d'une paire adulte (`PrincipalFrom`) ;
   - si les paires porteuses donnent moins de `0,3 × charge` (`MinSupport`), le tronc s'affaisse : entre 50 % et 100 % de
     cette force, les pattes ne le portent qu'en partie, et en dessous de 50 % elles ne le lèvent plus du tout.

   Une petite paire seule ne lève jamais le tronc.
5. **Rôles**, nommés d'après des effets continus :
   - **principale** : elle porte au moins la moitié de sa part ;
   - **auxiliaire** : elle touche le sol et pousse sans porter ;
   - **vestigiale** : elle suit le corps et paie sa matière.
6. **Pose** : le nombre de paires porteuses, compté en continu, prend la place de l'ancien nombre entier. Entre deux entiers,
   le plan mélange les deux anciens corps : une paire qui devient porteuse change le corps sans saut. Un corps sur une
   seule paire ne se dresse que si cette paire est au bassin. Avancée de plus de 0,1 longueur de tronc, la paire perd la
   capacité de redresser le corps, et l'a perdue entièrement à 0,4. Le corps n'a alors plus à s'équilibrer, mais son
   arrière traîne : 75 % de la vitesse au sol (`DraggedRearGait`).
7. **Ce que les anciennes formules ne voient pas**, corrections nulles pour un ancien corps :
   - la masse réelle des membres ;
   - la **traction** des membres auxiliaires (`contact × (1 − part portée) × √g`), qui donne :
     - +25 % de vitesse en sous-bois par unité de traction ;
     - +30 % sur une pente raide (écart d'altitude entre deux cases : rien sous 0,03, plein effet à 0,1) ;
     - de la prise (grimpe) ;
     - de la fouille (terriers) ;
     - un peu de nage.
   - la **traîne** des membres qui ne portent pas : coût du mouvement +10 % et ondulation −0,08 par unité.
8. **Entretien** : le coût du module `Legs` (0,04 par niveau) est payé au développement, soit `g³ × facteur de section²`
   par paire. Un bourgeon à 0,15 coûte 0,3 % d'une patte adulte, et une patte adulte exactement ce qu'elle coûtait.

## Compatibilité

L'ancien calcul est conservé tel quel (`ComputeOracleBodyPlan`, `ComputeLegacyBodyPlan`). Un corps dont toutes les paires
sont des pattes adultes, de robustesse neutre et entièrement porteuses est « canonique ». Pour lui :

- le nombre de paires porteuses est un entier exact ;
- le mélange ne s'applique pas ;
- chaque correction vaut exactement zéro.

Ses nombres sont donc identiques **bit à bit** aux anciens. `evo.TestBodyGraph` le vérifie sur plus de 1 000 génomes, et le
banc témoin de la 7A le confirme partie par partie.

**Calibrage à respecter** — Si vous touchez aux réglages, gardez ces deux règles :

- `ContactReach` ne doit pas dépasser la plus courte patte adulte (0,35) ;
- `PowerBase` doit être au moins égal à `MinSupport × 1,8 × (1 + SizeLoad / 2)` (0,65 aujourd'hui).

Sinon, un ancien corps cesserait d'être porté. Le test le signale (« lowest support of a legacy body »).

## 7B-2 — Hériter, muter, payer les échecs

**Transmission** — Quand un parent au moins a un graphe :
- l'axe et la tête viennent entiers d'un parent ;
- les paires sont homologues par clé : chaque clé de l'un ou l'autre parent, dans l'ordre croissant, vient d'un parent
  tiré au sort ;
- un parent sans cette clé transmet son absence, et une paire dormante se transmet dormante ;
- une paire dont l'ancrage manque sur l'axe reçu garde sa place le long du tronc ;
- `FEvoGeneOrigins::PairsFather` dit quelles paires viennent de l'autre parent.

Sans graphe chez les parents, il n'y a aucun tirage.

**Mutations de structure** — Elles sont définies par classe (`DA_Genome > Body Graph > Mutation`) et chaque classe tire
son sort à chaque naissance, même verrouillée ou au plafond :

| Classe | Effet |
|---|---|
| Bourgeon (0,005 par naissance) | Une paire de pattes naît à 0,03 de croissance quelque part sur le tronc |
| Croissance (0,25 par paire, σ 0,04) | La régulation fait grandir ou rapetisser la paire ; à 0, elle s'endort |
| Robustesse (0,15, σ 0,05) et place (0,05, σ 0,03 longueur de tronc) | Petits pas continus |
| Perte (0,003 par paire) | La paire s'éteint, garde sa clé et son identité ancestrale (dormante) |
| Réveil (0,01 par paire dormante) | L'identité ancestrale revient sous forme de bourgeon (0,05) : c'est l'atavisme |
| Dédoublement / suppression d'un segment du tronc (0,002) | Même longueur totale, les paires restent à leur place ; jamais le dernier segment |
| Identité (0 par défaut) | Patte, bras, aile, nageoire : leurs usages arrivent en 7D |

- **Tirage `Legs ±1`** : il est supprimé, car le module `Legs` n'est plus que la projection du graphe. Le nombre de tirages
  change, donc le banc a une nouvelle référence.
- **Recherche** : un module `Legs` encore fermé verrouille bourgeon, réveil et perte. La croissance varie toujours,
  comme un gène.
- **Porteur d'origine** : une paire changée à la naissance garde son porteur d'origine, c'est-à-dire l'Id du nouveau-né,
  écrit par `AddCreature`.
- **Marquage** : `MarkMutations` distingue la mutation (`PairsMutated`), la réexpression (`PairsReexpressed`) et
  l'héritage silencieux (aucun bit).

**Viabilité** — Le critère ne dépend pas du milieu : un nouveau-né dont les réserves couvrent moins de 5 s de sa dépense de
base (`MinReserveSeconds`) ne se développe pas. Le plus juste des anciens corps en a 7,4 s ; reptation, stades
intermédiaires et corps aveugles passent. Quand un corps n'est pas viable :
- le parent a payé, personne ne naît ;
- aucun cadavre n'est laissé, personne n'occupe la case ;
- l'échec compte sous « Développement », code de cause 21, après les 16 causes de facteurs : les causes des anciennes
  sauvegardes gardent leur sens ;
- il n'entre ni dans les morts ni dans les naissances : la variation de population reste naissances viables moins morts
  nés vivants ;
- le rapport de sélection affiche une pression « Développement » (part des conceptions perdues) dès qu'un échec a eu
  lieu.

Les petits nés sont comptés une fois insérés (`Offspring`, `IslandOffspring`).

**À l'écran** — Les paires qui ne portent pas sont dessinées : un bourgeon est un moignon sur chaque flanc, et une patte
auxiliaire descend vers le sol et rame avec les pas. Le plan du corps en transporte quatre au plus (`NumStubs`), sans
recalcul à chaque image.

**Gain d'accès** — Une règle d'adaptation en données (`MinTraction`) permet de creuser avec des membres qui poussent sans
porter (traction ≥ 0,4, masse ≤ 1,55), même quand ils raidissent l'ondulation sous le seuil du terrier par reptation. Elle
est ajoutée aux anciens `DA_SimulationConfig` à leur chargement (`RulesVersion`), sans régénération.

**Recherche** — Un nœud peut ouvrir des opérations du graphe (`BodyOperations`), comme il ouvre des gènes. Tant qu'il
n'est pas acquis, ces opérations tirent leur sort sans s'appliquer. Le nœud « Membres retrouvés » (après « Nombre de
pattes ») ouvre le bourgeon et le réveil. Les bourgeons sont suivis comme un gène (`Buds` : apparition, porteurs,
transmission). Le nœud et un palier de plus sont ajoutés aux anciens arbres à leur chargement (`DefaultsVersion`).

## 7B-3 — Preuves et mémoire

- **Spéciation** : `SplitBodyGap` mesure l'écart des corps développés entre les deux groupes. Il ne compte pas encore
  dans la compatibilité de reproduction : on mesure d'abord, puis on calibre sur les bancs d'isolement.
- **Portraits et fondateurs** : le graphe d'une forme ancestrale ou du fondateur d'une espèce fille est celui d'un membre
  réel proche du centre. Les nombres restent les moyennes.
- **Filiation** : pour chaque naissance, le registre garde les paires reçues de l'autre parent. Pour chaque changement de
  structure, il garde l'animal, le moment, la clé, la sorte et le génome entier. `TraceBodyPair` donne la lignée de
  parents d'une paire depuis son porteur d'origine.
- **v13** : le graphe n'est écrit que s'il est présent. Une sauvegarde plus ancienne n'a pas de graphe et le reconstruit
  depuis ses modules, sans conversion ni tirage. La cause « Développement » a le code 21, et les causes anciennes gardent
  leur sens.

## 7C — La pose suit les appuis

- **Les mêmes paires partout** : un corps qui a son propre graphe dessine ses pattes porteuses à leur place le long du
  tronc, chacune à sa longueur, jusqu'à huit paires. C'est vrai dans le squelette, le chemin par pièces, le portrait et
  les sondes. Ses moignons (bourgeons, membres auxiliaires) sont dessinés après elles. Les anciens corps gardent l'ancienne
  disposition, ce qui laisse leurs articulations identiques.
- **Une paire seule se dresse au bassin seulement** : plus avancée (`Uprightness` < 0,5), elle tire un corps dont
  l'arrière repose sur le sol.
- **Le ventre d'un corps qui rampe** repose sur le sol au lieu de s'y enfoncer de 15 %. C'est la seule différence voulue
  des articulations témoins : elle concerne les corps sans pattes.
- **La phase des pas** suit le déplacement réellement affiché dans le plan tangent : un virage, un bonus de pente ou un
  ×100 ne font plus glisser les pieds. Elle avance d'un demi-cycle par image au plus.
- **Pieds ancrés** (`FEvoFootAnchors`, état de rendu de chaque animal près de la caméra) :
  - la semelle d'un pied posé reste où elle a touché le support, en coordonnées de planète, jusqu'à ce qu'il se lève ;
    la cheville tourne autour d'elle quand le corps bascule (7C-2 ; avant, le pied était reposé sur le sol le long du bas
    du corps, ce qui le faisait glisser quand le corps se dressait contre un tronc) ;
  - le pas repart de là où le pied était et retombe sur la cible du cycle ;
  - dans un virage, il retombe en avant sur l'arc, de la moitié de la rotation de l'appui à venir, autour de sa hanche ;
  - un pied qui sort de portée ou passerait sous le corps fait un pas rapide au lieu de glisser (compté) ;
  - les ancres sont remises à zéro sur un saut, un rechargement, un changement de détail ou du nombre de pattes ;
  - loin de la caméra, les pieds suivent le cycle.
- **Repères de pose** (`FEvoSkeletonPose::Marks`) : racine, articulation, extrémité et appui de chaque membre, pattes
  d'abord. Le podium les mesure ; les pièces de la 7D s'y attacheront.

## 7C-2 — Passer d'une couche à l'autre

La simulation décide d'un changement de couche et de sa progression ; l'affichage suivait jusqu'ici une ligne droite entre
les deux positions et dressait le corps pour **tout** changement sur place, terrier, envol et plongée compris.
`EvoLayerMoves` (`Creatures/EvoLayerMoves.*`) dit maintenant, pour une progression donnée, où est le corps, vers où il
regarde et sur quoi ses pieds reposent. C'est une fonction pure : le rendu, la caméra qui suit l'animal et le podium
l'appellent de la même façon.

- **Montée** (sol ou sous-bois vers la cime, et l'inverse tête la première) :
  - l'animal marche jusqu'au pied de l'arbre dessiné sous sa cime (`UEvoVegetationComponent::FindNearestTree` garde le pied
    de chaque tronc) ;
  - il se dresse comme une échelle qui glisse contre un mur : pattes arrière au sol, pattes avant sur l'écorce, le corps sur
    la corde entre les deux, qui passe au-dessus de l'angle ;
  - il monte le long de l'écorce, les pieds resserrés autour du tronc (`Grip`), puis bascule par-dessus dans la couronne.

  Le support (sol au pied de l'arbre et cylindre du tronc, `FEvoLayerSupport`) donne la hauteur sous chaque pied le long
  du bas du corps et repousse la queue hors du sol selon la vraie normale.
- **De branche en branche** : le long de la branche, un bond au-dessus du vide (pattes avant tendues, arrière poussées),
  puis la branche suivante.
- **Terrier** : nez vers le bas, le corps s'enfonce ; à la sortie, nez vers le haut. Des mottes de terre dès l'entrée.
- **Envol et atterrissage** : un virage montant (ou descendant), ailes ou membranes qui s'ouvrent, corps incliné dans le
  virage.
- **Plongée et remontée** : un virage descendant, le corps qui se remet à plat et reste au-dessus du fond tant qu'il nage.
- **Entrée dans l'eau et sortie** : l'animal marche sur le fond, puis flotte à mesure que l'eau monte. Le squelette
  estompe le relief à mesure que la nage vient (`SwimAmount` entre 0 et 1), au lieu de basculer d'un coup à 0,5.

Les formes de ces trajets sont des réglages de chaque jeu de visuels (`FEvoSkeletonLook::LayerMoves`) ; le rayon des troncs
est `TrunkRadiusRatio` du rendu. Les gestes importés de Blender (`FEvoGaitCurves`) ne couvrent pas encore ces passages.

**Mesures.** Le podium (`evo.TestGaits`) fait dix trajets de plus : montée, descente, branche, terrier, envol,
atterrissage, plongée, remontée, entrée et sortie de l'eau. Il les juge avec les mêmes seuils, sur l'écorce et le sol au
pied de l'arbre ou sur le relief ; dans l'eau et dans l'air, seuls les contacts solides sont mesurés. `podium_moves.txt`
filme chaque passage dans une vraie partie (`evo.PodiumMove` envoie l'animal suivi vers une autre couche).

**Coût.** Les ancres ne sont tenues que pour les animaux dessinés en détail, dans une table à part
(`UEvoCreatureRendererComponent::NearAnchors`) : rangées dans l'état de chaque animal, elles alourdissaient la boucle sur les
800 animaux de 0,1 ms. Seuls les animaux qui changent réellement de couche passent par `EvoLayerMoves`. À effectif égal,
la mise à jour reste du même ordre qu'avant la 7B (journal du 21/12/2026).

## 7D-1 — Un même membre pour plusieurs usages, et la prise

Instruction technique : sections D1 et D2. Réglages : `DA_Genome > Body Graph > Hands` (`FEvoBodyGraphTuning`) et, pour chaque
aliment, `Reach` / `Extraction` (`UEvoFoodResource`). Code : `Genetics/EvoBodyGraph.*`, `Simulation/EvoSimulationEcology.cpp`
(`EvaluateFoodAccess`).

**Ce qui s'hérite** — Chaque paire porte une extrémité : nombre de doigts (0 à 5, 0 = patte aux doigts soudés), griffe,
opposition (pouce) et dextérité (coordination fine), ces trois dernières continues de 0 à 1. Toutes valent 0 pour un ancien
corps. La forme de l'extrémité (patte, griffe, main) est un nom, comme les rôles : une main a au moins trois doigts et une
opposition notable, une griffe une griffe marquée.

**Le budget du membre** — Chaque paire a des demandes : la course (1 pour une patte), la prise (la dextérité) et la fouille
(la moitié de la griffe). Ses parts sont ces demandes divisées par `max(1, somme)`. Une patte ordinaire garde donc toute sa
part de course, et un ancien corps reste exactement le même.
- **L'appui d'abord** : la part portée est calculée comme avant. La prise disponible est celle du membre libre. Une paire
  qui porte ne garde que `SeatedGrasp` (35 %) de sa prise quand l'animal est immobile (tenir un fruit assis), et rien en
  marchant (charge, 7D-2).
- **Prise utile** d'une paire : `section² × part de prise × liberté × portée × rendement des doigts × (prise de base +
  griffe + opposition)`. La portée est la longueur du membre en épaisseurs de tronc (plafonnée à 1,5). Le rendement des
  doigts sature : 0,3 pour une patte sans doigts, puis il monte vers 1 à cinq doigts. Une griffe sans pouce retient déjà
  un aliment.
- **Fouille** d'une paire : `section² × part de fouille × liberté × griffe`.
- **Course plus lente** : la part des paires porteuses qui ne sert pas à courir réduit la foulée au sol (`StrideLoss`).
  Elle réduit de même la poussée des membres auxiliaires : sous-bois, pentes, terrier et nage.
- **Grimpe** : la prise de toutes les paires (porteuses comprises, car on grimpe avec tous ses membres) s'ajoute à la
  tenue (`Grip`), divisée par la charge, sans s'ajouter à la poussée du même membre : on garde la plus grande des deux.
- **Coûts** : doigts, griffe et pouce ajoutent de la matière au membre (masse, entretien). La dextérité se paie en
  coordination (`NeuralUpkeep`, en pattes adultes d'entretien). Ce budget neural sera partagé avec les sens en 7F.

**Mutation** — Les extrémités mutent par petits pas (dextérité, opposition, griffe) et les doigts un par un. Chaque
classe tire son sort à chaque naissance, même verrouillée. Ces tirages viennent d'un flux dérivé de l'état du flux de
reproduction, sans l'avancer : les autres tirages restent ceux de la 7B. Le nœud de recherche « Mains » (après « Canopée »)
ouvre l'opération `Terminal`.

**Accès à la nourriture** (`EvaluateFoodAccess`) — Une seule requête dit, pour un corps, un aliment, une case et la couche
où il se trouve, si l'aliment est atteint, comment (direct, par portée, par extraction), à quel débit, jusqu'à quel seuil,
avec quelle dépense, et pourquoi il ne l'est pas. Le repas, le choix de destination, la valeur d'un aliment (inspecteur,
régimes) et la performance par case l'utilisent.
- **Fruits en cime** : on mange comme avant. La prise donne en plus un débit (`ReachRate`) et cueille les derniers fruits
  au bout des branches (`ReachFloor` abaisse le seuil de prélèvement). La portée est pleine à une prise de 0,15
  (`ReachGrasp`).
- **Tubercules** : la voie du fouisseur (couche terrier) ne change pas. Depuis le sol, une main ou une griffe qui a la
  force (`ExtractDifficulty`) extrait une partie du stock (`ExtractRate`) si le sol s'y prête : la couche terrier est
  ouverte dans la case (fertilité). L'extraction ajoute aussi à la digestion (`ExtractDigestion`), comme le fait un niveau
  de griffes fouisseuses.
- **Dépense** : se nourrir par la prise coûte `HandlingBurn` de la dépense de base pendant le repas.
- Le stock est débité à la prise et l'énergie créditée au même pas : le transport arrive en 7D-2.

**Choix assumés** — Le terme du module `Claws` reste dans le trait `TuberDigestion` : le déplacer change les nombres de tous
les fouisseurs, et le banc de référence avec. L'extraction par les membres est un terme à part, nul pour un ancien corps.
Aile et nageoire n'ont pas encore d'usage propre (`IdentityChance` reste 0) : le coût d'une main en vol et en nage se mesure
sur la poussée des membres, pas sur une aile.

## Restes des tranches 7B à 7D-1 — Équilibre, ailes et nageoires, gestes

Réglages : `DA_Genome > Body Graph > Pose` (`BalancePerLever`) et `> Wings and fins`. Code : `Genetics/EvoBodyGraph.*`,
`EvoGenomeConfig.cpp` (`Lean`), `Simulation/EvoSimulationHabitats.cpp` (règles), `Creatures/EvoCreatureSkeleton.cpp` (gestes).

**L'équilibre suit le centre de masse** (7B) — L'ancienne formule (base + queue − cou) reste celle du bipède ancien. Un corps
qui a son propre graphe mesure en plus de combien son centre de masse se tient plus en avant de sa paire porteuse la plus
reculée que dans le bipède ancien de mêmes longueurs (une paire adulte au bassin) : `BalanceLever`, en épaisseurs de tronc,
exactement 0 pour un corps converti. L'équilibre devient `formule ancienne avant son plafond − 2,4 × levier`, borné à
[0,5 ; 1] ; vitesse et prise suivent comme avant. Le facteur 2,4 fait peser une épaisseur de queue comme l'ancienne formule
au bipède par défaut (0,35 d'équilibre pour 0,14 épaisseur de levier).
- Des bras devant les pieds, des mains lourdes penchent le corps : bipède à queue par défaut 0,951, avec bras 0,924, avec
  mains 0,918.
- Une longue queue a de la marge : le bipède de la voie de la main reste à 1 avec ses bras.
- Une paire avancée sous le centre de masse l'équilibre (levier négatif), mais au-delà de 0,1 longueur de tronc le corps ne
  se dresse plus (`Uprightness`, inchangé).
- Le squelette penche déjà le tronc d'après `Balance` (7C) : la pose suit sans autre changement.

**Ailes et nageoires** (7D-1) — Deux surfaces héritables par paire, continues de 0 à 1 : la membrane portante (`Vane`) et la
palmure (`Webbing`). Elles entrent dans le budget du membre comme la prise et la fouille : demandes `FlyDemand × membrane` et
`SwimDemand × palmure`, parts divisées par `max(1, somme)`. Une patte porteuse qui vole ou nage court moins (`StrideSpent`).
- **Portance** (`FEvoBodyPlan::Lift`, en niveaux du module `Membrane`) : `2 × Σ section² × part de vol × portée × membrane /
  charge`. Des pattes avant qui marchent, entièrement ailées, donnent 1,2 niveau (vitesse au sol −15 %) ; les mêmes membres
  libres 2,4 ; une main sur l'aile prend sa part (0,52 au lieu de 0,84 sur des bras plus courts).
- **Poussée des palmures** (`Paddle`, en niveaux du module `Fins`) : même somme avec la part de nage. Vitesse dans l'eau
  `× (1 + 0,25 × poussée)` : des pattes avant palmées donnent 0,62 niveau, +16 % dans l'eau, −15 % au sol.
- **Accès** : deux règles d'adaptation ajoutées aux anciens `DA_SimulationConfig` au chargement (`RulesVersion` 3), copies
  des règles du module (même trait, même minimum, même masse) : nager avec une poussée ≥ 1, voler avec une portance ≥ 2. Le
  planage accepte une portance ≥ `MinLift` (2) au lieu du module (`UEvoInnovationDefinition::MinLift`), et le bonus de
  vitesse de la membrane prend la plus grande des deux surfaces.
- **Coûts** : matière de la membrane (0,8 du volume du membre à pleine membrane) et de la palmure (0,3) : masse, entretien,
  charge, donc moins de portance pour un corps lourd.
- **Noms** : une paire est une aile (`EEvoLimbTip::Wing`) dès une membrane de 0,5 qui l'emporte sur la palmure, une
  nageoire dès une palmure de 0,5.
- **Mutation** : par petits pas (chance 0,06 par paire exprimée et par naissance, σ 0,04), dans un flux à part dérivé de
  celui de la reproduction sans l'avancer : les extrémités gardent leurs tirages de la 7D-1. Les classes `Vane` et `Webbing`
  tirent leur sort même verrouillées. La recherche les ouvre avec les nœuds « Planage » et « Eau libre »
  (`UEvoResearchTree::Upgrade`, version 3).
- **Sauvegarde v15** : les deux surfaces (témoin `EvoV14.sav`).

L'identité d'une paire (patte, bras, aile, nageoire) ne mute toujours pas (`IdentityChance` 0) : une aile est un membre
dont la membrane l'emporte, et elle le devient pas à pas.

**Gestes** (7C) — Le squelette tire les gestes de l'état que la simulation donne déjà, sans machine d'actions (7D-2) :
- ailes repliées le long du flanc au repos, ouvertes en planant, battantes en vol battu (`FlyAmount` : couche `Air`, envol et
  atterrissage ; cadence `WingBeatRate`) ; la membrane est une nappe du bras au flanc ; une patte porteuse ailée bat aussi ;
- palmures qui rament sous le corps dans l'eau, pieds palmés élargis ;
- mains qui montent l'une après l'autre le long du tronc (prise sur l'écorce), doigts refermés ;
- au repas, une main cueille bas devant le corps puis monte à la bouche pendant que l'autre redescend.

Le podium les mesure (`evo.TestGaits`, lignes « gestures ») : main à 0,16 bras de la bouche puis 0,80, mains de 0,35 à 0,85
bras au-dessus de l'épaule sur un tronc, ailes repliées à 0,33 bras d'envergure et ouvertes à 0,99, battement de −0,49 à
+0,37. Deux corps de plus : bipède ailé (envol, atterrissage) et quadrupède palmé (nage, entrée et sortie de l'eau).
`podium_gestures.txt` filme chaque geste dans une partie.

## 7D-2 — Actions des membres libres et premières historiques

Instruction technique : sections D3 et D4. Réglages : `DA_SimulationConfig > Manipulation` et `> Milestones`. Code :
`Simulation/EvoSimulationActions.cpp` (actions, dépose, premières), `EvoSimulationCreatures.cpp` (boucle, lutte),
`Creatures/EvoCreatureSkeleton.cpp` (gestes), `Narrative/EvoChronicleDefinition.cpp` (premières de la chronique).

**Ce qui porte** — Seuls les membres qui ne marchent pas portent en se déplaçant : `CarryGrasp` est la prise des paires qui ne
portent pas le corps **et ne touchent pas le sol** (`1 − max(appui, contact)`). Une main qui marche sur ses phalanges
(patte auxiliaire) tient assise mais ne transporte rien. Sous `MinCarryGrasp` (0,02) rien n'est saisi : aucun corps ordinaire
n'agit (parité exacte du banc, voir plus bas).

**Une action à la fois** (`FEvoAction`, sauvée en v16 dans `FEvoCreatureSave`) — Nourriture ou petit, quatre phases :
- **Approche** (`ApproachSteps`, 2 pas) puis **Prise** (`GraspSteps`, 2 pas) : le membre se tend, les doigts se ferment ;
  le déplacement décidé attend. À la fin de la prise, le stock est **débité** de ce qui reste au-dessus du seuil du corps,
  au plus une poignée (`CarrySeconds` = 6 s de son débit de repas, réduite sous `CarryGraspFull`).
- **Transport** : la charge ralentit (`CarrySlow` 15 % à pleine charge) et coûte (`CarryBurn` 10 % de la dépense de base).
- **Consommation** : affamé et à l'arrêt, l'animal mange dans sa main à son propre débit, sans partage avec les rivaux de la
  case. L'énergie n'est créditée **qu'à l'ingestion** ; le repas, le régime et la dispersion des graines (depuis la case où le
  fruit a été cueilli) sont comptés une seule fois, à ce moment-là.
- **Déclenchement** : un adulte qui vient de décider de partir prend un de ses petits s'il y en a un dans sa case et sa
  couche, sinon une poignée de ce qu'il mangeait. Aucun tirage aléatoire.
- **Interruptions** : à la fuite la nourriture tombe (un petit est gardé) ; à la mort tout tombe ; au bout de
  `MaxHoldSeconds` (60 s) la nourriture est lâchée. Ce qui tombe retourne au stock de la case jusqu'à sa place (capacité du
  sol, des arbres, des cadavres), le reste est perdu et compté.
- **Bilan** (`FEvoCarryLedger`, par aliment) : `stock initial + production = stock final + tenu + mangé au stock + mangé à la
  main + perdu`, exact quand seules les créatures agissent (`DevStepCreatures`).

**Porter un petit** — Un parent (l'un des deux) prend un de ses petits plus jeune que `CarryYoungAge` (la moitié de sa
maturité), assez léger (`YoungLoad` : 35 % de sa masse pour une pleine prise). Le petit est référencé par Id, un seul
porteur, jamais de cycle (un petit ne porte pas, un porté ne porte pas). Il reste compté une fois, dépense son métabolisme,
peut manger dans la case du porteur, mais ne décide plus de déplacement et **n'est pas à portée des chasseurs**. Un seul
chemin déplace un animal (`RelocateCreature`) : cases, couches et compteurs du porteur et du petit ensemble, bond de chasse
et changement de couche compris. Un petit est posé à sa maturité de portage, à la mort du porteur, à une inondation, ou si
le porteur entre dans une couche où il ne peut pas vivre (sauf la canopée : on monte un petit dans un arbre ; lâché là, il
redescend par le repli d'habitat). Pas de planage avec un petit dans les bras. Les liens sont reconstruits par Id au
chargement.

**Lutter** — Dans `TryHunt`, quand le chasseur ou la proie a des membres libres, leurs prises pondérées par la masse se
confrontent (`RelativeAdvantage`) : ± `WrestleWeight` × l'avantage, au plus `WrestleCap` (30 %), en plus de la défense et
de la masse déjà comptées. Les deux paient `WrestleBurn` de leur dépense de mouvement, gagnée ou perdue. Aucun tirage de
plus.

**Gestes** (rendu seul) — La main droite se tend vers le stock (vers le bout des branches en cime, vers le sol sinon), les
doigts se ferment pendant la prise, la charge est tenue devant la poitrine (une petite boule de nourriture), la main la
porte à la bouche au repas, les deux bras poussent en avant dans une lutte, le petit est dessiné en travers de la poitrine
du porteur, à l'endroit de sa main. Le podium les mesure.

**Premières historiques** (décision 5) — Trois formes, jugées sur le corps développé d'une naissance viable, seulement pour
un génome qui a son propre graphe :
- **pattes retrouvées** (`RegainedLegs`) : une paire réexprimée après sommeil (`Origin` = `Reexpressed`, donc un épisode sans
  appui dans la lignée) qui porte au moins `RegainedBearing` (0,5) ;
- **forme dressée** (`Upright`) : une seule paire porte le corps, redressement ≥ `UprightMin` (0,75) et équilibre ≥
  `UprightBalance` (0,85) ;
- **mains préhensiles** (`PrehensileHands`) : une paire libre (ni appui ni contact) devant les pieds, une main (doigts et
  pouce), une prise ≥ `HandsMinGrasp` (0,05).

Chaque forme est datée trois fois, chacune avec son témoin : **apparition** (premier nouveau-né viable), **première
utilisation** (une marche au sol pour les pattes et la posture, une prise ou une cueillette à la main pour les mains ; comptée une fois
la forme apparue, si bien qu'une forme déjà présente dans une ancienne sauvegarde attend son premier nouveau-né) et
**première transmission** (un petit qui la montre, né d'un parent qui la montrait, sans que la paire concernée ait changé à
sa naissance). La preuve (`FEvoBodyMilestone` dans le registre de vie, sauvée en v16) garde l'individu, ses parents, sa
génération, la case, le pas, les deux mesures, la paire et l'animal où elle est apparue ou s'est réveillée (la chaîne de
la 7B), la lignée de ses mères et son génome complet : la galerie retrouve le bon individu après scission, élagage et
rechargement. Un événement `BodyMilestone` (journal) est émis ; la chronique a trois premières de plus (`DA_Chronicle`,
version 1 de ses réglages par défaut, ajoutées au chargement) dont la règle générique `Milestone` lit la preuve, pas la
fenêtre d'événements : la première est écrite même si l'événement a quitté l'historique. Les anciennes premières `Crawl` et
`Biped` restent. Rien de tout cela n'est lu par un choix (`AbilitiesOf` inchangé).

**Voie quadrupède → bipède, marche FreeHands** — Même bipède dressé (queue 0,85, proportions 0,7), mêmes extrémités de prise
sur la paire avant : A marche sur ses phalanges (paire de patte, au sol), B a des bras libres. Cible : herbe haute et un
chasseur ; témoin : plaine rase sans chasseur (`paths_upright.txt`, `paths_upright_confirm.txt`). Graines 1000 à 50 × 5 :
+1,42 [+0,17 ; +4,54] dans la cible, −0,21 [−0,35 ; −0,05] au témoin, conforme ; graines 3000 à 20 × 5 : même sens, non
tranché (+0,32 et −0,13). Avec trois chasseurs la cible s'effondrait ; la forêt dense donnait un léger avantage aux bras
(+0,09 [−0,01 ; +0,25]), d'où le témoin en plaine rase que prévoit la roadmap.
