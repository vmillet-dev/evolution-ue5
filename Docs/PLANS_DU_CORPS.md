# Plans du corps et compromis

Première étape du chantier « Formes du vivant » (voir `ROADMAP.md`). Le joueur ne dessine jamais une
créature : les gènes donnent une forme au corps, et cette forme change réellement la vie de l'animal
(ce qu'il pèse, comment il se déplace dans chaque milieu, ce qu'il voit et atteint, s'il se cache ou se
fait repérer, ce que lui coûte une armure). Aucune forme n'est la meilleure partout.

Planche de référence : [`Art/Creatures/07_plans_du_corps.png`](Art/Creatures/07_plans_du_corps.png), calculée avec
les formules du jeu (dix plans du corps, valeurs relatives au quadrupède fondateur).

## 1. Ce que le génome dit du corps

| Élément du génome | Type | Défaut | Ce qu'il règle |
|---|---|---|---|
| `Legs` | module 0 à 4 | 2 | Paires de pattes : 0 sans pattes, 1 bipède, 2 quadrupède, 3 hexapode, 4 octopode. Un pas à la fois (mutation structurelle rare, 1 %). Coût 0,04 par paire : un quadrupède paie ce qu'il payait avant, un serpent l'économise |
| `BodyLength` | gène de régulation | 0,20 | Longueur du tronc, de 1 à 5 épaisseurs |
| `NeckLength` | gène de régulation | 0,25 | Longueur du cou, de 0,15 à 2,6 épaisseurs |
| `TailLength` | gène de régulation | 0,40 | Longueur de la queue, de 0,3 à 3,2 épaisseurs, seulement si le module `Tail` est présent (niveau 2 : +25 %) |
| `Proportions` | gène de régulation | 0,50 | Longueur des pattes, de 0,35 à 2,2 épaisseurs |
| `Speed` | gène fondamental | — | Devient la **puissance musculaire** : la vitesse de base, que la forme transforme dans chaque milieu |
| `Size` | gène fondamental | — | Masse de base (inchangé) |

Les trois nouveaux gènes n'ont pas de coût d'énergie propre : ils paient par le corps qu'ils
construisent (masse, mouvement, chaleur, visibilité). Ils sont diploïdes comme les autres gènes de
régulation (un allèle silencieux peut ressortir).

## 2. La forme : `FEvoBodyPlan`

Calculé avec le phénotype (`UEvoGenomeConfig::ComputeBodyPlan`), stocké dans `FEvoPhenotype::Body`,
visible en Blueprint (`FEvoCreatureView::Body`) et dans `evo.Creature`. Les longueurs sont en épaisseurs
de tronc ; chaque effet est relatif au corps du génome par défaut (qui vaut donc 1 partout, quels que
soient les réglages).

