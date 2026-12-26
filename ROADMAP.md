# Feuille de route — Évolution

Vision détaillée : [Docs/VISION.md](Docs/VISION.md) (les « § » renvoient à ses paragraphes).

**La signature du jeu** : découvrir des formes de vie qu'on n'avait pas imaginées, mais dont on peut
comprendre l'origine. Le joueur agit sur les pressions, jamais sur les résultats.

## Comment lire et tenir cette feuille de route

- Le [journal d'avancement](Docs/JOURNAL.md) est tenu à part : ne le lire qu'au besoin.
- `[ ]` à faire, `[x]` fait **et vérifié** (compilation + script ou banc d'essai).
- Un élément commencé reste `[ ]`, suivi de *(en cours : ce qui manque)*.
- Les phases se font dans l'ordre. Chacune doit laisser un jeu jouable.

## Arbitrages (en cas d'écart avec la vision, ils priment)

| Sujet | Décision |
|---|---|
| Ordre | Une tranche complète « planage » avant la généralisation des innovations et des habitats |
| Départ de la vie | Sur terre ; l'aquatique vient ensuite |
| Biomes | Garder les 8 biomes actuels (et non revenir à 4, §18) |
| Niveaux de détail de simulation (§16.3) | Aucun tant que les mesures ne l'exigent pas : la simulation ne dépend jamais de la caméra |
| Architecture C++ (§16.1) | Des dossiers dans le module `evolution`, pas 12 modules |
| Bénédictions (§7.3) | Sélection artificielle temporaire, coûteuse et affichée ; jamais de mutation choisie |
| Intelligence et civilisation | En réserve (§17) |
| Diversité génétique (§15.2) | Jamais maintenue artificiellement |
| Fréquences de mise à jour par système (§16.4) | Pas de système général : la simulation coûte 0,05 à 0,06 ms par pas pour un budget de 9 ms par image. Un système passe à sa propre fréquence (pas fixe, donc déterministe) quand une mesure le montre ; premier cas : les arbres, une fois par seconde |
| Isolement reproductif (§6) | Sur terrain continu, une seule paire compatible des deux groupes dans la même couche (cases voisines), ou un seul hybride vivant, empêche la séparation. Juger sur les hybrides réels (`MaxHybridShare`) reste une option désactivée : à 2 %, elle triple les spéciations comportementales en 90 min |
| Forêts (§8.2, §8.3) | Le biome « forêt » est défini par le couvert arboré, qui suit le climat. Sous un couvert dense, l'ombre retire de l'herbe : la nourriture de la forêt est surtout dans la canopée |
| Régimes (§4.2) | La chasse reste une morphologie d'archétype (prédateur). Chaque ressource alimentaire est digérée selon un trait génétique, pour tous : une lignée d'herbivores peut devenir charognarde sans chasser. Un aliment n'est mangé (ni recherché) que s'il rapporte au moins la dépense de base (`MinFoodIntake`). Les malus d'un gène de régime n'agissent qu'au-delà d'un seuil (0,15) : la dérive seule ne coûte presque rien, la spécialisation coûte cher |
| Direction artistique | Planète-jouet colorée et propre (image de référence du 19/12/2026) : formes simples lisibles depuis l'orbite, détails doux de près. Le relief affiché est lissé entre les cases mais chaque centre de case garde son altitude, terres et mers restent du bon côté de l'eau, et rien du rendu ne nourrit la simulation. Pour les animaux, précisé le 26/12/2026 : réalistes, têtes mignonnes, l'étrange vient de l'évolution (« Refonte de l'univers 3D ») |
| Formes des créatures (§2.4, §3, demande du 20/12/2026) | Le corps est assemblé à partir du phénotype (plan du corps, segments, modules) et animé de façon procédurale : toute expression d'un gène se voit, et aucune forme n'est choisie à la main. Un modèle ou une animation faits dans Blender peuvent remplacer une pièce ou un mouvement par Data Asset, sans imposer une forme que les gènes n'expriment pas |
| Plans du corps (20/12/2026, [Docs/PLANS_DU_CORPS.md](Docs/PLANS_DU_CORPS.md)) | Quatre mécanismes seulement : masse (volume des segments), locomotion par milieu, stature (vue, portée, se cacher ou se faire voir), appui (prise, charge de l'armure). Le gène `Speed` devient la puissance musculaire ; la forme décide ce qu'elle devient dans chaque milieu. Les gènes de forme n'ont pas de coût d'énergie propre : ils paient par le corps qu'ils construisent. Chaque effet est relatif au corps du génome par défaut, qui ne change pas. Les pattes vont de 0 à 4 paires à 0,04 par paire (le quadrupède paie ce qu'il payait) |
| Progression et arbre de recherche (6C, 20/12/2026) | L'arbre entier est visible. À chaque palier, le joueur choisit un nœud parmi ceux dont les prérequis sont remplis ; les nœuds non choisis restent disponibles (le choix porte sur l'ordre, pas sur l'exclusion) ; les choix sont sauvegardés dans l'ordre. Un nœud a deux faces : un gène rendu possible pour les naissances futures (jamais attribué à un vivant, apparition aléatoire) et le plus souvent un élément à poser dans l'éditeur. Chaque nœud relève la capacité d'accueil de la planète. « Évolution libre » (sans verrou) est un mode à part, jamais le défaut |
| Compteurs de la 6C (20/12/2026) | Deux compteurs : espèces vivantes et individus vivants, avec des paliers maintenus sur une durée simulée et des descendants nés sur place. Pas de troisième repère (habitats occupés, régimes distincts) tant que les mesures ne montrent pas une recette dégénérée |
| Éléments posés par le joueur (6B2, 20/12/2026) | Mêmes règles de stock, de croissance et de repousse que les ressources naturelles : jamais de stock infini. Avant un geste, le jeu montre ce qui est en jeu, jamais le résultat |
| Mécanismes du corps (phase 7, 20/12/2026) | Ils passent de quatre à six : **manipulation** et **perception** s'ajoutent à masse, locomotion par milieu, stature et appui. Le corps devient un graphe borné (bilatéral, un axe, appendices par paires) : formes ouvertes, effets fermés. Le jeu ne connaît aucune forme cible et reconnaît les formes après coup. En cas d'écart, le cadrage de la phase 7 prime sur la ligne « Plans du corps » ; les anciens génomes gardent le même corps |
| Perception (phase 7, 20/12/2026) | Des champs par case (lumière, bruit, odeur, chaleur) échantillonnés par les organes, jamais de calcul par paires d'individus. Un champ passe à sa propre fréquence (pas fixe, donc déterministe) quand une mesure l'exige. Aucun sens sans organe visible ni sans coût |
| Musée entre parties (20/12/2026) | Reporté après la 7B, quand le format du génome est stable : voir 7H |
| Mains (7D-1, 21/12/2026) | Un membre partage sa force entre course, prise et fouille ; l'appui est servi d'abord (une paire qui porte ne tient qu'assise, et un peu). Les extrémités mutent dans un flux dérivé de celui de la reproduction, sans l'avancer. Le terme des griffes fouisseuses reste dans la digestion des tubercules (le déplacer changerait tous les fouisseurs) ; l'extraction par les membres est un terme à part. Ailes et nageoires (21/12/2026) : une membrane et une palmure continues sur chaque paire, dans le même budget ; elles valent des niveaux des modules `Membrane` et `Fins` par des règles à part, et l'identité d'une paire ne mute toujours pas (`IdentityChance` 0) |
| Actions des membres libres (7D-2, 21/12/2026) | Une seule charge à la fois, portée par des membres qui ne marchent pas (ni appui ni contact avec le sol). Le stock est débité à la prise, l'énergie créditée à l'ingestion ; ce qui tombe retourne au stock jusqu'à sa place, le reste est perdu. Un petit porté reste compté une fois, ne décide plus de déplacement et échappe aux chasseurs. La lutte module la capture sans tirage de plus. Aucun tirage aléatoire dans les actions : sans membres libres, une partie est identique bit à bit. Les premières (pattes retrouvées, forme dressée, mains préhensiles) sont de l'observation, prouvées dans le registre de vie |
| Équilibre (21/12/2026) | L'ancienne formule de la queue reste celle du bipède ancien ; un corps à graphe y ajoute l'écart de levier de son centre de masse sur ses pieds (nul pour un corps converti). Le banc de la voie juge « non favorable » un témoin dont la borne haute reste sous la marge (+2 %), sans exiger un intervalle étroit du côté négatif |
| Leviers du monde (7E-3, 22/12/2026) | Le joueur règle le milieu, jamais une lignée : ciel et saisons (global, comme le niveau de la mer), vent, météo et sol durables par case, émissions temporaires de bruit, d'odeur et de chaleur par les zones d'expérience. Un levier neutre ne change rien (banc identique à la 7E2, empreinte des modèles inchangée). Changer la durée du jour ou de l'année déplace un décalage, jamais le soleil. Les nœuds planétaires donnent des outils sans capacité ; chacun s'ouvre aussi après deux objectifs. Pas de source de chaleur dans le long hiver |
| Effets des champs (7E-2, 21/12/2026) | Un banc de 10 graines ne dit rien des extinctions : sur 60 graines (30 minutes, prédateurs à la 5e), la 7E-1 en perd 8, la 7E-2 sans aucun effet (le seul gène ajouté change les tirages) 12, la 7E-2 complète 9. Les pénalités du sol sont réduites de moitié après cette comparaison ; elles restent mesurables dans l'expérience contrôlée. La régulation thermique est centrée sur les fondateurs (r = 0,5 : ni coût ni gain, seul le froid les ralentit). Les saisons gardent un apport annuel exactement égal ; la déclinaison de base reste 12° (le ciel d'avant) |
| Champs du monde (7E-1, 21/12/2026) | Un champ n'est pas un facteur : il ne prend ni place de tolérance ni cause de mort. Les cadences de l'instruction sont des hypothèses : le vent passe à 10 pas et les odeurs à 4 après mesure. Les saisons tournent dès la 7E-1 (ceintures de vent), mais l'inclinaison du soleil (`SeasonTilt`) reste nulle jusqu'à ce que la 7E-2 branche la pousse et la reproduction saisonnières, avec une nouvelle référence de banc |
| Performance (20/12/2026, après la 7A) | Les optimisations sont reportées à plus tard : les tranches suivantes avancent sans attendre les 144 images/s. L'objectif de la décision 11 (144 images/s, 2 000 individus, ×100) reste la cible de clôture de la phase 7. Chaque tranche mesure son coût (`evo.StepCost`, `frames.txt`) et ne doit pas aggraver les chiffres de la 7A sans le consigner ; `FrameBudgetMs` reste à 9 ms d'ici là |
| Performance (22/12/2026) | La fluidité passe avant la vitesse : à ×10 et ×100, le jeu vise 144 images/s et la simulation prend le temps qui reste (`TargetFrameRate`). Les plantes et les créatures n'éclairent plus leur entourage par rebond. L'interface reste redessinée à chaque image. Faire tourner la simulation à côté de l'affichage, pour un vrai ×100, est reporté (`Docs/PLAN_FIL_SIMULATION.md`) |
| Interface (22/12/2026, [Docs/INTERFACE.md](Docs/INTERFACE.md)) | Charte « Verre » et HUD « Horizon ». Plus aucun aperçu 2D d'un animal. Échap fige tout ; Espace arrête seulement le temps. Avant un geste, l'interface montre toujours ce qui est en jeu, jamais le résultat. Pas de nom d'animal ni de sauvegardes multiples dans le premier lot. L'image du jeu (« planète-jouet colorée ») ne change pas |

## Acquis (prototype actuel)

État relevé par lecture du code et du README le 19/12/2026.

- [x] Planète sphérique hexagonale, 8 biomes, relief, eau, atmosphère, cycle jour/nuit
- [x] Biomasse végétale, flore visuelle, faune décorative
- [x] Facteurs d'environnement en données (température, humidité, altitude) et cartes de chaleur
- [x] Gènes en données avec coûts et compromis ; mutations indépendantes de l'utilité
- [x] Reproduction asexuée avec portées (stratégie r/K)
- [x] Herbivores et carnivores (chasse, fuite, défense)
- [x] Première spéciation (distance génétique) et noms d'espèces
- [x] Inspecteur d'espèce (gènes, causes de mortalité, courbe de population), suivi d'une créature
- [x] Journal des événements
- [x] Pouvoirs divins en données, énergie divine, annulation du relief
- [x] Objectifs et niveaux en données (2 niveaux)
- [x] Sauvegarde versionnée, menus, français et anglais
- [x] Banc d'essai sans rendu et scripts de vérification

## Phase 1 — Fondations

Objectif : préparer les données et les mesures dont tout le reste dépend.

### Génome et simulation
- [x] Génome extensible au-delà de 16 emplacements : fondamentaux, modules, régulation (§2.1)
- [x] Séparation claire génotype / phénotype / performance (§2.4)
- [x] Identité génétique, parents, lignée et génération pour chaque individu (§2.5)
- [x] Sauvegarde v3 (identités, lignées), avec reprise des sauvegardes v2 (`Tools/TestSaves.ps1`)
- [x] Sauvegarde v4 pour le génome extensible, avec reprise des v2 et v3
- Reporté : fréquences de mise à jour distinctes par système (§16.4), voir *Arbitrages*

### Historique et lisibilité
- [x] Enregistrement des lignées : ancêtres, génomes moyens, dates clés, sans croissance sans limite (§12)
- [x] Événements structurés : cause, contexte, conséquence, espèces, importance (§10.1)
- [x] Bilan de sélection par espèce, fondé sur les facteurs réellement calculés (§16.5)

### Mesures
- [x] Banc d'essai : diversité génétique, dérive, espèces, spéciations, extinctions, générations, coût par pas, CSV
- [x] Contrôle du déterminisme : empreinte de l'état et rejeu de chaque graine (`evo.Bench ... 1`)
- [x] Valeurs de référence notées ci-dessous (`Tools/Scripts/bench_reference.txt`)

#### Événements structurés (fait)

- Les systèmes qui provoquent quelque chose l'enregistrent : catégorie (biologique, écologique,
  géographique, catastrophique ; « historique » est réservée aux moments uniques du §10.3), importance
  (mineure, notable, majeure = bandeau et pause), espèces avec leur rôle (sujet, parente, cause,
  touchée), cause, contexte (lieu, biome, populations, pression principale du moment) et conséquence
  (trait, avant / après, nombre, durée).
- 13 types : introduction, spéciation (avec le gène qui distingue le plus les deux espèces), nouveau
  niveau de module, adaptation, paliers de génération et de population, explosion démographique,
  effondrement, nouvelle menace principale (dont la « rupture alimentaire »), colonisation d'un biome,
  extinction (avec la descendance survivante), pouvoir divin (victimes par espèce), changement de climat.
- Causes mesurées, jamais devinées : morts par cause depuis le dernier pic, prédateur qui a le plus tué,
  pouvoir en cours d'application, gène qui agit sur la plage de confort d'un facteur défavorable.
  Chaque événement peut pointer vers celui dont il découle (refroidissement → faim → effondrement →
  extinction) : c'est la base des cascades de la phase 6 (§10.2).
- Historique sauvegardé (v5, 500 événements au plus, les moins importants partent d'abord) ; les
  anciennes sauvegardes reçoivent un historique reconstruit à partir des lignées. Le journal n'invente
  plus rien : il raconte les événements. Réglages dans `DA_SimulationConfig` (*Events*).
- Limites : pas encore d'écran pour parcourir l'historique ni de chronique cliquable (phase 6) ; pour
  une adaptation, le sens de la pression (froid ou chaud) n'est pas vérifié, seulement le lien entre le
  gène et le facteur ; colonisations et effondrements vérifiés à chaque bilan (60 s).

#### Bilan de sélection (fait)

- Toutes les 60 s de simulation, chaque espèce reçoit un bilan tiré de ce que la simulation a
  réellement appliqué à ses individus : nourriture, énergie brûlée (de base, en mouvement, par facteur
  d'environnement, pour les petits), dégâts, morts par cause, attaques subies et évitées, naissances,
  reproductions empêchées par l'encombrement, nourriture gagnée ou perdue face aux concurrents.
- Une pression par facteur d'environnement, plus nourriture, prédation, compétition, reproduction,
  maladies et catastrophes, chacune avec une gravité commune (le « risque sur une vie » : morts
  attendues sur une durée de vie naturelle, plus le surcoût d'énergie pour l'environnement) et un
  niveau favorable / neutre / défavorable / très défavorable. Seuils réglables dans
  `DA_SimulationConfig` (*Selection report*). Pas d'interface encore (données accessibles aux
  Blueprints, commande `evo.Selection`).
- Ce qu'il ne fait pas : dire quels gènes sont favorisés (différentiel de sélection) ; à ajouter avec
  l'inspecteur si utile, en le présentant comme une tendance observée.

#### Constats d'équilibrage relevés par les mesures

- Les prédateurs disparaissent dans 8 parties sur 10 (banc de 30 min).
- Aucune mort directe par stress d'environnement dans les tests, même à -45 °C sur le troupeau : les
  créatures fuient les cases hostiles. Le climat sélectionne par le coût en énergie et par la
  nourriture (les plantes meurent), ce qui affaiblit la sélection des gènes de tolérance.
- La faim est la première cause de mort avant la vieillesse pour presque toutes les espèces.
- La taille corporelle chute dans beaucoup de parties (jusqu'à 0) : à surveiller, car un petit corps
  facilite aussi l'escalade (et masquait la sélection du gène tant que le trait n'exigeait pas le gène).
- Les événements le confirment : dans les scénarios de test, presque tous les effondrements et les
  extinctions ont la faim pour cause principale, y compris pendant un refroidissement.

#### Génotype, phénotype, performance (fait)

- Génotype : le génome hérité (gènes et modules).
- Phénotype : calculé à la naissance. D'abord des traits nommés définis en données dans `DA_Genome`
  (section *Phenotype* : base + gènes et niveaux de modules pondérés, éventuellement conditionnés par un
  module, bornés ; 32 au plus), puis la physiologie (masse, énergie, vitesse, vision, longévité,
  portée, défense, plages de confort) tirée des traits de base. Les formules ne lisent plus les gènes.
- Performance : ce que vaut ce corps dans une case, détaillé par facteur d'environnement (stress,
  énergie, santé) ; c'est ce qu'utilisent le métabolisme et les déplacements. La version complète
  ajoute la nourriture et le bilan énergétique (accessible aux Blueprints).
- Les six traits par défaut reprennent chacun un gène : rien ne change tant qu'on ne les modifie pas.

#### Génome extensible (fait)

- Capacité : 64 gènes et 16 modules par génome (une constante chacun ; seule la mémoire limite).
- Trois niveaux : chaque gène a une catégorie (fondamental, régulation, comportement) ; les modules
  sont des structures discrètes (niveau, mutation structurelle rare d'un cran, coût par niveau). Les
  paires de pattes sont devenues le module « Pattes », sans changer la simulation.
- Sauvegarde v4 : noms des gènes et des modules enregistrés, réaffectation par nom au chargement ;
  ajouter, retirer ou réordonner des gènes ne casse plus les sauvegardes.
- À la fin de la phase 1, aucun gène n'était classé « régulation » ou « comportement ». La membrane
  est ajoutée en phase 2. Les génomes des données de niveau restent rangés par emplacement.

#### Identités et lignées (fait)

- Individu : identifiant unique, parent (et second parent, prévu pour la reproduction sexuée),
  génération, mutations propres (distance génétique à son parent à la naissance).
- Espèce : racine de la lignée, profondeur dans l'arbre, génération de fondation, spécimen type (le
  premier représentant), moments clés (introduction, séparation, espèces filles, paliers de
  population, premier individu à nouveau plan corporel, extinction) et formes moyennes dans le temps.
- Bornes : 24 formes et 64 moments clés par espèce (réglables dans `DA_SimulationConfig`, section
  *Lineage*) ; l'arbre complet des individus n'est pas conservé.
- Limite connue : le « nouveau plan corporel » (paires de pattes) apparaît dès les premières minutes
  car cette mutation est fréquente ; à revoir avec les modules morphologiques (phase 3).

#### Valeurs intermédiaires de la phase 2 (19/12/2026, canopée)

Même banc (`bench_reference.txt`), mêmes graines. Ces mesures incluent les deux gènes, les arbres,
la canopée et l'ombre. Les mesures après ajout du planage figurent en fin de phase 2.

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | Dérive | ms / pas | Canopée | Gène d'escalade |
|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 117 [15..205] | 1,2 [1..3] | 0,2 [0..2] | 0 | 22 [20..26] | 0,136 | 0,168 | 0,062 | 4,9 % | 0,089 |
| 12 min, prédateurs à 3 min | 10/10 | 122 [10..213] | 1,6 [1..4] | 0,3 [0..3] | 0,5 [0..1] | 27 [21..31] | 0,135 | 0,175 | 0,061 | 8,2 % | 0,104 |
| 30 min, prédateurs à 5 min | 9/10 | 200 [0..375] | 5,1 [0..10] | 4,4 [0..9] | 1,1 [0..2] | 57 [26..67] | 0,130 | 0,257 | 0,061 | 13,7 % | 0,128 |

Rejeu identique sur 10/10 graines.

#### Valeurs de référence (19/12/2026, commit de départ de la phase 1)

Moyenne [min..max] sur 10 graines. Diversité : écart type pondéré des gènes au sein des espèces.
Dérive : distance génétique moyenne des individus aux fondateurs de leur lignée.

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | Dérive | ms / pas |
|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 137 [27..177] | 1,4 [1..3] | 0,4 [0..2] | 0 | 23 [20..27] | 0,150 | 0,177 | 0,045 |
| 12 min, prédateurs à 3 min | 10/10 | 142 [22..200] | 2,8 [1..6] | 1,6 [0..5] | 0,7 [0..1] | 27 [24..29] | 0,136 | 0,188 | 0,045 |
| 30 min, prédateurs à 5 min | 10/10 | 238 [99..383] | 7,0 [3..10] | 7,7 [4..12] | 2,7 [1..4] | 61 [52..70] | 0,122 | 0,272 | 0,050 |

Constats : rejeu identique sur 10/10 graines ; les prédateurs ne survivent que dans 2 parties
sur 10 à 30 min ; la graine 40595 plafonne vers 25 individus ; le coût par pas est négligeable à
cette population (la limite est de 2000 créatures).

**Terminé quand** : le jeu se comporte comme avant, les anciennes sauvegardes se chargent et le banc
d'essai donne le même résultat à graine égale. **Phase terminée le 19/12/2026.**

## Phase 2 — Première innovation : le planage

Objectif : prouver la signature du jeu sur un seul chemin, de bout en bout (§3).

- [x] Deux couches d'habitat : sol et canopée (§8.2)
- [x] Nourriture en hauteur (fruits) et efficacité digestive associée (§4.2, §8.3)
- [x] Aptitude à grimper, avec son coût
- [x] Module morphologique « membrane » et son apparence progressive (§2.1, §3.1)
- [x] Définition d'innovation en données : prérequis morphologiques, génétiques, écologiques (§3.2)
- [x] Planage : déplacement, avantage contre les prédateurs, inconvénients (§2.3)
- [x] Annonce de la découverte et entrée au journal
- [x] Inspecteur : prérequis déjà réunis et potentiel d'une espèce (§3.3)

**Terminé quand** : le banc d'essai montre le planage apparaissant sans intervention dans certaines
parties forestières (pas toutes), et jamais en terrain nu. **Phase terminée le 19/12/2026.**

#### Canopée (fait)

- Arbres : un couvert arboré par case (0 à 1), fixé par l'humidité, le froid, la chaleur et la
  fertilité, qui pousse lentement (quelques minutes) et recule plus vite ; le feu, les volcans et les
  météorites le détruisent. Il définit le biome forêt et les arbres affichés. Carte « Forêts ».
- Canopée : là où le couvert atteint 0,5 (environ 11 % des terres sur la planète du prototype). Les
  fruits y poussent (50 unités au plus par case, une unité vaut deux fois l'herbe) et ne se mangent que
  là-haut. Sous un couvert complet, l'herbe perd 40 %.
- Deux gènes : « Escalade » (coûte de l'énergie, ralentit la marche ; la taille gêne l'escalade) et
  « Régime fruitier » (digère mieux les fruits, moins bien l'herbe). Il faut un trait d'escalade de 0,15
  pour monter ; les fondateurs en sont loin (gène à 0,05-0,08).
- Comportement : chaque créature choisit sa case et sa couche (nourriture, menaces, foule, distance) ;
  monter et descendre prend du temps ; dans les arbres, elle avance de branche en branche, plus
  lentement. Les prédateurs ne chassent que dans leur couche : un grimpeur attaqué au sol fuit dans
  l'arbre. Les petits naissent dans la couche de leur parent ; la canopée a sa propre place (elle
  ajoute de la capacité d'accueil).
- Événement « installation dans la canopée » ; bilan de sélection : part de l'énergie tirée des fruits.
- Réglages dans `DA_SimulationConfig` (*Canopy*), traits dans `DA_Genome` (*Phenotype*).
- Ce que montre le banc (`bench_canopy.txt`, 30 min, contre-épreuve à graine égale sans canopée) :
  14 % des créatures vivent dans les arbres (0 à 24 % selon la partie), la population est 39 % plus
  nombreuse ; dans les 5 parties où la canopée est vraiment occupée (18 à 24 %), le gène d'escalade
  finit nettement plus haut que sans canopée (+0,04 à +0,09) ; ailleurs, il reste au niveau de la
  dérive. La sélection est réelle mais modérée à 30 minutes.
- Dans cette première version, les créatures perchées étaient décalées par rapport aux arbres.
  Le régime fruitier évoluait peu en 30 minutes et la graine 40595 s'éteignait vers la 15e minute.

#### De la membrane au planage

- Dans `DA_Genome`, une mutation structurelle peut faire gagner ou perdre un niveau de membrane
  (0 à 3). La probabilité de tentative est de 2,5 % par naissance au taux de mutation normal, quel
  que soit le terrain. Chaque niveau ajoute 0,04 au multiplicateur du métabolisme de base.
- `DA_Gliding` demande une membrane de niveau 2, un trait d'escalade d'au moins 0,18 et un départ
  dans la canopée sous un couvert d'au moins 55 %. Le trait combine le gène d'escalade et la taille.
  L'inspecteur compte les individus qui remplissent chaque condition et ceux qui les réunissent.
  Le survol du texte indique les seuils et le meilleur niveau de membrane de l'espèce.
- Un trajet relie deux cases voisines. Un planeur peut rejoindre une couronne à altitude égale ou
  inférieure, ou descendre au sol. Il peut aussi s'échapper après une attaque manquée. Les chasseurs
  ne peuvent pas l'atteindre en vol. Dans `DA_SimulationConfig`, la vitesse vaut 1,15 case/s et le
  surcoût de déplacement par seconde vaut 1,5 fois celui de la marche.
- Le premier atterrissage d'une espèce entre dans sa lignée et le journal. Le premier de la partie
  déclenche le bandeau et la pause automatique si elle est activée. La sauvegarde v7 conserve
  les trajets en cours et les atterrissages par espèce, même si l'événement sort du journal.
- Les replis des flancs grandissent avec le module et se déploient en vol. Les animaux perchés et
  la caméra suivent les couronnes des arbres affichés. Si aucune couronne n'est disponible pendant
  la croissance ou avec une flore personnalisée, le rendu utilise la hauteur de canopée par défaut.

#### Mesures du planage

`bench_gliding.txt` compare dix graines sur 30 minutes sans intervention, puis les mêmes graines
avec une température minimale de croissance des arbres de 100 °C. La température des cases reste
inchangée. Le planage apparaît dans **8 parties sur 10** en présence de forêts, avec 1 397
atterrissages, et **0 sur 10** sans arbres. Des porteurs de membrane survivent dans les dix témoins
sans arbres. La graine 56433 concentre 826 atterrissages, la graine 64352 en compte un seul.
Ces mesures établissent l'apparition de la capacité. Son effet sur la survie à long terme reste à mesurer.

Avec `gliding.txt` (graine 56433), le premier vol plané survient vers 12 min 44 s chez les Fenidor.
Le scénario s'arrête en vol pour vérifier la sauvegarde, puis suit la découverte et son annonce.

#### Valeurs de référence de la phase 2 (19/12/2026, planage)

`bench_reference.txt` mesure les mêmes dix graines par scénario. Les crochets indiquent le minimum
et le maximum autour de la moyenne. L'introduction des prédateurs attend la minute indiquée et
une population d'au moins 60 créatures. La dernière colonne compte les parties avec atterrissage.

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | Dérive | ms / pas | Canopée | Gène d'escalade | Planage |
|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 112 [16..176] | 1,1 [1..2] | 0,1 [0..1] | 0 | 22 [20..24] | 0,145 | 0,173 | 0,058 | 5,0 % | 0,123 | 1/10 |
| 12 min, prédateurs dès 3 min | 10/10 | 109 [20..170] | 2,1 [1..5] | 1,0 [0..4] | 0,7 [0..1] | 27 [25..30] | 0,136 | 0,182 | 0,056 | 8,7 % | 0,148 | 1/10 |
| 30 min, prédateurs dès 5 min | 10/10 | 200 [22..296] | 5,3 [1..9] | 4,9 [0..10] | 1,5 [0..4] | 59 [46..71] | 0,128 | 0,259 | 0,061 | 14,9 % | 0,171 | 5/10 |

Le rejeu du scénario de 30 minutes donne les mêmes empreintes pour les dix graines.

## Phase 3 — Évolution profonde

Objectif : des créatures qui changent réellement de forme et de capacités.

### Hérédité
- [x] Reproduction sexuée et recombinaison, sans effondrement des petites populations (§2.5)
- [x] Caractères ancestraux : variantes rares conservées puis réexprimées (§2.5)
- [x] Quatre familles de mutations : variation, régulation, structurelle, recombinaison (§2.2)

### Morphologie et comportements
- [x] Modules : membres, appendices, nageoires, carapace, cornes, organes sensoriels (§2.1)
- [x] Gènes de développement : proportions, pelage, pigments (§2.1)
- [x] Compromis qui interagissent (§2.3)
- [x] Besoins et prédispositions : sociabilité, prudence, agressivité... (§5.1, §5.2)

### Spéciation
- [x] Trois critères : génétique, isolement reproductif, différence écologique ou morphologique (§6)
- [x] Types de spéciation identifiés et expliqués (§6.1)
- [x] Événement spectaculaire : ralenti, caméra, comparaison, nom proposé (§6.2)
- [x] Arbre phylogénétique
- [x] Galerie des ancêtres et comparaison d'espèces (§12.2)

**Terminé quand** : deux populations séparées par une montagne finissent visiblement différentes et
ne se reproduisent plus entre elles. Critère atteint (`evo.TestMountain`, galerie). **Phase terminée
le 19/12/2026.**

#### Spéciation racontée et galerie des ancêtres

- Type de spéciation : décidé au moment de la séparation à partir de ce que la simulation a mesuré.
  Une séparation géographique suppose deux régions sans passage. Elle devient insulaire quand la
  fille vit sur une terre de 100 cases au plus que la mère n'occupe pas. Sur un terrain continu,
  aucun couple voisin compatible ne doit relier les deux groupes. Le type est alors climatique (climats
  écartés d'au moins 8 °C, confort décalé d'au moins 4 °C dans le même sens), écologique (écart de
  0,65 dans la part des membres qui savent grimper et vivent sous une canopée) ou comportemental
  (écart de tempérament de reproduction). Le journal, le bandeau et la galerie
  l'expliquent en une phrase, avec la distance génétique à la séparation.
- Naissance d'une espèce : le temps passe au quart de sa vitesse pendant 3 s, puis se met en pause
  si la pause automatique est activée (`SpeciationSlowMotion*` dans `DA_SimulationConfig`,
  *Events*). La caméra rejoint la population. L'inspecteur passe à la fille et la galerie s'ouvre avec
  le nom proposé, modifiable dans l'inspecteur, et l'espèce mère comme référence.
- Galerie (`WBP_Lineage`, bouton « Ancêtres et comparaison » de l'inspecteur, Échap pour fermer) :
  arbre de toutes les espèces, de la racine aux filles, une croix marquant les espèces éteintes et le
  survol rappelant la séparation. Trois profils dessinés à la même échelle à partir des génomes moyens
  montrent taille, couleur, pelage, pattes, proportions et modules. À gauche figure l'ancêtre
  originel ou une espèce fixée comme référence, au centre une forme intermédiaire de la lignée, à
  droite l'espèce actuelle. La forme intermédiaire se choisit parmi les formes enregistrées de chaque
  ancêtre avant sa séparation. Sous les profils, les gènes sont classés par écart avec la référence,
  puis viennent les modules. Commande `evo.Gallery`.
- Vérification : `lineage.txt` (spéciation géographique par la montagne puis partie de 45 min avec
  prédateurs : 4 espèces, 2 éteintes, une séparation comportementale), `evolution.txt`
  (`evo.TestIsland` : spéciation insulaire à 936 s, 345 naissances sexuées sans croisement après
  l'ouverture d'un isthme), `ecological.txt` (graine 1000 rejouée comme au banc : les Lumedor,
  grimpeurs frugivores, se séparent des Pimulis restés au sol à 5052 s).
- Limites : pas d'entrée de codex (phase 6) ; les profils sont des silhouettes 2D, pas le modèle 3D ;
  l'arbre est une liste indentée ; la forme intermédiaire dépend des 24 formes gardées par espèce.

#### Pourquoi la spéciation écologique n'apparaissait pas

`bench_speciation.txt` compte les raisons de chaque refus de séparation (ligne « speciation checks »
du banc). Ces mesures portent sur 10 parties de 30 et de 90 minutes.
- La niche se mesurait sur la couche occupée au moment du contrôle. Un grimpeur qui se nourrit au sol
  comptait comme un habitant du sol. Entre deux groupes génétiquement assez éloignés, l'écart de
  part en canopée valait 0,11 en moyenne et 0,63 au plus à 30 min, alors que l'écart de part des
  grimpeurs atteignait 0,97. Le seuil de 0,65 n'a été franchi que 10 fois en 90 min.
- Ces 10 cas ont tous été bloqués par l'isolement. Sur 3 426 paires de groupes assez éloignés,
  2 523 étaient refusées parce qu'au moins une paire compatible se croisait au sol. Pourtant, les
  hybrides réels restent rares : 3,8 % entre grimpeurs et marcheurs, contre 46 % si les
  accouplements se faisaient au hasard.
- Correction retenue : la niche se mesure par l'accès (savoir grimper et vivre sous une canopée).
  La règle d'isolement reste stricte. Résultat : 1 spéciation écologique à 30 min et 4 à 90 min, dans
  4 graines sur 10. Les autres types bougent peu (comportementales : 6 à 8 en 90 min).

| Variante (10 parties) | Écologiques, 30 / 90 min | Comportementales, 90 min | Espèces vivantes, 90 min |
|---|---|---|---|
| Niche à l'instant, isolement strict (avant) | 0 / 0 | 6 | 1,3 |
| Niche par l'accès, isolement strict (retenue) | 1 / 4 | 8 | 1,6 |
| Niche à l'instant, hybrides ≤ 2 % | 0 / 0 | 20 | 3,2 |
| Niche par l'accès, hybrides ≤ 2 % | 0 / 5 | 22 | 4,3 |
| Niche par l'accès, hybrides ≤ 5 % | 1 / 4 | 34 | 4,4 |

#### Valeurs de référence de la phase 3 (19/12/2026, hérédité, isolement et niche par l'accès)

Même banc, mêmes graines. La dernière colonne donne le type des espèces filles.

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | Dérive | ms / pas | Canopée | Gène d'escalade | Planage | Types de spéciation |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 83 [10..156] | 1,1 [1..2] | 0,1 [0..1] | 0 | 25 [22..28] | 0,142 | 0,182 | 0,051 | 8,7 % | 0,112 | 1/10 | 1 climatique |
| 12 min, prédateurs dès 3 min | 10/10 | 87 [15..163] | 1,5 [1..3] | 0,5 [0..1] | 0,8 [0..2] | 29 [25..32] | 0,137 | 0,194 | 0,050 | 9,3 % | 0,127 | 4/10 | 2 climatiques, 1 écologique, 2 comportementales |
| 30 min, prédateurs dès 5 min | 10/10 | 212 [24..316] | 1,4 [1..3] | 0,8 [0..3] | 1,3 [0..2] | 69 [63..77] | 0,181 | 0,266 | 0,061 | 19,4 % | 0,187 | 7/10 | 3 climatiques, 1 écologique, 4 comportementales |

Rejeu identique sur 10/10 graines. Avec les trois critères, la spéciation est six fois plus rare
qu'en phase 2 (0,8 contre 4,9 par partie de 30 min) et la diversité au sein des espèces monte
(0,181 contre 0,128) : les populations varient davantage sans se scinder.

## Phase 4 — Écosystème complexe

Objectif : des interactions émergentes, au-delà de la prédation.

- [x] Habitats supplémentaires : sous-sol, végétation basse, air, eau, fonds (§8.1, §8.2)
- [x] Ressources et régimes : herbes, feuilles, graines, insectes, cadavres, algues (§4.2)
- [x] Catégories végétales : arbres, aquatiques, spécialisées (§8.3)
- [x] Cycle de la matière : décomposition, charognards, nutriments (§8.4)
- [x] Compétition, mutualisme, parasitisme, commensalisme (§4.1)
- [x] Coévolution avec rendements décroissants (§4.3)
- [x] Dépendances écologiques et indicateur dans l'inspecteur (§4.4)
- [x] Migrations, routes visibles, historique (§5.3)
- [x] Comportements collectifs : troupeaux, chasse en groupe, surveillance (§5.2)
- [x] Maladies, résistances et épidémies (§9.1, §9.2)
- [x] Parasites spécialisés (§9.3)
- [x] Autres chemins d'innovation : vol, nage, carapace, vision nocturne, creusement (§3)

**Terminé quand** : plusieurs espèces coexistent durablement dans un même biome grâce à des niches
différentes. **Phase terminée le 19/12/2026.**

#### Habitats, comportements et santé (19/12/2026)

- Les sept couches de `DA_SimulationConfig` ont leurs propres effectifs, ressources et concurrents.
  Les petits animaux accèdent au sous-bois. Les griffes donnent accès aux tubercules du sous-sol,
  les nageoires aux algues et aux laminaires. Une membrane de niveau 2, une masse faible et une
  locomotion suffisante permettent le vol actif. Le planage reste indépendant du vol propulsé.
  Les antennes et la perception compensent la perte de vision nocturne. La carapace conserve
  ses coûts de vitesse et d'escalade. Le journal enregistre les premières observations.
- Une journée simulée dure 300 secondes. La position du soleil détermine la nuit de chaque case.
  La caméra n'intervient dans aucune décision. Les cartes **Algues**, **Laminaires** et
  **Tubercules** montrent les réserves.
- Les animaux sociables rejoignent des congénères. Un adulte disponible peut surveiller le groupe
  ou participer à une chasse et partager la viande. L'avantage relatif de vitesse, masse et
  perception suit `(a-b)/(0,25+a+b)`. L'armure a aussi un rendement décroissant. Les mutations
  restent indépendantes de la présence des prédateurs.
- La carte **Migrations** montre le dernier trajet par espèce, du bleu au doré. Toutes les 40 s,
  la simulation recherche au moins trois congénères partis du même voisinage et arrivés ensemble
  dans une autre zone, à environ trois cases ou plus. Elle conserve le chemin réellement emprunté
  par un représentant, sans les boucles, et les huit derniers trajets par espèce. Le journal
  donne les cases de départ et d'arrivée. Une migration ne suppose aucun calendrier saisonnier.
- La carte **Santé** distingue fièvre et parasites. La fièvre peut apparaître dans les groupes
  denses et se transmettre dans la même couche entre espèces de la même lignée. La guérison donne
  une immunité temporaire. Les parasites prélèvent de l'énergie et restent propres à l'espèce hôte.
  Le trait de résistance coûte de l'énergie. Les deux affections sont des états de jeu abstraits.
- La dépendance affichée correspond à la part d'énergie fournie par les fruits au dernier bilan.
  Le transport des graines accélère la croissance des arbres là où le climat le permet. Le survol
  des détails donne les semis réussis, la concurrence entre espèces, la part des restes de chasse
  consommée, les pertes dues aux parasites, les innovations et les trajets. Les plantes restent
  des stocks par case et les parasites ne possèdent pas de génome indépendant.
- La v10 conserve les états individuels, le dernier bilan complet, les trajets et les interactions.
  Une nouvelle fenêtre de mesure commence au chargement. Les versions 2 à 9 sont reprises.

#### Vérification de la coexistence (19/12/2026)

Pour distinguer une rencontre d'une coexistence durable, le banc relève chaque minute les mêmes
deux espèces, chacune représentée par au moins trois individus dans le même biome. Il compare
l'énergie qu'elles ont effectivement tirée de chaque aliment **dans ce biome** pendant le dernier
bilan. Un recouvrement de Pianka inférieur à 0,8 compte comme régime distinct. Un bilan vide ou
un relevé manqué interrompt la série. Ce seuil est une convention de mesure, sans effet sur le jeu.
Le CSV conserve les plus longues séries entre espèces du même régime général (`niche_minutes`,
`niche_biome`, `species_a`, `species_b`) et entre prédateur et proie (`hunter_minutes`).

- Sur la côte, les espèces 0 et 2 atteignent **17 relevés consécutifs** sur la graine 8919 et
  **11** sur la graine 24757. Dans la partie 8919, les Solaebu et les Velako sont encore présents
  à 30 min. Leurs régimes à l'échelle de la planète diffèrent aussi, avec davantage d'herbe
  et de feuilles chez les premiers, d'algues et de tubercules chez les seconds.
- Sur la graine 64352, le banc mesure **14 relevés consécutifs** entre prédateur et proie.
  À 30 min, 164 prédateurs subsistent parmi 522 animaux. Sur l'ensemble des graines, les
  prédateurs survivent dans 3 parties sur 10, contre 1 sur 10 à l'étape précédente. Leur survie
  reste variable. Les insectes du sous-bois et les graines sont peu exploités dans cette série.
- Les réserves initiales d'insectes volants ont fait plafonner plusieurs mondes à 2 000 animaux.
  Réglage retenu après comparaison à graines égales, 11 unités au lieu de 24 et repousse à 0,015,
  algues à 22 et laminaires à 28. Aucune intervention sur les mutations ou la diversité.
- `phase4.txt` vérifie les trajets voisins, les compteurs d'occupation et les rendements
  décroissants. Sur cinq parties de 30 min, il observe les sept couches, les cinq innovations,
  69 trajets conservés, 4 296 semis, 191 chasses en groupe, 600 attaques sous surveillance,
  7 102 cas de fièvre, 3 102 guérisons et 1 194 infestations. Les mesures d'énergie liée à la
  concurrence, au parasitisme et aux restes de chasse sont toutes positives.
- Les nouvelles parties de « Le premier souffle » utilisent la graine 64352. Le départ 2026
  s'éteignait avant cinq minutes sans intervention. Le test d'île est une expérience terrestre
  qui ferme temporairement l'air et les couches aquatiques. Avec les sept couches disponibles,
  le détroit n'assure plus l'isolement et la graine 1000 ne se sépare pas en 60 min.

#### Banc de référence final de la phase 4

| Banc | Survie | Population | Espèces vivantes | Spéciations | Générations | Diversité | ms / pas | Prédateurs vivants |
|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 62,8 [7..120] | 1,0 | 0 | 23,3 | 0,132 | 0,143 | – |
| 12 min, prédateurs dès 3 min | 10/10 | 75,8 [9..308] | 1,3 | 0,2 | 27,8 | 0,127 | 0,143 | 1/10 |
| 30 min, prédateurs dès 5 min | 10/10 | 570,3 [81..1167] | 1,7 | 0,5 | 72,3 | 0,172 | 0,170 | 3/10 |

`bench_reference.txt` rejoue les dix parties longues à l'identique. Le recouvrement moyen des
régimes à la fin vaut 0,282 sur les six parties ayant au moins deux espèces avec un bilan exploitable.

#### Plan de la phase 4 (19/12/2026)

Cinq tranches, chacune jouable et mesurée au banc :
1. **Réseau alimentaire** : ressources en données (herbe, fruits, cadavres, feuilles, insectes,
   graines), digestion génétique avec compromis, cycle de la matière, mesure de la coexistence et du
   recouvrement des niches (le critère de fin).
2. **Habitats et innovations** : couches d'habitat en données (sous-sol, végétation basse, eau, fonds,
   air) ouvertes par des innovations du type du planage (creusement, nage, vol actif, vision nocturne
   avec un cycle jour / nuit simulé, carapace) ; plantes aquatiques et spécialisées.
3. **Comportements collectifs et migrations** : troupeaux, surveillance, chasse en groupe ; migrations
   détectées, routes visibles et historique.
4. **Santé** : maladies (contagion, durée, gravité, spécificité d'hôte), résistances, épidémies nées de
   la densité, parasites spécialisés.
5. **Relations et dépendances** : compétition, mutualisme, parasitisme, commensalisme mesurés ;
   dépendances (dispersion des arbres par les frugivores) et indicateur dans l'inspecteur ; course aux
   armements à rendements décroissants.

Problème connu au départ : les prédateurs disparaissent dans 10 parties de 30 min sur 10 (valeurs de la
phase 3 comprises). La coexistence prédateurs / proies est à obtenir dans cette phase.

#### Cadavres, charognards et cycle de la matière (fait)

- Ressources alimentaires en données (`UEvoFoodResource`, `DA_SimulationConfig` > *Food web*) : une
  réserve par case, une couche d'habitat et un trait de digestion. L'herbe et les fruits y sont passés
  sans rien changer : avec les seules ressources herbe et fruits, le banc de référence donne les mêmes
  empreintes sur les 30 parties qu'avant. Chaque créature mange, dans sa couche, la ressource qu'elle
  digère le mieux. Elle ne mange ni ne cherche un aliment qui ne paie pas sa dépense de base.
- Une mort laisse un cadavre : 15 unités par unité de masse, moins chez les jeunes. La proie chassée
  ne laisse que ce que le chasseur rassasié n'a pas mangé. Le cadavre vaut 2,5 fois l'herbe avant
  digestion. Les décomposeurs le rendent au sol en nutriments (fertilité), avec une demi-vie de
  40 s, trois fois plus vite au chaud et à l'humidité. Les cadavres gelés durent.
- Gène « Charognage » (trait « digestion des charognes » : nul sous 0,09, puis croissant), qui coûte de
  l'énergie et 0,2 de digestion de l'herbe à 1. Les carnivores fondateurs partent à 0,3, les
  herbivores à 0.
- Visible : carte « Cadavres » et ossements sur la planète (couche de flore *Remains* qui suit une
  ressource). Bilan de sélection : énergie par ressource (`evo.Selection`, ligne *diet*). Banc :
  ligne « food web ». `evo.Config Food.<Id>.<propriété>` règle une ressource pour une contre-épreuve.
- Mesures (`bench_foodweb.txt`, 10 parties de 30 min) : 192 créatures sans prédateurs, 169 avec, 154
  avec prédateurs mais sans cadavres (ni engrais des corps). Sans prédateurs, une espèce d'herbivores
  tire au moins 10 % de son énergie des cadavres dans 3 parties sur 10 (spécialisation opportuniste,
  §4.2). Les prédateurs tirent environ 20 % de leur énergie des cadavres. Ils survivent un peu plus
  longtemps (vivants dans 3 parties sur 10 à 12 min, contre 0 avant), mais pas jusqu'à 30 min.
- Réglage écarté : avec un charognage de départ de 0,55 chez les carnivores, les prédateurs nourris aux
  cadavres tenaient 20 générations et exterminaient leurs proies (2 parties sur 10).
- Limites : pas de compétition par la taille autour des cadavres ; un aliment mangé ne rend rien au sol
  (pas de déjections) ; l'ajout du gène change le tirage aléatoire de toutes les parties (la graine
  2026 du niveau de départ connaît désormais une famine vers 4 min).

#### Feuillage, insectes et graines (fait)

- Ressources « produites » par les cases (`EEvoFoodSource::Produced`) : un stock qui repousse vers une
  capacité donnée par des réponses aux grandeurs de la case (`FEvoFoodDriver`), sans code par ressource.
  Feuillage : couvert arboré (40 unités). Insectes : chaleur et humidité, repousse rapide (15). Graines :
  herbe présente et sol sec (15, repousse lente).
- Gènes Broutage, Insectivorie, Granivorie. Digestion : feuillage meilleur chez les grands corps
  (principe de Jarman-Bell), insectes et graines meilleurs chez les petits. Malus sur l'herbe au-delà de
  0,15 (seuil de terme de trait, `FEvoTraitTerm::Threshold`, vérifié par `evo.TestTraits`).
- Visible : tête allongée, museau fin, bec dur (créatures et galerie des ancêtres), cartes Feuillage,
  Insectes, Graines, ligne « Nourriture » dans l'inspecteur. Banc : « Bench diets » (espèces tirant 10 %
  de leur énergie de chaque aliment, recouvrement des régimes de Pianka).
- Contre-épreuve (30 min sans prédateurs, `Capacity 0` sur les trois ressources) : 115 créatures, 2,1
  espèces vivantes, recouvrement 0,99, taille moyenne 0,32 ; avec elles : 299 créatures, 2,8 espèces,
  recouvrement 0,75. Graine 24757 (`diets.txt`) : un brouteur d'herbe, un frugivore de la canopée, un
  granivore et un grand brouteur de feuillage coexistent à 30 min.
- Réglages écartés : sans malus suffisants, un omnivore unique tire 55 à 63 % de son énergie des insectes
  et la population triple ; avec des malus sans seuil, la dérive des gènes freine le début de partie
  (59 créatures à 10 min).
- Limites : la taille moyenne baisse (0,11 contre 0,32 sans ces ressources : les petits stocks
  favorisent les petits corps) ; manger ne nuit pas au producteur (arbres, herbe) ; la graine 40595 meurt
  de faim dès la 2e minute (tirage, avant que ces ressources comptent) ; prédateurs vivants à 30 min dans
  1 partie sur 10 seulement.

#### Valeurs intermédiaires de la phase 4 (19/12/2026, feuillage, insectes et graines)

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | ms / pas | Feuillage | Insectes | Graines | Recouvrement | Prédateurs vivants |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 9/10 | 84 [0..156] | 1,2 [0..2] | 0,3 [0..1] | 0,1 | 23 [2..26] | 0,129 | 0,089 | 3,4 % | 3,0 % | 3,8 % | 0,99 | – |
| 12 min, prédateurs dès 3 min | 9/10 | 82 [0..158] | 1,6 [0..3] | 0,4 [0..1] | 0,6 | 27 [2..32] | 0,126 | 0,094 | 3,9 % | 3,7 % | 5,3 % | 0,52 | 3/10 |
| 30 min, prédateurs dès 5 min | 9/10 | 266 [0..377] | 2,4 [0..4] | 1,5 [0..3] | 1,0 | 63 [2..77] | 0,168 | 0,108 | 9,3 % | 15,9 % | 5,5 % | 0,76 | 1/10 |

Rejeu identique sur 10/10 graines. `bench_foodweb.txt` : 299 créatures sans prédateurs (2,8 espèces,
1,9 spéciation), 266 avec, 236 avec prédateurs mais sans cadavres.

#### Valeurs intermédiaires de la phase 4 (19/12/2026, cadavres et charognards)

Même banc, mêmes graines. « Cadavres » : part de l'énergie mangée tirée des cadavres à la fin.

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | Dérive | ms / pas | Canopée | Planage | Cadavres | Prédateurs vivants |
|---|---|---|---|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 75 [10..127] | 1,3 [1..3] | 0,3 [0..2] | 0 | 25 [23..26] | 0,139 | 0,185 | 0,055 | 9,7 % | 0/10 | 0,6 % | – |
| 12 min, prédateurs dès 3 min | 10/10 | 64 [6..134] | 1,6 [1..3] | 0,3 [0..1] | 0,5 [0..1] | 30 [28..32] | 0,140 | 0,194 | 0,055 | 8,1 % | 1/10 | 1,2 % | 3/10 |
| 30 min, prédateurs dès 5 min | 9/10 | 169 [0..252] | 1,8 [0..4] | 0,9 [0..3] | 1,0 [1..1] | 66 [51..74] | 0,173 | 0,255 | 0,065 | 14,8 % | 4/10 | 1,9 % | 0/10 |

Rejeu identique sur 10/10 graines. La graine 16838 s'éteint à 30 min, avec ou sans prédateurs (pic à
21 individus).

## Phase 5 — Laboratoire divin

Objectif : expérimenter à l'échelle de la planète.

### 5A — Monde vivant

- [x] Relier les dix aliments à leur stock réel, de la croissance à l'épuisement et à la repousse.
  Garder l'herbe et les ossements, distinguer fruits en cime, feuillage bas, épis et plantes à tubercules.
- [x] Animer les insectes du sous-bois et les essaims en altitude, y compris au-dessus de l'eau.
  Distinguer nappes d'algues en surface et laminaires sur les fonds.
- [x] Distinguer la faune décorative des espèces simulées. Adapter le détail visuel au zoom avec
  des instances et particules plafonnées. Vérifier que la caméra ne change jamais la simulation.
- [x] Montrer les effets différés des pouvoirs, des semis, des incendies et de la décomposition.

### 5B — Comportements observables

- [x] Montrer la capture, la bouchée et la diminution du stock. Distinguer nage, plongée, fouille,
  escalade, planage et vol actif par les gestes, sillages, bulles, mottes et traces de passage.
- [x] Rendre visibles naissances, chasse collective, partage, sentinelles, fuite, défense, maladie,
  migrations et dispersion des graines. Dégager la vue au suivi et montrer la portée de perception la nuit.
- [x] Afficher le régime réellement observé, la capacité de chasse et la part d'énergie des fruits.
  Au survol, préciser le stock, la couche et les obstacles à l'accès. Distinguer herbe et végétation.

### 5C — Cohérence évolutive et équilibre

- [x] Vérifier les compromis des 24 gènes et huit modules. Corriger la vitesse des nageoires,
  l'intérêt des griffes de niveau 2, le doublon des cornes et la respiration liée au pigment.
  Clarifier la digestion commune des graines et tubercules et les seuils de spécialisation.
- [x] Évaluer la rentabilité des repas par couche, frais d'habitat compris. Mesurer accès, consommation
  et descendance en prairie sèche, forêt, montagne et littoral avant de modifier les rendements globaux.
- [x] Distinguer variation, dérive possible et avantage probable dans le journal. Comparer survie et
  descendance sur plusieurs générations avec témoins. Vérifier que les mutations préservent les lignées.
- [x] Étendre la spéciation écologique aux sept couches et aux régimes locaux durables. Conserver
  divergence génétique et isolement reproductif. Suivre traversées, accouplements et descendance
  entre les îles avec nage et vol actifs.
- [x] Rejouer les graines de référence et des graines inédites. Comparer coexistence, spécialisations,
  extinctions et survie des chasseurs à durée égale avec le pouvoir du joueur et le banc.

### 5D — Expérimentation et découverte

- [x] Nouveaux pouvoirs : lumière, sanctuaire, glaciation, forêt dense (§7.1)
- [x] Zones expérimentales à paramètres temporaires (§7.2)
- [x] Bénédictions ciblées (§7.3)
- [x] Carte des potentiels évolutifs (§13.1, §13.2)
- [x] Comparaison de deux populations (§13.3)
- [x] Directeur d'évolution : détecte et signale, ne modifie jamais les gènes (§15)
- [x] Objectifs secondaires générés par l'écosystème (§11.2)
- [x] Calculer les potentiels par couche selon l'accès, les coûts, les aliments et les proies.
  Prévisualiser les refuges et risques de famine avant un lâcher de prédateurs.
- [x] Revoir le défi du froid pour observer une population exposée à −10 °C et des jeunes nés
  sur place atteignant la maturité. Éviter la validation simultanée des deux premiers objectifs.
- [x] À ×100, retrouver une découverte ou un repas marquant sans multiplier les pauses forcées.
- [ ] Tester avec des joueurs une rive arrosée face à une rive sèche. En deux minutes, identifier
  une conséquence visible, puis en cinq minutes formuler une nouvelle hypothèse à tester.
  *(En cours, essai automatisé réalisé. Il reste à observer des joueurs sans les guider.)*

**Terminé quand** : l'expérience des deux îles (§7.2) est faisable et lisible sans outil de développement.
Le joueur peut expliquer les différences de régime, de survie et de descendance, même si les
populations restent une seule espèce. Il peut reconnaître une ressource abondante ou épuisée sans carte.

#### 5A — Monde vivant (fait, 19/12/2026)

- Chaque aliment a sa flore dans `DA_Flora`, avec des emplacements propres dans chaque case
  (`OwnSlots`) : un aliment n'en cache jamais un autre. Deux affichages : **stock** (plus d'objets
  quand le stock monte : fruits, ossements, nappes d'algues) et **maturité** (les plantes se tiennent
  là où la case peut produire l'aliment ; mangées, elles rapetissent et passent à la couleur
  « épuisée », puis mûrissent à nouveau avec la repousse : feuillage bas, épis, plantes à tubercules,
  laminaires). Ancrages : sol, surface de la mer (algues), cimes des arbres dessinés (fruits).
  L'herbe suit toujours la biomasse et les ossements les cadavres.
- Particules animées par case (`UEvoCellParticlesComponent`, `DA_Flora` > *Particles*) : insectes du
  sous-bois, essaims dans l'air (au-dessus de l'eau aussi), mouches sur les cadavres, braises des
  incendies (chaleur transitoire), étincelles des rayons cosmiques (bonus de mutation). Seules les
  cases les plus fortes face à la caméra sont dessinées, dans un budget fixe d'instances par effet ;
  loin de la planète, moins de particules mais plus grosses.
