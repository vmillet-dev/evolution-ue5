# Phase 7E — Un monde que les organes pourront lire

Document de conception de la tranche 7E, tenu à jour lot par lot (sur le modèle de [PHASE_7_CORPS.md](PHASE_7_CORPS.md)).
Sections E1 à E4 de [l'instruction technique](PHASE_7_INSTRUCTIONS_TECHNIQUES.md#7e). Réglages : `DA_SimulationConfig >
World fields` (`FEvoWorldFieldSettings`). Code : `Source/evolution/Simulation/EvoWorldFields.*` (types, noyaux purs) et
`EvoSimulationFields.cpp` (branchement dans le sous-système). Essais : `evo.TestFields`, `evo.Fields`, `fields.txt`.

## 7E-1 — Champs, cadence, sauvegarde

### Deux usages des données de case

Les facteurs d'environnement (température, humidité, altitude) restent ce qu'ils sont : une valeur par case, une plage de
confort, un coût et deux causes de mort. Les **champs du monde** sont autre chose : des signaux que les organes liront en
7F, et dont certains porteront des effets en 7E-2. Ils ne prennent ni place de tolérance ni cause de mort. Chacun a :

- un **Id** stable (`Wind`, `Light`, `Weather`, `Noise`, `Scent`, `Substrate`, `Heat`), le même que sa fiche dans
  `DA_FieldSenseCharter` (le validateur vérifie la cadence de la fiche contre celle du réglage) ;
- une **cadence** en pas entiers (`StepCount % période == 0`, `Δt = période × Dt`), son **dernier pas** de calcul et un
  indicateur de **validité** (champ calculé au moins une fois depuis le départ ou le chargement) ;
- des **canaux** : tableaux contigus de la taille de la grille, ou par case et couche quand le signal l'exige (bruit et
  chaleur émis). Valeur publiée, tampon d'écriture et accumulateur de sources sont séparés ;
- des **cartes** numérotées à part (elles s'ajoutent à la fin de la liste des cartes : les numéros des scripts ne
  changent pas).

### Les sept champs

| Champ | Cadence | Canaux | Calcul |
|---|---|---|---|
| Lumière (`Light`) | chaque pas | jour du ciel par case ; couches par fonction | Soleil du pas achevé (même fonction au départ, au chargement et au premier pas), crépuscule, nuages de la météo. Une couche en dessous d'un couvert est assombrie (`CanopyShade`), le terrier est noir, l'eau absorbe avec la profondeur, `ZoneDark` éteint tout. Calendrier : année, saison, déclinaison, photopériode |
| Vent (`Wind`) | 10 pas | vecteur tangent par case, en cases/s | Fonction pure de la graine, du temps du pas et du relief : trois bandes zonales (alizés, vents d'ouest, vents polaires) et leurs retours méridiens, décalées par la saison, plus des tourbillons à divergence nulle qui tournent lentement (fonction de courant), freinés sur les terres hautes |
| Météo (`Weather`) | 10 pas | brouillard, pluie, orage (0–1) | Fronts déterministes : chacun naît, vit et meurt à des dates fixées par la graine (pas de flux aléatoire), dérive avec les bandes de vent. Pluie = front × humidité au-delà d'un seuil ; orage = pluie forte et chaude ; brouillard = air humide, calme, frais ou près de l'eau. La pluie passagère ne touche ni `Humidity` ni `HumiditySetting` |
| Bruit (`Noise`) | chaque pas | émis par case et couche ; ambiant par case | Émis : animaux en marche (masse × vitesse) et cris des actions du pas précédent (alarme, attaque, capture, fuite, lutte, naissance), déposés comme impulsions en attente. Ambiant : vagues sur les côtes (vent), pluie, orage. Pas de propagation dans le champ : en 7F, l'oreille évaluera les cases sources de son anneau avec le bruit ambiant chez elle (pas de double atténuation) |
| Odeurs (`Scent`) | 4 pas | un canal par entrée de données (proie, charogne, partenaire, territoire) | Sources intégrées à chaque pas (les vivants du début de pas, le stock de charogne), vidées à la publication. Transport orienté par le vent, diffusion, demi-vie, lessivage par la pluie, plafond, plancher (une trace plus faible que `Floor` s'éteint). Les pistes suivent les cases visitées |
| Substrat (`Substrate`) | 30 pas et à chaque relief changé | une part par sol (sable, roche, boue, neige, terre) | Règles en données sur les grandeurs de case (pente, rivage, altitude, température, humidité...) ; priorité par ordre, mélange ; le dernier sol prend le reste |
| Chaleur (`Heat`) | 3 pas (ressentie) ; chaque pas (émise) | température ressentie par case ; chaleur émise par case et couche | Ressentie = température − refroidissement par le vent − pluie + soleil. Émise = somme des occupants (masse^0,75) : la signature que lira la fossette thermique (7F). La régulation de chacun arrive en 7E-2 |

Aucun de ces champs n'a encore de lecteur biologique : les parties restent identiques bit à bit au témoin 7D2. La 7E-2
branche les effets (vent sur le planage, saisons sur la pousse, substrat sur la marche, régulation thermique) avec une
nouvelle référence de banc ; la 7F branche les sens.

### Ordre dans le pas

```text
StepSimulation
    SimTime, StepCount
    UpdateFieldsBeforeClimate : vent (10 pas), météo (10 pas)
    climat, plantes et aliments, arbres (inchangés)
    UpdateFieldsAfterClimate : substrat (30 pas ou relief changé), chaleur ressentie (3 pas), bruit ambiant (si vent ou météo)
    UpdateFieldsBeforeDecisions : calendrier et soleil, lumière ; bruit émis = impulsions en attente + marcheurs du début de pas ;
            chaleur émise ; sources d'odeur accumulées ; odeurs (4 pas) transportées puis publiées
    UpdateCreatures : décisions (les champs du pas sont les mêmes pour tous) ;
        RecordAction : chaque cri dépose une impulsion pour le pas suivant
```

`DevStepCreatures` (qui ne joue que les créatures) passe aussi par `UpdateFieldsBeforeDecisions`.

### Transport des odeurs

Pour chaque bord `i → j` (cinq ou six voisins), la direction de `j` est projetée dans le plan tangent en `i` et normalisée
une fois pour toutes. Le taux sortant par bord est `D + (2/3) × max(0, vent_i · direction)` (par seconde, vent en cases/s ;
le facteur 2/3 est le flux à travers un côté d'hexagone de largeur 1). La part qui sort pendant `Δt` est plafonnée
(`MaxOutflow`) : au-delà, tous les bords sont réduits dans la même proportion et le reste demeure sur place. Seul l'ancien
tampon est lu. La conservation est exacte hors demi-vie et lessivage. Les essais vérifient : conservation sans pertes,
centre de masse immobile sans vent, déplacement sous le vent et symétrique quand le vent s'inverse, pôles et pentagones,
demi-vie, plafond.

### Sauvegarde (v17)

Sauvé par Id de champ et de canal : dernier pas, valeurs publiées qui ont une mémoire ou qui ne se déduisent pas de l'état
sauvé (odeurs, accumulateurs d'odeur, météo, substrat, chaleur ressentie) et impulsions de bruit en attente. Recalculés sans
avancer le temps au chargement : vent (fonction pure du pas de son dernier calcul), lumière, bruit ambiant. Le chargement ne
diffuse, n'émet ni ne tire rien. Une sauvegarde plus ancienne démarre d'un état explicite : pas d'odeur ni de trace, météo
et substrat calculés au pas du chargement. Les champs liés au relief (vent, substrat, bruit ambiant) sont recalculés à
`RefreshTerrain` (gestes, niveau de la mer, même en pause), à leur dernier pas.

La somme de contrôle des champs (`ComputeFieldChecksum`, affichée par `evo.Checksum`) est à part de celle de l'état
biologique : les bancs restent comparables tant que les champs n'ont pas de lecteur.

### Cartes

Quatrième groupe « Monde » dans le panneau des cartes : jour, photopériode, vent, brouillard, pluie et orage, bruit émis,
bruit ambiant, un par canal d'odeur, substrat, température ressentie, chaleur émise. Flèches du vent et lecture au survol :
7E-2.

### Coût (mesuré, `evo.StepCost 2`, graine 8919 à la minute 30, 170 individus, éditeur ouvert à côté)

Premier jet : 0,42 ms par pas (p95 1,25 ms). Les tourbillons du vent recalculaient leurs paramètres dans chaque case, et le
transport recalculait les parts des bords pour chaque canal. Après précalcul (tourbillons une fois par mise à jour,
trigonométrie des latitudes à l'allocation, parts des bords communes aux canaux, une seule passe pour les quatre canaux,
couches de bruit vides non effacées) et cadences mesurées (vent 3 → 10 pas, odeurs 2 → 4 pas) : **0,066 ms par pas**, dont
odeurs 0,031, vent 0,010, lumière 0,007, vivants 0,006, météo 0,005, substrat 0,004, chaleur ressentie 0,002, bruit ambiant
0,001. La cible de la charte (0,05) est dépassée de 30 % par les odeurs : à reprendre si le chantier d'optimisation le
demande (lecture par rassemblement plutôt que dispersion, ou moins de canaux).

### Saisons

Le calendrier tourne dès la 7E-1 (`YearSeconds`) et décale les bandes de vent. L'inclinaison qui ferait varier la
déclinaison du soleil (`SeasonTilt`) reste à 0 dans ce lot : le soleil biologique garde sa déclinaison fixe actuelle (la
nuit ne change pas, d'où la parité). La 7E-2 la relève, avec la pousse et la reproduction saisonnières.

## 7E-2 — Ce que les vivants lisent des champs

Chaque effet est une règle courte, réglée en données à côté de son champ, et chacun a son expérience contrôlée dans
`evo.TestFieldEffects` (`field_effects.txt`) : une copie d'un animal vivant, des champs posés à la main, le monde remis en
place après. Un réglage nul donne le témoin (sans saisons, sol neutre, régulation sans coût ni effet) ; `evo.Config` règle
ces champs imbriqués (`evo.Config Fields.Calendar.SeasonTilt 0`, `evo.Config Fields.Substrate.EffectScale 0`).

### Saisons

Le soleil biologique prend sa déclinaison saisonnière : `BaseDeclination` (12°, le cours fixe d'avant) plus `SeasonTilt`
(20°) fois le sinus de l'année ; le ciel lit la même déclinaison (`GetSunDeclination`). La saison d'une case est le sinus de
sa latitude autour de l'axe du soleil fois ce sinus, ramené à l'inclinaison de référence : de −1 (fond de l'hiver) à 1
(plein été), exactement 0 sans inclinaison, de moyenne nulle sur l'année.

| Effet | Règle | Réglage |
|---|---|---|
| Pousse de l'herbe | × max(0,05 ; 1 + 0,4 × saison) : moyenne annuelle exactement 1 (même apport qu'une saison fixe) | `GrowthSwing` |
| Fruits | × max(0,05 ; 1 + 0,6 × saison) | `FruitSwing` |
| Reproduction | seuil d'énergie × (1 + 0,15 × hiver), plafonné sous une réserve pleine | `WinterBreeding` |
| Données | grandeur de case `Season` (et `FeltTemperature`) pour les règles des aliments produits et du sol | `EEvoCellQuantity` |

Mesuré (à 61° du cours du soleil) : pousse ×0,65 à ×1,35 sur l'année, moyenne ×1,0000 (fruits aussi) ; jour de 100 % en
été et 42 % en hiver ; se reproduire demande ×1,13 de réserve en hiver. Avec la déclinaison de base de 12°, le nord n'a
jamais de nuit polaire, le sud si : la pousse, elle, reste symétrique (elle lit la saison, pas la durée du jour). Les
migrations ne sont pas commandées : elles suivent l'herbe et les fruits qui se déplacent.

### Vent

| Effet | Règle | Réglage |
|---|---|---|
| Plané et vol | vitesse × (1 + vent le long du trajet / vitesse de plané), bornée 0,3 à 2 | `GlideWind`, `GlideWindRange` |
| Atterrissage | hauteur admise + 0,15 par case/s de vent dans le dos (moins contre lui) | `GlideWindHeight` |
| Feu | chaque case en feu allume ses voisines sous le vent à 2,5 × vent vers elles (part de sa force), deux anneaux | `FireWind`, `FireSpreadRings` |
| Froid | le refroidissement de la température ressentie (7E-1) que lit la régulation | `Heat.WindChill` |

Le feu passe par `ComputeFireZone`, que lisent le geste (`UEvoAction_AddPlants`) et son aperçu (`DescribeStakes`) : l'empreinte
montrée est la zone brûlée. Mesuré : un plané d'une case prend 0,69 s vent de 0,3 case/s dans le dos, 0,87 s par calme et
1,18 s contre lui ; un atterrissage 0,136 plus haut que le départ (hauteur de plané 0,12) n'est atteint que vent dans le dos ;
un feu de 7 cases en prend 16 de plus sous un vent d'est de 0,3 case/s, son centre se déplace de +0,77 case vers l'est et de
−0,78 quand le vent tourne ; l'aperçu montre les 23 cases brûlées.

### Météo

Le brouillard et la pluie voilent la vue à la chasse (×(1 − 0,5 × brouillard − 0,25 × pluie), au moins 0,3), comme la nuit ;
un brouillard épais (0,6 et plus) retire un anneau à la vue d'un animal qui choisit où aller. La chasse lit désormais
`GetHuntSight` et le choix du trajet `GetViewRings`. Le reste (odeurs lavées, bruit masqué) pèsera sur les sens en 7F.

### Sol

Les effets de chaque sol sont mélangés par les parts de la case (`MixSubstrateEffects`, dérivés des parts : jamais
sauvés) : vitesse et effort de la marche au sol, facilité de fouille (vitesse dans les terriers, aliments tirés du sol),
durée des pistes (demi-vie des canaux `bTrail` : proies, partenaires, territoire ; pas la charogne). La traction des membres
qui touchent le sol sans porter rend la moitié de la vitesse perdue (`TractionGrip`). `EffectScale` 0 donne le témoin.

| Sol | Marche | Effort | Fouille | Pistes |
|---|---|---|---|---|
| Neige | ×0,90 | ×1,10 | ×0,6 | ×2,5 (50 s pour une piste de proie) |
| Roche | ×0,97 | ×1,03 | ×0,15 | ×0,3 (6 s) |
| Sable | ×0,95 | ×1,05 | ×1,4 | ×0,8 (16 s) |
| Dunes | ×0,90 | ×1,10 | ×1,3 | ×0,5 (10 s) |
| Boue | ×0,87 | ×1,13 | ×1,2 | ×2,5 (50 s) |
| Terre | ×1 | ×1 | ×1 | ×1 (20 s) |

Les premières valeurs (neige 0,7, dunes 0,7, boue 0,65...) ralentissaient trop : réduites deux fois, la seconde après la
comparaison sur 60 graines (plus bas). Le camouflage par le sol attend la vue des prédateurs (7F).

### Régulation thermique

Un gène hérité, `Thermoregulation` (0,5 chez les fondateurs, sans coût de gène), et le trait `Regulation` qui le lit (r).
Les configurations du génome faites avant le reçoivent au chargement (`UEvoGenomeConfig::DefaultsVersion`, propriétaire
préservé) ; les sauvegardes plus anciennes remplissent le gène à sa valeur par défaut (disposition par Id). Les réglages
sont dans `DA_SimulationConfig > Thermoregulation` (`FEvoThermalSettings`). Une seule réponse par corps et par case
(`EvaluateThermal`), calculée pour chaque animal avant la première décision du pas (`FEvoCreature::Activity`,
`ThermalUpkeep`, jamais sauvés) :

- froid ressenti f et chaleur h au-delà de la plage de confort du facteur Température (la fourrure et la taille la
  déplacent déjà), sur 12 et 10 degrés, après l'abri de la case ; le terrier et l'eau retirent 80 % de l'écart entre ressenti
  et air ;
- activité = max(0,2 ; 1 − 0,6 × f × (1 − r)) : vitesse, repas, énergie des déplacements et course à la chasse ;
- entretien = métabolisme de base × (r − 0,5) × (0,3 + 0,6 f + 0,3 h) : nul pour les fondateurs, négatif pour un corps
  économe, positif pour un corps qui reste actif ; compté dans le poste du facteur Température (`ThermalBurn` en sous-poste) ;
- stress du facteur Température : froid × (1 − 0,8 (r − 0,5)), chaud × (1 + 0,4 (r − 0,5)) — le même dans
  `EvaluateEnvironment`, `GetFactorFit` et la performance ;
- chaleur dégagée × (0,3 + 0,7 r) : la signature que lira la fossette thermique (7F).

La température ressentie gagne 6° entre la nuit et le plein soleil (`SunWarmth`, 3 en 7E-1) : un corps qui régule peu
ralentit la nuit dans le froid. Mesuré (ectotherme / fondateurs / endotherme) : ressenti −15,5° pour un confort dès −9,5° :
activité 0,70 / 0,85 / 1,00, entretien −0,45 / 0 / +0,45 par seconde ; ressenti 9° : entretien −0,23 / 0 / +0,23. Bilan
d'énergie dans les deux sens (en métabolismes de base) : riche et froid, l'endotherme gagne (+2,57 contre +2,12) ; pauvre et
froid (−0,45 contre 0) ou pauvre et doux (−0,23 contre +0,23), l'ectotherme. `evo.TestTradeoffs` lit maintenant l'activité au
froid, les stress et l'entretien.

### Cartes

La lecture au survol d'une carte « Monde » (`DescribeFieldMap`, jamais de calcul) donne les valeurs avec leurs unités, ce
qu'elles font aux vivants et l'âge du relevé : saison, pousse et seuil de reproduction ; vent (vitesse, direction en
rose des vents, plané sous le vent, froid, feu) ; brouillard, pluie, orage et vue à la chasse ; bruit ; odeur et durée des
pistes sur ce sol ; parts du sol et leurs effets ; ressenti, air et chaleur des corps, avec la réponse thermique de l'animal
suivi (régulation, activité, entretien). Les flèches du vent attendent la 7E-3.

### Banc et coût

Nouvelle référence `Tools/Fixtures/Witness/7E2` : 39,3 / 41,8 / 257,6 individus à 10, 12 et 30 minutes (7D2 : 62,1 / 80,8 /
431,0), 2 extinctions sur 10 à 30 minutes, 30 rejeux identiques, corps fixes et articulations identiques à la 7D2. Le banc de
10 graines ne permet pas de juger : le seul gène ajouté change la suite des tirages, donc chaque partie. Comparaison sur 60
graines de 30 minutes (départs 1000 et 3000, prédateurs à la 5e minute) :

| Version | Moyenne | Médianes (1000 / 3000) | Extinctions |
|---|---|---|---|
| 7E-1 (biologie de la 7D2) | 411 | 183 / 474 | 8 |
| 7E-2, tous les effets coupés (seul le gène) | 391 | 176 / 377 | 12 |
| 7E-2, premier réglage du sol (moitié des graines) | 269 | 146 | 9 sur 30 |
| 7E-2 complète | 402 | 130 / 225 | 9 |

À 12 minutes (prédateurs à la 3e) sur 30 graines : 7E-2 complète 56,0, sans régulation 38,3, sans saisons 53,4, sans aucun
effet 53,5. Les effets ne réduisent pas la survie au-delà du bruit ; le premier réglage du sol (neige 0,7...) la réduisait.

Coût (`evo.StepCost 2`, graine 8919 à la minute 30, `witness_bodies.txt`) : pas complet 0,42 ms à 496 individus, dont
créatures 0,159 (0,32 µs par animal, 0,29 en 7D2) et champs 0,089 : odeurs 0,043, vivants 0,016 (réponse thermique comprise),
vent 0,010, lumière 0,007, météo 0,005, sol 0,005, ressenti 0,002, bruit ambiant 0,001.

### Reste pour la 7E-3 et la 7F

- 7E-3 : flèches du vent sur la carte, signature visible de la régulation sur le corps, leviers (outils de saison, de vent,
  de météo et de sol ; émissions temporaires ; nœuds planétaires de `DA_ResearchTree` ; `FEvoPlanetModel`). Fait, voir
  ci-dessous.
- 7F : le bruit, les odeurs, le brouillard et la chaleur des corps n'ont d'effet que par les sens ; leur preuve de
  comportement reste ouverte.

## 7E-3 — Flèches du vent, signature de la régulation, leviers

Le joueur change le milieu, jamais une lignée (« la pression thermique agit sur le milieu ; le joueur ne choisit pas le
métabolisme d'une lignée »). Chaque levier est un outil de la palette, ouvert par un nœud planétaire de `DA_ResearchTree`
dans une partie avec l'arbre, libre en évolution libre. Des leviers neutres laissent une partie exactement comme avant :
somme de contrôle, banc et empreinte des modèles de planète.

### Flèches du vent

`UEvoFieldArrowsComponent` (composant de `AEvoPlanet`, maillage procédural régénéré, jamais sauvé) : une flèche plate par
case, posée au-dessus du sol ou de la mer, dans la direction où souffle le vent publié, bordée d'un liseré sombre pour se lire
sur les couleurs claires comme sombres de la carte. Sa longueur et sa couleur suivent la vitesse (rien sous 0,015 case/s,
pleine longueur à 0,45). De l'orbite, on lit les ceintures, leurs retours et les tourbillons. Les flèches ne sont dessinées qu'avec la carte du vent ; elles sont
reconstruites quand le vent est recalculé, quand le relief change ou quand un levier le modifie (au plus quatre fois par
seconde réelle, car à ×100 le vent change plusieurs fois par seconde). Matériau `M_FieldArrows` (translucide, une lueur court
de la queue à la pointe), chargé par chemin : `BP_Planet` n'a pas eu à être régénéré. La légende de la carte le dit.

### Signature de la régulation

`FEvoRegulationLook` (`UEvoCreatureVisualSet` > Colors > Regulation, valeurs par défaut en C++, donc sans régénérer les jeux
d'apparence) : le rendu demande la réponse thermique de chaque animal visible (`EvaluateThermal`, la même que le
métabolisme) et en tire :

- un pelage au-dessus de la régulation des fondateurs (0,5) : couleur chaude et pâle mêlée à 35 % à r = 1, tronc 7 % plus
  épais ; au-dessous, une peau nue et sombre qui prend le soleil (40 % à r = 0, tronc 4 % plus mince) ;
- un corps qui régule gonfle son pelage au froid (+10 % × froid × r) et rougit les zones qui dissipent la chaleur au chaud
  (pattes, pieds et tête : rouge mêlé à 60 % × chaleur × r) ; un ectotherme ne fait ni l'un ni l'autre ;
- les fondateurs au repos gardent exactement l'apparence d'avant.

`evo.Regulation <0..1> [heat <degrés>]` donne cette régulation à l'animal suivi et chauffe ou refroidit sa case pendant
deux minutes (partie jetable) ; `levers_views.txt` filme les cinq cas.

### Les leviers

| Outil (`DA_Tool_*`) | Action | Ce qu'il change | Nœud planétaire (découverte) |
|---|---|---|---|
| Ciel et saisons (`Sky`), global | `UEvoAction_SetSky` | inclinaison des saisons (0 à 40°), durée du jour (1 à 12 min) et de l'année (10 à 60 min) pour toute la planète | Ciel et saisons (première migration) |
| Vents (`Wind`), pinceau durable | `UEvoAction_SetWind` | facteur du vent des ceintures, de 0 (abri) à 3 (couloir) | Vents (premier plané) |
| Météo (`Weather`), pinceau durable | `UEvoAction_SetWeather` | tendance de −1 (ciel clair) à +1 (humide) | Météo (une espèce s'installe en montagne) |
| Sols (`Ground`), pinceau durable | `UEvoAction_PaintGround` | part d'un sol peint (sable, roche, dunes, boue, neige) ou rendu à la nature | Sols (premiers terriers) |
| Grondement (`Noise`), Labo | `UEvoAction_FieldEmission` | bruit ajouté au bruit ambiant, 30 s à 5 min | Bruits et odeurs (des chasseurs vivent de leur chasse) |
| Leurre (`Scent`), Labo | `UEvoAction_FieldEmission` | odeur posée chaque pas sur un canal (proie, charogne, partenaire, territoire) | Bruits et odeurs |
| Source de chaleur (`Heat`), Labo | `UEvoAction_FieldEmission` | degrés ajoutés au ressenti (−20 à +20), lus aussitôt par la régulation | Sources de chaleur (une espèce s'installe dans la toundra) |

- **Ciel et saisons** est un outil global, comme le niveau de la mer : réglé dans la barre d'outils, appliqué depuis elle,
  toujours confirmé (`UEvoPowerAction::IsGlobal`, `CancelSettings`). Le soleil et l'année reprennent là où ils en sont : un
  changement de durée déplace un décalage (`FEvoSkyLevers::DayShift`, `YearShift`), jamais l'astre. Le soleil, la lumière et
  le vent sont recalculés à leur propre pas, même en pause.
- **Vents** : le vent des ceintures (fonction pure de la graine et du pas) est multiplié par le réglage durable de la case.
  Il change le plané, le feu, les odeurs, le brouillard (qui se forme par calme) et le froid ressenti (8 °C par case/s) : une
  vallée abritée est un refuge thermique, un couloir un col froid.
- **Météo** : sur un ciel humide, une bruine de `TendencyDrizzle` (0,45) × tendance × humidité de l'air tombe même sans front,
  et le brouillard se forme 30 points d'humidité plus bas (`TendencyFog`) ; sous un ciel clair, la pluie des fronts est
  multipliée par 1 + tendance (aucune à −1) et le brouillard demande 30 points de plus. Distincte de l'humidité durable du
  climat local (`HumiditySetting`).
- **Sols** : la part peinte remplace autant du mélange que donnent les règles ; marche, effort, fouille et pistes suivent ;
  « rendu à la nature » efface la peinture.
- **Émissions** : une zone d'expérience (`FEvoExperimentZone::NoiseEmission`, `ScentChannel` et `ScentEmission`,
  `HeatEmission`), avec sa durée et son bord adouci. Le grondement et le leurre n'ont pas encore de lecteur biologique (7F) :
  leur aperçu le dit. La chaleur agit tout de suite sur l'activité, l'entretien et le stress.
- Les nœuds n'ajoutent pas de capacité à la planète (des outils, pas de la place) ; chacun s'ouvre aussi après deux objectifs.
  Le long hiver n'a pas de source de chaleur (aucun outil n'y réchauffe la planète) ; les autres défis reçoivent les sept
  outils. Le générateur complète les palettes et l'arbre des contenus existants sans rien retirer.
- Chaque geste passe par le chemin commun des outils : aperçu (`DescribeStakes`) de la zone réellement touchée, geste du
  joueur dans la chronique, lecture au survol des cartes « Monde » (« votre main règle ici le vent à ×0 »).

### Sauvegarde (v18) et modèles de planète

Instantané v18 (témoin `EvoV17.sav`) : `Sky` (inclinaison, durées, décalages) et `CellLevers` (couches par Id : `Wind`,
`Weather`, `Ground.<sol>`, seulement si touchées) ; les émissions voyagent avec leurs zones. Une sauvegarde plus ancienne lit
le ciel de la config et rien de peint. Le modèle de planète (`FEvoPlanetModel`, `CapturePlanet`, `StartGame`) garde
l'inclinaison, les durées et les couches durables, jamais la météo du moment, les pistes ni les émissions ; une partie
lancée d'un modèle part de son soleil et de son année du début (décalages nuls). `Print()` n'ajoute les leviers que s'ils
ont été touchés : l'empreinte d'un modèle neutre est celle d'avant, et les records comparent des départs équivalents.

### Vérifications

- `evo.TestEdition levers` (`levers.txt`, aussi dans `edition.txt`) : les sept outils dans la palette, à leur famille, libres
  en évolution libre, seul le ciel global ; ciel à 35°, jour de 3 min, année de 15 min sans saut (soleil 79,40° avant et après,
  année 0,0206 avant et après ; +180,0° en 90 s, la moitié d'un jour de 3 min ; déclinaison = 12° + 35° × sinus de l'année) ;
  vallée abritée (réglage 0,02, aucune case touchée hors de la zone montrée avant le geste ; 2 542 flèches pour 2 542 cases
  ventées, aucune sans la carte) ; côte humide (bruine au moins celle de la tendance, 0,17) puis ciel clair (pluie 0) ; sable
  peint à 80 % sur la terre puis rendu à la nature (part des règles exactement retrouvée) ; source de chaleur +12,00° ressentis,
  grondement +3,00 au bruit ambiant, leurre posé sous le vent ; sept gestes dans la chronique ; sauvegarde au milieu (source en
  cours) puis 30 s : mêmes sommes de biologie et de champs qu'une partie jamais interrompue ; émissions finies à leur heure ;
  modèle de planète avec ses leviers, empreinte d'un modèle neutre identique à l'ancienne formule, partie lancée du modèle avec
  ses leviers et sans la météo du moment ; long hiver sans source de chaleur ; avec l'arbre, les sept outils verrouillés, la
  météo ouverte par une colonisation de montagne, tout ouvert après deux objectifs.
- `evo.TestFieldEffects` 41/41 : la signature (fondateurs au repos inchangés ; pelage plus clair et tronc ×1,07 au-dessus,
  peau plus sombre et ×0,96 au-dessous ; ×1,17 au grand froid ; extrémités rougies au grand chaud, jamais chez l'ectotherme).
- Banc de parité contre `Tools/Fixtures/Witness/7E2` : 30 parties et 30 rejeux identiques, corps et articulations identiques.
  Coût (graine 8919, minute 30, 496 individus) : pas complet 0,421 ms (0,422 en 7E-2), champs 0,090. Affichage
  (`frames_regulation.txt`, même partie, 2 000 animaux, en pause, signature avec / sans / avec) : 8,27 / 8,17 / 8,23 ms par
  image depuis l'orbite, 7,71 / 7,82 / 7,81 ms près du sol, soit l'ordre du bruit (`evo.RegulationLook 0` la coupe).

### Voie thermique en survie

Charte des voies, version 6 (`paths_warmth.txt`, voie `Warmth`) : les fondateurs reçoivent plus (B) ou moins (A) du gène
`Thermoregulation`. La régulation n'agit que sous la plage de confort, et les fondateurs de l'archétype y sont à l'aise jusque
vers −11 °C (fourrure, tolérance au froid). Un premier passage à +2 °C avec eux ne mesurait donc que le coût : réguler y était
défavorable partout (marche faible −0,27 [−0,40 ; −0,14] « au froid », −0,18 au témoin). La voie part donc de corps nus (peu
de fourrure et de tolérance au froid : confort dès +1 °C environ). Une cible froide sans chasseur (−3 °C, herbe qui tient le froid) laissait encore
la régulation défavorable (−0,24 et −0,29 à 10 × 3) : nourriture abondante et uniforme, la vivacité n'y sert à rien. D'où la
cible retenue, celle où la vivacité compte : froid, nourriture abondante et un chasseur, avec pour témoin la même terre, douce.

| Marche (s de B contre A, intervalle à 95 %) | Froid chassé (1000, 20 × 5) | Doux chassé (1000) | Froid (3000, 20 × 3) | Doux (3000) |
|---|---|---|---|---|
| Faible 0,10 → 0,35 | −0,15 [−0,31 ; +0,03] | −0,33 [−0,46 ; −0,17] | −0,03 [−0,25 ; +0,26] | −0,26 [−0,49 ; +0,07] |
| Intermédiaire 0,35 → 0,60 | −0,07 [−0,21 ; +0,10] | +0,24 [−0,24 ; +0,95] | +0,04 [−0,18 ; +0,33] | −0,22 [−0,47 ; +0,20] |
| Forte 0,60 → 0,90 | −0,30 [−0,47 ; −0,11] | −0,53 [−0,69 ; −0,25] | −0,41 [−0,55 ; −0,24] | −0,07 [−0,37 ; +0,37] |

| Retour 0,60 → 0,30 | Doux et pauvre (cible) | Froid chassé (témoin) |
|---|---|---|
| Graines 1000, 20 × 5 | **+0,27 [+0,09 ; +0,46]** | +0,15 [−0,09 ; +0,45] |
| Graines 3000, 20 × 3 | **+0,43 [+0,10 ; +0,87]** | +1,21 [−0,12 ; +3,87] |

Le sens « sobriété » est vérifié sur les deux lots de graines : moins réguler paie là où la nourriture manque. Le sens
« régulation » ne l'est pas : le froid rend la régulation faible ou intermédiaire neutre au lieu de coûteuse (de −0,33 à
−0,15, de −0,26 à −0,03), mais réguler n'est favorable nulle part, et la régulation forte reste défavorable même au froid.
L'entretien (`FixedCost` 0,3 du métabolisme de base par unité d'écart aux fondateurs, plus le chauffage) pèse plus que ce qu'il
rachète (vivacité au froid, stress du froid allégé). Le mécanisme est à reprendre, comme l'instruction le demande quand une
preuve manque : baisser la part fixe de l'entretien, ou faire payer davantage la lenteur au froid. Toute retouche change les
gènes en jeu, donc demande une nouvelle référence et la comparaison sur 60 graines.

### Reste

- La voie thermique dans le sens de la régulation (ci-dessus), avant de clore la 7E.
- Le grondement et le leurre n'ont pas de lecteur biologique avant les oreilles et les narines (7F) ; la lumière par couche, le
  bruit émis et ambiant, les odeurs et la chaleur des corps sont prêts à être lus.
- Le fond coloré du sol (camouflage, pigments) attend la vue de la 7F ; le sol peint ne change pas la couleur du terrain dessiné.