- Géométrie : tronc, cou, queue, pattes, tête, épaisseur (un tronc long s'amincit), hauteur des hanches,
  hauteur de la tête (un bipède se dresse : un tiers du tronc s'ajoute), longueur totale.
- Forme (`EEvoBodyForm`) : serpentiforme, bipède, quadrupède, hexapode, octopode.

## 3. Quatre mécanismes

Peu de règles, qui se combinent :

1. **Masse** : volume des segments (tronc, tête, cou, queue, pattes). Elle multiplie la masse de base
   (bornée entre 0,6 et 1,8) : réserves, dépense de base (en masse^0,75), vitesse de broutage, poids face
   aux autres mangeurs, proies trop grosses pour un chasseur, accès aux habitats limités en masse.
2. **Locomotion par milieu** : la puissance musculaire donne une vitesse de base, la forme décide ce
   qu'elle devient au sol (foulée, nombre de pattes, place sur le tronc, reptation), dans les terriers,
   dans l'eau (ondulation) et dans les branches (prise). Coût du mouvement : longues foulées, paires en
   plus, reptation.
3. **Stature** (hauteur de la tête) : vue plus lointaine (perception ±0,15 au plus), feuilles hautes à
   portée, mais un grand corps se voit de loin ; sous la stature par défaut, le corps se cache dans
   l'herbe (proie moins trouvée, chasseur à l'affût).
4. **Appui** : plus de pieds tiennent mieux aux troncs et portent mieux l'armure ; un bipède tient moins
   bien et porte mal ; un corps long sans pattes s'enroule.

## 4. Compromis par forme

| Forme | Avantages | Coûts |
|---|---|---|
| Sans pattes | Pas de coût de pattes ; caché dans l'herbe (stature ×0,3) ; terriers ×1,2 à 1,4 ; eau ×1,2 à 1,4 ; avec une ondulation ≥ 0,55 il nage, ≥ 0,6 il entre sous terre sans nageoires ni griffes ; s'enroule pour grimper | Rampe : 0,35 à 0,7 fois la vitesse au sol, donc fuit mal une fois repéré ; coût par pas plus élevé ; n'atteint pas les feuilles hautes ; corps long donc lourd |
| Bipède | Une paire de moins à nourrir ; se dresse : vue et feuilles hautes ; foulée libre | Équilibre : la queue doit faire contrepoids au tronc et au cou (sinon −30 % de vitesse et −40 % de prise au pire) ; prise ×0,8 ; armure ×1,4 plus ralentissante ; broute un peu moins bien ; se voit de loin |
| Quadrupède | Référence | — |
| Hexapode, octopode | Prise +7 % par paire ; creuse mieux ; l'armure et la carapace ralentissent ×0,82 et ×0,71 | −7 % de vitesse par paire au-delà de deux ; coût du mouvement +6 % par paire ; énergie des pattes ; il faut un tronc long, sinon les pattes se gênent |

## 5. Compromis par segment

| Segment long | Avantages | Coûts |
|---|---|---|
| Pattes | Foulée (vitesse en ^0,45), tête plus haute, évacue la chaleur | Coût du mouvement, se gênent sur un tronc court, freinent sous terre et dans l'eau, bouche loin du sol sans long cou, masse, se voit |
| Cou | Vue, feuilles hautes (+60 % par unité de stature), permet aux longues pattes de brouter | Masse, perte de chaleur, se voit de loin, déséquilibre un bipède, gêne sous terre |
| Queue | Équilibre des bipèdes, prise dans les arbres, ondulation (eau) | Masse, perte de chaleur |
| Tronc | Place pour les pattes, ondulation (reptation, nage, terriers, enroulement), réserves | Masse, s'affaisse sur des pattes au-delà de 2,4 épaisseurs, perte de chaleur |

Chaleur (règle d'Allen, données de `DA_SimulationConfig` > facteur température) : chaque segment long
relève la limite de froid et la limite de chaleur, centrés sur la valeur par défaut du gène (cou ±4/3 °C,
queue ±3/2 °C, tronc ±5/3 °C, pattes ±3/3 °C de 0 à 1).

## 6. Interactions voulues

- **Pâture** : la bouche atteint le sol si cou + 0,85 ≥ hauteur des hanches. Chaque épaisseur manquante
  divise la pâture par 1 + 0,6. De longues pattes sans long cou broutent mal (échassier : 69 %) ; l'herbe
  suit pleinement la pâture, les graines à 70 %, les cadavres à 50 %, les insectes à 40 %.
- **Feuilles** : leur digestion est multipliée par 1 + 0,6 × (stature − 1) : le long cou les atteint, le
  serpent presque plus.
- **Bipède** : équilibre = 0,6 + 0,35 × (queue − 0,6 × cou), borné à [0,5 ; 1]. Long cou et pas de queue :
  bipède pataud.
- **Encombrement** : chaque paire demande 0,55 longueur de patte de tronc ; au-delà, vitesse divisée par
  1 + 0,6 × excès. Le mille-pattes a besoin d'un tronc très long.
- **Ondulation** = 0,6 × part du tronc + 0,4 × part de la queue − 0,15 par paire : elle accélère la nage
  et ouvre la nage et le sous-sol aux corps longs sans pattes (`FEvoAdaptationRule::MinUndulation`).
- **Cachette** : dans l'herbe d'une case (pleine à 60 % de la biomasse maximale), un corps de stature s
  est caché de (1 − s), au plus 0,85 ; une proie cachée perd jusqu'à 60 % des attaques réussies, un
  chasseur caché en gagne jusqu'à 35 % ; une proie haute en concède 15 % par unité de stature en plus
  (au plus 1,5). Seulement au sol.

## 7. Où la simulation lit la forme

| Effet | Code |
|---|---|
| Masse, vitesse au sol, coût du mouvement, perception, prise, ralentissement de l'armure | `UEvoGenomeConfig::ComputePhenotype` |
| Vitesse par milieu (sol, terriers, eau, branches) | `UEvoSimulationSubsystem::GetCreatureMoveRate` (`BaseSpeed` × allure du milieu) |
| Cachette, affût, exposition | `Hunt` (`Visibility`) |
| Pâture et feuilles hautes | `GetFoodDigestion` (`UEvoFoodResource::GroundReach`, `HighReach`) |
| Nage et sous-sol par ondulation | `MeetsRule` (`FEvoAdaptationRule::MinUndulation`) |

## 8. Réglages (sans recompiler)

- `DA_Genome` > *Body plan* (`FEvoBodyPlanTuning`) : traits lus, plages de longueurs, volumes, foulée,
  reptation, encombrement, équilibre, terriers, eau, prise, coût du mouvement, stature, pâture, charge.
- `DA_SimulationConfig` > *Body plan* : `Concealment`, `Ambush`, `Exposure`, `ConcealmentGrass` ;
  *Habitats* > `Adaptations` : les deux règles d'ondulation.
- Chaque aliment : `GroundReach`, `HighReach`.
- `DA_Genome` > *Genes* et *Modules* : `BodyLength`, `NeckLength`, `TailLength`, `Legs` (0 à 4).

## 9. Le corps à l'écran : squelette procédural

`EvoSkeleton::Build` (`Source/evolution/Creatures/EvoCreatureSkeleton.*`) assemble chaque animal depuis son
`FEvoBodyPlan`, sans acteur ni squelette Unreal : une instance par perle, tout dans un seul maillage instancié par
apparence.

- Corps continu : des perles fines qui se chevauchent le long d'une courbe lisse (Catmull-Rom) passant par la queue, le
  tronc et le cou, puis la tête, les cuisses et jambes (os qui s'affinent) et les pieds. Quatre pièces, un maillage
  instancié chacune : segment, membre, tête, pied, faits dans Blender (voir [Art/CREATURES.md](Art/CREATURES.md)) ;
  `SM_CreatureBead` reste la pièce de secours. Le tronc a un poitrail profond, une taille, un ventre qui remonte vers les
  hanches, une croupe et des épaules qui relient les cuisses ; la queue et le cou naissent à l'épaisseur du tronc. Les
  perles sont ombrées comme un tube continu (`M_CreatureSkin`) : pas d'anneaux là où elles se recoupent.
- Organes : une pièce de l'apparence dont le parent est `Body`, `Head` ou `Tail` est posée sur cet os (yeux, oreilles,
  cornes, carapace, membrane, nageoires, griffes, bosse, plaques). Les pièces `Body`, `Head`, `Neck`, `Tail` et `Leg`
  restent dans les données, simplement non dessinées : décocher `Skeleton > bEnabled` rend l'ancien aspect.
- Pas : chaque pied reste au sol pendant `StanceRatio` de son cycle et recule d'une foulée pendant que le corps avance
  d'autant (le cycle avance avec la distance réellement parcourue) : les pieds posés ne glissent pas. Trot pour deux
  paires, tripode pour trois, vague pour quatre, bipède pied après pied.
- Relief : près de la caméra (`DetailDistance`), chaque pied et chaque perle d'un corps sans pattes prennent la hauteur
  du sol affiché, le tronc suit la pente, les genoux sont résolus par IK à deux os (coudes vers l'arrière devant, genoux
  vers l'avant derrière, pattes arquées en araignée à partir de trois paires). Au loin : perles espacées, pattes d'un
  seul segment, aucun échantillonnage du sol.
- Ondulation : une vague latérale descend la colonne, une longueur d'onde par cycle (sans pattes), un peu chez les
  corps longs sur pattes selon leur ondulation.
- Bipède : tronc redressé de `BipedPitch` s'il est équilibré, penché en avant et chaloupé s'il lui manque une queue.
- Le cou descend brouter autant que sa longueur le permet (un échassier sans cou garde la tête haute), se redresse en
  alerte ; la queue balance ; pattes écartées en plané ; pagaie à la nage ; corps dressé contre le tronc en montant.
- Galerie des ancêtres : les trois profils dessinés suivent aussi le plan du corps.
- Couches : la pose se construit dans l'ordre, un fichier par couche, chacune lisant ce que les précédentes ont placé
  (`EvoSkeletonLayers.h`) : posture (`EvoSkeletonPosture.cpp` : tronc, queue, cou, tête), pas (`EvoSkeletonSteps.cpp` : allure,
  appuis, genoux), gestes (`EvoSkeletonGestures.cpp` : membres libres, courbes de l'apparence), puis les pièces.
- Passages : rien ne commence ni ne s'arrête d'un coup. Chaque animal garde quelques ressorts d'une image à l'autre
  (`EvoCreatureMotion.*`, ressorts du moteur) : il part et s'arrête en douceur, le cou descend et remonte, la tête tourne avant le
  corps et la queue après lui, un pied resté en l'air à l'arrêt est reposé.
- Essai, éteint par défaut (`evo.BodySkin 1`) : près de la caméra, la rangée de perles laisse la place à une seule peau sur des os
  (`EvoCreatureSkin.*`, `UEvoSkinComponent`), voir [Art/CREATURES.md](Art/CREATURES.md), section 8.
- Netteté : chaque pièce dit aussi où elle était à l'image d'avant. Sans cela l'anti-crénelage (TSR) la croit immobile comme le sol
  derrière elle, et l'étale.

- Marche : la tête reste droite quand le tronc suit une pente et hoche à chaque pas, les orteils piquent quand le pied
  avance, genoux et coudes restent fléchis (les corps à trois paires et plus pendent entre des pattes arquées). Les
  courbes du pas (pied, tronc, tête, queue) peuvent venir du rig de marche de Blender (*Skeleton > Gait*).

Réglages dans chaque apparence (`DA_Visuals_*` > *Skeleton*) : pièces et matériau, épaisseur par rapport à la taille,
longueur des pattes dessinées, taille de la tête, section du tronc, poitrail, ventre, cuisses, croupe, pieds, gènes qui
épaississent le tronc ou allongent la tête, espacement des perles près et loin, distance de détail, part d'appui,
foulée, levée du pied, orteils, tête stabilisée, écartement, ondulation, inclinaison et chaloupe du bipède, balancement
de la queue, courbes d'allure, passages et poids du corps (*Motion*), gestes en chiffres et en courbes (*Gestures*), nuances. Le détail de chaque réglage et la pipeline Blender sont dans
[Art/CREATURES.md](Art/CREATURES.md).

## 10. Vérifier

- `evo.TestTradeoffs` (`coherence.txt`) : chaque gène et chaque niveau, `Legs` 0 à 4 compris, a un avantage et un
  coût ; sondes « vitesse dans les branches », « caché dans l'herbe », « vu de loin ».
- `evo.Creature` : ligne « body plan ».
- Banc : lignes « Bench body plans » (part des formes, graines où elles vivent, gènes de forme moyens,
  masse et stature moyennes).
- À l'écran : `skeleton.txt` (chaque forme de près, coûts), `render_check.txt` (`evo.TestCamera`).
- Planche : `Tools/Art/Blender/body_plans.py` (dans Blender : scène « BodyPlans », rendus dans
  `Saved/BodyPlans`), puis `py Tools/Art/Concepts/body_plan_sheet.py`. Le script Blender reprend les
  formules du C++ : modifier les deux ensemble.