- Effets différés : braises tant que dure la chaleur d'un volcan ou d'une météorite, étincelles tant
  que dure le bonus de mutation, jeunes pousses là où un animal a apporté des graines (une minute),
  champignons et mouches tant qu'un cadavre se décompose.
- Faune décorative : silhouettes sombres (sans couleur de lignée ni yeux), masquée quand la caméra
  descend sous 0,18 rayon et en fondu jusqu'à 0,38 : près du sol, seules les espèces simulées restent.
- La caméra ne change rien : `evo.TestCamera` fait tourner la partie avec rendu pendant que la caméra
  passe de l'orbite au gros plan, suit une créature et change de carte, puis compare l'empreinte avec
  un rejeu sans rendu des mêmes pas. Le seul ajout côté simulation est une observation non sauvegardée
  (date du dernier semis par case) et une pause au pas près réservée aux tests.
- Coût : 120 000 emplacements de flore, 21 000 instances dessinées ; la mise à jour (toutes les
  0,12 s) passe de 6 à 8 ms à 2 ms environ, découpée en plages fixes de cases calculées en parallèle.
  Particules : au plus 1 900 dessinées sur 3 600 instances réservées.
- Limites : les objets restent petits vus de haut (lisibles sous 0,15 rayon) ; les cendres fertiles
  ne se voient qu'à la repousse ; la date du semis n'est pas sauvegardée (pas de pousses au chargement).
