# Phase 7 — Instructions techniques pour l’évolution ouverte

**Base de lecture** — [ROADMAP.md, phase 7](../ROADMAP.md#phase-7--évolution-ouverte--formes-libres-sens-et-monde-riche), [arbitrages](../ROADMAP.md#arbitrages-en-cas-décart-avec-la-vision-ils-priment), code lu à la révision `7ec826f`, Unreal Engine 5.9. Les chemins C++ abrégés partent de [Source/evolution](../Source/evolution). Les générateurs se trouvent dans [Source/evolutionEditor/Private](../Source/evolutionEditor/Private).

**Statut** — Document de conception proposé, issu d’une lecture statique. Aucune tranche n’est validée par ce document. Les nouveaux types, identifiants, commandes, seuils et budgets ci-dessous sont des propositions à éprouver. Les mesures historiques sont identifiées comme telles. La roadmap reste la référence du besoin.

## Par où commencer

**Premier livrable recommandé** — Avant de modifier le génome, conserver un témoin v12, les sorties par graine et douze poses de référence. En 7A, éprouver le banc sur les formes existantes. En 7B, y comparer les étapes *sans membre → bourgeon → auxiliaire → appui porteur* sur un même fond génétique. Ce premier essai relie hérédité, dépense, gain local, pose, récit et rechargement avant de multiplier les pièces.

| Tranche | À livrer dans cet ordre | Condition pour passer à la suite |
|---|---|---|
| [7A](#7a) | Références, chartes, validation, galerie, classification, banc | 1 000 génomes sûrs, 30 parties inchangées |
| [7B](#7b) | Conversion, développement, mutation, viabilité, progression, mémoire | Anciens corps conservés, voie des pattes mesurée, sauvegardes relues |
| [7C](#7c) | Pose pilotée par les appuis, contacts, transitions, podium | Douze séquences mesurées à coût comparable |
| [7D](#7d) | Allocation des membres, préhension, actions, premières | Deux voies mesurées et histoire consultable |
| [7E](#7e) | Champs, thermorégulation, cartes, outils | Effets isolés et temps par pas mesurés |
| [7F](#7f) | Organes, perception, décisions, chasse, explication | Portées et survie vérifiées avec témoins |
| [7G](#7g) | Vue subjective, fiche, famille, journal, taxonomie | Un joueur explique un succès et un échec en deux minutes |
| [7H](#7h) | Archives, fusion, portraits, consultation | Une extinction de la première partie reste lisible dans la seconde |

[Arbitrages à confirmer](#arbitrages) · [Procédure et critères de clôture](#verification)

**Dépendances à anticiper**

- Préparer les emplacements de la tête, les origines de chaque pièce et les preuves de filiation dès 7B. Une fois les parents élagués, une première observée en 7D ne permet plus de les reconstituer.
- Livrer en 7B une représentation simple de toute pièce activée. Réserver la qualité du mouvement et les contacts à 7C. Activer les mains avec leurs poses en 7D.
- Mesurer la posture en 7D avec la stature, l’herbe et les coûts existants. Rejouer après 7E et 7F, qui changent l’intérêt de voir haut. Instrumenter les signaux dès 7E. Pour le brouillard, le son et les pistes, la preuve comportementale définitive dépend de 7F.
- Définir les informations à archiver en 7B, même si la lecture entre parties arrive en 7H. Avant chaque tranche, valider sa section, écrire les essais avec témoins, puis implémenter. Conserver un jeu jouable à chaque intégration.

## Contrats communs

| Ce qui fait foi | Point d’entrée existant | Règle d’extension |
|---|---|---|
| Hérédité | [FEvoGenome](../Source/evolution/Genetics/EvoGenome.h), [UEvoGenomeConfig](../Source/evolution/Genetics/EvoGenomeConfig.cpp) | Sauver les instructions de développement, y compris les variantes dormantes. Résoudre les noms en indices seulement à l’exécution. |
| Corps exprimé | `ComputeTraits → ComputeBodyPlan → ComputePhenotype` | Calculer une fois par naissance, restauration ou édition de test. Produire la géométrie et les six mécanismes. Le rendu et les diagnostics lisent le même résultat. |
| Situation et décision | [StepSimulation](../Source/evolution/Simulation/EvoSimulationSubsystem.cpp), [UpdateCreatures](../Source/evolution/Simulation/EvoSimulationCreatures.cpp) | Le corps donne des capacités. La case, la couche et le pas déterminent les possibilités actuelles. La perception fournit l’information utilisable pour choisir. |
| Observation | [EvoSimulationLife.cpp](../Source/evolution/Simulation/EvoSimulationLife.cpp), [EvoSimulationEvents.cpp](../Source/evolution/Simulation/EvoSimulationEvents.cpp) | Conserver les termes de calcul et les faits au moment où ils arrivent. Les libellés, portraits, visites du livre et archives ne changent aucun choix biologique. |
| Persistance | [FEvoSimulationSnapshot](../Source/evolution/Simulation/EvoSimulationTypes.h), [EvoSimulationStats.cpp](../Source/evolution/Simulation/EvoSimulationStats.cpp) | Sauver ce qui conditionne le prochain pas. Recalculer les caches purs. Versionner aussi les informations historiques qui ne peuvent plus être déduites. |

Garder les modules `evolution` et `evolutionEditor`. Ajouter de petits fichiers spécialisés dans les dossiers actuels. La simulation reste en C++, les réglages dans des Data Assets ou propriétés exposées, les classes de présentation configurables en BP/WBP. Interdire toute lecture de la caméra, des maillages, du temps réel et des statistiques de performance dans le modèle.

**Déterminisme** — Parcours canonique des emplacements, des cases et des voisins. Départager explicitement les égalités. Aucune décision fondée sur l’ordre d’itération d’un `TMap` ou d’un `TSet`. Le flux `Rng` du sous-système reste celui de la reproduction. Une mutation tire son sort indépendamment du bénéfice, même quand son verrou en empêche l’application. Garder les tirages de galerie et d’analyse à part. Tout changement du nombre ou de l’ordre des tirages biologiques impose une nouvelle référence documentée.

<a id="7a"></a>
## 7A — Construire les instruments sans modifier une partie

### A1. Geler les témoins

1. Sur la révision retenue pour le début des travaux, exécuter [bench_reference.txt](../Tools/Scripts/bench_reference.txt), [skeleton.txt](../Tools/Scripts/skeleton.txt) et [render_check.txt](../Tools/Scripts/render_check.txt). Conserver CSV, journaux, captures, version des assets, résolution, matériel, état des options et coût mémoire. Faire la sauvegarde v12 décrite en 7B avant de changer une propriété sérialisée.
2. Le dernier [journal de la phase 6](../ROADMAP.md#journal-davancement) rapporte **54,3 / 54,0 / 449,0** individus et 10 rejeux identiques sur 10. Les chiffres 66,5 / 75,1 / 767,5 du chantier précédent correspondent à un autre génome. Comparer les lignes de chaque graine sur la même révision, hors temps et horodatages. Les moyennes servent d’alerte.
3. Exporter aussi des cas fixes par archétype, `Legs` de 0 à 4, queue absente ou longue, limites des quatre longueurs, formes avec membrane, nageoires, griffes et antennes. Figer `Body`, physiologie, habilitations, coût de base et positions des articulations au repos. Inclure un génome par défaut et les fondateurs réels, qui diffèrent.

### A2. Deux chartes validées automatiquement

Créer deux classes de Data Asset modèles, avec une fiche par entrée ou un catalogue de structures typées. Les référencer par identifiant stable depuis `DA_Genome` et `DA_SimulationConfig`. En 7A, charger ces catalogues dans les outils seulement. Exposer les fiches à remplir dans Unreal et fournir deux exemples complets avec le générateur.

| Fiche proposée | Champs obligatoires | Exemple de raccord |
|---|---|---|
| `FEvoPartSpec` | Id, emplacement et symétrie, gènes/modules et courbes d’expression, minimum/maximum, contributions aux mécanismes, bénéfice, coût et unité, signature par apparence, rôle dans la pose, LOD proche/loin, voie et témoin | Bourgeon antérieur, croissance 0–1, masse et prise, gain de traction en sous-bois, entretien par volume, moignon visible et passif au repos, plaine rase témoin |
| `FEvoFieldSenseSpec` | Id, catégorie champ/sens, case ou case × couche, unité et plage, sources, fréquence entière en pas, propagation/décroissance, effet, carte et légende, organes lecteurs, coût énergétique si sens, scénario, mesure en ms/pas et sa provenance | Bruit produit, intensité relative par couche, pas et cris, atténuation par distance, masque ambiant distinct, oreille, carte et test à source fixe avec/sans pluie |

Pour chaque fiche, distinguer la cible de performance et le dernier résultat **mesuré** avec graine, charge, build, machine et date. Une fiche future reste en brouillon. Une entrée activable doit pointer vers un résultat vérifiable. Valider le circuit dès 7A avec des éléments existants, par exemple `Legs` et la température. Ne pas renseigner zéro à la place d’une mesure manquante.

**Validateur proposé** — Ajouter le commutateur `-ValidateEvolution` à [UEvoBuildContentCommandlet::Main](../Source/evolutionEditor/Private/EvoContentBuilder.cpp), avec retour avant `Builder.Run()` comme pour `-Inspect`. Le lancer par `.\Tools\BuildContent.ps1 "-ValidateEvolution"` une fois créé. Charger les assets réels, résoudre toutes les références et retourner un code non nul avec chemin, Id, champ, valeur et correction attendue. Tester une fiche valide puis des copies invalides en mémoire.

- Refuser les doublons, références absentes, ancrages cycliques, pièces sans effet, bénéfice sans contrepartie, sens sans organe dessiné sur les deux apparences, couche sans légende, période nulle, courbe non finie, LOD sans solution de secours et voie sans témoin. Pour les sources non sensorielles, exiger un consommateur explicite.
- Vérifier les tailles **avant** `NumGenes/NumModules/NumTraits` qui tronquent via `Min`. [EvoTypes.h](../Source/evolution/Core/EvoTypes.h) borne à 64 gènes, 48 traits, 16 modules, 8 facteurs de tolérance et 16 aliments. Vérifier les masques de verrous, d’origine, de niveaux vus et les tableaux statiques. Ajouter des tests à la limite et au-delà.
- [EvoGameplayDataBuilder.cpp](../Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp) initialise de nombreux tableaux seulement sous `if (bCreated)`. Prévoir une mise à niveau par version et Id, conservant les réglages existants, et contrôler le deuxième passage sans différence. Un changement du générateur seul ne met pas à jour les assets déjà créés. Éviter la régénération forcée d’une catégorie entière.

### A3. Budgets et galerie

**Point de départ proposé**, à ajuster aux mesures de la galerie. Un axe, 16 segments axiaux au total avec au moins un tronc, 8 paires d’appendices, 2 os longs par membre pour la première IK, 5 doigts par extrémité et 8 emplacements sensoriels bilatéraux sur la tête. Une paire utilise un seul emplacement héréditaire. Le coût et le rendu comptent les deux côtés. Réserver la place des variantes dormantes dans les mêmes limites. Distinguer ces plafonds des perles de rendu et des seuils d’expression. Les limites de données doivent rester dans les capacités compilées.

Mesurer `sizeof` et mémoire allouée par génome, phénotype, créature, sauvegarde et pose au maximum. `UpdateCreatures` réserve déjà `NumAtStart * 3 + 16` entrées. Éviter de multiplier les tableaux dynamiques dans les copies de génomes. Mesurer aussi le pic de `RestoreSnapshot` qui copie le snapshot. Régler l’entretien en énergie/seconde avec des coefficients par tissu actif, articulation et organe. Décompter la part déjà payée par la masse ou le module correspondant.

Ajouter une commande de développement `evo.GalleryExtremes <N> <seed>` et un script de composition inspiré de [creature_sheets.py](../Tools/Art/Concepts/creature_sheets.py). Le C++ génère les corps avec `FRandomStream` local, appelle les vraies formules, `EvoSkeleton::Build` et les contrôles de pose. Le script compose les captures et un index à partir du manifeste produit dans `Saved/`. Éviter de recopier la physiologie en Python. [body_plans.py](../Tools/Art/Blender/body_plans.py) reprend déjà les anciennes formules, à synchroniser ou à alimenter par l’export avant de réutiliser ses planches.

- Sur 1 000 tirages reproductibles, stratifier les minima/maxima, les mélanges improbables et les mutations successives. Tester plusieurs phases du cycle et les deux LOD. Dès 7B, inclure graphes saturés, bourgeons et atavismes. Rendre chaque échec rejouable par graine et index.
- Vérifier parents et ancrages, symétrie, longueurs, échelles et rotations finies, références de pièces, appuis désignés, bornes et nombre d’instances. Exporter coûts, viabilité, raison d’échec, étiquettes et vignette des cas extrêmes. Un refus biologique documenté est un résultat valide. Une pose invalide, une boucle ou un dépassement font échouer le test.
- Définir `FEvoFormRule` comme des prédicats combinables sur le plan exprimé, avec Id, texte, parent de classement et seuils. Un corps peut être à la fois dressé et préhenseur. « Ophidien » combine allongement, ondulation et absence d’appui principal. « Pattes retrouvées » requiert en plus une transition ancestrale. Vérifier qu’enlever toutes les étiquettes laisse identiques décisions et génomes. En 7A, afficher les étiquettes dans les outils seulement.

### A4. Banc commun aux six voies

Étendre [EvoEvolutionTests.cpp](../Source/evolution/Debug/EvoEvolutionTests.cpp). `evo.TestTradeoffs` sonde des effets statiques et `evo.TestAdvantage` décale un gène dans une espèce, puis additionne les survivants de toute sa lignée. Ce dernier donne un verdict à ±10 %. Une espèce sœur intacte peut masquer l’effet. Ajouter `evo.TestPath <voie> <étape> <graine> <répétitions>` et un scénario en données décrivant état initial, durée, pression, variante A, variante B, mesures secondaires et sens de l’effet.

1. Partir d’une population isolée sans autre branche de la lignée, à effectif, âge, ressources et fraction d’énergie initiale comparables. Pour une marche, A est l’état précédent, B ne change que le caractère étudié. Préparer quatre essais par répétition, A et B en milieu cible puis A et B dans le milieu témoin. Fixer la durée et les paramètres avant lecture des résultats.
2. Capturer un état initial par milieu. Restaurer avant chaque bras, utiliser le même `DevReseed(r)` dans A et B. Recalculer phénotype, `LifespanScale` appliqué une fois, capacités, énergie et occupation pour **les deux** bras. Ne laisser aucun individu dans une couche illégale. Même départ aléatoire, tirages susceptibles de diverger ensuite. Restaurer le monde, les réglages et la pause en sortie, même sur erreur. Isoler ces essais du journal de la partie et du musée.
3. Pour chaque répétition, mesurer `W = vivants de la lignée à T / effectif initial`, espèces filles incluses. Proposer comme coefficient sur la fenêtre `s = moyenne(W_B) / moyenne(W_A) − 1` par milieu. Publier aussi naissances viables, extinctions, porteurs et transmissions, énergie et effet direct. Si tous les A meurent, déclarer la comparaison indéterminée et revoir la fenêtre. Garder les extinctions individuelles, y compris les paires à deux zéros. Écarter comme preuve un essai saturé au plafond.
4. Commencer par 10 graines et 3 répétitions appariées, puis confirmer sur des graines réservées. Produire un intervalle à 95 % par rééchantillonnage des graines entières en conservant les paires. Cible attendue `s > 0`, témoin `s ≤ 0`. Exiger une borne basse positive en cible. Pour une neutralité au témoin, fixer avant le banc une marge d’équivalence, par exemple ±0,02, et exiger un intervalle inclus dans cette marge avec estimation non positive, ou une borne haute négative. Sinon marquer « à confirmer ». Une absence de précision ne valide rien.
5. Conserver un CSV par essai et un résumé par marche. Champs minimaux `voie, étape, milieu, graine, répétition, bras, version, N0, NT, porteurs, naissances, décès, coût, effet, pas, ms, empreinte`. Tester le banc sur A = B puis un écart de gène connu en 7A. Une marche défavorable impose de revoir le mécanisme et son compromis. Laisser les probabilités de mutation indépendantes de l’avantage.

| Voie et marches à isoler | Pression cible | Témoin et mesure directe |
|---|---|---|
| Perte de portance → reptation, puis réexpression → bourgeon → auxiliaire → appuis avant et arrière | Pour la perte, passage étroit et eau. Pour le retour, sous-bois, terrier et pente rocheuse selon la marche | Inverser les milieux pour la perte. Plaine rase pour le bourgeon. Mesurer progression par énergie, accès, charge portée et origine du membre |
| Quadrupède → transfert de charge vers le bassin → avant libre → redressement | Herbe haute, longues traversées, queue faisant contrepoids | Forêt dense et plaine rase. Distance de détection, coût par case et défaut d’équilibre |
| Membre avant → griffe de prise → doigts → opposition | Fruits en cime, tubercules, grimpe | Forêt sans fruits hauts puis plaine sans tubercules. Prises utiles, rendement net, perte en course/nage/vol |
| Tache → fossette → lentille, puis réduction | Lumière variable, cible directionnelle puis lointaine. Obscurité pour la réduction | Noir permanent pour les gains, jour pour la perte. Détection, direction, dépense et régression spontanée |
| Sans vue → ouïe, odorat ou chaleur, séparément puis combinés | Nuit, brouillard, abri sombre avec proie chaude | Jour clair, bruit masquant, vent contraire, proie froide. Portée, fausses alertes et survie face à un voyant |
| Régulation faible → intermédiaire → forte et retour | Nuits froides avec nourriture disponible, puis milieu chaud ou pauvre pour le retour | Croiser température et abondance. Temps actif, énergie au repos, repas, survie |

**Sortie 7A** — Les 30 empreintes et données biologiques des trois bancs restent identiques, le validateur échoue sur les contre-exemples, la galerie passe et le rapport distingue clairement avantage, désavantage et incertitude. Les formes futures peuvent rester des scénarios en attente tant que le code correspondant manque.

<a id="7b"></a>
## 7B — Faire du corps un graphe héritable

### B1. Séparer hérédité, développement et pose

Conserver [les unités et les facteurs relatifs](PLANS_DU_CORPS.md) de `FEvoBodyPlan`. Créer `Genetics/EvoBodyGraph.h` et `.cpp` pour les types et fonctions pures. Préférer une liste axiale ordonnée et des emplacements rattachés par clé à un graphe général de pointeurs. Une seule direction de parenté rend les cycles impossibles par construction.

| Objet proposé | Contenu et durée de vie |
|---|---|
| `FEvoBodyGenome` dans `FEvoGenome` | Version propre, segments axiaux ordonnés avec clé stable et région cou/tronc/queue, longueur relative, paires avec clé, ancrage et position longitudinale, identité, croissance, robustesse et variante dormante, emplacements sensoriels. Données réfléchies et sérialisées, valeurs par défaut « absent/inconnu ». |
| `FEvoDevelopedBody` dans le phénotype | Segments exprimés en épaisseurs de tronc, centres, masse, bassin, orientation, prises, appuis par paire et rôles possibles, ancrages de tête, coûts, diagnostic de viabilité. Immuable pendant la vie hors recalcul explicite. |
| `FEvoBodyPlan` enrichi | Synthèse légère pour `FEvoCreatureView` et les consommateurs actuels. Distinguer paires exprimées, principales et libres. Conserver `LegPairs` comme projection documentée des paires de marche principales. |
| État instantané | Couche, mouvement, effort, transport, action, perception et mémoire éventuelle sur `FEvoCreature`. Les verrous de pieds et interpolations restent dans le renderer. |

**Clés** — Préallouer conceptuellement des emplacements homologues, par exemple des codes de région et d’ordre de développement. Une duplication prend la première clé libre de la classe et garde une référence d’origine. Conserver séparément l’ordre spatial. Un retrait ne renumérote rien. Ne pas confondre deux appendices occupant le même index dans des listes compactées. Prévoir un champ d’origine par clé, distinct des bits par gène de `FEvoGeneOrigins`.

**Conversion avant toute mutation** — Après `Sanitize`, projeter `Legs` en 0 à 4 paires symétriques, une paire au bassin si seule, sinon aux abscisses du squelette actuel allant de +0,34 à −0,34 longueur de tronc. Reprendre `Proportions`, `BodyLength`, `NeckLength`, `TailLength`, niveau de `Tail` et les attaches existantes. Une queue absente ne crée ni volume ni contrepoids. Des nageoires ou une membrane sur un ancien corps sans pattes doivent conserver leur attache axiale. Créer les ancrages tête compatibles avec `Eye`, `Pupil`, `Ear` et `Sensors`. Aucune invention de parent ni de membre dormant pour un ancien serpent sans histoire connue.

Maintenir **une seule autorité** par trait. Une fois le graphe présent, le nombre de paires résulte du développement. Retirer le tirage indépendant `Legs ±1` et conserver `Legs` comme projection pour anciens lecteurs, sans la relire comme entrée. Pour les autres modules, conserver leur rôle de régulateur commun tant que la fonction n’est pas individualisée. Définir explicitement à la bascule qui porte le coût, le verrou et l’effet. Chercher aussi les écritures `SetModule` des tests. Les tests doivent passer par le même constructeur que les parties.

**Cas des paires 5 à 8** — `Sanitize` borne chaque module à son `MaxLevel`. Garder la projection historique `Legs` saturée à 4 pour les données anciennes. Lire le nombre complet dans le graphe pour `MeanLegPairs`, les profils d’espèce, les conditions de recherche, les commandes de suivi et les nouveaux historiques. Ne pas augmenter seulement le maximum du module, ce qui changerait aussi la normalisation de `Shape` lors de la spéciation. Vérifier qu’une sauvegarde à huit paires en rend huit après relecture.

### B2. Développer une paire et calculer les appuis

1. Dans `UEvoGenomeConfig::ComputeRawBodyPlan`, extraire le calcul existant comme oracle de test. Construire la géométrie à partir de `ComputeTraits` et des emplacements. Répartir les longueurs axiales par poids normalisés. Diviser un segment à longueur totale égale doit conserver volume et centre de masse. Garder la normalisation par `GetCore().ReferenceBody` dans `ComputeBodyPlan`, sans rappel récursif depuis le calcul de la référence. Invalider le cache au changement des données.
2. Additionner les volumes, estimer `m_i = volume_i × densité_i` et `centre = Σ(m_i × position_i) / Σm_i`. Prendre en compte tête, cou, queue, armure et membres. Convertir en charge avec la masse de `ComputePhenotype`. Calculer d’abord la masse, puis les appuis, puis la locomotion et la stature. Éviter la boucle où la vitesse après pénalité fournit la force servant à calculer cette pénalité. Employer la puissance avant pénalités. Si la masse dépend des réglages de l’archétype, fournir ce contexte au développement et à sa référence. Le portrait, l’inspecteur et la pose de décès doivent alors recevoir le plan développé ou le même contexte. Leur appel actuel à partir du seul génome ne suffit plus.
3. Pour chaque paire, estimer `force utile = puissance × section × efficacité du levier × contact`. Le contact s’annule si le membre n’atteint pas le support. Comparer la somme des forces et la répartition des moments autour du bassin à la charge. Une paire minuscule ne doit jamais lever le tronc parce qu’elle est seule. Faire décroître continûment l’aide de la reptation ventrale vers zéro à mesure que les appuis deviennent suffisants.
4. Projeter le centre de masse sur l’intervalle entre appuis porteurs, élargi de la longueur utile des pieds. Pour éviter une dépendance circulaire entre hauteur, contact et angle, tester un nombre borné de poses candidates, du redressement demandé jusqu’à la position basse. Pour chacune, calculer la hauteur soutenable des hanches, éliminer les membres trop courts, puis vérifier la force et les moments. Retenir la plus haute pose soutenable et interpoler les effets entre deux seuils. Prévoir un repli sur le ventre. Pour une seule paire, garder un intervalle d’appui fini. La queue compense le poids avant. Pénaliser l’écart, borner le redressement demandé par l’équilibre réalisable et reporter l’effort dans `Balance`, `MoveCost`, `Grip` et la hauteur réelle de tête. Une paire seule n’implique plus automatiquement le redressement.
5. Les seuils de rôle en données nomment des effets continus. Vestigial, le membre suit le corps et paie sa matière. Auxiliaire, il contribue à la prise, à la fouille ou à la nage sans soutenir le tronc. Principal, il participe à la foulée, au partage de charge et à la pose. Le premier bourgeon doit déjà fournir une petite traction mesurable dans au moins un milieu. Mesurer aussi l’économie associée à la régression des vestiges. Distinguer le contact utile de l’appui porteur.
6. Reprendre les sorties `GroundGait`, `BurrowGait`, `SwimGait`, `Undulation`, `LoadPenalty`, `GrazeEase` et `Stature`. En 7B, la pente vient des altitudes source/destination et le sous-bois de `Understory`. Ne pas attendre le substrat 7E pour mesurer la traction. Valider l’accès réel à la couche avec `MeetsRule`, `AbilitiesOf`, `CanOccupy` et les seuils de masse avant de conclure à l’absence de bénéfice.

**Compatibilité** — Faire passer les anciens cas par un développement canonique qui reproduit les formules existantes aux points de référence. Pour des changements continus, calculer une correction relative à ce développement de référence, nulle quand il n’y a aucun écart. Vérifier la continuité avec croissance `0, ε, 2ε`. Conserver les volumes, performances et coûts des 0–4 paires dans les tests de conversion. Ne pas entretenir deux moteurs de locomotion selon la date de naissance.

`ComputePhenotype` ajoute déjà `EnergyCostPerLevel`, dont 0,04 par paire de `Legs` dans le générateur. Remplacer cette ligne de coût pour les paires par une somme pondérée par leur développement, calibrée à 0,04 à taille de référence. Un bourgeon ne paie pas une patte adulte. Séparer coût structurel et dépense en mouvement. Revoir `MoveBurn`, dérivé de la vitesse au sol même dans l’eau, avec `GetCreatureMoveRate`. Vérifier le coût par seconde **et** par case. Un gain de vitesse peut autrement rapporter deux fois.

### B3. Hériter, muter et payer les échecs

- **Transmission** — Dans `Recombine`, choisir la région axiale et les paires homologues par clé dans un ordre stable, en conservant la provenance des deux parents. Si l’ancrage manque, rattacher à l’emplacement homologue admissible le plus proche dans la région, sinon garder la variante dormante. La parthénogenèse copie aussi l’état dormant. `Latent[64]` porte les allèles continus diploïdes, il ne décrit pas un appendice perdu.
- **Variation** — Dans `Mutate`, par classe et taux en données, proposer allongement, dédoublement, suppression, changement d’identité, extinction ou réveil. Toute création d’appendice commence à une croissance `ε`. La perte d’une paire conserve sa clé et sa variante éteinte. Le réveil redémarre près de zéro et mémorise le porteur d’origine. Une duplication de segment axial répartit la longueur et réaffecte les attaches avant validation. Interdire la suppression du dernier tronc. À plafond atteint, ignorer l’opération sans nouveau tirage. `MarkMutations` doit distinguer mutation, héritage silencieux et réexpression.
- **Viabilité** — Distinguer une donnée mal formée, une opération structurelle impossible et un développement biologiquement non viable. Les deux premiers cas relèvent du validateur ou du rejet d’opération. Pour le dernier, proposer un critère indépendant du biome, par exemple entretien minimal du corps développé supérieur aux réserves mobilisables sur une durée de démarrage réglée. Vérifier sur la galerie qu’il n’élimine ni la reptation, ni les stades intermédiaires, ni un corps aveugle par principe. Publier mesure et seuil du refus.

**Ordre dans `TryReproduce`** — La boucle réduit déjà la portée si le budget manque et retire des candidats. Ne compter les échecs que pour la portée effectivement financée.

```text
héritage → mutation → développement de chaque candidat → budget de la portée
si budget insuffisant, suivre la règle existante de réduction de portée
une fois la portée retenue, débiter et appliquer le délai au parent
pour chaque candidat financé
    si non viable, enregistrer un échec de développement et passer au suivant
    sinon, vérifier place et plafond, ajouter le vivant, renseigner ses deux parents
    inscrire famille, recherche, colonie, spécimen et observations de forme
```

Le calcul actuel de `MeanMass` lit `GetBodySize`. Introduire la masse développée dans le budget et mesurer séparément l’écart d’équilibre induit. Passer le phénotype calculé à `AddCreature` pour éviter un second développement. Capturer les Id, origines et données parentales avant tout ajout pouvant réallouer `Creatures`. Remplacer les incréments anticipés de `Offspring` et `IslandOffspring` par le nombre de vivants effectivement insérés. Distinguer refus de place, échec de développement et décès après naissance.

**Mortalité proposée** — Enregistrer l’échec dans la ventilation des causes de mortalité, avec nombre de conceptions et taux d’échec propres. Ne pas appeler `KillCreature` pour une conception avortée, ce qui déposerait un cadavre et modifierait l’occupation. Préserver `variation de population = naissances viables − morts nés vivants` hors introductions et transferts. `BuildSelectionReport` somme actuellement `T.Deaths` pour le calcul de croissance. Séparer ce compteur du nouveau total de développement et afficher la pression dans l’inspecteur, le bilan et `evo.Selection`. Vérifier les colonies et la cohérence des statistiques d’extinction.

**Autres entrées** — Tester `MakeDefaultGenome`, `MakeGenome`, `MakeFounderGenome`, `CreateSpecies`, `SpawnCreatures` (mutation à échelle 0,5), `ReleasePair` et `DevShiftGene`. Le lâcher des deux rives copie le même génome sans mutation et passe directement par `AddCreature`. Raccorder son inscription familiale sans lui inventer des parents. Centraliser la finalisation une fois les métadonnées assignées. Un fondateur ou un spécimen relu ne doit pas déclencher une première évolutive.

### B4. Recherche, spéciation et preuves

1. Étendre [FEvoResearchNode](../Source/evolution/Research/EvoResearchTree.h) par des opérations ouvertes par Id. Dans [RefreshResearch](../Source/evolution/Simulation/EvoSimulationResearch.cpp), calculer des verrous dédiés aux opérations du graphe, avec la même convention que `GeneLocks` et `ModuleLocks`. Les verrous conditionnent les futures variations et réactivations. Les capacités déjà héritées restent exprimées. Aucun recalcul des vivants à `AcquireNode`.
2. Prolonger `Trunk → Legs` par le retour des membres, puis posture et préhension. Raccorder les sens à `Senses`. Préserver les voies existantes `Climb`, `Glide`, `Dig` et `Swim`. Rendre lisibles prérequis, coûts et pressions dans [EvoBookResearch.cpp](../Source/evolution/UI/EvoBookResearch.cpp). `CountTraitCarriers` et `CarriesTrait` ne consultent que gènes et modules. Ajouter les capacités mesurées et leur transmission dans `TrackBirth` sans dépendre d’une étiquette visuelle.
3. Le générateur définit 20 paliers à un choix et 20 nœuds biologiques, plus 5 nœuds automatiques. Ajouter autant de choix atteignables que de nouveaux nœuds biologiques, en prolongeant les paliers. Tester les prérequis circulaires, la place sur le canevas, la capacité bornée à `MaxCreatures`, les deux ordres d’achat et les défis à choix limités. Les scripts démarrent en évolution libre par défaut. Exécuter explicitement `evo.FreeEvolution 0` avant `evo.NewGame` pour tester les verrous.
4. `GeneticDistance` ne compare que les gènes. `UpdateSpeciation` compare aussi des moyennes de modules pour `Shape`. Garder la distance de reproduction inchangée dans un premier temps. Mesurer séparément la divergence des appuis, proportions, posture et organes. Si la distance doit intégrer ces dimensions, appliquer la même projection normalisée aux individus et centroïdes, à `Compatible`, aux rapports et aux deux rives. Refaire les témoins d’isolement. Aucune séparation déclenchée par le nom d’une forme.
5. `RecordAncestorForm` et `DaughterFounder` synthétisent aujourd’hui un génome moyen. Des topologies arrondies peuvent produire un être qui n’a jamais vécu. Conserver les moyennes numériques pour les statistiques et choisir un individu réel proche du centre, avec égalité départagée par Id, pour les portraits et le graphe fondateur. Reprendre la sélection du `TypeSpecimen`. Figer le dernier représentant avant disparition. Préserver `LineageId` et distinguer l’espèce à la naissance de celle après la scission.
6. Ajouter dès maintenant un index de filiation compact par Id, persistant par blocs de naissances, avec parents, espèce, génération, heure et origine des pièces. Conserver, par clé de pièce, le parent transmetteur et les changements d’expression. Pour une première, remonter ce chemin jusqu’à la source connue et figer les étapes significatives avec leur corps. Le registre de vie seul est insuffisant, voir 7G.

### B5. Sauvegarder sans casser les anciennes parties

**Écart avec la roadmap** — `FEvoSimulationSnapshot::CurrentVersion` vaut **12**. La v5 correspond déjà aux événements structurés. Utiliser **v13 si elle est encore libre** pour le graphe et accepter toutes les versions 2 à 12. L’enveloppe [UEvoSaveGame](../Source/evolution/Save/EvoSaveGame.h) a son propre `CurrentFormatVersion = 1`. La laisser à 1 si son contrat ne change pas. Conserver `UnwrittenVersion = 2` et tous les défauts de champs sauvegardés, car les valeurs par défaut peuvent être omises à l’écriture.

| Moment | Opération | Piège à couvrir |
|---|---|---|
| Avant changement | Produire la fixture v12 via [save_fixture.txt](../Tools/Scripts/save_fixture.txt), la conserver dans `Tools/Fixtures/Saves/EvoV12.sav` et l’ajouter à [saves.txt](../Tools/Scripts/saves.txt) | Les témoins versionnés actuels vont de v2 à v11. Prévoir aussi un cas v12 avec arbre, spécimens et premières. |
| Lecture | Dans `RestoreSnapshot`, faire `GetLegacyGeneLayout` pour v2–3, sinon lire `GeneLayout/ModuleLayout`. Appliquer `FEvoGenomeRemap` par nom, défauts de la configuration pour les absents, puis `Sanitize`. | `LegPairs` historique est transféré au module si nécessaire, puis remis à 2. Lire le module après cette opération. |
| Conversion | Construire le graphe manquant dans une passe dédiée, sans RNG, même si `Remap.bIdentity`. Traiter vivants, `FounderGenome`, `TypeSpecimen.Genome`, `Specimens[].Genome`, `AncestorForms[].MeanGenome` et futures archives. | `RemapSnapshot` retourne aussitôt si les dispositions sont identiques. Une absence de graphe diffère d’un graphe valide à zéro paire. |
| Reprise | Remapper les origines, allèles, historiques et masques, puis reconstruire phénotype, capacités et occupation. Conserver énergie, déplacement, délais, choix, lignées et Id. Initialiser les formes présentes comme déjà vues lors d’un import. | `RestoreSnapshot` relit certains champs depuis `Snapshot` et d’autres depuis `Upgraded`. Toute branche migrée doit être consommée depuis la copie convertie. Ne pas faire naître de première au chargement. |
| Écriture | Adapter `CaptureSnapshot`, `FEvoCreatureSave`, la permutation de `evo.SaveRemapped` et `ComputeStateChecksum`. Inclure les nouveaux états causaux dans un ordre stable, champ par champ. | Exclure pointeurs, remplissage mémoire, horloge réelle, UI et musée. Versionner de nouveau chaque évolution ultérieure du format persistant et conserver la fixture précédente. |

**Attention aux causes de mort** — Les cinq causes fixes occupent 0 à 4. `EvoDeath::Environment(F, haut)` commence à 5. Ajouter simplement `Development` avant `Count` transformerait les anciens décès par froid en échecs de développement. Conserver la plage existante et réserver un code stable après les 16 cases de causes environnementales actuelles (21), définir un accès dédié et mettre à jour `NumCauses`. Traiter ce code avant le décodage des facteurs dans `GetDeathCauseName` et `GetDeathCausePressure`. Ne pas étendre cette plage sans migration explicite. Pour l’avenir sauvegarder le couple Id du facteur et côté, ou son ordre dans un `FactorLayout`. Tester la lecture des tableaux `DeathsByCause`, `RecentHighDeaths`, des colonies, de `Life.Causes`, des spécimens et des indices de facteurs des rapports et événements. Ne pas réordonner les facteurs historiques à l’aveugle.

**Sortie 7B** — Tester au minimum les 0–4 paires avant/après, les premier et dernier emplacements, les plafonds, la suppression d’un support, un parent unique et deux parents très différents, la dormance sur plusieurs générations avec sauvegarde au milieu, les naissances refusées et le retour effectif par héritage. Comparer les flottants à une tolérance fixée avant test, par exemple `10⁻⁵` en relatif avec plancher absolu, et les Id, nombres de paires, rôles et couches exactement. Vérifier la voie des pattes avec les témoins 7A. Consigner le nouveau banc.

<a id="7c"></a>
## 7C — Faire suivre l’animation aux appuis calculés

### C1. Remplacer les hypothèses fixes

Lire [EvoCreatureSkeleton.cpp](../Source/evolution/Creatures/EvoCreatureSkeleton.cpp), [EvoCreatureRendererComponent.cpp](../Source/evolution/Creatures/EvoCreatureRendererComponent.cpp) et [le contrat Blender](Art/CREATURES.md). Le squelette produit déjà une colonne de perles, une cinématique inverse (IK) à deux os, des courbes de marche et des poses de nage et de plané. Conserver cette chaîne instanciée.

| Point actuel | Travail à faire |
|---|---|
| `ComputeRawBodyPlan` borne à 8, `EvoSkeleton::Build` à 6, `AppendCreature` relit `Legs` et borne à 4 | Partager la même liste de paires exprimées, y compris les auxiliaires. Adapter le chemin sans squelette, [EvoPortrait.cpp](../Source/evolution/UI/EvoPortrait.cpp), la galerie et les décès. Tester 0, 1, 4, 5, 7 et 8 paires. |
| `EEvoBodyForm` et `Bench body plans` ramènent les corps à cinq groupes | Conserver cette série pour régression historique. Exporter aussi nombre de paires, distribution par rôle et étiquettes cumulables. Aucune allure décidée par l’étiquette. |
| `FEvoSkeletonPose` expose surtout tronc, tête et queue | Ajouter des repères indexés par clé et côté pour racine, articulation, extrémité et organe. Déplacer griffes, doigts et membranes vers ces repères. Éviter les doublons avec `ReplacedParts` et les attaches en cascade. |
| `WalkPhase` avance avec la vitesse, la distance nominale et `AnimScale` limité à 4 | Mesurer le déplacement réellement affiché dans le repère tangent. Garder une phase continue lors d’un virage ou changement de LOD. Séparer les cycles du squelette des radians de l’ancien chemin. |

### C2. Construire la pose

1. Étendre [FEvoSkeletonInput](../Source/evolution/Creatures/EvoCreatureSkeleton.h) par vue constante sur les membres développés, milieu de départ et d’arrivée, pose d’action et état de contact précédent. Former d’abord le repère radial de la planète, puis les axes locaux X avant, Y latéral et Z haut. Convertir les épaisseurs en unités d’affichage une fois, croissance incluse.
2. Préparer un plan d’allure par topologie et milieu. Ordonner les principaux de l’avant à l’arrière, déphaser gauche/droite d’un demi-cycle. Retrouver alternance, trot, tripode, puis vague au-delà. Pondérer la foulée par longueur utile des appuis et charge. Zéro principal donne une onde axiale et un ventre au sol même si des bourgeons sont visibles. Les auxiliaires agissent selon le milieu, les vestiges suivent passivement avec limites articulaires.
3. À la pose du pied, figer la cible sur la surface affichée en coordonnées de planète. Pendant l’appui, la ramener dans le repère courant du corps. Pendant le retour, interpoler vers une cible anticipée sur l’arc du virage avec une levée. Garder les contacts proches par `(WorldGeneration, CreatureId, clé, côté)`, jamais par position dans `Creatures`. Relâcher sur décollage, changement de support, téléportation, disparition, rechargement ou forte discontinuité de vitesse.
4. Résoudre le bassin puis les deux os. Borner la distance entre `|L1 − L2| + ε` et `L1 + L2 − ε`, stabiliser le plan de flexion et limiter les angles. Si la cible est hors de portée, raccourcir la foulée ou lever le pied et compter l’écart. Conserver la posture et la participation à la charge décidées en 7B. Le relief de [FEvoTerrainSurface](../Source/evolution/Planet/EvoTerrainSurface.h) corrige uniquement la pose.
5. Mixer les allures sur une durée réglée. Pour `TargetCell == Cell` avec changement de couche, suivre la hauteur du tronc et placer les contacts sur l’écorce, puis dans la couronne. Le test actuel de `bClimbing` accepte tout changement de couche sur place. Restreindre le geste sur tronc au trajet sol–canopée. Vérifier séparément l’entrée en terrier, le décollage et la plongée. Montrer aussi le passage de branche en branche. Distinguer plané et vol en couche `Air`, pagaie en eau et fouille sous terre. Garder cou, queue, regard et respiration continus. À ×100, relâcher les contacts impossibles entre deux images plutôt que d’étirer les membres.
6. Conserver `DetailDistance`, le rejet derrière l’horizon, le regroupement par maillage et `SyncInstances`. De loin, réduire les perles et segments, fusionner les doigts en silhouette, supprimer les sondes de relief. Ne créer aucun acteur par animal. Prolonger `FEvoSkeletonLook`, `FEvoGaitCurves`, `Part:<nom>`, `manifest.json` et [EvoCreatureArt.cpp](../Source/evolutionEditor/Private/EvoCreatureArt.cpp) pour les mouvements remplaçables. Un canal manquant retombe sur le procédural. Une courbe importée peut changer un geste sans attribuer d’appui.

### C3. Podium et instrumentation

Créer `evo.TestGaits` avec trajectoires imposées au renderer de test, temps échantillonné fixe, et `evo.Podium` pour les séquences. Relever les contacts avant envoi aux instances. Fixer la même trajectoire à 30, 60 et 120 images/s. Exporter le pire membre, l’image fautive et les percentiles par corps. Le banc de pose doit pouvoir tourner indépendamment de la fréquence du moniteur.

| Corps | Épreuve | Corps | Épreuve |
|---|---|---|---|
| 1. Serpent | Crête et rampe, onde et contact ventral | 7. Octopode | Virage serré, passage proche/loin |
| 2. Serpent à bourgeons | Aucune élévation artificielle | 8. Axe long à huit paires | Allure en vague, coût maximal |
| 3. Saurien bas | Appuis écartés sur pente latérale | 9. Long cou | Brouter, relever la tête, stabilité |
| 4. Quadrupède | Arrêt, trot, accélération et demi-tour | 10. Grimpeur | Sol, tronc, cime, branche, retour |
| 5. Bipède | Deux variantes de queue, équilibre | 11. Planeur | Lâcher, plané et réception, puis variante ailée |
| 6. Hexapode | Tripode en terrain irrégulier | 12. Nageur | Entrée dans l’eau, nage et sortie |

**Seuils de départ à valider sur la référence**, calculés par corps et séparément par transition. Aucun NaN, inversion gauche/droite ou rôle d’appui incohérent. Définir `L` comme longueur du membre ou épaisseur du tronc pour le ventre.

- Glissement pendant l’appui, déplacement tangentiel maximal depuis l’ancre divisé par `L`, p95 ≤ 0,03. Exclure les pieds en retour, documenter toute perte d’ancre.
- Pénétration de la semelle ou de la surface ventrale dans le support, profondeur positive divisée par `L`, p95 ≤ 0,02 et maximum ≤ 0,05. Séparer eau et vol des contacts solides.
- Butées, zéro angle hors limites après résolution. Publier aussi la part de cibles inatteignables et de corrections aux bornes, alerte au-delà de 1 % des observations.
- Saccades, troisième différence de position divisée par `L × Δt³`, après retrait du mouvement global, avec même pas de rééchantillonnage. Comparer le p95 à l’ancienne allure correspondante, seuil initial +10 %. Pour une allure nouvelle, fixer une référence après inspection des pires images et avant le réglage final.

**Sortie 7C** — Conserver une courte séquence par corps, dont la montée complète du grimpeur. Rejouer `evo.TestCamera` et les mesures `evo.Visuals` sur scène figée puis en partie. Le chantier antérieur rapporte 487 visibles, 8 115 perles et 2,2 à 2,8 ms à mi-hauteur, graine 48514. Les nouvelles populations peuvent différer. Comparer aussi à effectif, cadrage, LOD et nombre de membres égaux. Le budget à tenir est celui mesuré avant la phase. Une capture isolée ne valide ni le mouvement ni le coût.

<a id="7d"></a>
## 7D — Donner une fonction aux mains

### D1. Répartir un même membre entre plusieurs usages

Ajouter au locus terminal patte/griffe/main, nombre de doigts, opposition et dextérité continus là où le caractère le permet. Pour chaque membre, normaliser les demandes positives de course, prise, nage, fouille et surface portante par `max(1, somme des demandes)`. Multiplier par la force mobilisable. Réserver la part nécessaire à l’appui avant de calculer la prise disponible. Si les deux mains portent le corps, elles ne sont pas simultanément disponibles pour transporter. L’IK reçoit les parts réalisées.

Calcul proposé pour une prise utile, `capacité libre × portée relative × rendement saturant des doigts × (prise de base + effet d’opposition)`. Une griffe sans pouce peut déjà retenir un aliment. Ajouter la coordination au budget neuronal partagé avec 7F, la matière au calcul de masse et la dépense de préhension à l’action. Une fraction consacrée aux doigts diminue la foulée, la poussée ou la membrane exploitables. Vérifier `CanLaunchGlide`, `MeetsRule`, `GetCreatureMoveRate` et `TryHunt` pour éviter qu’un ancien bonus de module accorde encore la pleine puissance.

### D2. Relier la prise à une ressource finie

[EvoSimulationEcology.cpp](../Source/evolution/Simulation/EvoSimulationEcology.cpp) calcule la digestion et la rentabilité. Le repas et le choix de destination parcourent chacun `GetLayerFoods`. `Fruit` est en `Canopy`, `Tubers` en `Burrow`, et `TuberDigestion` lit déjà `Claws`. Modifier la digestion seule ne rendra aucune nouvelle nourriture accessible.

1. Créer une requête commune `EvaluateFoodAccess` renvoyant Id de ressource, case et couche du stock, accès direct ou par prise, quantité maximale par seconde, coût et motif de refus. Résoudre une seule fois les voies concurrentes vers un même stock. Séparer l’efficacité d’extraction du rendement digestif et déplacer l’effet mécanique des griffes au bon endroit, avec témoin de parité.
2. En cime, laisser la consommation normale et rendre une fraction supplémentaire accessible par portée. Pour les tubercules, conserver la voie du fouisseur et autoriser une extraction superficielle depuis le sol si portée, force et substrat le permettent. L’accès à l’aliment ne débloque pas l’habitat. Déclarer les couches autorisées et la difficulté sur [UEvoFoodResource](../Source/evolution/Ecology/EvoFoodResource.h).
3. Partager cette évaluation entre `ChooseDestination`, le repas dans `UpdateCreatures`, `GetFoodValue`, `LayerPotential` et les explications. Avec 7F, scorer les estimations perçues puis vérifier le stock réel à l’arrivée. Garder `MinFoodIntake` et les seuils de prélèvement. Limiter par le stock restant au moment de la saisie.

### D3. Gérer les actions et leur interruption

| Action | État et effet dans la simulation | Image et cas de rupture |
|---|---|---|
| Saisir, porter, manger | `Libre → Approche → Prise → Transport → Consommation/Dépôt`, échéance en pas, clé de membre, aliment et quantité. Débiter le stock à la prise, créditer l’énergie uniquement à l’ingestion. Compter une fois le repas, le régime et la dispersion de graines. | Cible IK, fermeture des doigts, main vers bouche. À la fuite ou à la mort, déposer dans une couche compatible jusqu’à capacité, comptabiliser le reliquat perdu. |
| Grimper | La prise augmente la stabilité et la progression sur tronc/branche, plafonnée par le poids. Réutiliser `Climbing` et `Grip` sans cumul de bonus identiques. | Alternance main sur main. Si la cime disparaît, annuler les contacts et passer par le traitement de perte d’habitat. |
| Porter un petit | Référence par Id à un jeune vivant, charge et prise réservées, un seul porteur, aucun cycle. Le jeune reste compté une fois, dépense son métabolisme, suit la case et la couche du porteur et suspend sa décision de déplacement. | Attache au membre, libération à maturité, séparation, décès, inondation ou perte de prise. Définir une dépose légale avec la logique de repli d’habitat. |
| Lutter | Dans `TryHunt`, confronter les prises disponibles des deux individus avec `RelativeAdvantage`, contre défense et masse. Payer la tentative même ratée, plafonner le gain. | Accrochage bref, résistance, fuite ou capture, sans seconde résolution du combat. |

Pour le portage, centraliser les déplacements dans un chemin qui met à jour position et compteurs ensemble, y compris bond de chasse et changement de couche. Résoudre les couples par Id indépendamment de l’ordre des créatures, reconstruire les liens après chargement et empêcher qu’un petit porté occupe deux cases. Sauver les actions en cours et la charge dans `FEvoCreatureSave`. Tester le bilan `stock initial + production = stock final + transporté + ingéré + pertes`, avec interruption, deux concurrents et sauvegarde en pleine prise.

### D4. Inscrire les premières historiques

Le générateur déclare déjà `Crawl` et `Biped` sur `NewTrait/Legs` aux niveaux 0 et 1. Une paire ne prouve ni posture stable ni retour ancestral. Conserver ces anciennes clés et introduire trois observations distinctes, par exemple `RegainedLegs`, `Upright` et `PrehensileHands`.

- À la naissance viable, évaluer les prédicats de 7A sur le corps développé. Pour le retour, exiger un épisode sans appui puis une réexpression de la même clé devenue porteuse. Pour le redressement, exiger un angle réalisé et une marge d’équilibre. Pour les mains, exiger un membre antérieur libre, une opposition et une prise utiles. Garder la première utilisation comme fait séparé.
- Émettre un événement source générique portant `Consequence.Trait`, espèce, individu, lieu, pas, mesures et lien vers la chaîne de 7B. Réutiliser `AddLineageEvent` et `AddEvent`. Dans [EvoSimulationChronicle.cpp](../Source/evolution/Simulation/EvoSimulationChronicle.cpp), `FindRuleEvent` et `IsAbout` savent déjà filtrer par sujet. Ajouter les trois règles à `UEvoChronicleDefinition::Firsts` via le générateur. Une seule intégration générique suffit pour les prochaines formes.
- La liste `Events` est bornée et `UpdateChronicle` est périodique. Retenir la première occurrence candidate par Id dès son émission et la preuve dans un enregistrement persistant. La traiter une seule fois même si l’événement sort de la fenêtre. La galerie doit retrouver le bon individu après scission, élagage et rechargement. Les prédicats narratifs ne modifient jamais `AbilitiesOf`.

**Sortie 7D** — Exécuter les deux voies du banc, une forêt sans fruits hauts et une plaine rase. Vérifier séparément le coût d’une main en course, en vol et en nage sur le même membre. Contrôler les gestes de prise, l’alimentation à la main, la lutte et la grimpe en séquence. Aucun outil, apprentissage ou comportement culturel.

<a id="7e"></a>
## 7E — Calculer un monde que les organes pourront lire

### E1. Deux usages des données de case

[UEvoEnvironmentFactor](../Source/evolution/Environment/EvoEnvironmentFactor.h) fournit aujourd’hui une grandeur scalaire, une fenêtre de confort, un coût et deux causes de mortalité. [UpdateFactors](../Source/evolution/Simulation/EvoSimulationClimate.cpp) recalcule les couches avec le climat. Garder ce mécanisme pour température, humidité et altitude. Un vent tangent, un bruit de fond ou une trace ne justifient pas de consommer chacun une place de `Tolerance[8]` et deux causes de décès.

Ajouter `Simulation/EvoSimulationFields.cpp` sur le modèle des autres fichiers du sous-système. Allouer dans `InitializeLayers` des tableaux contigus par canal, à la taille de `Grid->Num()`, ou par case et couche uniquement quand le signal le demande. Séparer **source**, **valeur publiée** et **tampon d’écriture**. Résoudre les Id une fois au chargement. Associer à chaque champ sa charte 7A, un indicateur de validité et son dernier pas de calcul. Prévoir des identifiants de carte distincts des indices de tolérance.

**Ordre proposé dans `StepSimulation`**

```text
avancer SimTime et StepCount
mettre à jour calendrier, soleil, vent et météo si leur période arrive
appliquer le climat, les facteurs, les plantes, les aliments et les arbres aux cadences prévues
mettre à jour le substrat, les masques et les effets locaux nécessaires
dans UpdateCreatures, après RebuildCellLists et avant la première décision
    accumuler les sources à partir des vivants du début de pas et des actions du pas précédent
    faire évoluer les champs échus vers leurs tampons puis les publier ensemble
    laisser chaque animal lire ces mêmes valeurs pendant ce pas
    accumuler pour le prochain pas les impulsions des actions réalisées
retirer les morts, mettre à jour les expériences, statistiques, recherche et chronique comme aujourd’hui
```

### E2. Transport, cadence et sauvegarde

- `StepCount % période == 0`, avec `Δt = période × Dt` pour les mises à jour régulières. Reprendre le principe de `ClimateUpdateInterval` et `TreeUpdateInterval`, sans ordonnanceur général. Les taux ci-dessous sont des hypothèses à chronométrer. Pour les sources lentes, intégrer les émissions par pas et vider l’accumulateur à publication. Un cri bref ne doit pas disparaître entre deux mises à jour, ni être multiplié par la période.
- Utiliser `FEvoHexGrid::GetNeighbors`, y compris les cellules à cinq voisins. Pour un bord `i → j`, projeter la direction de j dans le plan tangent en i et normaliser. Vent tangent en unités de case/seconde. Pour une odeur, poids sortant proportionnel à `diffusion + max(0, vent · direction)`. Normaliser sur les voisins réels. Prélever au plus la fraction disponible, conserver le reste sur place et appliquer une décroissance par demi-vie. Lire exclusivement l’ancien tampon. Borner les concentrations, tester conservation sans pertes, vent nul, inversion et pôles.
- Éviter la double propagation. Une odeur diffusée est lue localement et par son gradient. Un son direct atténué par la distance peut être évalué sur les cases sources de l’anneau, avec le bruit ambiant au récepteur. Ne pas appliquer ensuite une seconde atténuation identique à un son déjà propagé. Séparer occlusion entre couches, masque et émission.
- Sauver par Id les réglages, phases non dérivables, fronts météo, traces avec mémoire, impulsions en attente, dernier pas et valeurs publiées encore utilisées. Reconstruire sans avancer le temps les valeurs instantanées pures. `UpdateFactors(0)` est appelé à la restauration. Le chargement ne doit ni émettre, ni diffuser, ni tirer de météo. Si un flux pseudo-aléatoire dédié est nécessaire, le dériver de la graine et le sauvegarder. Préférer une fonction stable de graine, cellule et période pour les variations locales.
- Tester la reprise juste avant et après une échéance, en pleine pluie et avec une piste en train de disparaître. Pour les anciennes sauvegardes, construire un état initial explicite sans traces fictives. Invalider les champs dépendants du relief lors de `RefreshTerrain`, du changement du niveau marin et des gestes en pause. Recalculer les seuls dérivés à durée nulle.
- Au démarrage, à la restauration et au premier pas, utiliser la même fonction de direction solaire. Réserver `GetSunAngle(true)` à l’interpolation du ciel dans `AEvoSkyEnvironment`. La biologie lit le pas achevé, y compris si `evo.Sun` déplace le soleil de prévisualisation.

### E3. Effets et expériences minimales

| Champ ou système | Calcul initial et branchement | Expérience contrôlée et image attendue |
|---|---|---|
| Vent, tous les 3 pas | Direction tangentielle et intensité. Projeter le vent sur la direction du mouvement dans `GetCreatureMoveRate` pour plané et vol. Ajuster portée admissible dans `CanLandGlide` si nécessaire, refroidissement et répartition de `BurnPlants`. | Même saut face au vent, dos au vent et calme. Temps de traversée, zone brûlée sous le vent, flèches sur carte. Garder l’emprise réelle du feu dans l’aperçu du geste. |
| Saison, jour et lumière, soleil à chaque pas | Centraliser `GetSunAngle`, `SunDirection` aujourd’hui calculé dans `UpdateCreatures`, et `IsNight`. Photopériode selon latitude et saison, lumière locale masquée par couche et `ZoneDark`. Raccorder pousse, fructification, coût d’activité et disponibilité pour la reproduction. | Année variable contre saison fixe à apport annuel comparable. Suivre repas, naissances, heures actives et routes de `DetectMigrations`. Les migrations résultent du déplacement des ressources. Carte d’éclairement et calendrier. |
| Météo, tous les 10 pas | Humidité et fronts déterministes donnent brouillard, pluie, orage. Borner opacité, lavage des pistes et masque sonore. Séparer précipitation passagère et `HumiditySetting` durable. | Même source par ciel clair, brouillard, pluie et orage. Comparer visibilité, durée des traces et alertes. Carte de météo, effet local lisible. |
| Bruit, chaque pas | Distinguer vagues/pluie et sources animales par couche. Intensité liée à masse × vitesse effective, milieu et cri. Déposer les événements à partir du modèle, indépendamment du son joué. | Marche contre repos, puis pluie seule à émission fixée. Mesurer contraste utile et distance d’alerte. Deux couches de lecture, émis et masqué. |
| Odeurs, tous les 2 pas | Canaux bornés proie, charogne, partenaire et territoire, diffusion orientée et mémoire. Utiliser `GetFoodStock` pour le cadavre. Les pistes suivent les cases visitées. | Source retirée à T, vent inversé, pluie et calme. Mesurer déplacement du maximum, temps d’effacement et premiers pas de pistage. Carte des panaches par canal. |
| Substrat, au changement de relief et de climat | Sable, roche, boue, neige issus de pente sur grille, proximité de l’eau, humidité et température. Priorité et mélange en données. Raccorder coût de marche, fouille, persistance des empreintes et couleur de fond. | Même trajet et même animal sur quatre sols, puis deux pigments. Mesurer coût par case, extraction, durée des traces et détection. Carte de sol et traces. |
| Chaleur et régulation, chaque pas pour la réponse | Température ressentie locale et contraste avec les émissions des occupants. Régulation continue héritée, consommation et activité dans le froid. Distinguer chaleur du milieu et signature thermique d’une proie. | Chaud/froid × jour/nuit × nourriture riche/pauvre. Comparer dépense, vitesse, survie et contraste à distance. Carte thermique et signature corporelle. |

`ZoneDark` et une couche abritée suffisent à la grotte d’essai. Calibrer son obscurité indépendamment des autres facteurs. Le jeu n’a pas à générer un réseau de cavernes. Le sous-bois a ses propres conditions de masse et d’herbe. Une forêt dense n’est pas à elle seule une garantie d’accès. Conserver les huit biomes.

### E4. Thermorégulation, cartes et leviers

**Réponse thermique** — Calculer un résultat unique par phénotype et case, partagé par `EvaluateEnvironment`, la locomotion, la dépense et `GetFactorFit`. Exemple à étalonner, avec `r` la régulation héritée dans [0,1] et `f` le froid ressenti normalisé après abri, vent et isolation.

- `activité = clamp(1 − k × f × (1 − r), minimum, 1)`. Appliquer ce facteur à la vitesse, à la prise alimentaire et au rythme d’activité. Réduire la part variable du métabolisme quand l’activité chute.
- `entretien thermique = base × (coût fixe × r + coût de chauffage × f × r)`. Répercuter la chaleur dégagée sur le canal thermique et la surcharge au chaud. La production de chaleur ne confère pas d’immunité générale.
- Appliquer le stress résiduel au froid une seule fois. `ComputeComfortRange` lit déjà fourrure, pigmentation, taille et longueur des segments. Distinguer température ambiante, ressentie et corporelle. Rapporter l’entretien dans un seul poste de `FEvoSelectionTally` et le détailler en sous-poste dans le livre. Montrer la signature de régulation sur le corps, par exemple isolation et zones de dissipation modulées par l’expression.

**Cartes** — Ajouter une source dédiée à `EEvoHeatmapSource` et une clé de champ dans `FEvoHeatmapLayer`. Ajouter les cartes **à la fin** de `GetHeatmapLayers` pour garder les numéros des scripts. Raccorder [ComputeCellColors](../Source/evolution/Planet/EvoPlanetTerrainComponent.cpp), [GroupOf, DescribeHover et ReadCell](../Source/evolution/UI/EvoHeatmapPanelWidget.cpp), rampes, unités, couche, flèches et date du relevé. La carte ne doit jamais provoquer une mise à jour biologique. Permettre de consulter la réponse thermique du sujet en plus du fond climatique.

**Leviers** — Prolonger [UEvoPowerAction](../Source/evolution/Powers/EvoPowerAction.h) sur le modèle de `UEvoAction_SetClimate`, avec `GetSettings`, `ChangeSetting`, `CanApply`, `DescribeStakes` et `Apply`. Utiliser `FEvoToolSetting` et la copie d’outil du monde. Séparer paramètres globaux de saison/jour, pinceaux locaux de vent, météo ou substrat et émissions temporaires de bruit, odeur ou chaleur. La pression thermique agit sur le milieu. Le joueur ne choisit pas le métabolisme d’une lignée.

Relier chaque outil à la palette du niveau et à un nœud planétaire de `DA_ResearchTree`. Choisir une découverte déjà possible sans l’outil ou un objectif de repli. `UpdateResearch` ouvre ces nœuds automatiquement, `IsToolLocked` vérifie le chemin de l’outil. Vérifier la prévisualisation, les restrictions de défi, la chronique et les deux modes. Pour le feu, passer par `UEvoAction_AddPlants` et modifier les poids de la zone brûlée de façon cohérente avec l’aperçu. Une simulation complète d’incendie persistant dépasserait ce besoin.

Sauver les paramètres durables dans `FEvoPlanetModel`, `CapturePlanet` et `StartGame`. Étendre `FEvoPlanetModel::Print` aux nouveaux paramètres pour que les records comparent des départs équivalents, avec compatibilité des empreintes quand les réglages sont neutres. La météo en cours et les pistes restent propres au snapshot de partie.

**Sortie 7E** — Chronométrer chaque champ et le pas complet en charge. Vérifier carte et outil contre l’état réellement appliqué. Un signal sans lecteur biologique avant 7F peut valider sa propagation, mais garder ouverte sa preuve de comportement. Vérifier la voie thermique dans les deux sens.

<a id="7f"></a>
## 7F — Remplacer la connaissance directe par des percepts

### F1. Développer les sens et payer la spécialisation

Le générateur branche déjà `Vision` sur `Eye`, `HeatTolerance` sur `Ear`, `Sensors` sur les antennes et ajoute une contribution au trait `Perception`. La règle `NightVision` dépend de `Sensors` et du trait de perception. Maintenir une correspondance pour les anciens corps. Au passage au sensorium, retirer les contributions devenues redondantes. `VisionRings` peut rester un résumé de compatibilité affiché comme tel.

Définir un profil par sens avec organe, taille, orientation, portée maximale en anneaux, seuil, sensibilité, précision, coût et signe visible. Partager la ressource neurale avec la dextérité. Exemple, réserver le coût de coordination puis appliquer `échelle = min(1, budget restant / max(ε, somme des demandes sensorielles))`. Les tissus exprimés paient leur entretien même en l’absence de signal. Pour garantir un véritable compromis quand le budget sature, tester qu’augmenter une demande visuelle réduit effectivement la part auditive et que sa dépense reste positive.

| Organe | Ce qu’il rend possible | Conditions à tester |
|---|---|---|
| Tache, fossette, lentille | Gradient lumineux utile à l’activité, puis direction grossière, puis résolution à distance, couleur et estimation du relief. Placement latéral pour champ large, frontal pour recouvrement. | Œil absent, œil rudimentaire, jour, nuit avec ou sans `NightVision`, brouillard, contraste pigment/fond. Un aveugle n’a aucun percept visuel même avec des antennes. |
| Oreille | Direction et alerte par différence entre émission et bruit ambiant. Taille, coût de captation et échanges thermiques. | Nuit silencieuse, pluie, vague, cri bref, source immobile. Ne pas payer deux fois les effets thermiques de l’oreille. |
| Museau et narines | Intensité locale et direction du gradient d’odeur par canal, mémoire de piste. | Vent de face, de dos, piste résiduelle sans animal actuel. |
| Moustaches, antennes, ligne latérale | Toucher au contact, vibration proche du sol ou de l’eau. | Courte portée, rupture de milieu, séparation sol/cime, eau et fond marin. |
| Fossettes thermiques | Contraste thermique avec le fond dans l’obscurité. | Même proie chaude puis à température du milieu. Pas de détection par simple lecture du gène de régulation. |

### F2. Une lecture bornée par décision

1. Au début du pas, construire les signaux agrégés par case et couche dans le passage de `RebuildCellLists` ou un passage dédié linéaire. Les canaux de proies, menaces, congénères, ressources et traces contiennent intensités, contraste, direction ou fraîcheur. Pour les congénères, proposer un index creux `(case, couche, espèce)` rempli en ordre stable et interrogé par clé. Exclure sa propre contribution à l’endroit de l’émission. Ne jamais parcourir tous les animaux pour évaluer un sens.
2. À l’échéance d’une décision ou d’une tentative de chasse, rassembler une fois les cases jusqu’au maximum des portées actives avec [FEvoHexGrid::GatherRings](../Source/evolution/Planet/EvoHexGrid.cpp). Réutiliser `ScratchCells`, `ScratchRings` et `ScratchFirstSteps`, sans appels imbriqués écrasant ces tableaux. Pour chaque sens, filtrer par **sa** portée, la couche et l’orientation. La case centrale a une distance nulle et aucune direction nécessaire. Pas de rayon minimal d’un anneau pour un œil absent.
3. Utiliser une direction biologique tangentielle persistante. `StartMove` renseigne `FacingCell`, mais après arrivée cette case peut être la case actuelle. Mémoriser la direction d’arrivée projetée ou la case de départ et définir un repli stable au repos. Sauver et inclure cette information dans l’empreinte. Aucune lecture de la rotation interpolée par le renderer.
4. Calcul proposé, `signal utile = émission × sensibilité × transmission × atténuation(distance)`, puis `certitude = signal utile / (signal utile + masque + seuil + ε)`. Faire dépendre la transmission du canal, du contraste, de la position de l’organe et de la couche. Pour l’odorat, utiliser la concentration et son gradient, sans révéler la case de la source. Pour la vision, tester le cône et son recouvrement par produit scalaire dans le plan tangent. Utiliser un masque local précalculé ou propagé par anneau pour l’herbe et le couvert.
5. Former un `FEvoPercept` contenant type de signal, sens, case ou secteur estimé, couche, distance estimée, certitude, date et premier pas. Fusionner les indices concordants de manière bornée. Éviter d’additionner plusieurs fois le même signal. Garder les meilleurs par catégorie et conserver à part un motif de rejet compréhensible. Un indice sonore ne livre ni l’identité ni les gènes d’une proie.
6. Coût visé par pas, `O(cases × canaux + individus + décisions × cases visitées × couches utiles × sens actifs)`, avec petites bornes en données. Un rayon R sur une grille hexagonale couvre jusqu’à environ `1 + 3R(R + 1)` cases avant recouvrement. Instrumenter le nombre de lectures et de visites individuelles, y compris les rassemblements denses. Éviter de créer un champ dense par espèce ou une liste de cibles par observateur.

### F3. Fermer toutes les voies de connaissance directe

| Site à modifier | Information qui fuit aujourd’hui | Règle après bascule |
|---|---|---|
| `UpdateCreatures` | `bThreatened` lit le compte local de prédateurs. `TryHunt` peut précéder la réflexion. | Obtenir un même relevé pour la menace, la chasse et le déplacement du pas. Provoquer une lecture si la chasse est prête avant `ThinkTimer`. |
| `ChooseDestination` | Stocks exacts, environnement distant, foule, prédateurs, congénères et compatibilité via `CellListItems` | Scorer les offres perçues pondérées par certitude. Garder faim, fatigue, stress ressenti ici, tempérament et exploration aveugle. Une destination inconnue n’est pas réputée sûre. La validité physique du prochain pas reste vérifiée. |
| `TryHunt` | Recherche aléatoire sur sa case puis les voisines, bonus `Sight` et `Visibility` | N’autoriser que les cases et couches repérées à portée d’attaque. Une piste seule autorise la poursuite. Résoudre ensuite la cible physique locale et la lutte. Conserver masse, défense, portée et risque d’échec. Retirer les bonus de dissimulation, nuit et perception déjà comptés à la détection. |
| `Flee`, vigie et meute | Comptage exact sur les cases de repli, compagnon automatiquement informé | Fuir depuis un contact réel ou un signal, choisir sur les risques connus. Un cri est une émission locale. Une aide exige un signal utilisable ou un contact. |
| `FindMate` et troupeau | Recherche d’un adulte compatible jusque sur une case voisine | Utiliser un indice social pour s’approcher. Autoriser la vérification génétique seulement à la rencontre, y compris le voisin si la portée de contact le permet. Conserver la parthénogenèse existante. |
| `GetNeeds`, `UpdatePerceptionRing`, livre | Peur reconstruite sur l’anneau brut, cercle nocturne et portée unique | Afficher le dernier relevé et son âge. Distinguer une menace ignorée de l’absence de menace perçue. |

La simulation peut toujours vérifier l’occupation, débiter un stock, appliquer un dégât, apparier les parents et résoudre une prise **locale**. Ces opérations doivent être séparées de la recherche d’information. Limiter les listes d’interaction aux cases choisies. Pour un attroupement, préparer des listes ou un échantillon borné par classe au début du pas, puis revérifier présence, `bAlive`, couche et portée. Tester une cible partie entre perception et résolution.

**Sortie 7F** — Mesurer, à distances et angles fixés, la première détection, la proportion détectée par anneau, les faux positifs, le temps avant alerte, la fuite, l’embuscade et la capture conditionnelle à détection. Comparer face et flanc à budget égal, voyant et aveugle bien équipé de jour puis dans le noir. Reprendre les témoins 7D et 7E. Pour la perte de vision en grotte, suivre plusieurs générations sous les mêmes mutations en lumière et obscurité, puis neutraliser le coût oculaire dans un bras de diagnostic. Une règle de mutation liée à la grotte invaliderait l’expérience.

<a id="7g"></a>
## 7G — Expliquer l’expérience de l’individu

### G1. Enregistrer la décision là où elle se prend

Créer une trace légère de la dernière décision pour chaque vivant, produite même sans caméra. Séparer de cette trace les percepts ou souvenirs dont le prochain pas dépend. Ces derniers sont des données de simulation sauvegardées. Une trace purement explicative peut être sauvegardée avec la fiche ou affichée « en attente d’une décision » après une ancienne sauvegarde.

| Donnée | Où la capter | Restitution |
|---|---|---|
| Pas, case, couche, orientation et paramètres des sens | Au début de la perception | « Ce qu’il pouvait percevoir » au moment de la décision |
| Meilleurs signaux retenus et un rejet représentatif | Lors du filtrage de 7F | Sens, secteur, distance, certitude, bruit ou masque, sans dévoiler une identité cachée |
| Option gagnante et alternative | Lors du score, avant `StartMove` | Trois plus grandes contributions signées à la différence de score, avec égalité départagée par Id de cause |
| Action et issue | `TryHunt`, `Flee`, repas, reproduction, fin du mouvement | Séparer absence de signal, cible hors de portée, cible partie, tentative manquée et réussite |

Reprendre les termes déjà calculés pour nourriture, peur, déplacement, foule, confort et recherche d’un partenaire. Garder la part d’exploration ou d’aléa réellement tirée, sans refaire de tirage dans l’UI. Si l’individu reste ou réagit par réflexe, garder les règles effectivement déclenchées. Ne pas inventer une troisième raison. Conserver la dernière tentative de chasse distincte de la dernière décision de marche pour éviter qu’un pas de fuite efface l’explication.

**Exemple de restitution** — « Il a entendu des pas à deux cases sous le vent. Le brouillard masquait la silhouette. Quand il a bondi, la case était vide. » Le diagnostic du joueur peut expliquer le masque. Il ne doit pas livrer à l’animal une position que ses sens n’ont pas fournie.

### G2. Voir comme lui

- Étendre `UpdatePerceptionRing`, aujourd’hui limité au suivi nocturne. Réutiliser `AEvoOrbitCameraPawn::GetFollowedCreature` et les repères du renderer. Dessiner sur la sphère le cône de vue, son recouvrement, la portée auditive, le panache olfactif échantillonné et les directions des percepts retenus. Utiliser largeur, pointillés et pictogrammes pour distinguer portée théorique, confiance et ancienneté. Une odeur propose un secteur incertain.
- Garder le filtre de couleur, contraste, obscurité et flou dans le rendu du joueur. Prévoir un retour immédiat à l’image normale en quittant le suivi, à la mort, au changement de carte, de partie ou de créature. Une absence de vue laisse lisibles les indices des autres sens et les commandes.
- En pause, conserver la date du relevé. À vitesse élevée, limiter les rafraîchissements visuels. Ne pas recalculer la détection dans le renderer. Vérifier `evo.TestCamera` avec filtre activé, masqué, sujet changé, puis désactivé.

### G3. Compléter le livre et les archives individuelles

[ReadLife, ReadGenes et ReadFit](../Source/evolution/UI/EvoBookLife.cpp) proposent déjà trois profondeurs, les origines, les besoins et une comparaison entre biomes. Étendre ces vues. Conserver les fonctions du laboratoire 5D, les deux rives, les rapports et les raccourcis.

| Niveau | Informations à montrer en premier |
|---|---|
| Résumé | Portrait, besoins urgents, intention, dernière réussite ou difficulté, accès à « Voir comme lui » |
| Détail | Famille navigable, trois raisons, sens utilisés, barres de confort, coûts nommés, événements récents |
| Expert | Organes, allèles, variantes dormantes, budget neural, appuis et charge, valeurs des signaux, seuils et comparaison par biome, sources et date |

1. [FEvoLifeRegistry](../Source/evolution/Simulation/EvoLifeTypes.h) élague après `MaxLifeRecords + 2000`, avec une cible de 8 000 par défaut. Il protège les vivants et trois générations ascendantes. `ReadLife` arrête la liste au-delà de 80 entrées. Conserver le registre comme accès rapide. Indexer l’historique compact de 7B pour les parents, fratries, demi-fratries et descendants oubliés, paginer par Id et afficher les trous des anciennes parties. `GetFamily` renvoie des indices temporaires susceptibles de changer après élagage.
2. Pour la famille complète, archiver les liens de **toutes** les naissances de la partie, y compris les morts entre deux relevés. Stocker les blocs clos une seule fois dans la sauvegarde, garder un index Id → bloc et lire les pages à la demande. Mesurer la croissance sur partie longue. Les génotypes détaillés restent ceux des vivants, des spécimens et des jalons conservés. Indiquer « origine inconnue » si `bKnown` est faux. Distinguer parent porteur, autre parent, mutation propre et réveil par couleur **et** symbole.
3. Enregistrer naissance, repas, fuite, accouplement, migration et blessure au moment des faits. Fusionner les bouchées d’un même repas, garder début/fin et énergie, inscrire les deux partenaires et rattacher une migration à une route réellement parcourue. Utiliser des enregistrements compacts datés par Id avec tampon des derniers épisodes et jalons persistants. `ConsumeActionRecords` vide la file destinée au rendu, bornée à 2 048. Elle ne constitue pas un journal.
4. `ReadFit` échantillonne une case sur trois et `EvaluatePerformance` se limite au pâturage au sol. Introduire une évaluation par couche accessible, reprenant le bilan thermique, la manipulation et les coûts locaux. Séparer nourriture disponible, opportunité de chasse et succès incertain. Pour chaque facteur et biome, afficher plage, unité, distribution du coût, taille de l’échantillon et cause nommée. Expliquer par exemple le lien entre grandes oreilles, écoute nocturne et perte de chaleur. Mettre en cache par individu, version du monde et date de mesure.
5. Afficher les étiquettes de 7A dans `ReadSpecies` et [EvoLineageWidget.cpp](../Source/evolution/UI/EvoLineageWidget.cpp). Construire un arbre de ressemblances par règles de classement, avec liens vers les acquisitions indépendantes et les premières. Garder accessible l’arbre de filiation fondé sur `ParentSpeciesId`. Des silhouettes proches peuvent appartenir à des lignées éloignées.

**Sortie 7G** — Étendre [EvoLifeTests.cpp](../Source/evolution/Debug/EvoLifeTests.cpp) et les contrôles d’interface aux familles élaguées, textes longs, anciens morts et déclenchements simultanés. Faire jouer, sans consigne de navigation, deux scènes inconnues, une détection réussie et une chasse ratée. Démarrer le chronomètre sur l’animal suivi. En deux minutes, le joueur doit identifier le sens en cause, l’obstacle ou l’avantage et l’issue. Confronter ses réponses à la trace. Les captures automatiques ne remplacent pas cet essai.

<a id="7h"></a>
## 7H — Conserver un musée commun aux parties

### H1. Définir l’unité d’archive

[La vision, §12.4](VISION.md#124-le-musée-de-lévolution) demande de retrouver les espèces, les lignées, les fossiles, les innovations et les événements. [UEvoSaveSubsystem](../Source/evolution/Save/EvoSaveSubsystem.cpp) vit dans la GameInstance et centralise déjà sauvegardes, modèles et records. Ajouter `Save/EvoMuseum.h`, un `UEvoMuseumSave` versionné séparément et un emplacement dédié configurable. `RecordGame` limite ses records à huit par départ et 400 au total. Le musée doit survivre à leur rotation et à la suppression de la sauvegarde de la planète.

| Enregistrement | Clé et contenu minimal |
|---|---|
| Monde | `Setup.GameId`, niveau, monde, graine, mode, modèle et empreinte, repère de grille, versions des règles et dispositions par nom. Conserver un aperçu léger du relief si la navigation géographique est voulue. |
| Espèce | Monde, Id local et identité de fondation, parent, lignée, dates, noms, état observé, habitats, locomotions, relations documentées, innovations et premières liées. |
| Spécimen ou fossile | Espèce, individu, génération, parents, date et case, causes, rôles de spécimen, génome complet, graphe et phénotype exprimé archivés, archétype et graine visuelle. Un même animal peut être premier et dernier. |
| Événement | Monde, identité de l’occurrence, pas, type, sujet, lieu, espèces, mesures, références de cause et de conséquence. Archiver les faits, conserver des Id localisables et un libellé de secours. |

**Piège du dernier représentant** — `RememberDeath` ne remplace `Last` que si `S.Population ≤ 5`. L’effectif est échantillonné dans `UpdateStatistics`. Une catastrophe peut faire passer de 20 à 0 entre deux relevés. Retenir systématiquement un candidat de dernière mort par espèce, avec ordre de résolution dans le pas. Le figer à l’extinction confirmée, avant `RecordExtinctionEvent`, et préserver le candidat lors d’une sauvegarde intermédiaire. Tester aussi une espèce née et morte entre deux mesures. Pour une ancienne partie où le dernier manque, afficher la lacune.

### H2. Capturer, fusionner et relire

1. **Collecte** — `MakeSpecimenRecord` conserve le génome, la graine et seulement quelques scalaires de phénotype. Créer une représentation sérialisable de la géométrie, des couleurs, organes, rôles, six mécanismes et valeurs utiles au portrait. `FEvoPhenotype` est un cache C++ recalculé au chargement. Stocker les dispositions des gènes/modules et la version du profil. Ne jamais archiver de maillage, composant ou pointeur de Data Asset.
2. **Identité** — [EvoGameMode.cpp](../Source/evolution/Core/EvoGameMode.cpp) attribue déjà `GameId` au démarrage réel. Une reprise conserve cet Id. Une nouvelle partie à graine identique en reçoit un autre. Pour une vraie ancienne sauvegarde où `GameId == 0`, conserver une association d’import durable à partir de l’identité de la sauvegarde et l’écrire à la prochaine sauvegarde. Exclure niveaux de fond, bancs, restaurations internes et emplacements de test. L’heure de collecte ne doit pas servir de clé.
3. **Collecte avant élagage** — Copier les événements utiles à leur émission via `OnEventRecorded`, et les faits de naissance, scission et extinction dans un lot d’archives en mémoire. Conserver aussi les liens causaux minimaux quand la source sort des 500 événements par défaut. Ne pas écrire sur disque dans `StepSimulation`. Prévoir un point de synchronisation périodique hors simulation, après sauvegarde réussie, à la fin d’un défi et avant changement de partie. Un simple parcours de `Events` en quittant perdrait des faits.
4. **Fusion idempotente** — Réimporter deux fois le même lot doit donner les mêmes clés, nombres et liens. Utiliser `(monde, type, Id local, signature d’origine)`. Calculer la signature sur des données immuables ordonnées, par exemple pas de fondation, parents, génome initial et contexte. Exclure nom modifiable, population et dates d’import. Pour les événements, inclure sujet, pas, espèces et lieu. En cas de collision vérifier les champs eux-mêmes. Conserver les liens par clés d’archive.
5. **Retour dans le temps** — Charger une sauvegarde plus ancienne ne retire aucune découverte ultérieure. Tant que les faits rejoués coïncident, réutiliser les entrées. Quand un même Id local désigne une autre fondation ou un événement incompatible, conserver une branche d’histoire distincte rattachée au même monde avec préfixe commun. Ne pas réécrire un dernier spécimen ni attribuer l’extinction d’une branche à l’autre. Sauver les clés déjà attribuées et le point de divergence.
6. **Écriture** — Prévoir deux emplacements alternés avec numéro de génération, contrôle de lecture et conservation du dernier valide. Réessayer un lot non acquitté. Si la version est trop récente ou illisible, préserver les données, signaler le problème et laisser la partie jouable. Mesurer taille et latence. Si nécessaire, séparer index et archives par monde sans éliminer les fossiles.
7. **Lecture** — Ajouter une vue « Musée » depuis [le codex](../Source/evolution/UI/EvoBookCodex.cpp) avec sélecteur de planète puis espèce, dernier spécimen, lignée, premières et événements. Réutiliser la page Codex évite de déborder `Subjects[5]`. Pour un nouvel onglet, adapter aussi `EEvoBookPage`, le tableau et les contrôles de navigation. Résoudre les sélections par clé d’archive, sans rechercher l’Id dans le monde en cours. Étendre `EvoPortrait::FitGirth/Draw` pour accepter le corps figé. Une définition disparue doit pouvoir afficher une silhouette de secours.

**Sortie 7H** — Créer `evo.TestMuseum` sur deux emplacements isolés comme dans [EvoSetupTests.cpp](../Source/evolution/Debug/EvoSetupTests.cpp). Partie A, provoquer une extinction massive, archiver deux fois, recharger en amont et rejouer puis diverger. Fermer et rouvrir le jeu. Partie B de même graine, retrouver le dernier mort de A, ses ancêtres, l’innovation et les événements de sa planète. Vérifier les comptes, les liens, l’absence d’effet sur B, la rotation des records, une disposition inversée et la récupération après écriture interrompue.

<a id="arbitrages"></a>
## Arbitrages à confirmer avant l’implémentation concernée

Les recommandations permettent d’avancer sur les bancs. Les décisions de produit restent explicites, notamment quand elles modifient une ancienne partie ou engagent la taille des sauvegardes.

| Quand | Question ouverte | Choix recommandé et conséquence |
|---|---|---|
| 7A | Combien de membres, quelle charge et quelle fluidité viser sur la machine cible ? | Partir des limites A3, du cas 2 000 vivants et du coût avant phase. Fixer la cadence cible avant d’accepter un dépassement ou de réduire le niveau de détail. |
| 7A | Comment trancher une neutralité au témoin ? | Valider avant l’essai la fenêtre de sélection et la marge A4. Un banc trop court ou sans porteurs reste indéterminé. |
| 7B | Que signifie « même corps » après conversion ? | Exiger la géométrie, les rôles et les effets historiques à la conversion. Les nouvelles pressions et les descendants peuvent modifier la trajectoire après reprise. Si une identité visuelle au pixel près est souhaitée, conserver un rendu patrimonial séparé. |
| 7B | Une conception non viable compte-t-elle comme naissance ? | Afficher la cause développement avec son dénominateur propre et le coût parental. Exclure les non-nés des vivants, de la descendance viable, du premier spécimen et des paliers. |
| 7B | La forme doit-elle créer directement une barrière reproductive ? | Commencer par mesurer la divergence sans modifier `MateDistance`. Décider ensuite à partir des bancs d’isolement et de coexistence. |
| 7B–7D | Un ancien bipède ou une paire toute neuve vaut-il une première ? | Conserver l’historique des anciennes règles. Compter une nouvelle première à l’expression viable en partie, démontrer la perte et la réexpression pour l’atavisme. Distinguer « possède une main » et « s’en est servi ». |
| 7D | Quels transports doit permettre la première livraison ? | Couvrir un aliment ou un petit à la fois, sans inventaire. Valider le comportement en cas d’attaque du porteur et la priorité de dépose. |
| 7E | Les facteurs existent-ils avant le déblocage ? | Appliquer les phénomènes naturels dès le départ. La recherche déverrouille le réglage par le joueur. Conserver uniquement les réglages durables dans les modèles. |
| 7F | Une piste suffit-elle à attaquer ou à choisir un partenaire ? | Orienter la recherche grâce à la piste, exiger un signal actuel ou un contact pour agir. Le joueur peut lire la cause d’un échec sans connaître une position cachée. |
| 7G | « Famille complète » exige-t-elle de garder tout le génome de chaque mort et chaque repas ? | Garder les liens complets pour les nouvelles parties, les preuves des premières et les spécimens détaillés. Paginer les proches et regrouper les repas en épisodes. Mesurer l’archive avant d’étendre la rétention. |
| 7H | Faut-il conserver plusieurs histoires après retour en arrière et tous les événements mineurs ? | Conserver les branches divergentes, toutes les premières, extinctions, innovations et faits associés. Chiffrer le coût des autres événements avant de définir leur durée. |
| Clôture | Les trois innovations doivent-elles former une seule lignée et sur quelle durée ? | La roadmap demande au moins un cas de chaque sur plusieurs graines. Publier séparément les trois preuves et signaler si elles se succèdent dans une même lignée. Fixer le nombre de graines et la durée avant l’essai. |

<a id="verification"></a>
## Vérification et clôture

### Recette reproductible

Les commandes suivantes existent dans le dépôt. Elles sont destinées à l’implémentation future. Depuis la racine en PowerShell, utiliser une partie jetable, préparer des emplacements de test et archiver les sorties de chaque lancement avant le suivant. [RunGame.ps1](../Tools/RunGame.ps1) réemploie `Saved/Logs/Tools/game.log` et efface les PNG de son dossier de captures au démarrage. [TestSaves.ps1](../Tools/TestSaves.ps1) recopie ses fixtures sous leurs noms de test.

```powershell
.\Tools\Build.ps1
.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\bench_reference.txt
.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\coherence.txt
.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\skeleton.txt
.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\render_check.txt
.\Tools\TestSaves.ps1
```

Avant le changement de version en 7B, avec le binaire et les assets v12 encore en place et un nom de fixture libre, exécuter une fois ce complément.

```powershell
.\Tools\RunGame.ps1 -Offscreen -Script Tools\Scripts\save_fixture.txt
Copy-Item -LiteralPath .\Saved\SaveGames\EvoFixture.sav -Destination .\Tools\Fixtures\Saves\EvoV12.sav
```

| Risque à contrôler | Scripts existants dans [Tools/Scripts](../Tools/Scripts) | Preuve supplémentaire à produire |
|---|---|---|
| Rejeu et coût | `bench_reference.txt`, `bench_determinism.txt`, `bench_5c.txt` | Comparaison par graine des CSV de `Saved/Bench`, arbre actif et évolution libre. |
| Graphe, hérédité et innovation | `coherence.txt`, `evolution.txt`, `gliding.txt`, `bodyplans.txt` | Galerie, podium, banc des six voies, mutations bloquées, dormantes et réexprimées. |
| Écologie et progression | `ecosystem.txt`, `bench_foodweb.txt`, `research.txt`, `bench_research.txt`, `bench_challenge.txt` | Contraste des pressions, compétition, chaînes alimentaires, diversité, progression et durée à ×100. |
| Édition et observation | `edition.txt`, `setup.txt`, `chronicle.txt`, `life.txt`, `laboratory.txt`, `book.txt` | Nouvelles cartes et leviers, trois premières avec filiation, sens, fiche, musée et essais joueur. |
| Affichage et sauvegarde | `skeleton.txt`, `render_check.txt`, `visuals_cost.txt`, `saves.txt` | Coût avant/après, captures en mouvement, scénario interrompu puis repris, permutation des dispositions. |

Pour un nouveau libellé, utiliser `LOCTEXT/NSLOCTEXT`, ajouter sa traduction dans `Tools/Localization/translations_fr_phase7.json` à créer et exécuter `.\Tools\LocalizeAll.ps1`. Mettre à jour [EvoWidgetBuilder.cpp](../Source/evolutionEditor/Private/EvoWidgetBuilder.cpp) avec les noms exacts de `BindWidget` et les références de classes des instances. Vérifier les logs complets, les contrôles `PASSED/FAILED` et les fichiers attendus. Pour les captures, laisser `wait 1` après `evo.Shot`. Utiliser `.\Tools\CaptureUI.ps1 -Book -Large -Culture fr -Height 720`, décliner en anglais et à 1080/1440, puis refaire le laboratoire.

### Mesurer sans masquer les régressions

- **Référence** — `evo.Bench` utilise `seedStart + 7919 × index`, départ 1000 par défaut. Le script de référence lance 10 minutes sans prédateurs, 12 avec introduction à 3 minutes et 30 avec introduction à 5. Seule la dernière série demande automatiquement le rejeu. Activer explicitement le quatrième argument pour les deux autres lors de la qualification complète. Utiliser un départ 3000 pour une série réservée.
- **Continuité** — Comparer deux exécutions depuis le même état restauré, puis une partie ininterrompue à une partie rechargée au milieu. Inclure actions, champs, pas et flux aléatoire. Le checksum actuel est partiel. Comparer aussi les événements, les familles et les premières. `RestoreSnapshot` réinitialise actuellement le cumul du rapport de sélection et `NextSelectionReportTime`. Pour garantir une chronologie identique au-delà de cette frontière, persister le cumul et l’échéance ou documenter et isoler cet écart préexistant avant de juger les nouveaux champs. Vérifier précisément le premier pas divergent.
- **Performance** — Les valeurs par défaut de [EvoSimulationConfig.h](../Source/evolution/Simulation/EvoSimulationConfig.h) donnent 10 pas/s simulée, 120 pas maximum par image et 9 ms de simulation **par image**. Pour ×100 à 60 images/s, il faut environ 16,7 pas par image, soit **0,54 ms/pas en moyenne** avant marge. Cette cible est conditionnelle à 60 images/s. Vérifier les valeurs réellement chargées. `Tick` borne le retard accumulé, donc mesurer aussi secondes simulées/seconde réelle. Une image fluide peut cacher un ralentissement.
- **Charge** — Mesurer sur population courante, au plafond et sur rassemblement dense. Séparer temps par champ, décision, développement, archivage et affichage. Publier moyenne, p95, maximum, mémoire et taille des sauvegardes. Dans [EvoDevSubsystem.cpp](../Source/evolution/Debug/EvoDevSubsystem.cpp), `step_ms_max` est le maximum des moyennes par minute. Ajouter des mesures par pas pour voir les pointes des champs qui tombent ensemble. Optimiser le canal mesuré, conserver la même biologie à toute distance.
- **Validation d’ensemble** — Pour le premier lot, prévoir 10 graines de référence et 10 réservées sur 150 minutes simulées, avec les pressions définies à l’avance et un parcours de recherche reproductible. Publier également les graines sans succès. Les interventions du joueur peuvent modifier les milieux. Les génomes imposés du banc, le podium et les introductions ne comptent pas comme émergence naturelle.

### Pièces à joindre au journal de chaque tranche

- [ ] Section de conception validée, choix restants explicités, version du format et révision des réglages.
- [ ] Compilation, scripts et contrôles négatifs, CSV par graine, raisons des différences et nouvelle référence si nécessaire.
- [ ] Rapport des marches et témoins concernés, coûts en charge, captures ou séquences et lien vers les preuves.
- [ ] Ligne datée dans le journal de la roadmap à l’implémentation. Cocher uniquement ce qui est vérifié.

**Clôture de la phase** — Retrouver dans les parties ordinaires au moins une réapparition de pattes, une posture dressée et des mains préhensiles, chacune avec graine, pas, individu, chaîne d’ancêtres et première historique. Chaque marche doit être favorable dans son milieu et neutre ou défavorable au témoin. Exiger les douze corps mesurés, la lecture de la perception, du ressenti et de l’héritage, puis la consultation de l’espèce éteinte depuis une autre partie. Si une preuve manque, garder la tranche ouverte et identifier le mécanisme à reprendre.
