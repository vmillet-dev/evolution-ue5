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