- Retour du propriétaire : les insectes ambrés et lumineux passaient pour des « points jaunes ». Ils sont
  désormais de petits points sombres qui bourdonnent vite (5B).

#### 5B — Comportements observables (fait, 19/12/2026)

- La simulation note ce que font les animaux, sans rien changer à l'état ni au tirage aléatoire :
  naissance, attaque, chasse en groupe, prise, partage, surveillance, fuite, défense, fièvre, graines
  déposées (`FEvoActionRecord`, consommés par le rendu comme les morts) et l'aliment mangé à chaque pas
  (`FEvoCreature::MealFood`). Rien n'est sauvegardé ; le bilan garde en plus les tentatives et prises
  de chasse, les attaques subies et les fuites.
- Effets de comportement en données (`DA_Visuals_*` > *Behaviours*, 18 signaux) : traces de pas au sol,
  sillage en surface, bulles sur les fonds, mottes au sous-sol, écorce à l'escalade, battements d'ailes,
  bouchées de la couleur de l'aliment (`DisplayColor` de chaque ressource, rouge sombre pour les
  proies), éclat de naissance, poussière d'attaque et de prise, marques au-dessus des chasseurs en
  groupe, miettes du partage, couronne jaune des sentinelles (qui gardent la tête levée), poussière de
  fuite, étincelles de défense, fièvre, parasites, graines portées. Seuls les animaux proches de la
  caméra (3 500 unités) émettent, dans un budget fixe par effet. Les nageurs flottent à la surface.
- Suivi : les arbres et buissons entre la caméra et l'animal suivi ne sont pas dessinés ; la nuit, un
  anneau montre sa portée de perception (une couronne de cases de moins sans vision nocturne, comme dans
  la simulation). Migrations : la dernière de chaque espèce est tracée pendant 150 s le long du chemin
  réellement suivi, avec une pulsation du départ vers l'arrivée.
- Inspecteur : ligne « Chasse » (prises sur tentatives, taille relative des proies) ou, pour une proie,
  attaques subies et fuites ; « Fruits x % de l'énergie » remplace « dépendance aux arbres ». Survol :
  herbe et arbres séparés, puis chaque aliment de la case avec son stock (restant / potentiel pour un
  aliment produit), sa couche et l'obstacle d'accès (« requiert : Nage », « requiert : escalade »,
  « petits corps seulement », « absent ici »).
- Limites : les effets restent schématiques (points) ; une prise n'a pas d'animation de bond dédiée ;
  l'anneau de perception est plat sur une planète courbe.

#### 5C — Cohérence évolutive et équilibre (fait, 19/12/2026)

- Compromis : `evo.TestTradeoffs` pousse chaque gène de 0,15 à 0,85 et chaque niveau de structure sur un
  animal de chaque archétype, et relève ce qui s'améliore ou se dégrade (corps, digestion de chaque
  aliment, plages de confort, accès aux couches, vitesses de nage, de vol, de planage et au sous-sol).
  41 / 41 ont un avantage et un coût ; les trois gènes de comportement agissent par les décisions.
  Il révélait la membrane de niveaux 1 et 3 sans avantage et la queue testée sur un corps qui ne grimpe pas.
- Corrections : les nageoires accélèrent dans l'eau (+50 % au trait 1) et sur la côte (+15 %), ralentissent
  ailleurs (−12 %), au lieu d'un malus partout ; la digestion des tubercules a son trait (griffes 0,25 par
  niveau, taille 0,15) : les griffes de niveau 2 rapportent ; le gène « Cornes » devient **Robustesse**
  (plaques sur le dos), les cornes ne viennent que de la structure ; la respiration suit le métabolisme et
  le thorax, plus le pigment ; le pigment a un vrai compromis (pelage sombre : −3 °C au froid, −2,5 °C au
  chaud, neutre à 0,5 : les effets de confort ont un centre) ; les plis de la membrane évacuent la chaleur
  (+1,5 °C par niveau) et le niveau 3 accélère planage et vol (+25 %) ; les seuils de spécialisation (15 %)
  sont écrits dans les descriptions des gènes.
- Rentabilité (bench, lignes « Bench layers » et « Bench biomes », `evo.Habitats`) : à 12 min l'eau
  (−0,31/s) et le sous-sol (−0,07/s) sont déficitaires ; à 30 min toutes les couches sont rentables
  (eau +0,75/s, air +0,78/s, sol +0,28/s, canopée +0,28/s). Seul réglage : le sous-sol coûte 1,08 au lieu
  de 1,18 (déficitaire à 30 min avant). Naissances pour 100 créatures-minutes : forêt 120, plaine 102,
  côte 86, toundra 34, montagne et désert presque vides (accès < 0,5 %).
- Journal : chaque adaptation compare le déplacement de la moyenne avec ce que le hasard produit
  (écart dans l'espèce × √(générations / effectif)) : « variation habituelle » sous 2 fois, « avantage
  probable » au-delà de 3 fois avec une pression mesurée, « dérive possible » entre les deux ou sans
  pression (`DriftSigmas`, `AdvantageSigmas`). `events.txt` : 16 variations, 7 dérives, 1 avantage.
- Témoins : `evo.TestAdvantage <gène> <écart>` rejoue la même partie (même état, mêmes tirages, 3 tirages
  différents) avec et sans le gène déplacé chez tous les membres. Graine 8919 à 15 min : taille +0,15
  sans différence nette (188 contre 190 survivants), résistance au froid +0,25 désavantageuse en climat
  tempéré (147 contre 190, 832 naissances contre 1 073). Les mutations gardent chaque enfant dans la
  lignée de son parent (PASSED).
- Spéciation : la règle de la canopée s'applique à l'accès à chacune des sept couches (`bNicheAllLayers`),
  et deux groupes dont les régimes sur les aliments à leur portée se recouvrent à moins de 0,6 occupent
  des niches différentes (`NicheDietOverlap`). Le veto d'échange (aucune paire compatible voisine dans
  une couche) est inchangé. Les témoins de la montagne et de l'île ferment l'air (les volants franchissent
  une crête) : séparations à 912 et 828 s, aucun croisement après réouverture.
- Îles : chaque terre (cases émergées connectées) a un numéro ; une arrivée sur une autre terre, un
  accouplement entre natifs de terres différentes et leurs petits sont comptés (inspecteur, banc).
- Comparaisons à durée égale (30 min, prédateurs à 5 min, `bench_5c.txt`) :

| Banc | Survie | Population | Espèces | Spéciations (clim. / écol. / comp.) | Extinctions | Recouvrement | Prédateurs vivants | Arrivées sur une autre terre / accouplements |
|---|---|---|---|---|---|---|---|---|
| Graines de référence | 10/10 | 520 [25..1227] | 2,4 | 1,5 (3 / 3 / 9) | 0,9 | 0,60 | 0/10 | 865 / 24 |
| Graines inédites (3000…) | 9/10 | 627 [0..1276] | 1,9 | 1,0 (2 / 4 / 4) | 1,1 | 0,23 | 4/10 | 897 / 38 |
| Référence + pluie du joueur à 10 min | 10/10 | 593 [57..1201] | 3,1 | 2,2 (4 / 8 / 10) | 1,0 | 0,49 | 1/10 | 1 197 / 63 |

- Limites : la survie des chasseurs à 30 min reste très variable (0 à 4 parties sur 10 selon les graines) ;
  les régimes durables sont jugés sur ce que les corps digéreraient, pas sur une mémoire des repas ;
  la membrane de niveau 1 n'est encore qu'un régulateur thermique.

#### Valeurs de référence de la phase 5C (19/12/2026)

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | ms / pas | Prédateurs vivants |
|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 69,6 [17..134] | 1,2 | 0,2 | 0 | 23,9 | 0,130 | 0,136 | – |
| 12 min, prédateurs dès 3 min | 10/10 | 75,0 [18..128] | 1,6 | 0,3 | 0,4 | 28,9 | 0,135 | 0,144 | 3/10 |
| 30 min, prédateurs dès 5 min | 10/10 | 519,8 [25..1227] | 2,4 | 1,5 | 0,9 | 70,8 | 0,156 | 0,165 | 0/10 |

Rejeu identique sur 10/10 graines.

#### 5D — Laboratoire, expérience des deux îles et découverte (19/12/2026)

- Le bouton **Labo** ouvre les pouvoirs 11 à 20. Les dix premiers gardent leurs touches.
  Éclipse réduit la vision diurne. Sanctuaire interdit la capture des proies. Glaciation refroidit
  pendant cinq minutes. Forêt dense plante immédiatement, puis le climat reprend la main.
  **Zone expérimentale** règle température et humidité cibles par décalage, repousse, succès de
  chasse, concurrence, durée et rayon. Le survol donne les effets locaux cumulés. Une bénédiction
  modifie temporairement le seuil d'énergie nécessaire pour se reproduire selon la variation
  existante d'un gène dans la lignée majoritaire. Elle ne modifie aucun allèle.
- **Colonies jumelles** installe simultanément le même échantillon de dix génomes sur les deux
  sites. **Comparer les populations** suit la dernière paire, y compris après migration ou
  spéciation. Les petits suivent le groupe du parent qui met bas. Les décès et les repas restent
  comptés après extinction. Le climat moyen pondère chaque individu par son temps de vie.
  Sans lâcher, l'inspecteur compare les résidents des deux terres les plus peuplées, ou ceux
  d'une zone et du reste du monde hors zones, à partir de trois individus de chaque côté.
- **Potentiels** retient la meilleure des sept couches ouvertes. Le score compare nourriture et
  proies en tenant compte des occupants et du coût de la couche. Les conditions d'accès se lisent
  au survol. **Refuges** indique les abris possibles. **Famine** estime les proies au sol à une
  case de distance, sanctuaires compris. Ces indices ignorent la masse de chaque proie.
- Le directeur signale les lignées menacées, l'isolement, les niches libres et les périodes
  stables. Il propose jusqu'à deux défis facultatifs parmi six. Le défi principal du froid exige
  dix individus de la même espèce à −10 °C ou moins, dont trois nés dans le froid pendant
  l'objectif et ayant atteint la maturité dans le froid. Les introductions sont exclues de ce
  dernier décompte. Les deux objectifs restent actifs au moins vingt secondes simulées chacun.
- Le filtre **Découvertes et repas** retrouve les innovations, spéciations, adaptations et le
  premier bilan où un aliment ou la chasse atteint 10 % des apports. **Voir** rejoint une case
  de consommation du bilan. Le signal de repas ne déclenche aucune pause.
- **Essai joueur restant** — Sur une nouvelle partie, demander de comparer une rive arrosée à
  une rive témoin sans indiquer quels boutons utiliser. À deux minutes réelles, noter la première
  conséquence montrée sur la planète et comment la personne reconnaît un stock abondant ou épuisé.
  À cinq minutes, relever son explication des écarts et sa prochaine hypothèse, avec le paramètre
  qu'elle changerait et celui qu'elle garderait fixe. Consigner aussi les aides nécessaires.

## Phase 6 — Façonner la planète et faire prospérer la vie

**But du bac à sable** — Maintenir en vie sa population et la faire croître : faire émerger et
coexister le plus d'espèces possible tout en accueillant le plus grand nombre d'individus vivants
sur une même planète. Le joueur poursuit ses propres records, sans fin de partie imposée. Les
objectifs guidés et les défis restent facultatifs. Il agit sur l'environnement, jamais directement
sur les êtres vivants : plus il dispose de leviers pour influencer le milieu, plus le jeu est riche.

**Ce que le joueur doit ressentir** — Du pouvoir et de la responsabilité. Chaque geste compte : une
forêt peut bouleverser un écosystème, un froid local fait disparaître la nourriture et baisser la
population à cet endroit. Avant d'agir, il voit ce qui est en jeu (populations présentes, ressources
qui vont changer, cases qui changent de milieu), sans qu'on lui annonce le résultat. Après, il
retrouve ce que son geste a causé. Il observe ensuite les lignées : d'où vient chaque individu,
quels gènes ont été transmis ou sont nouveaux, comment il se porte et comment il se sent.

**Boucle de jeu** — Observer ce qui limite la vie → aménager le monde en cours de partie → suivre
les populations et les nouvelles espèces → franchir un palier et choisir un nœud de l'arbre de
recherche (un gène rendu possible pour les prochaines naissances, et le plus souvent un élément à
poser) → poser cet élément, observer ce que la vie en fait et adapter la planète à nouveau → plus de
vie, plus de capacité d'accueil, un nouveau palier.

Par exemple, une prairie nourrit beaucoup de brouteurs. En boiser une partie réduit l'herbe
mais ouvre la canopée à d'autres espèces. Le joueur peut chercher un équilibre entre les deux,
suivre les effectifs et voir quelles lignées profitent réellement de ce nouvel habitat.

**Point de départ en 5D.** Dans la barre des pouvoirs, **Eau** (`1`) abaisse le sol. Sous le
niveau de la mer, l'eau apparaît. **Terre** (`2`) le soulève pour faire émerger une île ou
former une montagne. Maintenir le clic gauche répète le geste. `Ctrl+Z` annule le dernier
trait de relief pendant dix secondes et rembourse son coût. Le climat, les semis, la forêt
et les zones expérimentales permettent déjà d'agir sur le milieu (§7). Ces outils serviront
de base à l'atelier.

**Ordre de travail** (les lettres nomment les tranches, pas leur ordre) : essais joueur en attente
(deux rives de la 5D, nouveau joueur de la 6A) → fin de la 6A → 6B1 → 6B2 → 6C → 6D → 6E (fiche de
vie) → 6B3 → 6F → 6E (codex et spécimens). La 6B2 précède la 6C parce que les nœuds de l'arbre
ajoutent des éléments à la palette de l'éditeur. **Jalon « jeu correct »** : 6B1, 6B2, 6C, 6D et la
fiche de vie de la 6E. Le reste enrichit un jeu déjà jouable.

### 6A — Une interface lisible qui montre ce qu'on peut faire

- [x] Inventorier les informations, actions et raccourcis de la 5D avec des captures de référence.
  Voir la [correspondance 5D et 6A](Docs/UI/Inventaire.md).
  Pour chaque élément, indiquer où il se lit avant et après. Conserver les valeurs exactes, unités,
  courbes, légendes, historiques et comparaisons. Toute information visible par défaut le reste,
  sans clic supplémentaire ni passage obligé par une infobulle.
- [x] Harmoniser menus et interface de jeu avec une typographie redimensionnable, des chiffres
  alignés, des espacements réguliers, des fonds contrastés de jour comme de nuit et des icônes
  accompagnées de libellés. Distinguer sélection, disponibilité et danger par la forme et le texte
  en plus de la couleur.
- [ ] Organiser les commandes autour de la planète. Garder visibles le temps, la vitesse, l'énergie
  quand elle s'applique, les objectifs, le journal, les cartes, l'inspecteur et l'outil actif.
  Permettre de déplacer, redimensionner et épingler les panneaux, puis de rétablir la disposition.
  Préserver la vue sur la zone visée et empêcher les clics à travers les panneaux.
  Le mode **Observer** replie les panneaux à la demande. Les commandes du temps et les
  effectifs restent visibles. **Échap** rend la main aux outils.
  *(en cours, disposition et gestes testés, validation joueur à poursuivre)*
- [x] Afficher en permanence **Espèces vivantes** et **Individus vivants** côte à côte, leur
  tendance et le prochain palier de recherche.
  Distinguer les effectifs actuels, les records et
  le nombre d'espèces découvertes depuis le début. Relier une baisse aux naissances, décès,
  extinctions et ressources observés sur la même période.
- [x] Donner un accès direct à **Édition**, **Pouvoirs**, **Labo** et **Recherche**.
  *(Recherche en aperçu en attendant la 6C.)*
  Conserver les raccourcis directs et permettre d'épingler ses outils favoris. Pour chaque outil,
  montrer son nom, son geste, sa portée, son coût éventuel, sa durée et la manière de l'annuler.
  Distinguer les effets immédiats des changements progressifs et expliquer les actions indisponibles.
- [x] Vérifier chaque tranche suivante en français et en anglais, en 1280 × 720, 1920 × 1080 et
  2560 × 1440, avec texte agrandi. Comparer les captures, notamment à ×100 avec journal rempli,
  noms longs et plusieurs effets actifs. Corriger les chevauchements et les textes tronqués.
  *(Parcours vérifié pour la 6A, à rejouer à chaque tranche.)*

**Validation joueur à faire** — Sans consigne sur les commandes, un nouveau joueur trouve comment créer une île,
annuler son geste et lire l'altitude d'une case. L'inventaire confirme qu'aucune donnée de la 5D
n'a disparu ou été reléguée derrière un nouveau menu. Reprendre aussi l'essai des deux rives de 5D.

### 6B — Menu Édition en pleine partie et rôle des pouvoirs

**Édition** s'ouvre directement sur la planète habitée, dès le premier instant et à tout moment
de la partie. Le joueur garde sa caméra, sa sélection, ses cartes et la vitesse choisie, y compris
la pause. Il peut planter une forêt, observer les animaux, puis reprendre son pinceau au même endroit.

La 6B se livre en trois tranches jouables : le pinceau de relief (6B1), l'édition complète (6B2),
puis les départs de partie et les modèles (6B3).

#### 6B1 — Le pinceau

- [x] Réunir **Élever**, **Creuser**, **Aplanir** et **Lisser**. Régler la taille du pinceau,
  d'une case à une région, sa force et la douceur des bords. Prélever l'altitude d'une case pour
  prolonger un plateau. Accepter le clic précis et le trait continu sur la sphère.
- [x] Façonner les côtes et les fonds marins. Tracer un détroit, creuser un lac, faire émerger
  un archipel ou relier deux îles par un isthme. Afficher le niveau de la mer et permettre de
  le régler à l'échelle de la planète avec aperçu des terres qui seront submergées ou découvertes.
- [x] Avant application, montrer ce qui est en jeu, jamais le résultat : l'emprise réelle du pinceau,
  les altitudes avant/après, les cases qui changent de milieu, les populations présentes et les
  ressources concernées. Permettre d'abandonner l'aperçu sans effet. Demander confirmation avant une
  submersion à grande échelle.
- [x] En bac à sable, annuler et rétablir plusieurs traits entiers, sans délai. Expliquer la
  portée de l'annulation sur un monde en marche. Restaurer le terrain ne remonte pas le temps.
  Proposer une sauvegarde de la partie avant une transformation globale pour retrouver aussi la vie.
- [x] Actualiser relief, rivages, terres connectées, accès aux habitats et cartes après chaque
  modification, annulation et chargement. Montrer les effets différés sur le climat, les ressources
  et les déplacements. Recalculer les possibilités de passage sans imposer de migration ni de spéciation.

**Validation 6B1** — Sans consigne sur les commandes, un nouveau joueur crée une île, annule son
geste et lit l'altitude d'une case. Sur un océan vierge, tracer un détroit, l'annuler puis le
rétablir : trajets terrestres, rivages et cartes restent justes, y compris après rechargement.
Vérifier le déterminisme à graine et gestes identiques et la reprise des anciennes sauvegardes.

#### 6B2 — Édition complète

**Répartition proposée des 20 actions de la 5D**

| Accès | Intention du joueur | Actions existantes à regrouper |
|---|---|---|
| Édition → Terrain | Dessiner les côtes et le relief | Eau, Terre |
| Édition → Végétation | Planter de l'herbe ou des arbres avec une densité choisie | Semer, Forêt dense |
| Édition → Climat | Régler le milieu local avec deux curseurs, température et humidité | Refroidir, Réchauffer, Pluie, Sécheresse |
| Édition → Faune | Peupler un habitat | Herbivores, Prédateurs |
| Pouvoirs → Protection et évolution | Donner un répit aux proies, favoriser une variation existante ou augmenter l'incertitude des naissances | Sanctuaire, Bénédiction, Rayons cosmiques |
| Pouvoirs → Perturbations | Mettre l'écosystème à l'épreuve ou ouvrir de nouvelles niches | Éclipse, Glaciation, Épidémie, Volcan, Météorite |
| Labo | Comparer deux groupes ou isoler l'effet temporaire d'un paramètre | Colonies jumelles, Zone expérimentale |

- [x] Remplacer les deux pages de pouvoirs par ces accès. Dans **Édition**, choisir la matière
  ou le paramètre puis régler un même pinceau. Autoriser les gestes répétés sans dépense d'énergie
  divine en bac à sable. Garder les réglages du dernier outil et revenir à l'observation en un geste.
- [x] Faire de la palette de l'éditeur une **liste en données**, extensible par les nœuds de
  recherche : aliments, plantes, habitats, protections et résistances à poser (Végétation, Faune),
  sans code par nouvel élément. Un élément posé suit les mêmes règles de stock, de croissance et de
  repousse que les ressources naturelles ; jamais de stock infini. Quand personne ne peut encore
  s'en nourrir, la carte des potentiels l'indique (« aucun consommateur pour l'instant ») sans
  prédire qui l'adoptera.
- [x] Proposer des pinceaux de température, d'humidité, de fertilité et de végétation. Afficher
  la valeur actuelle, la cible et la durée de l'intervention. Laisser les biomes, la repousse
  et les populations réagir aux conditions locales. Conserver les expériences temporaires du Labo.
- [x] Avant chaque geste d'édition (semis, forêt, climat, faune), montrer ce qui est en jeu :
  populations présentes, ressources qui vont changer, cases qui changent de milieu. Annoncer les
  conséquences possibles sans promettre un résultat.
- [x] Réserver l'énergie divine aux interventions exceptionnelles. Montrer pour chacune son intérêt,
  son risque, sa portée, son coût, sa durée et les traces durables éventuelles. Un sanctuaire peut
  sauver des proies et affamer les chasseurs. Une glaciation doit proposer une épreuve distincte
  du réglage local de température. Fusionner les doublons si les essais ne révèlent aucun choix
  différent, en conservant leurs effets et raccourcis.
- [x] Séparer les réglages ordinaires du monde, les effets temporaires actifs et les expériences
  du Labo dans la lecture d'une case. Montrer ce qui reviendra à la normale et à quel moment.
  Conserver la confirmation des catastrophes et les règles de sélection de la 5D.

**Validation 6B2** — Sur une partie habitée en marche, planter des arbres, creuser un lac, puis
fermer Édition sans interrompre la simulation. Vérifier la vitesse, le suivi de l'espèce et les deux
compteurs. Refaire l'essai en pause. Vérifier que les vingt actions restent accessibles. Poser un
aliment que personne ne mange encore : la carte des potentiels le signale et son stock obéit aux
mêmes règles que les autres.

#### 6B3 — Départs et modèles

- [x] À la création, proposer une planète générée, un océan ou une plaine, avec ou sans vie.
  Retrouver les mêmes outils en ouvrant une sauvegarde existante. Les restrictions éventuelles
  de la campagne et des défis sont annoncées avant le départ.
- [x] Enregistrer une planète façonnée comme modèle réutilisable, avec son relief, son niveau marin
  et ses réglages de milieu. Distinguer clairement **Repartir de ce monde** et **Reprendre la partie**
  pour pouvoir tester deux peuplements sur le même terrain.

**Validation 6B3** — Partir d'un océan vierge, créer deux îles et un passage, y installer des colonies
jumelles, puis couper le passage. Annuler et rétablir le détroit. Vérifier les trajets terrestres,
les cartes et la comparaison des colonies après rechargement. Rejouer le même relief depuis le modèle.
Vérifier aussi les anciennes sauvegardes et le déterminisme à graine et gestes identiques.

### 6C — Biodiversité, population et arbre de recherche

La recherche progresse avec la vie de la planète. À chaque palier, le joueur choisit un nœud de
l'arbre. Un nœud a deux faces : il rend un gène possible pour les prochaines naissances et, le plus
souvent, il met un élément à disposition dans l'éditeur. Chaque nœud relève la capacité d'accueil de
la planète : plus de vie, un déblocage, plus de capacité, plus de vie.

- [x] Faire progresser l'arbre biologique au cours de la partie sur deux axes, le nombre d'espèces
  qui coexistent et l'effectif total de la planète, toutes espèces confondues. Prévoir des paliers
  propres à chaque axe et des paliers qui exigent les deux à la fois. Montrer la condition exacte,
  la progression et les nouveaux gènes accessibles au prochain palier.
- [x] Distinguer espèces introduites et espèces apparues par évolution. Compter tous les vivants
  à l'écran. Pour la recherche, tester des seuils maintenus sur une durée simulée, avec des
  descendants nés sur place et des paliers de spéciation naturelle. Un lâcher massif à lui seul
  ne doit pas suffire. Régler seuils et durées sur plusieurs graines, en tenant compte des
  limites de population et des performances à ×100.
- [x] Décrire l'arbre en données. Un nœud a des prérequis (paliers, traits présents dans la
  population, autres nœuds) et forme des branches qui se suivent, pas une liste à plat. Chaque nœud
  indique le gène rendu possible, la pression qui le favorise, les éléments ajoutés à la palette et
  la capacité d'accueil qu'il relève. Les familles de formes de la phase 7 s'y raccrochent en fond
  de branche.
- [x] Montrer l'arbre entier, nœuds verrouillés grisés avec leur condition. À chaque palier, le joueur
  choisit un nœud parmi ceux dont les prérequis sont remplis. Les nœuds non choisis restent
  disponibles aux paliers suivants : le choix porte sur l'ordre, pas sur l'exclusion. Les nœuds
  proposés ensemble sont de natures différentes (un gène, une ressource, un habitat). Sauvegarder
  les choix dans l'ordre. *(Tranché : un choix par palier.)*
- [x] Débloquer un gène ne l'attribue à aucun individu existant : il devient possible pour les
  prochaines naissances. Distinguer **débloqué**, **apparu** et **transmis**. Chaque nouveau gène
  peut interagir avec les traits existants, avec des avantages et des coûts selon le milieu. Son
  apparition reste aléatoire ; l'hérédité et la sélection déterminent sa diffusion.
- [x] Un nœud qui ajoute un élément à poser (nouvel aliment, habitat, protection, résistance) le place
  dans la palette de l'éditeur (6B2). Vérifier qu'un élément posé ne devient pas un robinet à
  individus : un stock infini serait le lâcher massif que la recherche exclut.
- [x] Montrer dans le journal la première apparition et suivre la diffusion du trait. Sauvegarder
  les choix et les paliers atteints. Une extinction réduit les compteurs actuels sans retirer une
  recherche acquise. Un palier déjà acquis ne rapporte rien de plus au franchissement suivant.
- [x] Conserver les trois arbres (§11.1). La recherche **biologique** porte la progression principale.
  Les découvertes et objectifs ouvrent aussi des milieux **planétaires** et des interventions
  **divines** avancées. Les pinceaux de base restent libres dès le départ.
- [x] Mesurer par graine le temps de jeu entre deux paliers et régler seuils et durées pour que le
  premier arrive vite et que le dernier nœud reste une récompense, y compris à ×100 et avec les
  limites de population. Deux compteurs seulement : un troisième repère (habitats occupés, régimes
  distincts) n'est ajouté que si les mesures montrent une recette dégénérée.
- [x] Proposer une option de partie **Évolution libre**, sans verrou : tous les gènes sont possibles
  dès le départ. C'est un mode à part, jamais le défaut, et ses records ne se comparent pas à ceux
  du bac à sable à arbre. Après le dernier nœud, les records continuent : l'arbre complet marque la
  fin de la progression par déblocage, pas la fin de la partie.

**Validation** — Comparer une planète très peuplée par une seule espèce, une planète accueillant
plusieurs petites populations et une planète qui combine les deux réussites. Vérifier les paliers
obtenus, y compris après baisse et rechargement. Choisir un nœud, poser l'élément associé et
vérifier qu'aucun génome existant n'a changé. Sur plusieurs graines, suivre l'apparition, la
transmission ou la perte des nouveaux traits sans en garantir le succès. Choisir deux ordres
différents de nœuds sur le même relief et comparer. À graine et décisions identiques, le rejeu reste
stable.

### 6D — Chronique vivante et ères biologiques

- [x] Relier les interventions du joueur et les événements observés dans une chronique cliquable
  (§10.2). Depuis chaque étape, retrouver le lieu, la date, les espèces et les données associées.
  Lier un geste à ses suites observées par fenêtre de temps, lieu et espèces concernés, y compris
  quand aucune espèce nouvelle n'apparaît (une forêt plantée, l'herbe qui recule, les brouteurs en
  baisse). Distinguer les liens établis, les hypothèses et les événements simplement contemporains.
- [x] Inscrire une seule fois les premières historiques dans la chronologie (§10.3), par exemple
  la première colonisation d'une île ou la première extinction de masse. Les définir comme une liste
  de conditions en données, pour que la phase 7 ajoute « première forme dressée » ou « premières
  mains » sans code.
- [x] Découper la chronologie en ères biologiques à partir des changements observés et expliquer
  ce qui marque chaque transition. Calculer les titres des espèces à partir de leurs records (§10.4).
  *(À faire en dernier : peu coûteux une fois que le directeur détecte les transitions.)*

**Validation** — Après avoir créé un détroit, retrouver le geste et ses suites observées, même
si aucune nouvelle espèce n'apparaît. Planter une forêt et retrouver la baisse de l'herbe et des
brouteurs sur la même zone. Recharger la partie sans perdre ni doubler les premières.

### 6E — Fiche de vie, codex et spécimens

- [x] Créer la **fiche de vie** d'un individu. Famille : parents, fratrie, descendants, avec les gènes
  colorés selon leur origine (mère, père, mutation propre). Santé et besoins en icônes accompagnées
  de libellés (faim, froid, peur, maladie), avec l'intention en cours. Ce qui lui convient ou non,
  par facteur d'environnement, depuis la performance déjà calculée. Trois niveaux de lecture
  (résumé, détail, expert) sans retirer d'information de la 5D. Les sens et la vue « comme lui »
  viennent avec la 7G.
- [x] Compléter la fiche biologique de chaque espèce avec sa lignée, ses habitats, son régime,
  ses traits, ses effectifs et son histoire (§12.1). Relier la fiche à la galerie des ancêtres.
  Conserver le génome, le phénotype et la graine, jamais des maillages, pour pouvoir redessiner
  n'importe quelle forme plus tard.
- [x] Conserver les spécimens remarquables (§12.3), dont le premier et le dernier représentant
  d'une espèce, avec les données qui expliquent leur place dans la galerie.

Le musée commun aux parties (§12.4) est reporté après la 7B : voir 7H.

**Validation** — Choisir un individu et retrouver ses parents, ce qu'il a hérité et ce qui est
nouveau chez lui, son état de santé et ce qu'il fait. Depuis la fiche d'une espèce éteinte,
retrouver sa lignée et son dernier spécimen dans la même partie.

### 6F — Défis évolutifs et rejouabilité

- [x] Créer un mode de défis avec contraintes, conditions de réussite, suivi et bilan (§11.3).
  Afficher avant le départ les outils disponibles et les coûts applicables. Un défi peut plafonner
  le nombre de déblocages de l'arbre de recherche (par exemple cinq) : avec le même arbre, le choix
  devient définitif et dessine l'identité de la planète.
- [x] Tester des scénarios contrastés, par exemple diversifier la vie sur un archipel, traverser
  une glaciation ou préserver une lignée dans un dernier refuge.
- [x] Comparer les records par graine : le déterminisme rend deux parties comparables à relief,
  graine et choix identiques.

**Validation** — Terminer un défi, consulter sa chronique et ses découvertes dans le codex, puis lancer
un bac à sable sans hériter des restrictions du défi.

**Phase terminée quand** un joueur peut remodeler une planète habitée en pleine partie, faire
progresser ses populations et leur diversité, choisir ses déblocages dans l'arbre de recherche et
poser les éléments qu'ils apportent, comparer les effets de ses gestes, retrouver ce que chacun a
causé, et suivre ses individus (lignée, gènes hérités, santé, besoins). L'interface conserve toutes
les informations de la 5D et les outils de création sont utilisables sans aide extérieure. Le musée
commun aux parties vient avec la 7H.

## Phase 7 — Évolution ouverte : formes libres, sens et monde riche

**Objectif** — Laisser les lignées explorer des formes et des sens qui ne figurent dans aucune liste,
par de petits pas dont chacun a un bénéfice et un coût mesurés. Un serpent peut retrouver des
bourgeons de pattes, puis des pattes, se dresser, libérer ses membres antérieurs et finir avec des
mains. Le jeu ne connaît aucune forme cible : il reconnaît après coup une forme dressée à mains
préhensiles et inscrit la première dans la chronique. Intelligence, outils et culture restent en
réserve (§17) ; la posture et les mains en seraient la base. La phase prolonge le chantier
« Formes du vivant et animation procédurale ».

**Demande du propriétaire (20/12/2026)** — Des formes qui ne se limitent pas à 1, 2, 3 ou 4 pattes,
des animations cohérentes avec elles, beaucoup plus de facteurs du monde réel, des sens inégaux
(meilleure vue, meilleure ouïe, aucune vue mais un avantage ailleurs) et une lecture visuelle de ce
que chaque individu perçoit, ressent et hérite. Le tout reste arcade : beaucoup de paramètres, mais
lisibles pour le joueur qui veut comprendre.

### Cadrage

1. **Ouvert dans les formes, fermé dans les mécanismes.** Le corps devient un graphe libre, mais tous
   ses effets passent par six mécanismes : masse, locomotion par milieu, stature et appui (déjà là),
   puis **manipulation** et **perception** (nouveaux). Une pièce qui n'alimente aucun mécanisme
   n'entre pas.
2. **Chaque marche sert à quelque chose.** Un bourgeon de patte aide d'abord la prise, la nage ou le
   terrier avant de porter le corps (exaptation). Une étape sans bénéfice mesurable dans aucun milieu
   coupe la voie, et le banc le dit.
3. **On mesure l'escalier, pas l'arrivée.** Chaque voie de référence a son banc avec témoins et son
   coefficient de sélection par étape, comme `evo.TestAdvantage`. Rien n'est scénarisé, rien n'est
   garanti.
4. **Ce qui se voit est ce que la simulation calcule.** Un membre ne porte le corps à l'écran que s'il
   le porte dans le calcul (force contre masse). Sinon il traîne.
5. **Aucun trait sans signature visible, aucune signature sans coût.** Un sens sans organe visible
   n'existe pas.
6. **Budgets durs en données.** Corps bilatéral à un axe, appendices par paires, plafonds de segments,
   de paires, de doigts et d'organes, coût d'entretien de la complexité, filtre de viabilité (cause de
   mortalité « développement »). Symétrie radiale et formes à plusieurs axes hors périmètre.
7. **Perception par champs, jamais par paires d'individus.** Lumière, bruit, odeur et chaleur sont
   calculés par case, à leur propre fréquence (pas fixe, déterministe), puis échantillonnés par les
   organes. Le coût reste en nombre de cases plus individus × anneau.
8. **Deux chartes que l'IA remplit et qu'un script valide** : la *Charte d'une pièce du vivant* et la
   *Charte d'un facteur ou d'un sens*.
9. **Méthode.** Chaque tranche commence par un document de conception validé (comme
   `Docs/PLANS_DU_CORPS.md`), puis le banc avec témoins, puis le code. Tous les paramètres sont en
   données. Chaque étape se clôt par compilation, banc de référence, capture et une ligne de journal.
   Un changement du tirage aléatoire donne un nouveau banc de référence, assumé et consigné.

### Voies de référence (les bancs d'acceptation)

| Voie | Pression qui la favorise | Ce que le témoin doit montrer |
|---|---|---|
| Serpent ↔ quadrupède | Sous-bois, pentes rocheuses, terriers | Le bourgeon est avantagé ici, pas en plaine rase ; les pattes peuvent revenir par atavisme |
| Quadrupède → bipède | Herbe haute (voir loin), longues distances, queue longue | Le gain de vue et d'endurance dépasse le coût d'équilibre ; aucun avantage en forêt dense |
| Membre antérieur → main | Fruits en hauteur, tubercules | Accès aux aliments et grimpe ; main, aile et nageoire sont en compromis sur le même membre |
| Œil : tache → fossette → lentille | Alternance jour/nuit ; grotte | La perte de l'œil en grotte émerge du coût, sans règle spéciale |
| Ouïe, odorat, chaleur | Nuit, brouillard, grotte | Un animal sans vue mais bien équipé ailleurs survit mieux dans le noir qu'un voyant |
| Ectotherme ↔ endotherme | Climat froid ou chaud, nuit | Lent mais économe au froid contre actif mais coûteux, selon le milieu |

### Liens avec la phase 6

- **Arbre de recherche (6C)** : les familles de formes (pattes retrouvées, posture dressée,
  préhension) et de sens sont des nœuds de fond de branche. Débloquer un nœud les rend possibles,
  jamais acquises. L'option « Évolution libre » les ouvre toutes.
- **Leviers du joueur** : les nouveaux facteurs du monde (vent, saisons, météo) s'ouvrent par l'arbre
  planétaire et reçoivent leur réglage dans l'éditeur.
- **Chronique (6D)** : « première forme dressée » et « premières mains » rejoignent la liste des
  premières historiques, sans code.
- **Fiche de vie (6E)** : elle s'enrichit des sens et de la perception en 7G.

### 7A — Chartes, budgets et galerie des extrêmes (le jeu ne change pas)

- [x] Écrire la *Charte d'une pièce du vivant* sous forme de Data Asset modèle : gènes qui la
  pilotent, mécanismes qu'elle alimente, bénéfices et coûts, signature visible, rôle d'animation,
  LOD, bornes. Un script de validation refuse une pièce incomplète.
- [x] Écrire la *Charte d'un facteur ou d'un sens* : champ par case, fréquence, effet, couche de
  carte, organes qui l'échantillonnent, coût de simulation mesuré.
- [x] Fixer en données les budgets du cadrage : plafonds de segments, de paires d'appendices, de
  doigts et d'organes, coût d'entretien de la complexité.
- [x] Créer la galerie des extrêmes : un script tire N génomes aléatoires et sort des planches (dans
  la lignée de `creature_sheets.py` et de `skeleton.txt`) avec des métriques de viabilité.
- [x] Créer le classificateur de formes : étiquettes calculées depuis le plan du corps (ophidien,
  saurien, dressé, préhenseur…), en données, sans aucun effet sur la simulation.
- [x] Créer le banc « voie de référence » : scénario, témoin, coefficient de sélection par étape,
  rapport lisible.
- [ ] Tenir 144 images par seconde avec 2 000 individus à ×100 *(en cours : depuis le
  22/12/2026, 144 images par seconde tenues en moyenne avec 2 000 individus à ×1, ×10 et ×100, mais ×100 n'avance qu'à
  ×41–×50 réels ; voir [Docs/PERFORMANCES.md](Docs/PERFORMANCES.md) et le plan, reporté, [Docs/PLAN_FIL_SIMULATION.md](Docs/PLAN_FIL_SIMULATION.md))*.

**Validation** — 1 000 génomes tirés sans plantage ni squelette invalide ; banc de référence inchangé
à l'identique.

#### 7A — Instruments (fait, 20/12/2026)

Mode d'emploi pour le propriétaire : [Docs/PHASE_7_OUTILS.md](Docs/PHASE_7_OUTILS.md). Le jeu ne change pas : les
30 parties des trois bancs et leurs 30 rejeux restent identiques au témoin gelé (`Tools/Fixtures/Witness/7A`,
`.\Tools\CompareBench.ps1`), de même que les 139 corps fixes et leurs articulations ; sauvegardes v2 à v12 relues.

- Chartes dans `Content/Charters` (jamais supprimées par `-Force`, défauts ajoutés par version et par Id) : fiches
  modèles `Legs` et `Temperature`, brouillons `ForelimbBud` (7B) et `Noise` (7E), référencées par Id depuis
  `DA_Genome` (`ActiveParts`) et `DA_SimulationConfig` (`ActiveFields`). Validateur
  `.\Tools\BuildContent.ps1 "-ValidateEvolution"` : les effets déclarés sont vérifiés dans les vraies formules ;
  35 contre-exemples refusés, limites exactes acceptées, second passage des défauts sans différence.
- Budgets (`DA_Genome > Complexity`) : plafonds de la décision 1, pièces dessinées (154 au plus sur 1 000 génomes, budget
  260 de près, 64 de loin), entretien mesuré seulement (le jeu ne le fait pas encore payer).
- Galerie (`gallery_extremes.txt`, `gallery_sheet.py`, planche `09_galerie_des_extremes`) : 1 000 génomes en cinq strates,
  toutes les poses, 0 invalide ; 56 corps sans foyer sur la graine 8919 (tous « brûle plus que le sol ne nourrit ») ;
  contrôles éprouvés sur 10 poses abîmées.
- Formes (`DA_FormCatalog`) : 16 noms dont « pattes retrouvées » (exige l'histoire) et « préhenseur » (brouillon, 7D) ;
  `evo.TestForms` : même empreinte avec et sans noms.
- Banc des voies (`evo.TestPath`, `paths.txt`) : étalonnage conforme (A = B : s = 0 exactement ; cuirasse inutile
  s = −0,23 [−0,39 ; −0,07] ; fourrure à 0 °C s = +0,68 [+0,35 ; +1,10] et désavantage au doux ; le bruit de A = B à
  tirages séparés va de −30 % à +58 % sur 10 graines × 3 répétitions). Sur les graines réservées (3000), A = B à tirages
  séparés donne un faux désavantage de −11 % et la cuirasse reste « à confirmer » : le banc ne tranche pas un effet de
  ~10 % à cette taille d'échantillon.

**Constats des voies avec les mécanismes actuels** (10 graines × 3 répétitions, ce que la 7B doit changer) : perdre la
dernière paire est avantagé partout, témoin compris (pas de compromis) ; retrouver une paire est défavorable en forêt
dense (s = −0,36) ; la deuxième paire, le redressement, la vue et les antennes restent « à confirmer » (les milieux avec
chasseurs s'effondrent : W ≈ 0,2) ; les griffes sont un avantage sur sol à tubercules (+0,29) et neutres à confirmer
ailleurs ; un métabolisme plus rapide est défavorable dans les deux milieux. 22 marches attendent le code de 7B à 7F.

**Constats de performance** (Ryzen 7 9800X3D, RTX 5070 Ti, 1600 × 900 hors écran, éditeur du projet ouvert à côté) :
la simulation coûte 0,41 ms par pas à 840 individus et 0,6 à 0,7 ms à 2 000 (cible de travail 0,54) ; ×100 à 2 000
individus demanderait 4,5 ms de simulation par image à 144 images/s. Le rendu seul, en pause, avec ~800 animaux, donne
143 images/s vu d'orbite, 132 à mi-hauteur et 93 au sol ; à 2 000 animaux et ×100 la vitesse atteinte n'est que ×19 à ×29.
Le budget de 9 ms de `FrameBudgetMs` n'est pas changé : le recalibrer n'atteint pas 144 images/s tant que le rendu
seul dépasse 6,94 ms. Décision du propriétaire (20/12/2026) : les optimisations du rendu et du pas sont reportées à plus
tard ; ces chiffres servent de référence pour vérifier que les tranches suivantes ne les dégradent pas.

### 7B — Le corps comme graphe

- [x] Axe en segments (cou, tronc, queue) avec des emplacements d'appendices portant une identité
  (patte, bras, aile, nageoire, aucune) et une place avant ou arrière, pour distinguer membres
  antérieurs et postérieurs. Emplacements d'organes de la tête (yeux, oreilles, museau, antennes),
  requis par la 7F.
- [x] Orientation du corps, de l'horizontale au dressé, et centre de masse. L'équilibre du bipède
  vient du graphe (bassin, queue). *(fait le 21/12/2026 : l'équilibre ajoute à l'ancienne formule l'écart de levier du
  centre de masse sur les pieds ; la pose de la 7C penche le tronc d'après lui)*
- [x] **Bourgeons** : un appendice naît à taille quasi nulle et grandit par régulation, sans saut.
  Duplication et suppression bornées de segments et d'appendices. Taux de mutation structurelle par
  classe, réglés en données.
- [x] Un membre porte le corps selon sa force et sa longueur face à la masse : vestigial (il traîne),
  auxiliaire (il aide la prise, la nage ou le terrier), principal. Chaque marche alimente au moins un
  mécanisme.
- [x] Atavisme : la perte d'un appendice laisse une variante dormante (caractères ancestraux de la
  phase 3) qui peut se réexprimer.
- [x] Filtre de viabilité et mortalité « développement » visible dans les causes de mortalité.
- [x] Sauvegarde v13 (et non v5, déjà prise par les événements : voir l'instruction technique), avec
  reprise des v2 à v12 par conversion nom à nom. Nouveau banc de référence, assumé et consigné.

**Validation** — Voie serpent ↔ quadrupède avec témoins et coefficient de sélection par étape. Les
anciens génomes (0 à 4 paires de pattes) donnent le même corps qu'avant.

#### 7B-1 — Graphe héritable et développement (fait, 20/12/2026)

Conception : [Docs/PHASE_7_CORPS.md](Docs/PHASE_7_CORPS.md). Le génome porte un graphe du corps (`FEvoBodyGenome` :
16 segments, 8 paires, 8 emplacements de tête, clés stables, variantes dormantes), absent tant qu'aucun changement de
structure n'a touché la lignée (le corps est alors celui des modules, reconstruit sans tirage). Le développement calcule
volumes, centre de masse, contact, force contre charge, part portée de chaque paire, traction et entretien. Le plan du
corps reprend l'ancien calcul pour le nombre de paires porteuses compté en continu, avec des corrections nulles pour un
ancien corps.

- Anciens corps identiques **bit à bit** : 1 030 génomes dans `evo.TestBodyGraph` (PASSED, 1 068 contrôles), 139 corps
  fixes et leurs articulations, 30 parties et 30 rejeux des trois bancs identiques au témoin 7A, sauvegardes v2 à v12
  relues. Le nouveau banc de référence est donc l'ancien.
- Un bourgeon pousse sans porter. Une petite paire seule ne lève pas le tronc, et une paire avancée ne se dresse pas.
  Des membres grêles sous un corps lourd le laissent s'affaisser.
- Coût : 0,43 ms par pas à 840 individus (créatures 0,25), contre 0,41 (0,23) en 7A, soit +5 %. Un individu pèse
  2 384 octets et un génome 956. Phénotype : 1,02 µs.

**Constats des voies** — Banc de 20 graines × 5 répétitions, milieux fixés d'avance :

| Marche | Cible : pente rocheuse | Témoin : plaine rase |
|---|---|---|
| Bourgeon | s = +0,14 [−0,02 ; +0,31], à confirmer | s = +0,37 [−0,02 ; +0,94], bruité |
| Patte auxiliaire | s = −0,01 [−0,15 ; +0,17], pas d'avantage | s = −0,26 [−0,46 ; −0,02], désavantage conforme |

Le compromis de la patte auxiliaire existe, mais son gain local (vitesse sur les pentes raides) ne fait que compenser
son coût sur une île sans prédateur. Le sous-bois est hors de portée d'un herbivore long (masse ≥ 1, limite 0,95).
La 7B-2 doit donner aux membres auxiliaires un gain d'accès, et pas seulement de vitesse.

#### 7B-2 — Mutation, viabilité, recherche du graphe (fait, 21/12/2026)

- **Transmission** : les paires sont homologues par clé, l'axe vient d'un parent, et rien n'est tiré quand aucun parent
  n'a de graphe.
- **Mutations de structure** par classe : bourgeon à 0,03, régulation de la croissance, perte en dormance, réveil
  (atavisme), dédoublement et suppression de segment. Les verrous ne changent pas les tirages. Le tirage `Legs ±1` est
  supprimé.
- **Viabilité** : réserves d'au moins 5 s de dépense de base ; le plus juste des anciens corps en a 7,4 s. Une conception
  non viable compte sous la cause « Développement » (code 21) : ni naissance, ni cadavre, et la pression a son nom dans le
  rapport de sélection.
- **Rendu et accès** : les bourgeons sont dessinés, et des membres qui poussent peuvent creuser (`MinTraction`, ajouté
  aux anciens `DA_SimulationConfig` au chargement).
- **Recherche** : nœud « Membres retrouvés » (bourgeon et réveil, après « Nombre de pattes ») et un palier de plus,
  ajoutés aux anciens arbres au chargement.

**Nouveau banc de référence** (les tirages changent, témoin `Tools/Fixtures/Witness/7B`) : population 54,5 / 71,6 /
512,2 à 10, 12 et 30 minutes (7A : 54,3 / 54,0 / 449,0), 30 rejeux identiques. Les 139 corps fixes restent identiques au
témoin 7A. `evo.TestBodyGraph` (1 082 contrôles), galerie (1 000 génomes, 0 pose invalide, bourgeons compris), recherche
3/3, sauvegardes v2 à v12 : tout passe.

| Voie des pattes, mutations actives | Graines 1000, 20 × 5 | Graines 3000, 10 × 3 |
|---|---|---|
| Bourgeon (pente rocheuse) | −0,04, saturé | +0,01 |
| Bourgeon, témoin (plaine rase) | −0,18 | −0,38 |
| Auxiliaire (sol meuble, terrier) | +0,05 [−0,15 ; +0,29] | +0,22 [−0,12 ; +0,67] |
| Auxiliaire, témoin (sol trop pauvre) | −0,08 | +0,02 |

Le sens est le bon, mais aucune marche n'est tranchée : le corps léger sature l'île en pente rocheuse.

#### 7B-3 — Spéciation, filiation, sauvegarde v13 (fait, 21/12/2026)

- **Écart des corps à la scission** (`SplitBodyGap`) : la plus grande différence entre les paires porteuses, la traction,
  le redressement et les paires exprimées. Il est mesuré seulement (0,11 et 0,23 dans le banc) et ne décide encore
  d'aucune scission.
- **Formes ancestrales et fondateurs d'espèce fille** : leur graphe est celui d'un membre réel proche du centre (Id le
  plus petit à distance égale), et non une moyenne de formes.
- **Registre de vie** : il garde, pour chaque naissance, les paires venues de l'autre parent (`PairsFather`), et la
  trace de chaque changement de structure (bourgeon, perte, réveil) avec le génome entier de son premier porteur. Il en
  garde 256, et le premier de chaque sorte n'est jamais oublié. `TraceBodyPair` remonte la lignée de parents d'une paire
  jusqu'à son porteur d'origine (`evo.BodyChanges [créature]`).
- **Sauvegarde v13** : graphe, provenance, changements de structure, écart des corps, représentant. Une v12 n'a besoin
  d'aucune conversion, car un génome sans graphe est relu tel quel.

Vérifié : un monde à huit paires, dont une dormante, est sauvegardé puis relu à l'identique (même empreinte). 20 paires
sont remontées jusqu'à leur porteur sans ligne brisée. Les bancs sont identiques au témoin 7B (aucun tirage changé), et
les sauvegardes v2 à v13 sont relues, avec la permutation.

### 7C — Animation procédurale générale

Prolonge l'item « Animations procédurales vraies » du chantier transversal, qui reste ouvert tant que
cette tranche n'est pas terminée.

- [x] Planificateur d'allures dérivé du graphe (nombre et symétrie des membres), IK par membre,
  ondulation de l'axe, équilibre du bipède, membres vestigiaux qui traînent passivement.
- [x] Rôles de membre : appui, prise, nage, fouille, vol. Transitions entre allures, virages, pentes,
  changements de vitesse. *(appui, moignons qui rament, transitions, virages, pentes et changements de vitesse en 7C ;
  passages entre couches en 7C-2 ; ailes repliées, ouvertes et battantes, palmures qui rament, mains sur l'écorce et à la
  bouche le 21/12/2026, mesurés au podium : 343/343 et trois lignes de gestes)*
- [x] Vérifier par **métriques automatiques** (glissement des pieds, pénétration du sol, butées
  d'articulation, saccades), en plus des images fixes. Capturer de courtes séquences sur un
  « podium » de douze corps de référence (serpent, bourgeons, saurien, quadrupède, bipède,
  hexapode, long cou, grimpeur, planeur, nageur…). *(264/264 dans les seuils, dont 48 passages entre
  couches ; séquences `podium.txt` et `podium_moves.txt`, dont la montée complète du grimpeur)*
- [x] Coût d'affichage mesuré par `evo.Visuals` : pas d'acteur par créature, LOD des membres. Pièces
  et animations Blender toujours remplaçables par Data Asset.

**Validation** — Le podium passe les métriques ; le coût d'affichage reste dans le budget mesuré avant
la phase.

#### 7C — Pose pilotée par les appuis (21/12/2026)

Conception : [Docs/PHASE_7_CORPS.md](Docs/PHASE_7_CORPS.md), section 7C.

- **Les mêmes membres partout** : les pattes porteuses du graphe sont dessinées à leur place et à leur longueur (jusqu'à
  huit paires), dans le squelette, les pièces, le portrait et les sondes. Une paire seule ne se dresse qu'au bassin.
- **Pieds ancrés** près de la caméra : le pas repart d'où était le pied, retombe en avant sur l'arc d'un virage, et un
  pied hors de portée fait un pas au lieu de glisser. La phase des pas suit le déplacement affiché.
- **Ventre** : celui des corps qui rampent repose sur le sol.
- **Podium** (`evo.TestGaits`) : 216/216 combinaisons dans les seuils (douze corps, quatre à six trajets, 30 à
  144 images/s). Glissement p95 nul en ligne droite, arrêt et virage ; il était de 0,2 à 1,3 longueur de membre avant les
  ancres.
- **Contrôles** : `evo.TestCamera` PASSED, bancs identiques au témoin 7B, articulations témoins (`Tools/Fixtures/Witness/7C`)
  changées pour les seuls corps sans pattes.
- **Coût** : les ancres sont sans écart mesurable sur une même scène (285 animaux, 2,1 à 2,4 ms de mise à jour).

Séquences par corps : `Tools/Scripts/podium.txt` (`evo.Podium <corps>` donne un corps du podium à un adulte en terrain
dégagé et le suit, trois images par corps).

**7C-2 — Passages entre couches** (21/12/2026). Conception : [Docs/PHASE_7_CORPS.md](Docs/PHASE_7_CORPS.md), section 7C-2.

- **Avant**, tout changement de couche sur place (terrier, envol, plongée compris) dressait le corps comme contre un tronc,
  et la montée allait en ligne droite du sol à la cime.
- **Maintenant** (`EvoLayerMoves`, fonction pure appelée par le rendu, la caméra et le podium) : le grimpeur marche au pied
  de l'arbre dessiné, se dresse contre l'écorce, monte les pieds serrés autour du tronc, bascule dans la couronne, descend
  tête la première ; il bondit de cime en cime. Terrier nez en avant, envol et plongée en virage, entrée dans l'eau en
  marchant sur le fond. Formes réglables par jeu de visuels (`FEvoSkeletonLook::LayerMoves`).
- **Pieds ancrés** : c'est la semelle qui reste au point du monde où elle s'est posée (la cheville tourne autour) ;
  la nage s'installe progressivement au lieu de basculer d'un coup.
- **Podium** : 264/264 (dix trajets de plus, glissement nul sur l'écorce). `podium_moves.txt` filme chaque passage
  (`evo.PodiumMove` pilote l'animal suivi).
- **Contrôles** : bancs identiques au témoin 7B (30 graines), articulations identiques au témoin 7C, `evo.TestCamera` PASSED.
- **Coût à effectif égal** : même scène v12 (graine 8919, minute 30, 795 animaux) chargée par la version d'avant la 7B et
  par celle-ci (`cost_scene.txt`, `cost_compare.txt`). Mêmes animaux dessinés, mêmes perles. Médianes de mise à jour :
  1,14 contre 1,39 ms en scène figée à mi-hauteur, 1,18 contre 1,14 près du sol, 1,70 contre 1,61 et 1,29 contre 1,51 en
  partie. Squelettes, assemblage et tampons coûtent pareil ; l'écart restant (0,05 à 0,19 ms) est dans la boucle sur tous
  les animaux et vient d'un individu plus gros depuis la 7B. Deux surcoûts de la 7C corrigés en chemin : les ancres dans
  l'état de chaque animal et le contrôle de couche sur chaque marcheur.
- **Pas fait** : les gestes de ces passages ne s'importent pas encore de Blender (`FEvoGaitCurves`).

### 7D — Mains et manipulation

- [x] Organe terminal du membre (patte, griffe, main), nombre de doigts borné, opposition,
  dextérité. Un budget de membre force le compromis entre main, aile, nageoire et course. *(extrémités en 7D-1 ;
  membrane portante et palmure dans le même budget le 21/12/2026 : portance et poussée en niveaux des modules, règles de
  vol, de nage et de planage)*
- [x] Mécanisme « manipulation » : accès aux fruits en cime et aux tubercules, grimpe, saisie,
  transport de nourriture ou de petits, lutte. Coût neuronal et énergétique, course plus lente. *(accès, grimpe, coûts et
  course plus lente en 7D-1 ; saisie, transport, repas à la main, portage d'un petit et lutte en 7D-2, le 21/12/2026)*
- [x] Animation : portée IK, poses de prise, grimpe main sur main, manger à la main. *(grimpe et main à la bouche en 7D-1 ;
  portée vers le stock, fermeture des doigts, charge tenue, petit porté et lutte en 7D-2, mesurés au podium)*
- [x] Événements « première forme dressée » et « premières mains préhensiles » dans la chronique
  (liste de premières historiques de la 6D), avec la chaîne d'ancêtres. *(7D-2 : plus « premières pattes retrouvées » ;
  apparition, première utilisation et première transmission datées séparément)*

**Validation** — Voies quadrupède → bipède et membre antérieur → main avec témoins (forêt dense sans
fruits en hauteur, plaine rase). Aucun outil ni culture : hors périmètre. *(en cours : marche FreeHands conforme sur les
graines 1000, même sens non tranché sur les 3000 ; griffe de prise et pouce de la voie de la main à revoir, voir 7D-1)*

#### 7D-1 — Un même membre pour plusieurs usages, et la prise (21/12/2026)

Conception : [Docs/PHASE_7_CORPS.md](Docs/PHASE_7_CORPS.md), section 7D-1.

- **Extrémité héritable** de chaque paire : doigts (0 à 5), griffe, opposition, dextérité. Toutes à 0 pour un ancien corps
  (patte aux doigts soudés). Une main a au moins trois doigts et un pouce.
- **Budget du membre** : course, prise et fouille se partagent sa force (demandes divisées par `max(1, somme)`). L'appui est
  servi d'abord : une patte avant porteuse avec une dextérité de 0,4 ne prend que 0,008 et coûte 8,5 % de vitesse. Un bras
  libre prend de plus en plus d'une marche à l'autre : 0,018 (griffe de prise), 0,060 (doigts), 0,131 (pouce). La
  dextérité se paie en coordination, doigts, griffe et pouce en matière.
- **Accès à la nourriture** (`EvaluateFoodAccess`, une seule règle pour le repas, le choix de destination, la valeur d'un
  aliment et la performance) : avec le pouce, les fruits sont cueillis 44 % plus vite, jusqu'à un seuil abaissé de 70 %.
  Une griffe ou une main arrache les tubercules depuis le sol, là où un terrier pourrait s'ouvrir.
- **Mutation** des extrémités dans un flux dérivé de celui de la reproduction. Nœud de recherche « Mains », forme
  « Préhenseur » active, sauvegarde v14 (témoin `EvoV13.sav`).
- **Parité** : mutations des extrémités coupées, les 30 parties sont identiques au témoin 7B, et les corps et articulations
  au témoin 7C. Actives, les tirages des autres mutations ne changent pas. Nouvelle référence de banc :
  `Tools/Fixtures/Witness/7D`, avec une population de 44,9 / 42,0 / 410,6 à 10, 12 et 30 minutes (7B : 54,5 / 71,6 / 512,2).
- **Ce n'est pas une charge** : sur les graines réservées 3000, la population à 30 minutes est de 489 sans mutations
  d'extrémité et de 553 avec (`bench_hands.txt`, mesuré avant que la portée soit pleine à 0,15 de prise). Dans les parties
  ordinaires, les extrémités restent minimes : dextérité moyenne 0,05 ; 6 % de la force des pattes porteuses ne sert pas à
  courir, soit une foulée réduite de 4 % ; aucune main à 30 minutes.
- **Contrôles** : `evo.TestHands` 40/40, `evo.TestBodyGraph` (1 030 anciens corps bit à bit), podium 280/280 (13 corps, dont
  le bipède à mains), validateur 35/35, recherche 3/3, sauvegardes v2 à v13.

| Voie membre avant → main | Forêt à fruits hauts, 20 × 5 | Graines 3000, 10 × 3 | Témoin sans fruits ni tubercules, 20 × 5 |
|---|---|---|---|
| Griffe de prise | +0,011 [−0,014 ; +0,039] | +0,018 | +0,047 [+0,009 ; +0,083] |
| Doigts | **+0,040 [+0,014 ; +0,070]** | +0,021 | −0,027 [−0,059 ; +0,006] |
| Pouce | +0,005 [−0,043 ; +0,047] | +0,017 | +0,013 |
| Griffes fouisseuses (7A) | **+0,24 [+0,06 ; +0,47]** (sol à tubercules) | +0,41 | +0,02 (plaine sans tubercules) |

Le sens est le bon dans la cible, mais les effets sont de 1 à 4 %. Seuls les doigts sont tranchés. Le banc ne sépare pas des
effets de cette taille (7A). La voie quadrupède → bipède attend la 7D-2.

**Marches tranchées** (21/12/2026, après l'équilibre par le centre de masse et les ailes) :

| Marche | Cible, graines 1000 | Témoin, graines 1000 | Cible, graines 3000 | Verdict |
|---|---|---|---|---|
| Griffe de prise (50 × 5) | **+0,021 [+0,005 ; +0,037]** | −0,019 [−0,047 ; +0,011], non favorable | −0,010 [−0,042 ; +0,017] (50 × 5) | non confirmée |
| Pouce (100 × 5) | **+0,013 [+0,002 ; +0,024]** | +0,019 [−0,014 ; +0,063] | +0,001 [−0,028 ; +0,034] (20 × 3) | pas propre aux fruits |

La griffe de prise aide sur un lot de graines et pas sur l'autre. Le pouce aide autant sans fruits en hauteur, ce qui
désigne la prise sur les troncs (le témoin est une forêt) plutôt que la cueillette. Aucune des deux marches ne passe : leur
bénéfice est à revoir, pas leur mutation. Pistes : une portée utile dès la griffe (`ReachGrasp` 0,15 est 8 fois la prise
d'une griffe), un témoin en plaine rase pour le pouce.

#### 7D-2 — Actions des membres libres et premières historiques (21/12/2026)

Conception : [Docs/PHASE_7_CORPS.md](Docs/PHASE_7_CORPS.md), section 7D-2.

- **Saisir, porter, manger** : une action à la fois (approche, prise, transport, repas à la main), sauvée en v16 (témoin
  `EvoV15.sav`). Le stock est débité à la prise, l'énergie créditée à l'ingestion, le repas et les graines comptés une fois.
  Seuls les membres qui ne marchent pas portent : une main posée au sol (sur les phalanges) tient assise mais ne transporte
  rien. À la fuite ou à la mort la nourriture tombe, au stock jusqu'à sa place, le reste est perdu.
- **Porter un petit** : un parent aux membres libres prend un de ses petits encore jeune et assez léger ; le petit suit sa
  case et sa couche (jusque dans les arbres), ne décide plus de déplacement et échappe aux chasseurs. Il est posé à son âge,
  à la mort du porteur, à une inondation, ou avant une couche où il ne peut pas vivre. Tout déplacement passe par un seul
  chemin (`RelocateCreature`).
- **Lutter** : chasseur et proie confrontent leurs prises libres pondérées par la masse (± 30 % au plus sur la capture), et
  paient l'effort, gagné ou perdu.
- **Gestes** : la main se tend vers le stock (sol ou bout des branches), les doigts se ferment, la charge est tenue devant la
  poitrine et portée à la bouche, le petit est dessiné dans les bras, les bras poussent dans une lutte.
- **Premières historiques** : « premières pattes retrouvées », « première forme dressée », « premières mains préhensiles »,
  chacune datée à son apparition, sa première utilisation et sa première transmission, avec son témoin, sa lignée de mères et
  son génome dans le registre de vie ; la chronique les écrit même quand l'événement a quitté l'historique.
- **Contrôles** : `evo.TestActions` 50/50 (bilan des stocks exact à 0,00004 près sur 27 888, sauvegarde en pleine prise relue
  et rejouée à l'identique, petit porté, lutte, premières, chronique, rechargement), podium 346/346 (dont la portée à
  0,00 bras de sa cible contre 0,47 et 1,56 au repos), validateur 35/35, `evo.TestHands` 56/56.
- **Parité** : avec les premières hors d'atteinte, les 30 parties du banc sont identiques bit à bit au témoin 7D1b. Les
  actions ne se déclenchent donc jamais dans une partie ordinaire. Les premières, elles, y apparaissent ; leurs événements
  changent la somme de contrôle, d'où la nouvelle référence `Tools/Fixtures/Witness/7D2`.

| Marche FreeHands (bras libres contre phalanges au sol) | Herbe haute, un chasseur | Plaine rase, sans chasseur | Verdict |
|---|---|---|---|
| Graines 1000, 50 × 5 | **+1,42 [+0,17 ; +4,54]** | **−0,21 [−0,35 ; −0,05]** | conforme |
| Graines 3000, 20 × 5 | +0,32 [−0,48 ; +3,83] | −0,13 [−0,45 ; +0,31] | même sens, non tranché |

Le compromis est là : les bras libres coûtent sans chasseur (matière, coordination, rien à porter) et aident face à lui. La
cible reste un milieu qui décline (W ≈ 0,14 contre 0,34), d'où des intervalles larges ; avec trois chasseurs, elle
s'effondrait, et la forêt dense donnait un léger avantage aux bras (+0,09 [−0,01 ; +0,25]) : ce n'est pas le bon témoin pour
cette voie.

### 7E — Facteurs et champs du monde

- [x] Un champ par case pour chaque facteur, à sa propre fréquence (pas fixe, déterministe), avec sa
  couche de carte. Coût mesuré en ms par pas.
- [ ] Les facteurs ci-dessous, chacun avec un effet visible et un témoin *(en cours : champs calculés, sauvés et
  cartographiés (7E-1) ; saisons, vent, météo et sol branchés en 7E-2, chacun avec son expérience contrôlée
  (`evo.TestFieldEffects`) ; flèches du vent sur la carte (7E-3) ; le bruit, les odeurs et le brouillard au-delà de la chasse
  n'agissent que par les sens (7F))*.
- [ ] Régulation thermique continue, de l'ectotherme à l'endotherme *(en cours : gène hérité et réponse unique faits en 7E-2,
  bilan d'énergie vérifié dans les deux sens ; signature visible sur le corps en 7E-3 ; en survie (banc des voies), la
  sobriété paie là où la nourriture manque, mais réguler davantage n'est favorable nulle part, même au froid avec un chasseur :
  le compromis est à reprendre)*.
- [x] Les facteurs deviennent des leviers : déblocage dans l'arbre planétaire, réglage dans l'éditeur (7E-3 : ciel et
  saisons, vents, météo, sols, grondement, leurre, source de chaleur ; `evo.TestEdition levers`).

| Facteur | Effet arcade | Concerne |
|---|---|---|
| Vent (direction, force) | Porte odeurs et sons, aide ou gêne le planage et le vol, refroidit, attise le feu | Odorat, vol |
| Saisons et durée du jour | Nourriture, reproduction, migrations, rythme d'activité | Tout |
| Météo (brouillard, pluie, orage) | Réduit vue et odeur, masque les bruits | Vue, ouïe, odorat |
| Bruit | Ambiant (vagues, pluie) qui masque ; produit (pas, cris) qui trahit | Ouïe, discrétion |
| Odeurs | Panaches et pistes : proies, cadavres (déjà là), partenaires, territoire | Odorat, pistage |
| Substrat (sable, roche, boue, neige) | Coût de marche, terrier, empreintes, camouflage | Pieds, creusement, pigments |
| Régulation thermique | Ectotherme : lent au froid, économe. Endotherme : actif la nuit, coûteux | Métabolisme, isolation |

**Validation** — Chaque facteur change visiblement un comportement ou une survie, mesuré avec
témoin ; la simulation reste dans son budget par pas.

#### 7E-1 — Champs, cadence, sauvegarde (21/12/2026)

Conception : [Docs/PHASE_7_MONDE.md](Docs/PHASE_7_MONDE.md), section 7E-1.

- **Sept champs** à part des facteurs (ni tolérance ni cause de mort) : lumière (chaque pas, par couche : arbres, eau,
  terrier, zones sombres), vent (fonction pure de la graine et du pas : trois ceintures qui suivent les saisons, tourbillons
  sans divergence, freinés sur les hauteurs), météo (fronts datés par la graine seule : brouillard, pluie, orage), bruit
  (pas des marcheurs et cris des actes, par couche ; bruit ambiant des vagues, de la pluie et du tonnerre), odeurs (proies,
  charognes, partenaires, territoire : transport conservatif sous le vent, demi-vie, lessivage, plafond, plancher),
  substrat (neige, roche, sable, dunes, boue, terre : règles en données sur les grandeurs de case, pente et rivage
  compris), chaleur (température ressentie, chaleur des corps). Calendrier : année de 30 minutes.
- **Cadence** : chacun à son nombre de pas, dans `StepSimulation` (avant le climat, après les arbres, avant les décisions) ;
  un cri du pas est entendu au pas suivant. Les champs du relief se redessinent à chaque geste, même en pause.
- **Sauvegarde v17** (témoin `EvoV16.sav`) : par Id, ce qui a une mémoire (odeurs et leurs sources, météo, substrat,
  température ressentie, cris en attente) ; le vent et la lumière sont recalculés sans avancer le temps. Une sauvegarde plus
  ancienne repart sans trace.
- **Cartes** : onglet « Monde » (13 cartes, après toutes les autres : les numéros des scripts ne bougent pas).
- **Parité** : aucun lecteur biologique dans ce lot ; les 30 parties du banc et leurs rejeux sont identiques au témoin 7D2.
- **Coût** : 0,066 ms par pas à 170 individus (premier jet 0,42) ; vent tous les 10 pas et odeurs tous les 4 après mesure
  (hypothèses de l'instruction : 3 et 2). Les odeurs dépassent la cible de 0,05 de la charte.
- **Contrôles** : `evo.TestFields` 18/18 (conservation 2e-6 sur 500 mises à jour, centre immobile sans vent, +5,95 cases
  sous le vent et −5,94 vent inversé pour 6 attendues, pôles et pentagones, demi-vie, pluie, plafond, plancher ; deux rejeux
  après chargement juste avant et juste après une échéance, sous la pluie, identiques en champs et en biologie ; ancienne
  sauvegarde sans trace ; geste en pause), sauvegardes v2 à v17, `evo.TestActions` 51/51, `evo.TestHands` 56/56, validateur
  35/35.

#### 7E-2 — Effets des champs, régulation thermique, lecture des cartes (21/12/2026)

Conception : [Docs/PHASE_7_MONDE.md](Docs/PHASE_7_MONDE.md), section 7E-2.

- **Saisons** : le soleil prend sa déclinaison saisonnière (`SeasonTilt` 20°, le ciel la suit) ; pousse de l'herbe et des
  fruits selon la saison de la case, moyenne annuelle exactement inchangée ; l'hiver demande plus de réserve pour se
  reproduire. `SeasonTilt 0` donne le témoin sans saisons.
- **Vent** : il accélère ou freine le plané et le vol, change la hauteur d'atterrissage, et pousse le feu sous le vent
  (même zone pour le geste et son aperçu).
- **Météo** : brouillard et pluie voilent la vue à la chasse ; le brouillard épais raccourcit la vue d'un anneau.
- **Sol** : neige, roche, sable, dunes et boue changent la vitesse et l'effort de la marche, la fouille et la durée des
  pistes ; la traction des membres libres rend une part de la vitesse.
- **Régulation thermique héritée** (gène `Thermoregulation`, trait `Regulation`) : une seule réponse par corps et par case
  (activité au froid, entretien, stress du facteur Température, chaleur dégagée), centrée sur les fondateurs ; la course à la
  chasse lit l'activité. Bilan d'énergie vérifié dans les deux sens.
- **Cartes** : lecture au survol des cartes « Monde » (valeurs, effets, âge du relevé, réponse thermique de l'animal suivi).
- **Expériences contrôlées** : `evo.TestFieldEffects` 38/38 (`field_effects.txt`) : plané d'une case en 0,69 s vent dans le
  dos, 0,87 s calme, 1,18 s contre ; atterrissage 0,136 plus haut seulement vent dans le dos ; feu de 7 cases +16 sous un
  vent d'est, centre +0,77 / −0,78 case, aperçu = zone brûlée ; pousse ×0,65 à ×1,35 sur l'année, moyenne ×1,0000 ;
  même marche sur chaque sol (neige ×0,90, boue ×0,87, pistes 6 à 50 s) ; ectotherme / fondateurs / endotherme au froid :
  activité 0,70 / 0,85 / 1, entretien −0,45 / 0 / +0,45 par seconde ; vue ×0,5 dans le brouillard.
- **Nouvelle référence** `Tools/Fixtures/Witness/7E2` : 39,3 / 41,8 / 257,6 individus à 10, 12 et 30 minutes (7D2 :
  62,1 / 80,8 / 431,0), 30 rejeux identiques, corps fixes et articulations identiques à la 7D2. L'écart vient surtout des
  tirages (un gène de plus) : sur 60 graines de 30 minutes, 7E-1 411 en moyenne et 8 extinctions, 7E-2 sans effet 12, 7E-2
  complète 402 et 9 ; à 12 minutes sur 30 graines, 7E-2 complète 56,0 contre 53,5 sans effet.
- **Coût** : pas complet 0,42 ms à 496 individus (graine 8919, minute 30), champs 0,089 ms dont odeurs 0,043 ; créatures
  0,32 µs par animal et par pas (0,29 en 7D2).
- **Contrôles** : `evo.TestFields` 18/18, `evo.TestTradeoffs` 50/50 (le gène : activité au froid et stress contre
  entretien), `evo.TestActions` 51/51, `evo.TestHands` 56/56, sauvegardes v2 à v17 (dispositions inversées : même somme),
  validateur 35/35, traductions complètes.
- Reste pour la 7E-3 : flèches du vent, signature visible de la régulation sur le corps, leviers.

#### 7E-3 — Flèches du vent, signature de la régulation, leviers du monde (22/12/2026)

Conception : [Docs/PHASE_7_MONDE.md](Docs/PHASE_7_MONDE.md), section 7E-3.

- **Flèches du vent** sur la carte du vent (`UEvoFieldArrowsComponent`, `M_FieldArrows`) : une par case, bordée de sombre,
  longueur et couleur selon la vitesse ; on lit de l'orbite les ceintures, leurs retours et les tourbillons.
- **Signature de la régulation** (`FEvoRegulationLook` dans chaque jeu d'apparence) : pelage pâle et plus épais au-dessus
  des fondateurs, peau nue et sombre au-dessous ; gonflé au froid, extrémités rougies au chaud chez qui régule. Les fondateurs
  au repos sont inchangés ; coût d'affichage dans le bruit (`frames_regulation.txt`).
- **Leviers** (le milieu, jamais une lignée) : ciel et saisons (outil global : inclinaison 0 à 40°, jour 1 à 12 min, année
  10 à 60 min, sans saut du soleil), vents, météo et sols (pinceaux durables par case), grondement, leurre et source de
  chaleur (émissions temporaires par les zones d'expérience). Sept nœuds planétaires sans capacité, chacun ouvert par une
  découverte possible sans lui ou par deux objectifs ; pas de source de chaleur dans le long hiver.
- **Sauvegarde v18** (témoin `EvoV17.sav`) et **modèles de planète** : les leviers durables voyagent, la météo du moment non ;
  l'empreinte d'un modèle neutre est inchangée.
- **Contrôles** : `evo.TestEdition levers` (outils et familles, ciel sans saut, vallée abritée lue par la carte et ses 2 542
  flèches, bruine puis ciel clair, sable peint puis rendu, émissions, chronique, sauvegarde au milieu, modèle, long hiver,
  deux modes), `evo.TestFieldEffects` 41/41 (signature comprise), `evo.TestFields` 18/18, `evo.TestTradeoffs` 50/50,
  `evo.TestActions` 51/51, `evo.TestHands` 56/56, `evo.TestBodyGraph`, sauvegardes v2 à v18, validateur 35/35, traductions
  1608/1608. `evo.TestResearch locks` et `evo.TestEdition palette` échouaient pour une raison sans lien avec les leviers (un jalon
  atteint en 420 s donnait un choix, une paire perdue par le graphe déplaçait `Legs`, un fongivore apparu pendant l'essai) :
  essais corrigés pour vérifier ce qu'ils annoncent.
- **Parité** : leviers neutres, 30 parties et 30 rejeux identiques à `Tools/Fixtures/Witness/7E2` (la référence reste
  7E2), corps et articulations identiques ; pas complet 0,421 ms à 496 individus.
- **Voie thermique en survie** (charte des voies v6, `paths_warmth.txt`, corps nus) :

| Marche (s) | Froid, un chasseur (1000 / 3000) | Doux, un chasseur (1000 / 3000) | Verdict |
|---|---|---|---|
| Régulation faible 0,10 → 0,35 | −0,15 / −0,03 | **−0,33** / −0,26 | le froid annule le coût, sans avantage |
| Intermédiaire 0,35 → 0,60 | −0,07 / +0,04 | +0,24 / −0,22 | non tranché |
| Forte 0,60 → 0,90 | **−0,30** / **−0,41** | **−0,53** / −0,07 | défavorable même au froid |
| Retour 0,60 → 0,30 (doux et pauvre / froid) | **+0,27** / **+0,43** | +0,15 / +1,21 | conforme |

  Seul le sens « sobriété » est vérifié. Le compromis (entretien contre vivacité et stress du froid) est à reprendre avant de
  clore la 7E ; toute retouche demandera une nouvelle référence et 60 graines.

### 7F — Sensorium et perception individuelle

- [ ] Organes sensoriels sur les emplacements de la tête (7B), chacun avec sa signature visible.
- [ ] Sens inégaux selon le tableau ci-dessous. La vue progresse par étapes (tache, fossette,
  lentille) et garde la vision nocturne déjà en place.
- [ ] **Budget neural** partagé entre les sens, avec un coût énergétique : plus de vue, moins d'ouïe.
  Un organe inutile se perd par le seul jeu du coût.
- [ ] **Percepts** : chaque individu ne connaît que ce que ses organes échantillonnent (sens, distance,
  certitude). Le comportement lit ces percepts. Les portées par sens remplacent l'anneau de
  perception unique.
- [ ] **Détectabilité** : couleur contre fond, bruit (masse × vitesse), odeur, chaleur.
- [ ] Conséquences visibles : embuscade ou poursuite, vie nocturne, alerte par le son, pistage.

| Sens | Signature visible | Gain | Compromis |
|---|---|---|---|
| Vue | Taille, nombre, placement des yeux | Acuité, nuit, couleur ; champ large (proie) ou recouvrement binoculaire (chasseur) | Tissu coûteux, gêné par brouillard et obscurité |
| Ouïe | Oreilles | Alerte lointaine, direction, nuit | Chaleur, bruit ambiant |
| Odorat | Museau, narines | Pistes, panaches sous le vent | Dépend du vent |
| Toucher, vibration | Moustaches, ligne latérale | Proximité, sol, eau | Portée courte |
| Chaleur | Fossettes thermiques | Proies endothermes dans le noir | Inutile contre un ectotherme |

**Validation** — Comparer un animal sans vue mais bien équipé en ouïe à un voyant dans le noir et en
plein jour ; un chasseur à recouvrement binoculaire à une proie à champ large. Mesurer les distances
de détection par condition. Coût par pas dans le budget.

### 7G — Lisibilité : la vie d'un individu et la lecture des formes

Chaque tranche livre sa part de lisibilité ; la 7G rassemble le reste.

- [ ] **Voir comme lui** : cône de vue, rayon de bruit, panache d'odeur, flèches vers ce qu'il a
  repéré, filtre visuel (rendu seulement, jamais dans la simulation).
- [ ] Famille complète (extension de la fiche de la 6E) et gènes colorés par origine.
- [ ] Ressenti : besoins et intention en cours, avec les trois raisons de la dernière décision.
- [ ] Ce qui lui va ou non : barres par facteur dans la case et dans les autres biomes, avec des
  causes nommées (« grandes oreilles : audition de nuit, chaleur »).
- [ ] Journal individuel : naissance, repas, fuites, accouplements, migrations, blessures.
- [ ] Taxonomie : étiquettes automatiques, arbre morphologique, premières historiques.
- [ ] Trois niveaux de détail (résumé, détail, expert) sans retirer d'information de la 5D. La règle
  « tout visible par défaut » de la 6A est assouplie pour tenir cette densité.

**Validation** — Un nouveau joueur sait en deux minutes pourquoi tel prédateur a trouvé ou raté sa
proie.

### 7H — Musée commun aux parties (reporté de la 6E)

À faire une fois le format du génome stable (après la 7B).

- [ ] Rassembler fossiles, espèces disparues, innovations et événements dans un musée commun aux
  parties (§12.4). Conserver le monde d'origine et éviter les doublons lors des rechargements.
  Stocker génome, phénotype et graine pour redessiner les formes.

**Validation** — Depuis une deuxième partie, retrouver une espèce éteinte de la première, son dernier
spécimen, sa lignée et les événements de sa planète.

### Ordre, dépendances et risques

La chaîne de forme (7A, 7B, 7C, 7D) et la chaîne de monde et de sens (7E, 7F) sont presque
indépendantes : la 7F n'a besoin de la 7B que pour les emplacements d'organes de la tête. Ordre
conseillé : 7A, 7B, 7C, 7D, 7E, 7F, 7G, 7H. Inverser les deux chaînes reste possible.

- **Attracteur dominant** : un bipède à mains ne doit pas devenir strictement meilleur partout. Coûts
  réels et rendements décroissants, comme pour la coévolution.
- **Vallées jamais franchies** : si un banc montre une voie impossible, on corrige les bénéfices des
  étapes, jamais les mutations.
- **Coût de simulation** : mesurer les champs dès la 7E ; un champ passe à sa propre fréquence si la
  mesure l'exige.
- **Hors périmètre** : outils, culture, symétrie radiale, formes à plusieurs axes (voir Réserve).

**Phase terminée quand**, sur plusieurs graines et dans les milieux de référence, on observe au moins
un cas de pattes retrouvées, un de posture dressée et un de mains, sans qu'aucun soit garanti. Chaque
première est consignée avec sa chaîne d'ancêtres, et chaque marche mesurée est positive en milieu
cible et nulle ou négative au témoin. Le podium de douze corps passe les métriques d'animation.
Le joueur peut lire ce que chaque individu perçoit, ressent et hérite.

## Direction artistique (chantier transversal, 12/2026)

Rapprocher le rendu d'une planète colorée, propre et détaillée : relief doux, côtes courbes, plages,
roche et neige, eau turquoise, forêts denses, ciel sarcelle. Pipeline : maillages de flore générés
dans Unreal à partir des recettes de `Content/Art/DA_FloraRecipes` (générateurs à graine, variantes,
bouton Generate Meshes ; archive Blender optionnelle `Tools/Art/Blender/flora.blend`), placés par
`DA_Flora` ; processus documenté dans `Docs/Art/FLORE.md`. Planches 2D des créatures dans
`Docs/Art/Creatures` (`Tools/Art/Concepts/creature_sheets.py`).

- [x] Relief lissé partagé (`FEvoTerrainSurface`) : noyau de Wendland résolu pour passer par l'altitude
  de chaque case, bruit de collines et de crêtes nul au rivage, cellules subdivisées et normales
  lisses. Flore, créatures, particules, pinceau et caméra posent sur la même surface. Les cartes
  gardent des cases nettes et leurs contours.
- [x] Matériaux : plages au ras de l'eau, roche sur les pentes et les sommets, neige des cases froides
  (alpha des sommets) sur les pentes douces, nuances d'herbe ; eau turquoise selon la profondeur,
  écume, ondulations et reflets ; ciel sarcelle à halo autour de la planète ; atmosphère et nuages doux.
- [x] Flore modélisée : sapin, épicéa, feuillu rond, arbre large, palmier, buisson, rocher facetté,
  nuage. Deux essences nouvelles, arbres plus petits et plus nombreux répartis sur toute la case,
  menue flore masquée de loin, LOD automatiques des modèles pleins.
- [x] Palette (biomes, feuillages, fonds marins), exposition, occlusion ambiante et post-traitement.
- [x] Planches de référence des créatures : fondateur herbivore, gènes visibles, modules, prédateur,
  poses d'animation, formes émergentes.
- [x] Flore procédurale dans Unreal : 24 espèces, 59 modèles (variantes par graine : sapins, feuillus à
  un ou deux lobes, chênes et acacias, bouleaux, palmiers, arbres morts, buissons, fougères,
  broussailles, cactus, touffes, fleurs, champignons, roseaux, bois mort, rochers, cailloux), recettes
  éditables en Data Asset, forme par plante (largeur, taille selon la croissance), 20 arbres par case.
- [x] Sol et herbe de près : tapis de prairie, touffes sèches, trèfle, fleurs, litière, fougères et
  cailloux semés autour de la caméra sur le terrain affiché ; détail et relief fin du sol par matière.
- [x] Eau jade : fond vu par transparence et réfraction, absorption par canal le long du trajet de la
  lumière, diffusion vert sarcelle en profondeur.
- [ ] Créatures modélisées et animées d'après les planches : voir le chantier « Formes du vivant »
  ci-dessous (session dédiée).
- [x] Rivage : vagues qui déferlent sur les hauts-fonds (crêtes parallèles à la côte, éclaircies en montant, écume
  brisée), remontée de chaque vague sur la plage avec sa dentelle d'écume et le sable mouillé, embruns translucides
  posés sur la ligne d'eau (tapis de sol, source « Shore »). La houle vue de loin s'efface près de la caméra.
- [x] Plantes à nourriture refaites dans le générateur : fruits (ronds, grappes, gousses), feuillages bas, épis (blé
  barbu, panaches, épillets), plantes à tubercules (rosette, feuilles en cœur, feuilles raides), tapis d'algues,
  pousses, varech, coraux (corne de cerf, cerveau, table) ; 25 modèles, recettes ajoutées à l'asset existant.

### Refonte de l'univers 3D (choix du propriétaire le 23/12/2026)

Demande : garder le côté jouet, les couleurs vives et l'eau en dégradé ; une nature plus détaillée, texturée et luxuriante ; de belles lumières ; des
animaux texturés et détaillés, toujours générés. Choix, maquettes Blender, technique, budget et ordre : [Docs/Art/UNIVERS.md](Docs/Art/UNIVERS.md).

- [x] Choix du propriétaire : feuilles et poils de près, volumes peints au loin ; pigments naturels ; motif de lignée sans effet sur la survie ; arbres environ une
  fois et demie plus grands ; nuit lumineuse ; arbres et mi-hauteur d'abord.
- [x] Décisions du propriétaire (26/12/2026), à la place de « Unreal fabrique tout » : **Blender produit les modèles 3D**, sans aucun export ni import à la main ; **des arbres entiers**, plusieurs par essence,
  qu'Unreal sème ; **des pièces d'animaux sans limite de nombre**, qu'Unreal assemble selon les gènes en une seule peau ; **mesurer avec des formes provisoires avant de modeler**. Plan et lots refaits en conséquence.
- [x] Précisions du propriétaire (23/12/2026) : un animal est **une seule peau continue avec tous ses composants dedans** (tête, pattes, mains, griffes, nageoires, ailes,
  cornes…), sans couture visible ni forme posée sur une autre, jamais un modèle unique ; les arbres gardent **de vraies feuilles**, avec nos propres niveaux de détail plutôt que
  la réduction automatique d'Unreal, et Nanite essayé à côté ; **la direction et la force du vent des feuilles viennent des variables de l'environnement** (`GetWind`). Plan, lots et consignes pour reprendre : [UNIVERS.md](Docs/Art/UNIVERS.md), sections 4, 8 et 9.
- [x] Décision du propriétaire (26/12/2026) sur l'allure des animaux : **réalistes, avec des têtes mignonnes**, une seule direction pour tous ; pas de dessin animé, ce n'est pas un jeu pour enfants. **L'étrange vient de
  l'évolution**, jamais d'un modèle fait exprès. Planche de référence validée et règles : [UNIVERS.md](Docs/Art/UNIVERS.md), section 4.
- [x] Décisions du propriétaire (26/12/2026) : **la refonte ne retire aucune variante**, de zéro à huit paires de membres, pattes, bras, ailes ou nageoires, avec ou sans griffes, doigts et pouce ; **le C++ garde le cœur et la
  logique**, les outils fournis par Unreal font le reste, pour rester facile à maintenir. Liste des variantes à contrôler : [UNIVERS.md](Docs/Art/UNIVERS.md), section 4.
- [ ] Lot P1, premier passage sur le PC : compiler la branche où sont fusionnées l'interface terminée et les animations, puis vérifier ces animations en jeu (ressorts, départs, virages, arrêts, coût). *(en cours : fusion
  contrôlée hors d'Unreal, portraits identiques au bit près, poses identiques hors des passages ; commandes et résultats attendus : [UNIVERS.md](Docs/Art/UNIVERS.md), section 9)*
- [ ] Lot B1 : le passage de Blender à Unreal en une seule commande.
- [ ] Lots V, les arbres : mesurer avec des formes provisoires (V1), modeler des arbres entiers dans Blender (V2), les semer dans le jeu (V3), avec de vraies feuilles, un vent léger et une prairie visible à mi-hauteur.
  *(en cours : l'essai qui servira à mesurer est écrit et vérifié hors d'Unreal ; à adapter au lot V1 avant de le lancer sur le PC)*
- [ ] Lots A, les animaux : mesurer avec des pièces provisoires (A1), gabarit et première tête (A2), pièces dans Blender (A3), assemblage selon les gènes (A4), couleurs (A5), foule (A6). *(en cours : 29 pièces provisoires à
  raccords communs essayées dans Blender, 180 animaux au hasard sans une ouverture, de zéro à huit paires de membres ; rien n'est encore dans le jeu, coût non mesuré)*
- [ ] Lots M : sol et mi-hauteur ; lumière, ciel et eau ; biomes, saisons, météo et nuit.

## Refonte de l'interface (chantier transversal, 12/2026)

Une interface adulte et sobre, posée sur deux bords : le centre de l'écran reste au monde. Marche à suivre, maquettes, bugs et règles :
[Docs/INTERFACE.md](Docs/INTERFACE.md). Choix du propriétaire (22/12/2026) : charte **Verre** (vitre sombre et fine, police Jost, ivoire
et bleu glacier, braise pour le danger seulement) et HUD **Horizon** (une ligne en bas, quelques repères en haut). Un animal se montre
toujours en 3D.

Premier lot, sur la branche `interface/lot-1`, une étape par commit :

- [x] Étape 0 : planches, fiches et inventaire lus ; références « avant » prises. *(captures dans `Saved/UI/avant-lot-1` ; 2 000 animaux,
  1600 × 900 : 3,96 à 4,05 ms par image avec l'interface actuelle (`frames_ui.txt`), 4,06 / 4,09 / 3,83 ms en orbite, à mi-hauteur et au
  sol (`frames_quick.txt`))*
- [x] Étape 1 : bugs qui n'attendent pas le nouveau style. *(Échap met le moteur en pause : plus rien ne bouge ni ne répond, reprise à la même
  vitesse ; quitter, recommencer et « Avant la transformation » gardent d'abord le monde, sinon on ne part pas ; annonces titrées d'après
  l'événement et devant toute fenêtre ; arbre de recherche défilable ; planète morte, inspecteur et objectif justes. `interface.txt` et
  `interface_leave.txt` : 43 contrôles ; banc identique à `7E2`)*
- [x] Étape 2 : socle du style. *(`DA_UIStyle` lu par le générateur et les widgets C++ ; Jost 400, 500 et 600 avec sa licence OFL ; vitre,
  boutons, onglet, curseur, jauge et touche comparés à la planche sur `WBP_Components` ; 87 pictogrammes en `.svg` dans `Tools/Art/Icons`,
  un par outil ; flou de trois vitres : 0,1 ms de carte graphique, gardé. Le portrait rond vient avec l'étape 3)*
- [x] Étape 3 : portraits 3D des espèces et petite planète, coût mesuré, montrés au propriétaire avant la suite. *(dix portraits, la ligne du bas et la
  petite planète coûtent 0,09 à 0,16 ms par image avec 2 000 animaux ; accord du propriétaire donné le 22/12/2026)*
- [x] Étape 4 : le HUD au repos. *(deux bords : objectif, saison et vitesses, recherche et menu en haut ; espèces, énergie, six familles, lentilles et petite
  planète en bas ; une seule chose ouverte à la fois au-dessus de la ligne ; journal, recensement, inspecteur et disposition retirés, leurs données dans
  le livre ; mode Observer sur P. `interface_hud.txt` et `interface_species.txt` : 50 contrôles ; coût du HUD 0,11 à 0,14 ms par image ; banc identique à
  `7E2`)*
- [x] Étape 5 : barre d'outils en six familles, réglages et leviers sur un plateau de taille fixe. *(44 outils à deux chiffres, 88 réglages dans la même largeur ;
  carte des conséquences près de la zone visée, avec les animaux que le geste dépasse ; la lentille utile suit l'outil et rend celle du joueur ; axe de la
  planète saisi à la souris et année qui vient ; zone d'essai posée d'abord, question ensuite ; la Météorite annonce son vrai cratère. Anciens panneaux, favoris
  et onglets retirés. `interface_tools.txt` 55 contrôles (16:9, 4:3, 720 en anglais, grand texte), `interface_locked.txt` 8 ; 0,2 à 0,5 ms par image de plus
  que sans interface ; banc identique à `7E2`)*
- [x] Étape 6 : trouver les animaux, carte de l'animal reliée à lui. *(un clic sur un portrait allume l'espèce : un repère par troupeau, une carte au bord pour ceux
  qu'on ne voit pas ; second clic ou Tab : la caméra va au suivant ; recherches Affamés, Jeunes, Chasseurs, Au hasard ; un clic sur un animal ouvre sa carte,
  reliée par un fil, avec un anneau à ses pieds, tenue au bord s'il sort du cadre, fermée avec la cause s'il meurt. `interface_find.txt` 39 contrôles et
  `interface_animal.txt` 26 (16:9, 4:3, 720 en anglais, grand texte) ; repères 0,03 ms par image, carte 0,09 ms avec 2 000 animaux ; simulation non touchée)*
- [x] Étape 7 : lentilles et nouvelles. *(37 cartes en quatre familles, légende aux vraies couleurs avec la tolérance de chaque espèce, chaque lieu lu en une phrase ; annonces en trois
  tailles, fil à droite et signes plantés dans le monde ; `interface_lenses` 29 et `interface_news` 36 contrôles ; 2 000 animaux : 4,16 ms par image au repos, 4,14 sous une carte, 4,14 avec
  trois vignettes et une grande annonce, 3,88 sans interface)*
- [x] Étape 8 : la pause en Verre. *(Échap : colonne à gauche, monde gris et flou, interface cachée ; une question avant tout ce qui change de monde, qui ne promet que ce qui est vrai ;
  « Avant la transformation » échange les deux mondes au lieu d'en perdre un ; Espace : « Le temps est arrêté » et un liseré glacier. `interface_leave` 21 contrôles et `interface_hud` 47, en
  16:9, 4:3, 720 en anglais et grand texte ; sauvegardes des versions précédentes relues)*
- [x] Étape 9 : anciens widgets retirés, documents à jour, captures à côté des planches. *(journal permanent, inspecteur, barre d'outils et panneau des cartes retirés ; README, inventaire et
  CLAUDE.md réécrits ; 14 captures dans `Docs/UI/Lot1` ; deux langues, trois hauteurs, deux tailles de texte ; 3,73 à 3,85 ms par image contre 3,95 à 4,05 avant le lot ; banc identique à `7E2`.
  Reste au propriétaire : une partie à la main, et les choix par défaut de la section 11 de la note)*

Premier lot fusionné dans `main` le 22/12/2026. Lots suivants, d'une traite sur la branche `interface/suite` (planches, décisions, pièges et étapes : section 12 de la note) :

- [x] Lot 2 : fiches de l'animal et de l'espèce, arbre de la vie, comparaison. *(l'animal en grand, avec une peau continue ; un nom pour chacun ; sa vie, son corps, sa famille, son milieu ; la courbe
  datée d'une espèce ; l'arbre couché dans le temps, sans croisement ; deux lieux photographiés face à face ; tout l'ancien inspecteur derrière « Montrer les chiffres ». 7 captures dans `Docs/UI/Lot2` ;
  deux langues, trois hauteurs, deux tailles de texte ; 3,71 à 3,84 ms par image avec 2 000 animaux ; banc identique à `7E2`)*
- [x] Lot 3 : livre (recherche, chronique, collection, partie). *(l'arbre de recherche entier sur un écran, avec une raison mesurée pour chaque piste ; trois idées photographiées à chaque palier ; la chronique en collines,
  avec les suites d'un geste et leur certitude ; une vitrine par espèce, les héros et les premières fois ; votre planète, avec son nom, vue de loin derrière la page. 6 captures dans `Docs/UI/Lot3` ; banc identique à `I34`)*
- [x] Lot 4 : plusieurs planètes gardées, menu principal, options, nouvelle planète et défis. *(plusieurs planètes et leurs moments, gardés sans jamais toucher à ce qui est bon et sans à-coup ; « Mes planètes », et un chargement qui montre le monde tel qu'on l'a quitté ;
  le menu, avec la planète quittée qui vit derrière lui ; les options, avec leurs touches et leurs palettes ; une nouvelle planète, la vraie, que l'on façonne sous ses yeux ; deux mondes de plus et les affiches des défis. 9 captures dans `Docs/UI/Lot4` ; banc identique à `I34`)*
- [x] Lot 5 : grands moments (naissance d'une espèce, planète silencieuse, fin d'un défi). *(une espèce naît dans le monde, puis on la rencontre et on la nomme ; la planète qui se tait raconte sa chute et laisse toujours une porte ;
  un défi finit sur un chiffre, une phrase et le moment où tout a tourné. 5 captures dans `Docs/UI/Lot5` ; banc identique à `I34`)*
- [x] Lot 6 : mode Observer et photos. *(P ne laisse que le monde, un cadre et une lumière ; chaque photo devient une carte postale, rejoint « Mes photos » et la fiche de l'animal. L'ancien style est retiré.
  Planches dans `Docs/UI/Lot6` ; banc identique à `I34`, 3,8 ms par image avec l'interface à 2 000 animaux. Lots 2 à 6 sur `interface/suite`, à fusionner quand le propriétaire aura joué)*

## Formes du vivant et animation procédurale (chantier transversal, demandé le 20/12/2026)

Laisser libre cours à l'évolution : les animaux ne se limitent plus aux bipèdes et quadrupèdes, et
l'expression de chaque gène se matérialise sur le corps. Aujourd'hui le module `Legs` va de 1 à 3
paires, la queue est un module à niveaux, les pièces sont des maillages instanciés animés par
`EEvoPartAnimation` (balancement des pattes, queue, respiration, broutage, membranes). Les
mutations restent indépendantes de leur utilité : chaque nouvelle forme doit avoir un bénéfice et
un coût mesurés (`evo.TestTradeoffs`, `evo.TestAdvantage` avec témoins).

- [x] Plans du corps et leurs compromis : `FEvoBodyPlan` calculé avec le phénotype (géométrie en épaisseurs
  de tronc, forme, masse, allures au sol / sous terre / dans l'eau, prise, coût du mouvement, stature,
  pâture, équilibre du bipède, charge de l'armure, ondulation), réglages dans `DA_Genome` > *Body plan*.
  Branché sur la masse, la vitesse par milieu, la perception, la grimpe, la cachette dans l'herbe et
  l'affût (chasse), la pâture et les feuilles hautes (portée des aliments), la nage et le sous-sol par
  ondulation (règles d'adaptation), le froid et le chaud (règle d'Allen, données). Conception :
  [Docs/PLANS_DU_CORPS.md](Docs/PLANS_DU_CORPS.md), planche `Docs/Art/Creatures/07_plans_du_corps.png`.
- [x] Corps sans pattes (reptation, comme un serpent) : le module `Legs` va de 0 à 4 paires. Sans pattes :
  pas de coût de pattes, caché dans l'herbe, terriers et eau ×1,2 à 1,4, nage et sous-sol sans nageoires
  ni griffes si le corps ondule assez, grimpe par enroulement ; mais reptation à 0,35–0,7 fois la vitesse
  au sol, coût par pas plus élevé, feuilles hautes hors de portée. Bipède, hexapode et octopode ont aussi
  leurs compromis (équilibre par la queue, charge de l'armure, place des pattes sur le tronc).
- [x] Cou, queue et tronc de longueur continue (gènes `NeckLength`, `TailLength`, `BodyLength`, en plus des
  modules ; `Proportions` reste la longueur des pattes) : cou long pour voir loin, atteindre les feuilles
  hautes et laisser brouter de longues pattes, au prix de la masse, de la chaleur et d'être vu ; queue
  longue pour l'équilibre du bipède, la prise et la nage ; tronc long pour loger des pattes et onduler.
- [x] Squelette assemblé depuis le phénotype : colonne en segments (cou, tronc, queue), paires de
  pattes réparties le long du tronc, modules accrochés à leurs os (cornes, membranes, carapace,
  antennes, nageoires, griffes). Corps continu plutôt que pièces séparées de près. *(`EvoCreatureSkeleton` :
  perles fines qui se chevauchent le long d'une courbe de Catmull-Rom, ombrées comme un tube continu (`M_CreatureSkin`),
  tronc à poitrail, taille, ventre et croupe, tête, cuisses et jambes qui s'affinent, pieds ; quatre pièces faites dans
  Blender (segment, membre, tête, pied) ; les pièces dont le parent est `Body`, `Head` ou `Tail` suivent l'os ;
  réglages `FEvoSkeletonLook` dans chaque apparence, `bEnabled` décoché = ancien aspect)*
- [ ] Animations procédurales vraies : cycle de pas avec pieds posés sur le relief (IK), allure selon
  le nombre de pattes et la taille, reptation par ondulation, cou et queue qui suivent le mouvement,
  grimpe le long des troncs et de branche en branche, plané, nage. *(en cours : fait — pas réglés sur la
  distance parcourue (pieds sans glissement), trot, tripode et vague de pattes, IK à deux os vers le relief
  près de la caméra, tronc qui suit la pente, ondulation latérale des corps longs, bipède redressé selon
  son équilibre (penché et chaloupé s'il manque de queue), cou qui descend brouter autant que sa longueur
  le permet, queue qui balance, pattes écartées en plané, pagaie à la nage, corps dressé contre le tronc
  en montant, tête stabilisée sur les pentes et hochée à chaque pas, orteils qui piquent en avançant, genoux fléchis,
  courbes du pas importables depuis Blender ; depuis le 23/12/2026, passages adoucis par des ressorts (partir, s'arrêter, manger,
  s'alarmer, tourner), tête qui tourne avant le corps et queue après lui, pied reposé à l'arrêt, mouvement des pièces donné à
  l'anti-crénelage, gestes en chiffres et en courbes dans l'apparence, écrits et mesurés hors d'Unreal ; reste : compiler et voir ces
  passages en jeu, mesurer leur coût (`gaits.txt`, `motion_views.txt`, `frames_motion.txt`), une allure qui change avec la vitesse, la
  montée le long du tronc, pas encore vue à l'image)*
- [x] Pipeline Blender : modèles et animations exportés avec un squelette et des noms d'os
  conventionnels, qui remplacent par Data Asset (`UEvoCreatureVisualSet`) une pièce ou un mouvement
  procédural ; documenté pour le propriétaire comme `Docs/Art/FLORE.md`. *(`Tools/Art/Blender/creatures.blend` : 13
  pièces (segment, membre, sabot, patte, deux têtes, corne, griffe, oreille, antenne, carapace, nageoire, plaque) et
  le rig de marche `GaitRig` aux os `trunk`, `neck`, `head`, `tail`, `leg_upper`, `leg_lower`, `foot` ;
  `creature_export.py` écrit OBJ, courbes et manifeste dans `Tools/Art/Creatures` ; `DA_CreatureArt` > Import From
  Blender (ou catégorie `Creatures` du générateur) les place dans les apparences ; process :
  [Docs/Art/CREATURES.md](Docs/Art/CREATURES.md), planche `Docs/Art/Creatures/08_pieces_blender.png`)*
- [x] Coût d'affichage mesuré par `evo.Visuals` : milliers d'animaux animés au loin sans acteur par
  créature (données par instance ou animation par sommets), animation complète près de la caméra.
  *(une instance par perle, perles espacées et pattes d'un seul segment au loin, IK et relief dans
  `DetailDistance`, animaux derrière l'horizon non dessinés ; graine 48514 à 30 min, 1 094 animaux :
  487 dessinés et 8 115 perles en 2,2 à 2,8 ms par image vue de mi-hauteur, pièces de Blender comprises)*
- [x] Vérification : `evo.TestCamera` PASSED, captures d'un serpent, d'un long cou et d'un grimpeur
  dans un script dédié. Ajouter des gènes change le tirage aléatoire : nouveau banc de référence.
  *(`skeleton.txt` : chaque forme au sol, le plus long cou, un animal des cimes, coûts et galerie ;
  `render_check.txt` : `evo.TestCamera` PASSED ; banc de référence ci-dessous)*

#### Valeurs de référence (20/12/2026, plans du corps)

| Banc | Survie | Population | Espèces vivantes | Spéciations | Extinctions | Générations | Diversité | ms / pas | Prédateurs vivants |
|---|---|---|---|---|---|---|---|---|---|
| 10 min, sans prédateurs | 10/10 | 66,5 [14..151] | 1,0 | 0,0 | 0 | 23,6 | 0,128 | 0,140 | – |
| 12 min, prédateurs dès 3 min | 10/10 | 75,1 [22..182] | 1,3 | 0,2 | 0,6 | 28,1 | 0,131 | 0,141 | 1/10 |
| 30 min, prédateurs dès 5 min | 10/10 | 767,5 [124..1265] | 2,3 | 1,5 | 1,2 | 72,7 | 0,162 | 0,175 | 1/10 |

Rejeu identique sur 10/10 graines. Formes à 30 min (ligne « Bench body plans », part des animaux et graines
où la forme vit) : sans pattes 2,3 % (5), bipèdes 22,4 % (9), quadrupèdes 66,2 % (10), hexapodes 8,8 % (9),
octopodes 0,3 % (5) ; gènes moyens : cou 0,30 [0,16..0,51], queue 0,47, tronc 0,35, pattes 0,52 ; masse
×1,14, stature ×1,10. Graine 48514 : 800 bipèdes, 93 sans pattes et 9 octopodes sur 1 094 animaux. Ces
fréquences ne prouvent pas une sélection (les gènes proches de 0 dérivent vers le haut, et une structure
mute de 1 % par naissance) : un témoin reste à faire avant de l'affirmer.

## Réserve (§17, hors périmètre)

Intelligence et culture, civilisation, réseaux de cavernes, écosystèmes nocturnes complexes,
constructions animales, hibernation, métamorphose.

Issus de la phase 7, hors périmètre : outils et culture (suite possible des mains et de la posture),
symétrie radiale et formes à plusieurs axes, eau et sel (soif, salinité), gravité de planète,
écholocation, magnétoréception.
