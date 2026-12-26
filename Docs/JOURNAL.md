# Journal d'avancement — Évolution

Historique des étapes de la [feuille de route](../ROADMAP.md). Les nouvelles lignes s'ajoutent à la fin.

Une ligne par étape terminée : date, ce qui est fait, comment c'est vérifié, mesures utiles.

- 19/12/2026 : vision 2.0 reçue, feuille de route créée. Aucun code modifié.
- 19/12/2026 : mesures du banc d'essai (`evo.Bench`), empreinte d'état `ComputeStateChecksum`, CSV
  dans `Saved/Bench`. Vérifié : compilation, `bench_determinism.txt` et `bench_reference.txt`
  (10/10 graines rejouées à l'identique). Valeurs de référence dans la phase 1.
- 19/12/2026 : identités des individus et enregistrement des lignées, sauvegarde v3, commandes
  `evo.Lineage`, `evo.Save`, `evo.Load`. Vérifié : banc de référence identique à la référence sur
  les 30 parties (le comportement de la simulation ne change pas), `TestSaves.ps1` (sauvegarde v3
  rechargée à l'identique, sauvegarde v2 mise à niveau puis jouée 5 min). Correction au passage : le
  numéro de version des sauvegardes n'était jamais écrit, donc jamais vérifié.
- 19/12/2026 : génome extensible (64 gènes, 16 modules, catégories), pattes en module, sauvegarde v4
  par noms, commandes `evo.SaveRemapped` et `evo.Checksum`, sauvegarde v3 de référence. Vérifié :
  banc de référence identique sur les 30 parties, coût par pas inchangé (0,051 ms) ; `TestSaves.ps1` :
  sauvegarde aux gènes réordonnés (plus un gène et un module inconnus) rechargée avec la même empreinte,
  v3 et v2 chargées avec leurs pattes et leurs gènes, v2 rejouée 5 min à l'identique d'avant ; niveau
  du menu (3 paires de pattes dans les données) correct.
- 19/12/2026 : séparation génotype / phénotype / performance : traits du phénotype en données,
  physiologie tirée des traits, performance détaillée par facteur ; commandes `evo.Creature` et
  `evo.TestTraits`. Vérifié : banc de référence identique sur les 30 parties, coût par pas inchangé
  (0,051 ms) ; `evo.TestTraits` 9/9 (termes de module, trait conditionné, gène inconnu, physiologie
  inchangée) ; `TestSaves.ps1` identique (même empreinte qu'avant) ; performances par biome cohérentes
  (espèce adaptée au chaud : 71 % des côtes viables, 0 % de toundra, pression principale le froid).
- 19/12/2026 : bilan de sélection par espèce (comptages passifs, gravité « risque sur une vie »,
  niveaux réglables), commande `evo.Selection`, script `selection.txt`. Vérifié : banc de référence
  identique sur les 30 parties, coût inchangé ; bilans cohérents (morts par pression + vieillesse =
  morts de la fenêtre ; prédation défavorable après l'arrivée des prédateurs ; température
  défavorable, +22 % d'énergie, pendant un refroidissement ; prédateur affamé « très défavorable »
  quand ses proies s'effondrent) ; `TestSaves.ps1` identique.
- 19/12/2026 : événements structurés (cause, contexte, conséquence, espèces, importance, lien vers
  l'événement d'origine), historique sauvegardé (v5), journal tiré des événements, victimes des
  pouvoirs par espèce, commande `evo.Events`, script `events.txt`, sauvegarde v4 de référence.
  Vérifié : banc de référence identique sur les 30 parties, rejeu identique (10/10, l'empreinte compte
  les événements), coût stable (0,052 à 0,053 ms par pas contre 0,050 à 0,052) ; `events.txt` : 13 types produits en 18 min, contrôle de
  cohérence PASSED, causes chaînées (refroidissement → faim → effondrement → extinction ; prédation
  rattachée à l'arrivée des prédateurs), historique identique après sauvegarde et chargement ;
  `TestSaves.ps1` : même empreinte pour la sauvegarde normale et la sauvegarde aux génomes
  réordonnés, v4 / v3 / v2 chargées avec un historique reconstruit (8, 8 et 3 événements), v2 rejouée
  à l'identique ; journal à l'écran en français, bandeau de spéciation avec la principale différence.
- 19/12/2026 : phase 1 close (fréquences par système reportées, voir *Arbitrages*). Phase 2, canopée :
  couvert arboré et biome forêt, fruits, ombre sur l'herbe, couches sol / canopée, gènes Escalade et
  Régime fruitier, fuite dans les arbres, carte « Forêts », sauvegarde v6, commandes `evo.Config` et
  `evo.ViewHerd ... canopy`, scripts `canopy.txt` et `bench_canopy.txt`, données régénérées. Vérifié :
  `evo.TestTraits` 9/9 ; `bench_canopy.txt` (canopée occupée à 14 %, population +39 %, gène
  d'escalade plus haut que la contre-épreuve dans les 5 parties forestières) ; nouvelles valeurs de
  référence, rejeu identique 10/10 ; `TestSaves.ps1` (même empreinte normale / réordonnée, v5 à v2
  chargées) ; créatures dessinées dans les arbres. Arbres mis à jour une fois par seconde : coût par
  pas ramené de 0,073 à 0,06 ms. La première version ne sélectionnait rien (les petits corps grimpaient
  sans le gène, la forêt était le meilleur pâturage) : corrigé, voir *Canopée*.
- 19/12/2026 — Phase 2 terminée. Membrane progressive, `DA_Gliding`, planage et fuite, découverte,
  inspecteur, caméra sur les arbres et sauvegarde v7. Compilation UE 5.9 réussie, `evo.TestTraits`
  9/9 et `evo.TestGliding` 7/7. Bancs pilotés par MCP, 8/10 parties avec vol contre 0/10 sans arbres,
  rejeu identique sur les 10 graines de référence. Les scripts `saves.txt` et `gliding.txt` ont vérifié
  le chargement des versions 2 à 6 et la reprise en vol de la v7. Même empreinte `3fea4511` pour
  167 créatures avec et sans réordonnancement du génome. Captures en français vérifiées, une seule
  annonce après rechargement et huit atterrissages.
- 19/12/2026 — Phase 3, hérédité, corps, comportement et isolement. Compilation UE 5.9,
  `evolution.txt` (32 recombinaisons témoins et 18 réexpressions sur 128, carapace vérifiée, séparation
  à 972 s puis 280 naissances sexuées sans croisement après réouverture), `saves.txt` (v2 à v7 et
  v8 réordonnée, empreinte `0e374953`), `bench_reference.txt` (30/30 survies, 10/10 rejeux identiques,
  0,066 ms/pas à 30 min). Le vol naturel de contrôle est désormais sur la graine 64352.
- 19/12/2026 — Phase 3, spéciation racontée : types de spéciation dans le journal et la galerie,
  ralenti et caméra à la naissance d'une espèce, arbre des espèces et galerie des ancêtres
  (`WBP_Lineage`), `evo.Gallery`, `evo.TestIsland`, types comptés par le banc, ralenti réglable dans
  `DA_SimulationConfig`. Compilation UE 5.9, `lineage.txt` (captures en français, 4 espèces dans
  l'arbre), `evolution.txt` (traits, hérédité, montagne et île réussis), `bench_reference.txt`
  (30/30 survies, 10/10 rejeux identiques, 0,060 ms/pas à 30 min, valeurs de la phase 3 ci-dessus).
  Correction : les profils de la galerie se dessinaient hors du cadre quand la fenêtre n'était pas
  dans le coin de l'écran. Ajout au dépôt de la sauvegarde témoin v5 et des scripts de la canopée.
- 19/12/2026 — Phase 3 terminée : spéciation écologique. Le banc compte les raisons de refus et les
  hybrides réels (`bench_speciation.txt`). La niche se mesurait à l'instant ; elle se mesure désormais
  par l'accès (`bNicheFromAccess`). `MaxHybridShare` est une option désactivée. Nouveau texte
  d'explication et commandes `evo.NewGame` et `evo.UntilSplit`. Compilation UE 5.9 ;
  `bench_reference.txt` (30/30 survies, 10/10 rejeux identiques, 1 écologique à 12 et à 30 min),
  `bench_speciation.txt` (4 écologiques en 90 min), `ecological.txt` (capture en français),
  `evolution.txt` et `lineage.txt` inchangés (montagne, île, Fenubu comportementaux).
- 19/12/2026 — Phase 4 démarrée, plan en cinq tranches. Réseau alimentaire, première étape :
  ressources en données (`UEvoFoodResource`), cadavres, charognage et décomposition. Ajouts : gène
  Charognage, carte « Cadavres », ossements, sauvegarde v9 avec la sauvegarde témoin v8,
  `evo.Config Food.<Id>.<propriété>`, `evo.ViewHerd ... carcass`, scripts `foodweb.txt` et
  `bench_foodweb.txt`. Vérifié :
  - compilation UE 5.9 ;
  - avant l'ajout des cadavres, banc de référence identique (mêmes empreintes sur les 30 parties) ;
  - `bench_reference.txt` (valeurs ci-dessus, rejeu identique 10/10) et `bench_foodweb.txt` ;
  - `saves.txt` : même empreinte `d402ee0b` en sauvegarde normale et réordonnée, v2 à v8 chargées ;
  - `evolution.txt` : traits, hérédité, montagne et île réussis ;
  - `foodweb.txt` : captures en français de la carte et des ossements.
- 19/12/2026 — Réseau alimentaire, deuxième étape : feuillage, insectes et graines (ressources produites
  par les cases), gènes Broutage, Insectivorie, Granivorie, seuil des termes de trait, organes visibles,
  cartes, ligne « Nourriture » de l'inspecteur, ligne « Bench diets » et recouvrement des régimes,
  `evo.ViewHerd ... <ressource> | gene <Id>`, `evo.Gallery close`, script `diets.txt`. Vérifié :
  - compilation UE 5.9 ;
  - `bench_reference.txt` (valeurs ci-dessus, rejeu identique 10/10), `bench_foodweb.txt` et
    contre-épreuve sans les trois ressources ;
  - `saves.txt` : même empreinte `81860ffa` en sauvegarde normale et réordonnée, v2 à v8 chargées ;
  - `evolution.txt` : traits (dont les deux contrôles du seuil), hérédité, montagne (séparation à
    1368 s) et île (936 s) réussis ;
  - `diets.txt` : captures en français des cartes, de la galerie (bec, tête allongée) et de l'inspecteur ;
    les gros plans 3D restent peu lisibles (créatures vues de dos).
- 19/12/2026 — Phase 4 terminée. Habitats, innovations, alimentation aquatique, groupes, migrations,
  santé, relations, inspecteur et sauvegarde v10. Compilation UE 5.9, données et widget régénérés,
  français et anglais compilés. Vérifications dans `Tools/Scripts/` :
  - `bench_reference.txt` et `phase4.txt` réussis, résultats détaillés dans la phase 4.
  - `ecosystem.txt` sur la graine 8919, captures des algues, des migrations et de la santé.
    Même empreinte `557fceb3` avant et après rechargement à 1 128 créatures.
  - `saves.txt` charge les témoins v2 à v9. Les deux dispositions de génome en v10 donnent
    `62aa87ab` sur 457 créatures, avec reprise en vol.
  - `evolution.txt` réussit les traits, l'hérédité, la montagne et l'île terrestre.
    Séparations à 564 et 1 236 secondes, aucun croisement après réouverture.
- 19/12/2026 — Phase 5A, monde vivant : flore des dix aliments liée à leur stock (stock ou maturité,
  ancrages au sol, à la surface de la mer et aux cimes), particules par case (insectes, essaims,
  mouches, braises, étincelles), jeunes pousses, faune décorative en silhouettes, `evo.Visuals`,
  `evo.TestCamera`, `evo.ViewHerd ... depleted <aliment> | seeding | fire | mutation`, maillages et
  `M_Speck` générés, données régénérées. Vérifié :
  - compilation UE 5.9 ;
  - `living_world.txt` (graine 8919, 15 min) : captures de chaque aliment, d'une case mangée, des
    insectes, essaims, mouches, pousses, braises et étincelles ; `evo.TestCamera` PASSED (600 pas,
    10 déplacements de caméra, empreinte `ac6ea815` avec et sans rendu) ;
  - `visuals_cost.txt` : flore 2 à 2,7 ms par mise à jour, faune décorative masquée à 0,10 rayon et
    visible à 0,60 ;
  - `bench_reference.txt` identique à la référence finale de la phase 4 sur les trois bancs (rejeu
    10/10) : la simulation et les données régénérées n'ont pas changé.
- 19/12/2026 — Phase 5B, comportements observables : actions des animaux enregistrées pour le rendu,
  18 effets de comportement par apparence, nage en surface, tête levée des sentinelles, vue dégagée au
  suivi, anneau de perception la nuit, tracé des migrations, chasse et fruits dans l'inspecteur, aliments
  par couche et accès au survol, `evo.BenchRun`, `evo.CellInfo`, `evo.ViewHerd ... layer <couche> |
  hunter | sick | carrier | night`, insectes plus discrets, traductions. Vérifié :
  - compilation UE 5.9, données régénérées, français compilé (402 entrées, aucune manquante) ;
  - `behaviours.txt` : graine 64352 rejouée comme au banc jusqu'à 14 min (chasseur suivi, « Chasse :
    4 prises sur 9 tentatives (44 %) »), graine 8919 à 30 min (nageurs, fonds, sous-sol, air ; sillage
    et anneau de perception de nuit) ; jusqu'à 495 particules de comportement et 42 repères de migration ;
  - `evo.CellInfo` : par exemple « Tubercules 19/20 (Sous-sol, requiert : Creusement) » ;
  - `bench_reference.txt` identique à la référence (rejeu 10/10) ; `TestSaves.ps1` : témoins v2 à v9
    chargés, même empreinte `62aa87ab` pour les deux dispositions du génome.
- 19/12/2026 — Phase 5C, cohérence évolutive et équilibre : `evo.TestTradeoffs`, nageoires selon le milieu,
  digestion des tubercules par les griffes, Robustesse au lieu du doublon des cornes, respiration et
  pigment, membrane thermique et rapide au niveau 3, effets de confort centrés ou par structure, mesures
  par couche et par biome (banc, `evo.Habitats`), sous-sol moins coûteux, lecture des adaptations
  (variation, dérive possible, avantage probable), `evo.TestAdvantage`, niches sur les sept couches et
  les régimes locaux, traversées et accouplements entre terres, `evo.Bench` sur graines inédites ou avec
  un pouvoir du joueur, traductions. Vérifié :
  - compilation UE 5.9, données régénérées, français compilé (408 entrées, aucune manquante) ;
  - `coherence.txt` : compromis 41/41, `evo.TestTraits` PASSED ; `evolution.txt` : hérédité, montagne
    (912 s) et île (828 s) réussies ; `events.txt` : cohérence PASSED ;
  - `bench_reference.txt` : nouvelles valeurs ci-dessus, rejeu 10/10 ; `bench_5c.txt` : tableau ci-dessus ;
  - `TestSaves.ps1` : témoins v2 à v9 chargés, même empreinte `b186be0a` pour les deux dispositions.
- 19/12/2026 — Phase 5D, laboratoire et découverte. Compilation UE 5.9 réussie, sept pouvoirs
  et leurs icônes ajoutés, six widgets et le prototype actualisés, français compilé
  (506 entrées, aucune manquante). L'essai avec des joueurs reste à faire selon le protocole 5D.
  - `laboratory.txt` a validé les six étapes de `evo.TestLab`. Le directeur et les trois cartes
    laissent l'empreinte de simulation inchangée. À ×100, le filtre du journal retrouve un repas
    et sélectionne la bonne espèce sans pause forcée. Les états contrôlés du défi du froid
    vérifient les conditions de réussite. Sa difficulté en partie libre reste à évaluer.
  - Graine 64352, cases 2324 et 902 sur les terres 0 et 4, dix génomes identiques d'un site
    à l'autre. Après 65 s et rechargement, il reste 6 et 0 individus, avec 7 et 1 naissances
    et 11 décès dans chaque groupe. Le bilan reste accessible après extinction.
  - Essai distinct sur les rives 2324 et 719, même état initial rejoué avec et sans arrosage de A.
    À 120 s simulées, l'humidité de A passe de 53,3 % à 82,1 % et son couvert arboré de 42,7 %
    à 58,7 %. Sur B, l'humidité reste à 53,2 % et le couvert proche de 43 %. Avec arrosage,
    A et B comptent respectivement 2 et 12 survivants, 2 et 20 naissances. Une seule graine
    ne permet pas d'attribuer ces écarts démographiques à l'arrosage.
  - `bench_reference.txt` retrouve les valeurs 5C et un rejeu identique sur 10/10 graines.
    Les témoins v2 à v10 se chargent. Les deux dispositions en v11 donnent la même empreinte
    `881b5c97`.
- 19/12/2026 — Phase 6 réorganisée en six tranches. Vérification des outils Eau, Terre et de
  l'annulation dans le code. Ajout des critères de lisibilité et de création libre. Planification
  uniquement, aucune fonctionnalité de phase 6 validée à ce stade.
- 19/12/2026 — Priorité à l'édition en cours de partie et à la recherche dès 6C. Répartition
  proposée des vingt actions existantes entre Édition, Pouvoirs et Labo après lecture de leurs
  définitions. Les seuils de diversité et d'effectifs restent à mesurer en jeu.
- 19/12/2026 — 6A, inventaire de la 5D sur `84ddd91`. Huit captures en français à 1920 × 1080
  avec `Tools/CaptureUI.ps1` et `-Menu`. Contrôles `evo.TestLab start` et `shores` réussis.
- 19/12/2026 — 6A, barre Édition, Pouvoirs, Labo et favoris par asset. Les dix touches restent
  visibles au départ. Geste, rayon, énergie, temporalité, annulation et délai restant sur le relief.
  Compilation, génération des widgets, localisation et parcours français à 1280 × 720 réussis
  (dont les deux tests Labo). Les coûts et la simulation restent ceux de 5D.
- 19/12/2026 — 6A, recensement mondial en lecture seule et aperçu Recherche. Compilation et
  parcours anglais 1280 × 720, à ×100 sur 60 s le solde de −25 correspond à 96 naissances
  et 121 décès. Records échantillonnés depuis le départ ou le chargement. Les cibles provisoires
  (2/100, 4/300, 8/600) ne débloquent rien et restent à étalonner en 6C.
- 20/12/2026 — Direction artistique, premier passage (relief lissé, matériaux, flore Blender, palette,
  planches de créatures). Vérifié par `beauty.txt` (vues sans interface, `evo.Shot <nom> noui`,
  `evo.Sun`) et `render_check.txt` : terraformation reconstruite localement (montagne rocheuse,
  nouvelle côte), carte à cases nettes, `evo.TestCamera` PASSED (empreinte `98e00781` rendue et
  sans rendu). Graine 8919 à 15 min, caméra à 0,6 rayon : 20 594 plantes dessinées, mise à jour
  de la flore 3,8 ms toutes les 0,12 s (boucle 2,5 ms), image 6,1 ms. Simulation inchangée
  (seules les couleurs par défaut des biomes et des fonds marins ont changé dans `UEvoBiomeSet`).
  Défaut corrigé au passage : l'aide `UseOutput` des matériaux lisait le RVB au lieu de l'alpha
  des couleurs de sommet (aussi pour l'opacité de l'aperçu du pinceau).
- 20/12/2026 — Direction artistique, deuxième passage : flore générée dans Unreal (recettes
  `DA_FloraRecipes`, 24 espèces et 59 modèles par Geometry Processing, Blender sorti de la chaîne,
  archive `flora.blend`), variantes et forme par plante dans `DA_Flora`, 20 arbres par case, tapis
  de sol autour de la caméra (`UEvoGroundCoverComponent`), détail et relief fin du sol de près
  (`M_Terrain`), herbe à deux faces (`M_Grass`), eau jade par absorption et réfraction (`M_Water`).
  Vérifié par `beauty.txt` (vues jusqu'au ras du sol) et `render_check.txt` : `evo.TestCamera`
  PASSED (empreinte `2c7a82a7` rendue et sans rendu), cartes à cases nettes. Graine 8919 à 15 min :
  caméra à 0,6 rayon, 25 638 plantes, mise à jour de la flore 3,7 à 4,2 ms toutes les 0,12 s (boucle
  3,1 ms sur 174 216 emplacements), image 4,3 ms ; au ras du sol (0,06), 5 239 éléments de tapis
  reconstruits en 0,8 ms. Simulation inchangée (le rendu ne fait que lire les cases).
- 20/12/2026 : vision des formes du vivant reçue (corps sans pattes, cou et queue de longueur
  variable, squelette et animations procédurales, modèles et animations remplaçables depuis Blender),
  inscrite en chantier transversal et en arbitrage. Aucun code modifié.
- 20/12/2026 : rivage et plantes à nourriture. `M_Water` : profondeur verticale du fond (indépendante de la vue), vagues
  près de la caméra, houle effacée de près ; `M_Terrain` : remontée des vagues, dentelle d'écume, sable mouillé, réglages
  recopiés depuis l'eau ; embruns (`ShoreSpray`, `M_Spray`) ; 9 générateurs de plantes à nourriture et d'embruns
  (`DefaultsVersion` 2 ajoute leurs recettes sans toucher aux autres) ; `evo.ViewShore`, `shore.txt`, comptes par type
  du tapis dans `evo.Visuals`. Vérifié : `render_check.txt` (`evo.TestCamera` PASSED, empreinte `2c7a82a7` rendue et sans
  rendu ; 0,6 rayon : 25 638 plantes, mise à jour 3,3 à 3,6 ms, image 4,8 ms ; au sol : 5 300 éléments en moins de 1 ms),
  `shore.txt` (côte de la case 459, graine 8919 à 15 min : 2 700 à 3 100 éléments dont 200 à 220 embruns, reconstruits
  en 1 ms, image 5,5 à 6,7 ms), `beauty.txt`. Modèles de 145 à 740 triangles. Simulation inchangée.

- 20/12/2026 — Formes du vivant, première étape : plans du corps et leurs compromis. `FEvoBodyPlan` calculé avec le
  phénotype (réglages `FEvoBodyPlanTuning` dans `DA_Genome`), module `Legs` de 0 à 4 paires (0,04 par paire), gènes
  `BodyLength`, `NeckLength`, `TailLength` sans coût propre, `Speed` devenu puissance musculaire, vitesse de base et allure
  par milieu, cachette et affût dans l'herbe, portée des aliments (`GroundReach`, `HighReach`), nage et sous-sol par
  ondulation (`MinUndulation`), règle d'Allen en données, critère morphologique de la spéciation étendu aux gènes de forme,
  apparence transitoire (pattes 0 à 4, cou, tronc et queue étirés, `OffsetGene`, `CrawlHeight`), ligne « body plan » de
  `evo.Creature`, lignes « Bench body plans », `evo.ViewHerd ... legs <paires>`, `bodyplans.txt`, conception
  `Docs/PLANS_DU_CORPS.md`, planche `07_plans_du_corps` construite dans Blender par le module MCP (`body_plans.py`,
  `body_plan_sheet.py`), traductions. Vérifié :
  - compilation UE 5.9, données régénérées, français compilé (515 entrées, aucune manquante) ;
  - `coherence.txt` : compromis 46/46 (`Legs` 0→1 à 3→4 compris), `evo.TestTraits` PASSED ;
  - `bench_reference.txt` : valeurs ci-dessus, rejeu 10/10, temps par pas inchangé. Premier essai écarté : la bouche du
    corps par défaut touchait tout juste le sol (pattes 1,28 contre cou + marge 1,31), toute pousse des pattes coûtait de
    l'herbe et les pattes coûtaient 25 % de plus : population à 30 min 353 au lieu de 520, une graine éteinte. Marge de
    pâture 0,85, coût des pattes et des gènes de forme ramenés : 768, 10/10 ;
  - `evolution.txt` : hérédité, île (1 140 s) et montagne réussies ; la montagne passe sur la graine 8919 (912 s) car la
    graine 1000 garde des paires compatibles des deux côtés de la crête avec le nouveau tirage (141 vetos « pont au sol »,
    message de diagnostic ajouté) ; 16838 et 64352 réussissent aussi (900 et 744 s) ;
  - `TestSaves.ps1` : témoins v2 à v10 chargés, même empreinte `22c32adb` pour les deux dispositions ;
  - `bodyplans.txt` : un animal de chaque forme suivi sur la graine 48514 à 30 min ; avec les pièces actuelles les
    formes restent peu lisibles (octopodes visibles, serpentiformes et longs cous difficiles à distinguer) : le
    squelette est l'étape suivante.

- 20/12/2026 — Formes du vivant, deuxième étape : squelette procédural et animations. `EvoSkeleton::Build` assemble le
  corps depuis `FEvoBodyPlan` (colonne de perles lisses `SM_CreatureBead` qui se chevauchent, tête, pattes à deux os,
  pieds), `FEvoSkeletonLook` dans `UEvoCreatureVisualSet` (proportions, détail, allures, nuances, gènes qui grossissent
  le tronc ou allongent la tête), organes accrochés aux os, pas réglés sur la distance parcourue, IK et pente près de la
  caméra, ondulation, équilibre du bipède, broutage selon la longueur du cou, plané, nage, montée contre le tronc,
  animaux derrière l'horizon non dessinés, profils de la galerie des ancêtres dessinés depuis le plan du corps,
  `evo.ViewHerd ... legs <paires> ground`, ligne « creatures » de `evo.Visuals`, script `skeleton.txt`. Vérifié :
  - compilation UE 5.9, maillages (ajout seul de `SM_CreatureBead`) et données régénérés ;
  - `skeleton.txt` (graine 48514 à 30 min) : serpents ondulants, bipèdes, quadrupèdes, hexapodes et octopodes debout sur
    leurs pattes, nageurs à long cou, animal des cimes, galerie : 232 animaux dessinés près du sol (6 959 perles pour 487
    vus de mi-hauteur), mise à jour 0,8 à 1,9 ms ;
  - `render_check.txt` : `evo.TestCamera` PASSED (empreinte `63f1d31a` rendue et sans rendu), flore inchangée ;
  - simulation inchangée depuis l'étape précédente (seul le rendu et les commandes de développement ont changé) : banc
    de référence non relancé.

- 20/12/2026 — Formes du vivant, troisième étape : pipeline Blender et finition des corps. Dans Blender,
  `creature_pieces.py` modélise 13 pièces (unions douces d'ellipsoïdes maillées par numpy pour les têtes, pieds et
  carapace, tubes pour membres, cornes, griffes, antennes, occlusion cuite dans les couleurs de sommets) et le rig de
  marche `GaitRig` (action `Walk`, un cycle sur 48 images), puis enregistre `creatures.blend` ; `creature_export.py`
  écrit OBJ en repère Unreal, courbes d'allure et manifeste dans `Tools/Art/Creatures`. Dans Unreal, `UEvoCreatureArt`
  (`DA_CreatureArt`, bouton Import From Blender, catégorie `Creatures` du générateur, refait après les données) crée
  `Content/Meshes/Creatures/SM_*` et remplit les apparences : pièces du squelette (`BeadMesh`, `LimbMesh`, `HeadMesh`,
  `FootMesh`), organes (`Part:<nom>`) et courbes `FEvoGaitCurves` (`StanceRatio` réglé sur le pas). Matériau
  `M_CreatureSkin` (masque peau / kératine, occlusion, ventre clair, normale de tube et pente du rayon par donnée
  d'instance). Squelette : colonne en Catmull-Rom, perles fines très chevauchantes près de la caméra, tronc profilé,
  croupe et épaules, cuisses et tibias qui s'affinent, pieds orientés, queue et cou nés à l'épaisseur du tronc, organes
  de la tête replacés sur les nouvelles têtes, tête stabilisée et hochée, orteils, genoux fléchis. Documentation
  `Docs/Art/CREATURES.md`. Vérifié :
  - compilation UE 5.9, matériau et maillages ajoutés, données régénérées, import relu (13 pièces, une allure,
    `StanceRatio` 0,6), script testé en arrière-plan et par le module MCP ;
  - `skeleton.txt` : corps lisses (anneaux et croupes plates disparus), têtes à museau, sabots et pattes, carapace à
    écailles ; restent quelques facettes sur des nageurs très courbés ; 487 animaux et 8 115 perles en 2,2 à 2,8 ms vus
    de mi-hauteur ; une exécution s'est arrêtée sur une perte du périphérique GPU (passe des ombres virtuelles), non
    reproduite à la relance ;
  - `render_check.txt` : `evo.TestCamera` PASSED, empreinte `63f1d31a` inchangée (simulation intacte, banc non
    relancé).
- 20/12/2026 — 6A, reprise après la refonte du vivant. Régénération des 16 widgets pour
  inclure les panneaux et commandes liés au C++. Compilation et lancement réussis, dix captures
  en français à 1280 × 720 avec texte agrandi, contrôles Labo et rives réussis. Les libellés
  d’outils et les noms longs demandent encore une correction.
- 20/12/2026 — 6A, palette jade, compteurs en colonnes, noms longs dans la fiche et l’arbre,
  libellés complets dans la barre. Compilation et 14 contrôles réussis en français 1280 × 720
  agrandi, dont 10 contrôles de géométrie, déplacement, taille, verrouillage, rétablissement,
  ordre des raccourcis, annulation et remboursement, labo et rives. Le journal de test détecte
  aussi les erreurs Slate. Le libellé de chargement en pause reste à élargir.
- 20/12/2026 — 6A, menus harmonisés et boutons de pause élargis. Compilation et génération
  des 16 widgets réussies. 84 contrôles en jeu réussis sur six parcours en texte agrandi
  (FR et EN, 720p, 1080p et 1440p), dont navigation entre onglets, ajout, sélection et retrait
  d’un favori sans écrire dans les préférences. Le script contrôle aussi les dimensions des PNG.
- 20/12/2026 — 6A, effectif de la fiche en direct et mention du dernier relevé dans l’objectif,
  sans changer le calcul de victoire. Masquage des consignes derrière le menu de pause.
  Compilation Win64 réussie, 562 traductions renseignées, aucune manquante. À 720p agrandi
  en français et anglais, le nouveau contrôle vérifie que la fiche de l’unique espèce et le
  bandeau comptent les mêmes individus que la simulation, même en pause après une naissance.
- 20/12/2026 — 6A, [captures de comparaison et protocole](UI/Inventaire.md).
  90 contrôles réussis en texte agrandi sur la planète, 15 par combinaison de langue
  (FR/EN) et de résolution (720p, 1080p et 1440p). Menu principal capturé aux mêmes
  résolutions dans les deux langues. Les six étapes du laboratoire passent
  à 1080p en français, y compris les deux rives, la sauvegarde et le rechargement sur un
  emplacement de test isolé. L’essai sans indication des commandes reste à faire.
- 20/12/2026 — 6A, retour joueur sur la densité de l’interface. Journal raccourci et
  catégorisé, fiche avec raccourcis de défilement Besoins, Biologie et Gènes, altitude
  en tête de case et tendance chiffrée avec sa période. Les cartes se parcourent par
  familles, sans changer le calque affiché tant qu’on n’en choisit pas un. Compilation,
  génération des widgets et 15 contrôles réussis en français à 1280 × 720, texte agrandi.
- 20/12/2026 — 6A, mode Observer, repère de suivi avec génération, énergie et âge,
  outils du labo à côté des réglages et aide adaptée à la sélection. Compilation Win64
  et 18 contrôles réussis à 720p en français agrandi. Nouveaux contrôles des familles de
  cartes, du repère en mode Observer et du défilement vers les gènes. Aucun changement de
  caméra ou de simulation.
- 20/12/2026 — 6A, contrôle après les retours sur la densité. Les 18 vérifications du HUD
  passent dans chacune des six configurations avec texte agrandi (FR/EN, 720p, 1080p,
  1440p), ainsi que les six étapes du laboratoire à 1080p en français. Captures mises à
  jour dans [l’inventaire](UI/Inventaire.md). La validation finale reste au joueur.
- 20/12/2026 — Phases 6 et 7 réécrites avec le propriétaire. But du bac à sable : maintenir et faire
  croître la vie. Arbre de recherche à un choix par palier (gène rendu possible et élément à poser, nœuds
  non choisis toujours disponibles). 6B en trois tranches, palette de l'éditeur en données, fiche de vie
  dans la 6E, musée reporté en 7H. Phase 7 « Évolution ouverte » (7A à 7H) : corps en graphe, animation
  générale, mains, facteurs du monde, sens et perception, lisibilité. Aucun code modifié.
- 20/12/2026 : 6B1 à 6E, première livraison jouable (textes français et captures à suivre avant de
  cocher). Pinceau partagé (élever, creuser, aplanir, lisser, niveau de la mer), aperçu de ce qui est en
  jeu, annuler et rétablir sans délai ; palette en données (climat, sol, plantes, aliments à poser) ;
  arbre de recherche de 25 nœuds et 20 paliers ; chronique (gestes, premières, ères, titres) ; fiche de
  vie et codex ; sauvegarde v12. Vérifié : `edition.txt` 8/8, `research.txt` 3/3, `chronicle.txt` 3/3,
  `TestSaves.ps1` (v2 à v11, dispositions de gènes inversées : même empreinte), 10/10 parties rejouées
  à l'identique. Trois gènes ajoutés (lichen, champignons, cactus) : référence 54,3 / 54,0 / 449,0
  individus ; sur 30 graines avec et sans eux, 5 extinctions dans les deux cas et un écart de population
  de −87 ± 86, non significatif. Arbre joué 150 min avec soins : 16,7 paliers, premier à 4,6 min, écart
  médian 3,1 min ; 60 min sans aucun soin : 6,7 paliers.
- 20/12/2026 : 6B3 et 6F. Départs en données (planète générée, plaine, océan, avec ou sans vie, évolution
  libre, graine), modèles de planètes, trois défis (archipel, long hiver, dernier refuge), bilan et records
  par graine dans la page Partie du livre. Vérifié : `setup.txt` 4/4, `edition.txt` 8/8, `research.txt` 3/3,
  `chronicle.txt` 3/3, `life.txt` 2/2, parcours depuis le menu (`start.txt`). Défis sur 8 graines, sans
  joueur puis avec un joueur simple : archipel 0 et 7 victoires, long hiver 2 et 5 ; dernier refuge 0 et 5
  (objectif relevé à 75 descendants). Corrigés au passage : un défi
  relancé après une victoire était gagné à la seconde zéro ; une partie sur de petites îles pouvait
  commencer sans animal. Rejoués ensuite : référence 54,3 / 54,0 / 449,0, 10/10 rejeux
  identiques, sauvegardes v2 à v11, Labo 6/6, 12 séries de captures (FR/EN, 720p à 1440p, texte agrandi).
  Restent à faire : essais joueur, README et inventaire.
- 20/12/2026 : 7A (A1 à A4), le jeu ne change pas. Témoins gelés à `7f36eec` (`Tools/Fixtures/Witness/7A`, `EvoV12.sav`) :
  après la tranche, 30 graines et 30 rejeux identiques colonne par colonne (`CompareBench.ps1`), 139 corps fixes identiques,
  sauvegardes v2 à v12 relues. Chartes `Content/Charters` (Legs, Temperature prêtes ; ForelimbBud, Noise brouillons),
  validateur `-ValidateEvolution` : 0 erreur, 35/35 contre-exemples refusés. Galerie : 1 000 génomes, 0 pose invalide,
  10/10 poses abîmées refusées, 154 pièces au plus, 56 corps sans foyer. `evo.TestForms` PASSED. Banc des voies :
  `evo.TestPathStats` 6/6, étalonnage 4/4 conforme sur 1000 (fourrure à 0 °C après deux milieux trop froids où tous
  mouraient). Graines réservées 3000 : A = B exact, fourrure +0,49 [+0,35 ; +0,67], mais cuirasse « à confirmer »
  (−0,26 [−0,51 ; +0,06]) et faux désavantage de A = B à tirages séparés (−0,11 [−0,20 ; −0,01]) : effets de ~10 % non
  tranchés à 10 graines × 3 répétitions. Marches actuelles : 3 conformes sur 8 (voir la roadmap). Coûts :
  0,41 ms/pas à 840 individus (climat 0,03, plantes 0,13, créatures 0,23), 0,6–0,7 ms à 2 000 ; phénotype 1 µs ;
  snapshot 1,2 Mo à 795 individus ; rendu en pause 143 / 132 / 93 images/s (orbite, mi-hauteur, sol), ×100 à 2 000
  individus non atteint (×19 à ×29).
- 20/12/2026 : 7B-1 (B1 et B2), graphe héritable du corps et développement (`Genetics/EvoBodyGraph.*`,
  `Docs/PHASE_7_CORPS.md`). Génome : graphe absent par défaut, reconstruit sans tirage depuis `Legs`, `Tail` et `Sensors`,
  donc format v12 inchangé. Développement : volumes, centre de masse, contact, force contre charge, part portée, traction,
  entretien. Plan : ancien calcul au nombre continu de paires porteuses, plus des corrections nulles pour un ancien corps.
  Vérifié : `evo.TestBodyGraph` PASSED, avec 1 068 contrôles, 1 030 anciens corps identiques bit à bit à l'oracle et un
  appui minimal de 1,045 pour un ancien corps. `Witness.ps1 -Name 7B-1` : 30 graines et 30 rejeux identiques
  (`CompareBench.ps1`), 139 corps et articulations identiques (`CompareBodies.ps1`, nouveau). Sauvegardes v2 à v12 relues,
  permutation identique. Validateur 35/35. Banc des voies, marches bourgeon et auxiliaire désormais exécutables :
  - sur 20 graines × 5, en pente rocheuse : bourgeon +0,14 [−0,02 ; +0,31], auxiliaire −0,01 [−0,15 ; +0,17] ;
  - témoin plaine rase : bourgeon +0,37 [−0,02 ; +0,94], auxiliaire −0,26 [−0,46 ; −0,02].

  Premier passage écarté car biaisé : traction sur tout relief, d'où auxiliaire +0,61 avec un témoin à +0,69. Désormais une
  pente compte au-delà de 0,03 d'écart d'altitude. Le sous-bois est inaccessible au corps long (masse ≥ 1, limite 0,95).
  Coûts : 0,43 ms par pas à 840 individus (créatures 0,25, +5 % sur la 7A), individu 2 384 octets, phénotype 1,02 µs,
  snapshot en mémoire 1,58 Mo à 795 individus (génome 956 octets). Compilé dans une copie (`Saved/Phase7B`, sources en
  jonction), l'éditeur du projet étant ouvert.
- 21/12/2026 : 7B-2 (B3, et la partie recherche de B4) : mutations du graphe, viabilité, nouveau banc de référence.
  - Recombinaison par clé (axe d'un parent, `PairsFather`). Mutations de structure par classe, en données, chaque classe
    tirant son sort même verrouillée.
  - Tirage `Legs ±1` supprimé. Viabilité à 5 s de réserve : le plus juste des anciens corps en a 7,4 s, donc 12 s en
    tuait 22 sur 1 030.
  - Cause « Développement » (code 21) : hors du bilan des morts, avec sa propre pression.
  - Bourgeons dessinés. Règle `MinTraction` (creuser avec des membres qui poussent) et nœud « Membres retrouvés »,
    ajoutés aux anciens assets à leur chargement.

  Vérifié :
  - `evo.TestBodyGraph` PASSED : 1 082 contrôles, dont chaque opération, les verrous à tirages égaux, la dormance sur
    10 générations, la recombinaison par clé (≈ 50 %) et une partie sans petit viable (13 conceptions perdues, aucune
    naissance) ;
  - galerie : 1 000 génomes, 0 invalide, après avoir exclu les moignons d'un corps ondulant du contrôle gauche-droite ;
  - recherche 3/3 (test des ordres corrigé : un nœud peut attendre par un prérequis) ;
  - sauvegardes v2 à v12, permutation identique ;
  - traductions : 0 manquante.

  Bancs : nouvelle référence `Tools/Fixtures/Witness/7B` (population 54,5 / 71,6 / 512,2), 30 rejeux identiques, puis
  identiques entre deux révisions. Les 139 corps restent identiques au témoin 7A.

  Voie des pattes (`body_graph.txt`) :

  | Marche | Graines 1000, 20 × 5 | Graines 3000 |
  |---|---|---|
  | Bourgeon en pente rocheuse | −0,04, saturé | +0,01 |
  | Auxiliaire sur sol meuble | +0,05 | +0,22 |

  Aucune n'est tranchée. Coût : 0,52 ms par pas à 954 individus (+18 % par individu sur la 7B-1), phénotype 1,03 µs.
- 21/12/2026 : 7B-3 (B4 et B5) : écart des corps mesuré à la scission (`SplitBodyGap`, sans effet sur la compatibilité),
  graphe des formes ancestrales et des fondateurs pris sur un membre réel, registre de vie avec provenance des paires et
  trace des changements de structure (génome du premier porteur, 256 au plus), `TraceBodyPair` et `evo.BodyChanges`,
  sauvegarde v13.
  Vérifié :
  - `evo.TestBodyGraph` PASSED (1 086 contrôles) : 50 changements enregistrés, 20 paires remontées à leur porteur en
    82 étapes sans ligne brisée, et un monde à huit paires dont une dormante relu à l'identique (empreinte 06601eb0 avant
    et après) ;
  - bancs identiques au témoin 7B (30 graines, 30 rejeux) et 139 corps identiques au témoin 7A ;
  - saves.txt : v13 écrite, relue avec la permutation (même empreinte), v2 à v12 relues ;
  - recherche 3/3 ;
  - écart des corps des scissions du banc : 0,11 et 0,23.
- 21/12/2026 : 7C-1 (C1, C2 et les métriques de C3).
  - Les pattes du graphe sont dessinées à leur place et à leur longueur, jusqu'à huit paires : squelette, pièces,
    portrait, sondes. Une paire seule ne se dresse qu'au bassin, sinon elle tire un arrière couché.
  - Repères de pose (racine, articulation, extrémité, appui).
  - Phase des pas sur le déplacement affiché (un demi-cycle par image au plus).
  - Pieds ancrés près de la caméra (`FEvoFootAnchors`) : retombée en avant sur l'arc d'un virage, pas rapide au lieu de
    glisser hors de portée ou sous le corps.
  - Ventre des corps qui rampent posé sur le sol.
  - Ligne « Bench body graph » (paires par rôle).

  Vérifié :
  - `evo.TestGaits` (podium, `gaits.txt`) : 216/216 dans les seuils, contre 88/216 avant les ancres. Glissement p95 nul
    en arrêt et virage, au lieu de 0,2 à 1,3 longueur de membre ; ventre p95 0 au lieu de 0,067 ; aucune inversion
    gauche-droite ;
  - alertes de portée en pente : 3 à 11 % des genoux au bout de leur portée sur une pente de 25 % ;
  - `evo.TestCamera` PASSED, bancs identiques au témoin 7B ;
  - articulations des 139 corps : seuls les corps sans pattes changent (colonne et tête, nouvelle référence
    `Tools/Fixtures/Witness/7C`) ;
  - galerie : 1 000 génomes, 0 invalide ;
  - `visuals_anchors.txt` (graine 8919, minute 30, 285 animaux dessinés) : mise à jour 2,20–2,41 ms sans ancres et
    2,12–2,22 ms avec, puis près du sol 1,32–1,40 contre 1,41–1,63 ms : écart dans le bruit.
- 21/12/2026 : 7C-2 (partiel) : séquences du podium. `evo.Podium <corps>` donne un corps du podium à un adulte en terrain
  dégagé et le suit. `podium.txt` capture 42 images : quatorze corps, trois images chacun en marche, graine 8919 à la
  minute 5.
  Vu sur les captures :
  - le bipède se tient sur ses deux pieds, équilibré par sa queue ;
  - l'axe long marche sur ses huit paires réparties le long du tronc ;
  - les bourgeons du serpent sont de petits moignons sur les flancs.

  Reste : la montée du grimpeur, les transitions de couche et le coût à effectif égal.
- 21/12/2026 : 7C-2 : passages entre couches, montée complète du grimpeur, coût à effectif égal. `EvoLayerMoves` dessine les
  changements de couche : montée par l'écorce (le corps sur la corde entre sol et tronc, pieds serrés autour du tronc,
  bascule dans la couronne, descente tête la première), bond de cime en cime, terrier, envol et plongée en virage, entrée
  dans l'eau en marchant sur le fond. Avant, tout changement sur place dressait le corps contre un tronc imaginaire. La
  semelle d'un pied posé reste au point du monde ; la nage s'installe progressivement.
  Vérifié :
  - `evo.TestGaits` : 264/264 dans les seuils (48 lignes de passages). En chemin : ventre dans l'angle sol–tronc jusqu'à 1,8
    épaisseur (corrigé par la corde), glissement 0,06 à 0,19 dans l'angle (corrigé en tenant la semelle), ventre du nageur dans
    le fond en plongée 0,26 puis 0,01 ;
  - `podium_moves.txt` (`evo.PodiumMove`, graine 8919) : 160 images, montée, branche, descente, eau, fond, terrier, envol ;
  - bancs : 30 graines identiques au témoin 7B ; articulations des 139 corps identiques au témoin 7C ; `evo.TestCamera` PASSED ;
  - coût : scène v12 de 795 animaux écrite par la version d'avant la 7B, chargée dans les deux. Mêmes animaux et perles
    (197 et 3 388 à mi-hauteur). Médianes 1,14 → 1,39 ms (figé, mi-hauteur), 1,18 → 1,14 (figé, sol), 1,70 → 1,61 et
    1,29 → 1,51 (en partie). Deux surcoûts corrigés : ancres dans l'état de chaque animal (−0,1 ms) et contrôle de couche
    sur chaque marcheur (−0,1 ms). Reste 0,05 à 0,19 ms dans la boucle sur tous les animaux (individu plus gros depuis la 7B).
- 21/12/2026 : 7D-1 : un même membre pour plusieurs usages, et la prise (D1, D2). Chaque paire du graphe a une extrémité
  héritable : doigts (0 à 5), griffe, opposition, dextérité. Course, prise et fouille se partagent la force du membre, et
  l'appui est servi d'abord. La dextérité coûte de la coordination, l'extrémité de la matière ; la course ralentit.
  `EvaluateFoodAccess` est la règle commune du repas, du choix de destination, de la valeur d'un aliment et de la
  performance : les fruits se cueillent plus vite et jusqu'aux derniers, et les tubercules s'arrachent depuis le sol là où
  un terrier pourrait s'ouvrir.
  Le reste :
  - les mutations d'extrémité tirent dans un flux dérivé, sans avancer celui de la reproduction ;
  - nœud « Mains », forme « Préhenseur », sauvegarde v14 ;
  - mains dessinées au bout des bras libres, bipède à mains au podium ;
  - `evo.TestHands`, `evo.TipChance`, ligne « Bench hands ».

  Vérifié :
  - parité : mutations d'extrémité à 0, 30 graines identiques au témoin 7B ; corps et articulations identiques au témoin 7C ;
  - `evo.TestHands` 40/40 ; `evo.TestBodyGraph` PASSED (1 030 anciens corps bit à bit) ; podium 280/280 ; validateur 35/35 ;
    recherche 3/3 ; sauvegardes v2 à v13 relues (permutation au même checksum) ; `evo.FindGlide 64352` trouve un vol (833 s) ;
  - mesures : une patte avant porteuse de dextérité 0,4 prend 0,008 et perd 8,5 % de vitesse. Un bras libre prend 0,018,
    0,060 puis 0,131 (griffe de prise, doigts, pouce) ; avec le pouce, les fruits se cueillent 44 % plus vite et jusqu'à un
    seuil abaissé de 70 % ;
  - nouvelle référence `Tools/Fixtures/Witness/7D` : population 44,9 / 42,0 / 410,6 (7B : 54,5 / 71,6 / 512,2), 30 rejeux
    identiques, 0,167 / 0,167 / 0,202 ms par pas (7B : 0,172 / 0,175 / 0,217) ;
  - témoin sur les graines 3000 : population à 30 minutes de 489 sans mutations d'extrémité et de 553 avec, donc l'écart des
    graines 1000 est le chaos des parties. Dans les deux lots, il y a plus de spéciations avec les extrémités (0,6 → 1,9 et
    0,2 → 1,3), à suivre ;
  - voie membre avant → main : 20 × 5 sur la forêt à fruits hauts. Doigts +0,040 [+0,014 ; +0,070], et −0,027 au témoin sans
    fruits ni tubercules. Griffe de prise +0,011 et pouce +0,005, non tranchés. Graines 3000 : +0,018 / +0,021 / +0,017.
    Les griffes fouisseuses (7A) donnent +0,24 et +0,41.
  - le premier témoin (forêt sans fruits mais avec tubercules) donnait un faux avantage à la griffe de prise, qui extrait les
    tubercules : témoins corrigés, sans fruits ni tubercules.
- 21/12/2026 : restes des tranches 7B à 7D-1. **Équilibre** : un bipède à graphe ajoute à l'ancienne formule de la queue
  l'écart de levier de son centre de masse sur ses pieds par rapport au bipède ancien de mêmes longueurs (`BalanceLever`,
  2,4 d'équilibre par épaisseur, nul pour un corps converti, pris avant le plafond de l'ancienne formule). **Ailes et
  nageoires** : membrane (`Vane`) et palmure (`Webbing`) continues sur chaque paire, dans le budget du membre ; portance et
  poussée en niveaux des modules `Membrane` et `Fins` ; règles de vol et de nage par les membres (`RulesVersion` 3), planage
  par `MinLift` ; mutation dans un flux à part ; recherche par « Planage » et « Eau libre » ; sauvegarde v15 (témoin
  `EvoV14.sav`). **Gestes** : ailes repliées, ouvertes et battantes (`FlyAmount`), palmures qui rament, mains sur l'écorce
  l'une après l'autre et à la bouche au repas. Banc de la voie : verdict « non favorable » pour un témoin dont la borne haute
  reste sous la marge.

  Vérifié :
  - `evo.TestBodyGraph` PASSED (1 030 anciens corps bit à bit) ; `evo.TestHands` 56/56 ; podium 343/343 plus trois lignes de
    gestes (main à 0,16 bras de la bouche puis 0,80 ; mains de 0,35 à 0,85 bras au-dessus de l'épaule ; ailes à 0,33 puis
    0,99 bras d'envergure, battement −0,49 à +0,37) ; corps fixes et articulations identiques au témoin 7C ; validateur 35/35 ;
    recherche 3/3 ; `evo.TestPathStats` 7/7 ; sauvegardes v2 à v14 relues, permutation au même checksum ;
  - mesures : bipède à queue par défaut 0,951, avec bras 0,924, avec mains 0,918, à longue queue 1 ; pattes avant ailées qui
    marchent 1,2 niveau de membrane (vitesse −15 %), libres 2,4 ; pattes avant palmées 0,62 niveau de nageoire, +16 % dans
    l'eau et −15 % au sol ;
  - nouvelle référence `Tools/Fixtures/Witness/7D1b` : population 62,1 / 80,8 / 431,0 (7D : 44,9 / 42,0 / 410,6), 30 rejeux
    identiques, binaire final identique (30 graines) ; coût seul : système des créatures 0,30 µs par individu et par pas
    comme en 7B-1, phénotype 1,13 µs (1,02 en 7B-1) ;
  - voie membre avant → main, marches à trancher. Griffe de prise : graines 1000 à 50 × 5, +0,021 [+0,005 ; +0,037] et
    témoin −0,019 [−0,047 ; +0,011] (non favorable) ; graines 3000 à 50 × 5, −0,010 [−0,042 ; +0,017] et témoin −0,001 : non
    confirmée. Pouce : graines 1000 à 100 × 5, +0,013 [+0,002 ; +0,024], mais témoin +0,019 [−0,014 ; +0,063] ; graines 3000
    à 20 × 3, +0,001 : l'avantage n'est pas propre aux fruits hauts. Tranché : aucune des deux marches ne passe ; leurs effets
    sont de 1 à 2 % et le bénéfice doit être revu (pas la mutation).
- 21/12/2026 : **7D-2 — actions des membres libres et premières historiques** (`Simulation/EvoSimulationActions.cpp`,
  conception dans `Docs/PHASE_7_CORPS.md`). Une action à la fois par animal (`FEvoAction` : approche, prise, transport, repas à
  la main), sauvée en v16 (témoin `EvoV15.sav`). Le stock est débité à la prise, l'énergie créditée à l'ingestion ; ce qui
  tombe (fuite, mort, 60 s sans manger) retourne au stock jusqu'à sa place. Seuls les membres qui ne marchent pas portent
  (`CarryGrasp` exclut désormais les paires au contact du sol). Un parent porte un petit (un seul porteur, pas de cycle,
  compté une fois, hors de portée des chasseurs, posé légalement), tous les déplacements passent par `RelocateCreature`.
  Lutte dans `TryHunt` (± 30 % au plus, payée des deux côtés). Gestes : portée vers le stock, doigts qui se ferment, charge
  devant la poitrine, petit dans les bras, bras en avant dans la lutte. Premières `RegainedLegs`, `Upright`,
  `PrehensileHands` : apparition, première utilisation (après l'apparition) et première transmission, preuves dans le
  registre de vie (témoin, parents, case, pas, mesures, chaîne de la 7B, mères, génome) ; événement `BodyMilestone` ; trois
  premières de plus dans `DA_Chronicle` (réglages par défaut version 1) par la règle générique `Milestone`. Voie
  quadrupède → bipède : marche `FreeHands` (charte des voies, version 5). `evo.Milestones`, ligne « Bench milestones ».

  Vérifié :
  - `evo.TestActions` 51/51 : bilan de l'herbe 27 888,31 = 27 504,32 + mangé 383,98 (dont 22,95 à la main), résidu 0,00004 ;
    deux rivaux prennent 28,2 et 20,0 (poignée de 28,7) ; fuite et mort en pleine prise ; sauvegarde en pleine prise relue au
    même checksum, puis 30 pas identiques à la partie ininterrompue ; petit porté (suit sa case, sa couche, n'est pas
    chassable, relié de nouveau au chargement, posé à sa mort et à son âge, recensement exact) ; une lutte ; mains apparues
    chez #94 (parent #92), transmises, utilisées ; première écrite après le départ de l'événement de l'historique ;
    rechargement sans doublon ; forme dressée enregistrée ;
  - `evo.TestHands` 56/56, `evo.TestBodyGraph` PASSED (1 030 anciens corps identiques à l'oracle), podium 346/346 avec trois
    lignes de gestes (portée à 0,00 bras de la cible contre 0,47 au sol et 1,56 en cime au repos ; charge à 1,15 bras devant
    le tronc ; bras à 0,91 en avant dans la lutte), validateur 35/35, `evo.Events` PASSED, `life.txt` 2/2, `research.txt`
    PASSED, sauvegardes v2 à v15 relues et permutation au même checksum, localisation sans phrase manquante ;
  - parité : premières hors d'atteinte (`bench_witness_nomilestones.txt`), 30 parties identiques bit à bit à 7D1b sur le
    binaire final. Avec les premières, seule la somme de contrôle change (événements). Nouvelle référence
    `Tools/Fixtures/Witness/7D2` : 62,1 / 80,8 / 431,0, 30 rejeux identiques, corps et articulations identiques ; aucune
    action dans ces parties ; forme dressée vue dans 9, 10 et 10 parties sur 10 vers la 4e minute ;
  - coût : créatures 0,049 ms par pas à 170 individus (0,29 µs par individu, 7D1b 0,30), phénotype 1,11 µs, individu 3 352
    octets ;
  - marche FreeHands (bras libres contre phalanges au sol, mêmes extrémités) : graines 1000 à 50 × 5, herbe haute et un
    chasseur +1,42 [+0,17 ; +4,54], plaine rase sans chasseur −0,21 [−0,35 ; −0,05], conforme ; graines 3000 à 20 × 5,
    +0,32 [−0,48 ; +3,83] et −0,13 [−0,45 ; +0,31], même sens non tranché. Premier essai (trois chasseurs, témoin forêt
    dense) : cible effondrée, témoin +0,09 [−0,01 ; +0,25], non conforme ; d'où un chasseur et la plaine rase de la roadmap ;
  - trouvé en passant : `evo.TestChronicle forest` échoue (« the grass that recedes is not told ») avec ou sans les premières,
    donc déjà avec la biologie de la 7D-1 ; l'essai n'avait plus tourné depuis la phase 6. Non traité dans ce lot.

- 21/12/2026 : **7E-1 — champs du monde, cadence, sauvegarde.** Conception `Docs/PHASE_7_MONDE.md`. Sept champs à part des
  facteurs (`Simulation/EvoWorldFields.*`, `EvoSimulationFields.cpp`, réglages `DA_SimulationConfig > World fields`) :
  lumière par couche, vent (ceintures, tourbillons, relief ; fonction pure du pas), météo (fronts datés par la graine),
  bruit émis (marcheurs, cris des actes entendus au pas suivant) et ambiant, odeurs (proie, charogne, partenaire,
  territoire ; transport conservatif sous le vent, demi-vie, lessivage, plafond, plancher), substrat (règles
  `FEvoFoodDriver`, nouvelles grandeurs `Slope` et `Shore`), chaleur ressentie et chaleur des corps ; calendrier. Sauvegarde
  v17 par Id (témoin `EvoV16.sav`), onglet de cartes « Monde » (13 cartes en fin de liste), fiches brouillon dans
  `DA_FieldSenseCharter` (défauts version 2) et contrôle de leur cadence par le validateur. Aucun lecteur biologique.

  Vérifié :
  - `evo.TestFields` 18/18 (`fields.txt`) : conservation 1,9e-6 sur 500 mises à jour ; centre d'une odeur immobile sans
    vent (0,000 case), +5,95 cases en 20 s sous 0,3 case/s et −5,94 vent inversé ; pôles et pentagone ; demi-vie, pluie,
    plafond, plancher ; sauvegarde aux pas 1839 et 1871 (avant et après une échéance de la météo, 123 à 128 cases sous la
    pluie, traces 6 300) : champs relus égaux aux champs sauvés, 25 pas rejoués identiques (champs et biologie) ; ancienne
    sauvegarde sans trace ; geste en pause (pente et sol redessinés, vent à son pas) ;
  - parité : 30 parties et 30 rejeux identiques au témoin `7D2` (`CompareBench` PASSED), corps inchangés ; sauvegardes v2 à
    v16 relues, v17 et permutée à la même somme (`checksum=5efa2712 fields=78896055`) ; `evo.TestActions` 51/51,
    `evo.TestHands` 56/56, validateur 35/35, localisation sans phrase manquante ;
  - coût (`evo.StepCost 2`, graine 8919, minute 30, 170 individus, éditeur ouvert) : premier jet 0,42 ms par pas (p95
    1,25) ; après précalcul des tourbillons et des parts des bords, passe unique des canaux, couches vides non effacées,
    vent tous les 10 pas et odeurs tous les 4 : 0,066 ms (odeurs 0,031, vent 0,010, lumière 0,007, vivants 0,006, météo
    0,005, substrat 0,004). Banc : pas moyen 0,18 → 0,23 ms ;
  - cartes capturées (`fields_maps.txt`) ; planète de test : 122 à 160 cases de pluie, 72 de brouillard, vent moyen 0,18
    case/s (max 0,45), sol des terres : neige 11 %, roche 8 %, sable 16 %, dunes 12 %, boue 1 %, terre 52 %.
- 21/12/2026 : **7E-2 — ce que les vivants lisent des champs, régulation thermique héritée, lecture des cartes.** Conception
  `Docs/PHASE_7_MONDE.md` (section 7E-2). Saisons (soleil incliné de 20°, ciel compris ; pousse et fruits selon la saison de
  la case, moyenne annuelle exactement 1 ; seuil de reproduction relevé en hiver), vent (plané et vol, hauteur
  d'atterrissage, feu poussé sous le vent par `ComputeFireZone`, aperçu du geste compris), météo (vue à la chasse, anneau de
  vue en moins dans le brouillard épais), sol (marche, effort, fouille, durée des pistes, par sol et mélangés par case),
  gène `Thermoregulation` et trait `Regulation` (réponse unique `EvaluateThermal` : activité au froid, entretien centré sur
  les fondateurs, stress du facteur Température, chaleur dégagée ; ajoutés aux génomes plus anciens par `DefaultsVersion`),
  lecture au survol des cartes « Monde » (`DescribeFieldMap`), `evo.Config` sur les réglages imbriqués. Vérifié :
  - `evo.TestFieldEffects` 38/38 (`field_effects.txt`) : plané d'une case en 0,69 / 0,87 / 1,18 s (vent de 0,3 case/s dans le
    dos, calme, contre) ; atterrissage 0,136 plus haut seulement vent dans le dos ; feu de 7 cases +16 sous un vent d'est,
    centre +0,77 / −0,78 case, aperçu = les 23 cases brûlées ; à 61° du cours du soleil, pousse ×0,65 à ×1,35, moyenne
    ×1,0000, jour 100 % en été et 42 % en hiver, réserve ×1,13 en hiver ; même marche sur chaque sol (neige ×0,90, roche
    ×0,97, sable ×0,95, dunes ×0,90, boue ×0,87 ; pistes de 6 s sur roche à 50 s sur neige et boue) ; ectotherme / fondateurs
    / endotherme à −15,5° ressentis : activité 0,70 / 0,85 / 1, entretien −0,45 / 0 / +0,45 par s, bilan riche et froid en
    faveur de l'endotherme, pauvre (froid ou doux) en faveur de l'ectotherme ; jour et nuit à 6° d'écart ; vue ×0,5 dans le
    brouillard ; 13 cartes lues sans rien changer ;
  - `evo.TestFields` 18/18 (rejeux après chargement identiques, l'activité n'est pas sauvée mais recalculée avant toute
    décision), `evo.TestTradeoffs` 50/50, `evo.TestTraits`, `evo.TestActions` 51/51 (l'essai des petits avec mains attend
    désormais un petit de ce parent : un animal d'une partie précédente avait déjà transmis ses mains), `evo.TestHands`
    56/56, sauvegardes v2 à v17 (dispositions inversées : même somme `eaa26b55`), validateur 35/35, traductions 1510/1510 ;
  - nouvelle référence `Tools/Fixtures/Witness/7E2` : 39,3 / 41,8 / 257,6 individus (7D2 : 62,1 / 80,8 / 431,0), 30 rejeux
    identiques, corps et articulations de la 7D2 ; contrôle de parité après le dernier remaniement : 30 parties identiques.
    Le banc de 10 graines trompait : sur 60 graines de 30 minutes, 7E-1 411 en moyenne et 8 extinctions, 7E-2 sans aucun
    effet (seul le gène change les tirages) 391 et 12, 7E-2 complète 402 et 9. Le premier réglage du sol (neige 0,7, boue
    0,65) tuait davantage (269 et 9 sur 30) : pénalités réduites deux fois. À 12 minutes sur 30 graines : 56,0 contre 53,5
    sans effet ;
  - coût (graine 8919, minute 30, 496 individus) : pas complet 0,42 ms, créatures 0,32 µs par animal (0,29 en 7D2), champs
    0,089 ms (odeurs 0,043, vivants 0,016, vent 0,010).
- 22/12/2026 : **7E-3 — flèches du vent, signature de la régulation, leviers du monde.** Conception `Docs/PHASE_7_MONDE.md`
  (section 7E-3). Flèches du vent sur la carte du vent (`UEvoFieldArrowsComponent`, `M_FieldArrows`, liseré sombre) ;
  signature de la régulation sur le corps (`FEvoRegulationLook` : pelage ou peau nue, gonflé au froid, extrémités rougies au
  chaud, `evo.Regulation`, `evo.RegulationLook`) ; leviers : ciel et saisons (outil global, `IsGlobal` / `CancelSettings`,
  décalages `FEvoSkyLevers` pour un soleil et une année continus), vents, météo et sols (pinceaux durables `WindSetting`,
  `WeatherSetting`, `GroundPaint`), grondement, leurre et source de chaleur (`UEvoAction_FieldEmission` par les zones
  d'expérience), sept nœuds planétaires sans capacité, palettes et arbre existants complétés par le générateur, pas de
  source de chaleur dans le long hiver ; sauvegarde v18 (témoin `EvoV17.sav`) et `FEvoPlanetModel` (empreinte d'un modèle
  neutre inchangée). Vérifié :
  - `evo.TestEdition levers` (`levers.txt`, aussi dans `edition.txt`) : sept outils à leur famille ; ciel 35°, jour 3 min,
    année 15 min : soleil 79,40° avant et après, +180,0° en 90 s ; vallée abritée (réglage 0,02, rien hors de la zone
    montrée), 2 542 flèches pour 2 542 cases ventées, aucune sans la carte ; bruine 0,17 puis pluie 0 ; sable 80 % puis part
    des règles exactement retrouvée ; +12,00° ressentis, +3,00 de bruit ambiant, leurre posé ; sept gestes dans la chronique ;
    sauvegarde au milieu puis 30 s : mêmes sommes de biologie et de champs ; modèle avec ses leviers, empreinte neutre
    identique à l'ancienne formule ; avec l'arbre, sept outils verrouillés, la météo ouverte par une colonisation de montagne,
    tout ouvert après deux objectifs ;
  - `evo.TestFieldEffects` 41/41 (signature : tronc ×1,07 pelage, ×0,96 peau nue, ×1,17 au grand froid ; extrémités rougies
    seulement chez qui régule), `evo.TestFields` 18/18, `evo.TestTradeoffs` 50/50, `evo.TestTraits`, `evo.TestActions` 51/51,
    `evo.TestHands` 56/56, `evo.TestBodyGraph` 1086/1086, `edition.txt` et `research.txt` entiers, sauvegardes v2 à v18 (même
    somme `eaa26b55` qu'en 7E-2, dispositions inversées comprises), validateur 35/35, traductions 1608/1608 ;
    `evo.TestResearch locks` et `evo.TestEdition palette` échouaient sans lien avec les leviers (jalon « Quarante habitants »
    atteint en 420 s, `Legs` d'une paire perdue par le graphe, fongivore de troisième génération en deux minutes) : essais
    corrigés pour juger ce qu'ils annoncent ;
  - parité : 30 parties et 30 rejeux identiques à `Tools/Fixtures/Witness/7E2`, corps et articulations identiques ; pas
    complet 0,421 ms à 496 individus (0,422), champs 0,090 ; signature à l'affichage dans le bruit (même partie, 2 000
    animaux en pause : 8,27 / 8,17 / 8,23 ms à l'orbite, 7,71 / 7,82 / 7,81 au sol) ;
  - voie thermique en survie (charte des voies v6, corps nus, `paths_warmth.txt`, 30 min) : sobriété conforme (0,60 → 0,30
    au doux et pauvre : +0,27 [+0,09 ; +0,46] et +0,43 [+0,10 ; +0,87]) ; régulation jamais favorable : au froid avec un
    chasseur, faible −0,15 et −0,03 (−0,33 et −0,26 au doux), intermédiaire −0,07 et +0,04, forte −0,30 et −0,41. Premiers
    passages écartés : à +2 °C les fondateurs (confort jusqu'à −11 °C) ne sentaient aucun froid (faible −0,27) ; à −3 °C sans
    chasseur, faible −0,24 et forte −0,29 (10 × 3). Le compromis thermique reste à reprendre.
- **2026-12-22 — Performances, étape 1 : maillages instanciés hors de l'éclairage indirect.** Mesure de départ à 2 000 animaux
  (graine 8919, minute 30, 1600 × 900) : 103 i/s en orbite à ×1, 28 i/s au sol, 15 i/s au sol à ×100. La carte graphique passait
  88 ms sur 92 à recapturer dans Lumen les cartes des instances réécrites, et le fil de rendu 5 à 19 ms à renvoyer leurs champs de
  distance. Créatures, flore, couvert et particules n'y participent plus (`UEvoInstancedMeshComponent`, réglage
  `bAffectIndirectLighting` par composant, comparaison `evo.IndirectLighting`). Au sol : 35,2 → 5,7 ms à ×1, 64,7 → 24,1 ms à ×100.
  Quatre vues capturées avant et après (`lighting_views.txt`) : luminosité moyenne à 0,5/255 près, seul le vent diffère.
- **2026-12-22 — Performances, étape 2 : créatures dessinées en parallèle.** Poses puis corps calculés par paquets d'animaux sur
  les fils de travail, chacun dans ses tampons, écrits ensuite dans l'ordre des paquets ; ancres des pieds, particules et jeunes
  portés restent sur le fil du jeu. Fantômes des morts : plan du corps calculé une fois (il l'était à chaque image) et rien
  au-delà de l'horizon. Seules les instances montrées, ou qui l'étaient, sont renvoyées. En orbite à ×1 et 2 000 animaux : mise à
  jour des créatures 5,3 → 1,1 ms, fil du jeu 9,1 → 4,1 ms (99 → 206 i/s). Mêmes captures qu'avant (0,13 % des pixels au plus).
- **2026-12-22 — Performances, étape 3 : flore étalée, limites fixes.** La mise à jour de la flore (3 ms d'un coup toutes les
  0,12 s : les pointes) se fait en 12 pas répartis sur les images, stocks des cellules compris. Limites des créatures et de la
  flore fixées à la planète (recalculées de toutes les instances à chaque image auparavant) ; un bloc d'instances déjà affiché tel
  quel n'est plus renvoyé. À ×1 et 2 000 animaux : 219 i/s en orbite, 250 à mi-hauteur, 287 au sol ; 95 % des images sous 4,6 à
  5,3 ms (`frames_quick.txt`). Mêmes captures qu'à l'étape 1 (0,30 % des pixels au plus).
- **2026-12-22 — Performances, étape 4 : le pas de simulation.** Cas d'essai refait : les copies de fondateurs meurent de faim et
  coûtent deux fois moins que de vrais animaux ; `step_cost.txt` prend un monde fertile qui en nourrit 2 000. Sur ce monde, le pas
  passe de 0,95 à 0,73 ms (déjà 0,1 ms gagnée avant cette mesure). Nourritures, plantes, biomes et odeurs par plages de cellules en
  parallèle ; environnement et chaleur de chaque animal préparés en parallèle ; ce qu'un corps tire de chaque aliment gardé avec
  lui (recalculé si une règle change) ; génome et détails du corps rangés à part (un animal occupait 3,4 Ko, tous déplacés à chaque
  mort) ; anneaux de cellules gardés. `BenchParallel.ps1` : témoin en 52 s au lieu de 164, 30 graines et 30 rejeux identiques à 7E2.
- **2026-12-22 — Performances, étape 5 : accès répétés et vérifications en parallèle.** `evo.StepSamples` (`step_samples.txt`)
  relève où passe le temps du pas, fonction par fonction : plus rien ne domine, mais beaucoup de petits accès résolvaient un
  pointeur d'objet à chaque lecture. Copies simples de ces pointeurs, module du vol plané trouvé une fois : 0,73 → 0,69 ms par pas à
  2 000 animaux. `ChecksParallel.ps1` lance les autotests ensemble, sans rendu. Témoin 30 graines et 30 rejeux identiques à 7E2 ;
  139 corps et leurs articulations identiques à 7E2 ; autotests PASSED (actions, champs, effets, mains, marches, graphe du corps,
  cohérence, édition, chronique, famille, recherche, départs) ; anciennes sauvegardes chargées ; `camera_check.txt` PASSED.
- **2026-12-22 — Performances, étape 6 : le temps des pas suit les images.** `TargetFrameRate` (144) et `MinFrameBudgetMs` (2) dans
  `DA_SimulationConfig > Time` : à ×10 et ×100, les pas prennent le temps que l'image laisse libre, `FrameBudgetMs` (9) restant le
  maximum. Les pas eux-mêmes ne changent pas, seule la vitesse atteinte change ; `TargetFrameRate` 0 rend l'ancien réglage.
  Monde fertile, 1 997 animaux, 1600 × 900 : ×1 à 234 / 265 / 285 images par seconde (orbite, mi-hauteur, sol) ; ×100 demandé à
  159 / 159 / 161 images par seconde, vitesse atteinte ×41 à ×50.
- **2026-12-22 — Performances : rapport.** `Docs/PERFORMANCES.md` (avant / après, goulots, corrections, complexité, ce qui bloque
  encore, décisions à prendre) et annexe `PERFORMANCES_METHODES.csv` (1 129 méthodes, `Tools/MethodInventory.js`). Avant et après
  mesurés dans le même monde à 1 997 animaux : ×100 de 39 à 159 images par seconde en orbite et de 12 à 161 au sol ; pas de 1,09 à
  0,69 ms. ×100 n'avance qu'à ×41–×50 réels : case de la roadmap laissée ouverte.
- **2026-12-22 — Nettoyage du code et plan du fil de simulation.** Douze fonctions C++ sans appel retirées, une seule formule de distance
  génétique (`FEvoGeneScales`), une seule lecture des repas (`EvaluateMeal`), `UpdateCreatures` (400 lignes) découpée en dix parties nommées,
  `frames_profile_fast.txt` fondu dans `frames_profile.txt`. Vérifié : 30 graines et 30 rejeux identiques à 7E2, 139 corps et articulations
  identiques octet pour octet, autotests et sauvegardes réussis ; pas à 0,69–0,70 ms pour 1 997 animaux, comme avant. Plan écrit, non codé :
  `Docs/PLAN_FIL_SIMULATION.md` (×85 à ×95 réels attendus à ×100, estimation).
- **2026-12-22 — Décisions sur les performances.** Fluidité avant vitesse, pas d'éclairage par rebond des plantes et des créatures, interface
  redessinée à chaque image, plan du fil de simulation reporté. Réglages déjà en place : aucun code changé. Performances et nettoyage passent
  sur `main`.
- **2026-12-22 — Images isolées de 10 à 15 ms expliquées et corrigées.** Trace Unreal Insights : toutes les 0,35 s, le terrain renvoyait d'un bloc
  tous ses sommets pour rafraîchir ses couleurs ; à ×100, le budget des pas ajoutait une troisième image lente. Envoi étalé sur 0,2 s
  (`ColorRefreshSpread`), morceaux inchangés non renvoyés, ombres non refaites, budget insensible à un retard isolé. Même session :
  image la plus lente sur cent de 11,4–11,8 à 5,6–5,8 ms à ×1 et de 12,8–13,9 à 8,6 ms à ×100. Vérifié : 30 graines et 30 rejeux identiques à 7E2,
  `evo.TestCamera` réussi, captures (relief modifié, carte, sol) identiques à l'ancien code au bruit près. `evo.FrameCost` affiche la part
  d'images de plus de 9 ms et ne compte plus la préparation du monde.
- **2026-12-22 — Interface, étape 0 : préparation du premier lot.** Branche `interface/lot-1`. Note de passation, 25 planches et fiches, inventaire
  et code de l'interface lus. Références « avant » : 42 captures (`Saved/UI/avant-lot-1`), coût à 2 000 animaux, 1600 × 900 : 3,96 à 4,05 ms par image
  (`frames_ui.txt`), 4,06 / 4,09 / 3,83 ms en orbite, à mi-hauteur et au sol (`frames_quick.txt`). `evo.CheckUI maps` échoue déjà sur `main` : il attend
  trois familles de cartes, la 7E en a ajouté une quatrième.
- **2026-12-22 — Interface, étape 1 : les neuf bugs de la note.** Pause, touches, objectif, bandeau, inspecteur et planète morte reproduits d'abord par des
  contrôles (13 échecs attendus sur l'ancien code) ; sauvegarde, titres et arbre corrigés d'après la cause lue ou vue en jeu. Échap met le moteur en pause (`SetGamePaused`), seule l'action Annuler répond encore : onze touches et gestes essayés menu
  ouvert ne changent rien, les mêmes agissent menu fermé ; deux captures à 2,5 s d'écart ne diffèrent plus que du lissage (0,4 % des pixels, 5
  niveaux sur 255 au plus, contre 24 % et 51). Quitter, recommencer (menu et livre) et « Avant la transformation » sauvegardent d'abord ; disque
  refusé, on reste et le menu le dit. Titres d'annonce d'après l'événement, bandeau devant les fenêtres, « Membres retrouvés » choisi depuis la
  page (7 nœuds sur 33 étaient hors cadre). `interface.txt` 33 contrôles, `interface_leave.txt` 10, `ui.txt` 21 (`maps` réparé), livre 8, labo 6 ;
  banc identique à `7E2` (30 graines) ; édition, recherche, chronique, vie, départs : 21 verdicts sans échec. Widgets sans retouche à la main :
  arbres exportés (`-Inspect`, 2 015 lignes) identiques avant et après régénération.
- **2026-12-22 — Interface, étape 2 : le socle du style « Verre ».** Data Asset `DA_UIStyle` (couleurs, tailles, rayons, police) lu par le
  générateur et par les widgets C++. Police Jost 3.7, trois graisses prises au dépôt officiel d'Indestructible Type avec la licence OFL ;
  accents, guillemets et chiffres vérifiés, flèches prises dans la police de secours du moteur. 87 pictogrammes des planches en fichiers `.svg`
  (`Tools/Art/Icons`), lus par nanosvg : les 290 lignes de formes codées en dur disparaissent, les 44 outils ont chacun le leur (six en
  empruntaient un). Vitre, boutons, onglet, curseur et jauge (`UEvoTrack`), touche : comparés à la planche `Composants` sur `WBP_Components`.
  Flou de trois vitres grandes comme celles du HUD, 2 000 animaux, 1600 × 900 : carte graphique 2,83 → 2,89 ms, image 3,62 → 3,70 ms : gardé.
  Contrôles : interface 33, retour 10, ancien HUD 21, livre 8, labo 6.
- **2026-12-22 — Interface, étape 3 : portraits 3D et petite planète.** Portraits : un vrai animal, l'adulte le plus proche de la moyenne de son
  espèce, assemblé comme sur la planète et photographié dans une scène à part (lumière constante, 256 px) ; une photo par image au plus, 0,2 ms du
  fil de jeu, reprise seulement si l'apparence de l'espèce a bougé de 12 %. Petite planète : globe orienté comme la caméra, carte peinte sur un
  autre fil (3 ms ; la côte est celle du relief affiché), un point par troupeau, cadre de ce que montre l'écran, clic pour s'y rendre. Coût avec dix
  espèces vivantes, 33 troupeaux et 2 000 animaux, 1600 × 900 : sans interface 3,50 et 3,55 ms par image, avec la ligne du bas, les dix portraits
  et la petite planète 3,59 et 3,71 ; pire image 5,2 ms en reprenant les dix photos. L'ancien HUD prend 0,4 à 0,7 ms du fil de jeu, les nouvelles
  pièces rien de mesurable. Contrôles `interface_portraits.txt` 10 ; anciens contrôles d'interface 78 ; banc identique à `7E2` ; `evo.TestCamera`
  réussi. Corrigé en route : première photo sombre (ombrages pas encore prêts : reprise peu après), cadre centré sur l'aplomb de la caméra au lieu
  du sol regardé (8° d'écart près du sol).
- **2026-12-22 — Interface, étape 4 : le HUD au repos.** Deux bords et le monde au milieu. En haut : objectif (une ligne, un nombre, une jauge), saison du lieu
  regardé et vitesses, recherche avec son point, menu. En bas, une ligne de 124 px : portraits des espèces avec leur nombre et leur tendance, braise
  en danger, « + n » au-delà de cinq ; énergie, six familles, lentilles, petite planète. Un portrait ouvre une petite carte : où vit l'espèce, comment
  elle va, « Y aller », « Fiche ». Rester sur un élément l'explique. Mode Observer sur P et dans la pause. Journal, recensement, inspecteur et
  disposition retirés de l'écran : nom modifiable, gènes, courbe, confort, aliments, chasse, écologie et migrations sont sur la page de l'espèce ; records,
  dernière minute et défis bonus sur la page Partie. Observations ajoutées à la simulation : année et saison en mots, continues quand un levier
  change la durée de l'année (l'année sautait). Contrôles : `interface_hud` 40, `interface_species` 10 (aussi en 4:3, 21:9, 720 et 1440, anglais, grand texte),
  `interface` 33, retour 10, `ui.txt` 21, livre 8, labo 6, portraits 10. Ils ont attrapé un conseil posé sur la carte et un objectif lu une image
  avant les espèces à ×100. Coût dans la même partie, dix espèces et 2 000 animaux : 0,11 à 0,14 ms par image de plus que sans interface, 0 à 0,2 ms
  du fil de jeu (ancien HUD : 0,4 à 0,7) ; `frames_ui.txt` 4,05 à 4,07 ms contre 3,95 à 4,05 avant, dans le bruit d'une séance à l'autre. Banc identique à
  `7E2` (30 graines) ; édition, leviers, recherche, chronique, vie, départs et champs sans échec.
- **2026-12-22 — Interface, étape 5 : la barre d'outils et les leviers.** Un plateau de 1120 × 114 px posé sur la ligne : les outils d'une famille, puis les réglages de
  l'outil pris, à la même place et à la même taille. Deux chiffres mènent à chacun des 44 outils. Près de la zone visée, un anneau, un fil et une carte :
  avant et après sur une échelle, les espèces qui vivent là et combien d'animaux la valeur visée dépasse, ce qui peut suivre. La lentille utile vient avec
  l'outil et repart avec lui ; une carte choisie entre-temps reste. Ciel et saisons : la caméra recule, l'axe se tourne à la souris, l'année qui vient montre la
  pousse de l'herbe des pôles à l'équateur. Zone d'essai : le lieu d'abord, puis la question (froid, sans chasseurs, plus rien ne repousse, à ma façon). La Météorite
  annonce le cratère qu'elle creusera vraiment (même calcul que l'impact), les cases noyées et les animaux dessous. Anciens `WBP_PowerBar`, `WBP_PowerButton`, `WBP_Slider`
  et favoris retirés ; conseils du niveau réécrits sans les anciennes touches. Contrôles : `interface_tools` 55 (16:9, 4:3, 720 en anglais, grand texte), `interface_locked` 8,
  `interface` 34, `interface_hud` 41, `interface_species` 10, `ui.txt` 21, livre 8, labo 6 ; édition, leviers, recherche, chronique, vie et départs sans échec ; banc
  identique à `7E2` (30 graines). Ils ont attrapé un texte de tuile réduit à zéro, l'axe sous la saison et l'étiquette de l'axe sur la carte de l'année en 4:3. Coût, 2 000 animaux :
  3,62 ms par image sans interface, 3,82 à 4,19 plateau ouvert, 3,85 à 4,16 outil en main ; aucune image au-delà de 6,94 ms.
- 2026-12-22 (soir) · Interface, étape 6 : trouver et rencontrer. Un clic sur un portrait allume l'espèce (repère par troupeau, carte au bord pour les animaux hors de vue), un second
  clic ou Tab mène au troupeau suivant ; quatre recherches (Affamés, Jeunes, Chasseurs, Au hasard) y vont et ouvrent la carte. L'animal sous la souris est celui qu'on voit, plus le
  premier de la case : son nom au survol, sa carte au clic (envie, trois besoins, proches, fiche, suivre), reliée par un fil, anneau à ses pieds ; elle attend au bord s'il sort du
  cadre et se ferme avec la cause s'il meurt. Ancienne étiquette de suivi et `WBP_SpeciesCard` retirées. Contrôles : `interface_find` 39 et `interface_animal` 26 (16:9, 4:3, 720 en
  anglais, grand texte), `interface_hud` 42, `interface_tools` 55, `interface` 34, `interface_leave` 10, `ui.txt` 21, livre 8, labo 6 ; édition, leviers, recherche, chronique, vie et
  départs sans échec ; aucun fichier de `Simulation/` touché. La mesure à 2 000 animaux a montré qu'une espèce étendue à tout un continent ne faisait qu'un troupeau, au milieu
  parfois en mer : leur taille est maintenant bornée. Coût : 4,07 ms par image au repos contre 4,10 espèce allumée ; 3,74 sans interface contre 3,83 animal suivi avec sa carte.
- **22/12/2026, interface, étape 7 : lentilles et nouvelles.** Les 37 cartes du monde sont rangées en quatre familles sur le plateau (`DA_Lenses`), avec une légende aux couleurs exactes de la planète, la
  tolérance de chaque espèce posée sur l'échelle, et chaque lieu lu en une phrase, trois jauges, ses aliments et les espèces qui pourraient y vivre (90 animaux sur 109 vivent bien là où la carte le dit). Les
  événements sont racontés en trois tailles par `UEvoNewsSubsystem` : grande annonce avec l'animal entier en 3D, fil de vignettes, ligne ; ils sont plantés dans le monde et un clic y mène. Plus aucun
  numéro de case dans le journal. Contrôles : `interface_lenses` 29 et `interface_news` 36 (16:9, 4:3, 720 en anglais, grand texte), et `interface_hud` 42, `interface_tools` 55, `interface_find` 39,
  `interface_animal` 26, `interface` 34, `interface_leave` 10, `ui.txt` 21 ; édition, leviers, recherche, chronique, vie et départs sans échec ; aucun fichier de `Simulation/` touché. À ×100, six secondes
  donnent 3 grandes annonces, 30 vignettes et 36 lignes : jamais plus de trois vignettes et une annonce à l'écran. Trouvé en chemin : la photo d'une première montrait l'adulte typique, donc quatre pattes
  pour « premier corps à deux pattes » ; c'est maintenant l'individu lui-même. Coût à 2 000 animaux : 4,16 ms par image au repos, 4,14 sous une carte, 4,14 avec les nouvelles, 3,88 sans interface.
- **22/12/2026, interface, étape 8 : la pause en Verre.** Échap cache l'interface, ôte ses couleurs au monde et le floute ; le menu tient dans une colonne à gauche. Une question précède tout ce qui change de
  monde (recommencer, dernière sauvegarde, monde d'avant), avec ce qui sera gardé et où ; Échap ramène au menu. Trouvé en chemin : « Avant la transformation » rendait l'ancien monde, puis la sauvegarde
  automatique effaçait celui qu'on venait de quitter ; les deux mondes changent maintenant de place (écrit à part d'abord, rien n'est perdu si le jeu s'arrête entre les deux). Espace : « Le temps est arrêté »
  à la place de la saison et un liseré autour de l'écran. Contrôles : `interface_leave` 21 (disque qui refuse, aller et retour entre les deux mondes) et `interface_hud` 47, en 16:9, 4:3, 720 en anglais et
  grand texte ; toutes les autres suites repassent ; sauvegardes des anciennes versions relues ; sauvegardes du joueur inchangées.
- **22/12/2026, interface, étape 9 : clore le premier lot.** Retirés : le journal permanent et sa ligne, après l'inspecteur, la barre d'outils, le curseur et le panneau des cartes. README, inventaire, CLAUDE.md et
  note du chantier décrivent le nouvel écran ; une capture par planche dans `Docs/UI/Lot1` (`interface_boards`). `ui.txt` passe en français et en anglais, à 720, 1080 et 1440, en texte normal et grand (252
  contrôles), avec le livre, le menu et le labo ; les onze suites `interface_*` passent (315 contrôles). Coût, seul sur la machine : 3,73 à 3,85 ms par image contre 3,95 à 4,05 avant le lot. `camera_check` réussi, banc identique à
  `7E2` sur 30 graines, sauvegardes du joueur inchangées. Reste au propriétaire : jouer dix minutes à la main et confirmer les choix par défaut.
- **22/12/2026, interface, étape 2.1 : l'animal en grand.** Le corps des photos n'est plus un collier de perles : les mêmes volumes (colonne, hanches, os) sont fondus en une seule peau (`EvoStillBody`), avec l'ombre des creux ; yeux,
  lèvres et becs sans facettes. On photographie maintenant un corps gardé par les registres (premier de l'espèce, forme ancestrale) comme un vivant, en grand, posé sur un sol, et plusieurs formes à la même échelle. Trouvé en
  chemin : une première version en tube se déchirait au garrot et bloquait le jeu 10 ms par photo ; la peau se fait maintenant sur les autres fils (0,05 s pour un corps, 0,02 s pour une tête), 2 ms du fil du jeu par grande photo.
  Contrôles : `interface_large` 5, `interface_portraits` 10, `interface_news` 36, `interface_boards` 10, `interface_hud` 47, `interface_species` 10, `interface_animal` 26, `interface_find` 39. Coût à 2 000 animaux : 3,34 ms par image
  avec la page de l'animal comme sans interface, 5,8 ms au plus quand toutes les photos sont reprises d'un coup. Aucun fichier de `Simulation/` touché ; sauvegardes du joueur inchangées (empreintes).
- **22/12/2026, interface, étape 2.2 : les noms et la fiche de l'animal.** Chaque animal porte un nom calculé à partir de son numéro (13 648 noms différents pour 20 000 animaux, 9 lettres au plus), le même sur sa carte, au survol, dans
  les nouvelles et les fiches ; rien dans la sauvegarde. Sa fiche remplace la page du livre : l'animal en grand, puis sa vie, son corps, sa famille, son milieu, en mots, et tout le détail de l'ancien niveau Expert derrière « Montrer les
  chiffres ». Trouvé en chemin : ajouter un réglage au milieu des entrées du matériau des portraits le cassait, et tous les ronds du jeu étaient vides sans qu'aucun contrôle ne le dise ; un matériau qui ne compile pas fait maintenant échouer
  la série. Contrôles : `interface_sheet` 24 (1080, 720 en anglais, 1440, 4:3, grand texte), et sans échec `interface` 34, `interface_leave` 21, `interface_hud` 47, `interface_species` 10, `interface_animal` 26, `interface_find` 39,
  `interface_tools` 55, `interface_lenses` 29, `interface_news` 36, `interface_locked` 8, `interface_portraits` 10, `interface_large` 5, `interface_boards` 10, `ui.txt` 21, livre 7, labo 6, vie, chronique et départs. Banc identique à `7E2` (30 graines).
  Coût à 2 000 animaux : 3,62 ms par image sans la fiche, 3,52 à 3,62 avec. Sauvegardes du joueur inchangées (empreintes).
- **23/12/2026, interface, étape 2.3 : la page de l'espèce.** Un vrai animal en grand, leur nombre au fil des ans avec les grands moments plantés sur la courbe, ce qui pèse sur eux, ce qu'ils mangent, ce qui a changé depuis le premier jour ;
  tout ce que l'ancienne page mesurait reste derrière « Montrer les chiffres ». Les pages s'enchaînent et reviennent d'un pas. Anciens `WBP_GeneBar` et `WBP_Graph` retirés, le codex n'est plus qu'une liste. Trouvé en chemin : un plantage venu de
  l'étape 2.1 (recommencer pendant qu'une photo se prépare : le monde photographié n'existait plus), corrigé et rejoué par `interface_portraits` (quatre mondes de suite) ; un animal qui se pose sur le ventre était photographié minuscule ; la carte de
  l'animal, plus haute depuis qu'elle porte un nom, passait sous le bandeau de pause en grand texte. Contrôles : `interface_kind` 19 (1080, 720 en anglais, 1440, 4:3, grand texte), `interface_leave` 21 dans les cinq formes, et sans échec
  `interface` 34, `interface_hud` 48, `interface_species` 10, `interface_animal` 26, `interface_find` 39, `interface_tools` 55, `interface_lenses` 29, `interface_news` 36, `interface_locked` 8, `interface_portraits` 11, `interface_large` 5,
  `interface_sheet` 24, `interface_boards` 10, `ui.txt` 21, livre 7, labo 6, vie et départs. Coût à 2 000 animaux : 3,99 ms par image sans page, 3,84 à 3,88 avec celle de l'espèce. Aucun fichier de `Simulation/` touché ; sauvegardes du joueur inchangées.
- **23/12/2026, interface, étape 2.4 : l'arbre de la vie.** Toute une lignée couchée dans le temps, une branche par espèce, épaisse selon leur nombre, sans qu'aucune en croise une autre (200 arbres au hasard, 4 231 espèces : 0 croisement) ; ce qui les
  a séparées, comment les disparues ont fini, et trois formes à la même échelle pour raconter le chemin. L'ancienne galerie et ses profils en 2D sont retirés. Trouvé en chemin : un pinceau sans texture ne dessine rien, sans erreur (les branches, et le fond
  sous la courbe de la page de l'espèce, manquaient) ; un contrôle compte maintenant les triangles envoyés. Contrôles : `interface_tree` 17 (1080, 720 en anglais, 1440, 4:3, grand texte) ; sans échec `interface` 34, `interface_hud` 48, `interface_leave` 21,
  `interface_news` 36, `interface_kind` 19, `interface_animal` 26, `interface_find` 39, `interface_lenses` 29, `interface_species` 10, `interface_boards` 10, `ui.txt` 21, labo 6, vie, chronique. Coût à 2 000 animaux, seul sur la machine : 3,78 ms par
  image sans page ; fiche de l'animal 3,70 à 3,73, espèce 3,72 à 3,74, arbre 3,76. Aucun fichier de `Simulation/` touché.
- **23/12/2026, interface 2.5, la comparaison.** Page `WBP_ComparisonPage` : deux lieux photographiés face à face, la phrase du résultat, une colonne de lignes triées par écart (les treize lignes de l'ancien panneau, plus les aliments et les gènes), « Garder ce
  résultat » dans la chronique, et l'offre des colonies jumelles quand il n'y a qu'une population. `ComparePopulations` rend en plus ce qui sépare les deux groupes, la case où ils sont le plus nombreux et l'un d'eux (observation seule). `UEvoPhotoSubsystem`
  photographie le monde derrière une page : deux photos en 1,2 s, image la plus longue 80 à 280 ms, cachée par la page ; la caméra revient au même endroit (contrôle `spot`). Trouvé en route : un animal photographié pouvait être ailleurs une demi-seconde plus tard,
  ou perché dans un arbre ; le cadrage le suit maintenant à chaque image. Banc contre 7E2 : identique (30 graines). Contrôles : `interface_compare` 22 dans cinq formes d'écran ; sans échec `interface` 34, `interface_hud` 48, `interface_leave` 21, `interface_news` 36,
  `interface_kind` 19, `interface_tree` 17, `interface_boards` 10, `ui.txt` 21, labo 6. Sauvegardes du joueur inchangées (empreintes).
- **23/12/2026, interface 2.6, clôture du lot 2.** `interface_boards2` refait les sept planches du lot dans un même monde (graine 8919, 70 minutes) : 12 contrôles, sans échec dans onze formes (français et anglais, 720, 1080, 1440, 4:3, texte normal et grand). Sans échec aussi :
  livre 7 (normal et grand), menu, labo 6, `interface_sheet` 24, `interface_animal` 26, `interface_find` 39, `interface_species` 10, `interface_portraits` 11, `interface_locked` 8, `interface_tools` 55, `interface_lenses` 29, `interface_large` 5, vie, chronique, départs.
  `TestSaves.ps1` : versions 2 à 17 relues. `camera_check.txt` : PASSED. Coût seul sur la machine, 2 000 animaux : fiche 3,71 et 3,78 ms par image, espèce 3,83, arbre 3,83, comparaison 3,84.
- **23/12/2026, interface 3.1, le cadre du livre et l'arbre de recherche.** `UEvoBookWidget` devient une page à quatre onglets ; `UEvoResearchViewWidget`, `UEvoGrove` (ciel, horizon, 22 fibres) et `UEvoResearchNodeWidget` remplacent l'arbre qu'il fallait faire
  défiler. `FEvoResearchNode` porte sa place, son signe, son prix et ses raisons (asset version 4) ; `EvoResearchTell` compte forêts pleines de fruits, chasseurs au sol, animaux dans le gel. Les trois autres onglets gardent leur ancien contenu dans le nouveau cadre
  jusqu'aux étapes 3.3 à 3.5. Contrôles : `interface_research` 14 (1080, 720 en anglais, 4:3, grand texte), livre 7, `interface` 33 (le contrôle du défilement n'a plus lieu d'être), `interface_hud` 48, `interface_leave` 21, `interface_news` 36, `ui.txt` 21, labo 6, vie,
  chronique, départs. Coût seul sur la machine, 2 000 animaux et dix pistes ouvertes : 3,82 ms par image, 3,94 sans page. La recherche elle-même n'a pas changé : `Simulation/` ne gagne qu'une lecture rendue publique (`CarriesTrait`).
- **23/12/2026, interface 3.2, un palier atteint.** Deux pages : `UEvoIdeasPageWidget` (trois idées, de branches différentes, chacune avec la photo d'un lieu ou d'un animal qui la justifie : trois photos en 1,7 à 1,9 s, la caméra du joueur revient à sa place) et
  `UEvoOpenedPageWidget` (ce qu'une piste rend possible, « Me prévenir à la première naissance »). Le contrôle `asked` simule jusqu'au premier porteur et vérifie que l'annonce montre ce nouveau-né. Contrôles : `interface_ideas` 15 dans cinq formes d'écran ;
  sans échec `interface_news` 36, `interface_hud` 48, `interface_leave` 21, `interface_research` 14, `interface_locked` 8, livre 7, `ui.txt` 21.
- **23/12/2026, interface 3.3, la chronique.** `UEvoChronicleViewWidget` et `EvoChronicleTell` : collines des populations, ères, moments plantés, récit d'un geste et de ses suites avec les trois certitudes de la simulation. La phrase d'une sécheresse était trompeuse
  (« l'air est plus humide », le lieu s'en remettait) : les deux temps sont dits. Contrôle `history` : les collines finissent au nombre d'animaux vivants, les 95 moments d'une partie de 53 minutes se racontent tous, une carte est aussi sûre que la donnée, lire ne
  change pas le monde. Contrôles : `interface_chronicle` 16 dans cinq formes d'écran ; sans échec `interface_news` 36, `interface_kind` 19, `interface_hud` 48, `interface_leave` 21, `interface_research` 14, laboratoire 6, livre 7, `ui.txt` 21, `chronicle`, `life`,
  `setup`. Coût avec 2 000 animaux : 3,71 ms par image, contre 3,86 sans page. Sauvegardes du propriétaire identiques.
- **23/12/2026, interface 3.4, la collection.** `UEvoCollectionViewWidget` et `EvoCollectionTell` : une case par espèce (cinquième cadrage du photographe, 480 × 352), les héros de toute la planète, les vingt premières fois. Bug du jeu corrigé : `UpdateResearch` ne recomptait
  les espèces vivantes qu'avec la recherche active ; en évolution libre, la première fois « trois espèces » n'arrivait jamais. Banc : toutes les colonnes de vie identiques à `7E2`, 10 empreintes changent (un événement de plus) ; avec cette première fois hors d'atteinte, 30
  parties sur 30 identiques. Nouvelle référence `Tools/Fixtures/Witness/I34`. Contrôles : `interface_collection` 16 dans cinq formes d'écran (chaque espèce a sa case une seule fois, un héros est le meilleur, une page au repos ne reprend aucune photo) ; sans échec
  `interface_chronicle` 16, `interface_kind` 19, `interface_hud` 48, `interface_leave` 21, `interface_large` 5, `chronicle`, `life`. Coût avec 2 000 animaux : 3,93 ms par image, contre 3,98 sans page.
- **23/12/2026, interface 3.5, votre planète.** `UEvoPlanetViewWidget`, `EvoGameTell`, `EvoNames::OfPlanet` (3 056 noms sur 20 000 graines, aucun mot, aucun prénom, aucun bégaiement). La caméra recule derrière la page et revient à sa place ou à l'animal suivi. Bilan 40/39 : le
  but garde le nombre du jour où le défi s'est décidé ; un défi perdu puis rechargé n'atteint plus son but (nouveau contrôle dans `evo.TestSetup rules`). Les anciennes pages de texte du livre sont supprimées ; un script a ses emplacements de sauvegarde à lui, un jeu par
  lancement, effacés à la fin. Contrôles : `interface_planet` 19 dans cinq formes d'écran ; sans échec `interface_chronicle` 16, `interface_collection` 16, `interface_sheet` 24, `interface_kind` 19, `interface_tree` 17, `interface_compare` 22, `interface_news` 36, `interface_hud` 48, `interface_leave` 21, `interface_locked` 8, `setup` 4, livre 7, laboratoire 6, `ui.txt` 21, `life`. Sauvegardes du propriétaire identiques.
- **23/12/2026, interface 3.6, clôture du lot 3.** Script `interface_boards3.txt` (une capture par planche, graine 2026, douze espèces). Chronique corrigée : 48 portraits au lieu de 14, une coïncidence n'ouvre plus la chaîne des suites d'un geste, petits titres des ères sur trois rangs. 27 passages
  sans échec avant ces corrections, puis la chronique, la recherche, les idées et les planches dans toutes les formes. `TestSaves.ps1` relit les versions 2 à 17, `camera_check.txt` confirme que le dessin ne change pas la simulation, le banc est identique à `I34` sur 30 parties. Coût, seul sur la machine, avec 2 000 animaux : 3,98 ms par image sans page, 4,25 recherche, 3,94 chronique, 3,91 collection, 4,66 votre planète (le monde entier est à l'écran).
- **23/12/2026, interface 4.1, plusieurs planètes et leurs moments.** Un fichier par moment, écrit à côté, relu, renommé ; liste en deux exemplaires, refaite si elle manque ; anciennes parties copiées une fois, jamais écrites. `evo.TestPlanets` : jeu coupé à sept étapes, disque plein ou qui refuse, ancien
  fichier tronqué, rotation, corbeille, écriture sur un autre fil, moments qui se gardent seuls, refus dit une seule fois. Vrai lancement dans un dossier à part avec des copies (`Tools/PlayCopy.ps1`) : rien de touché, rien copié deux fois, monde de la fermeture retrouvé à l'identique. À-coup sur 44,5 Mo : 0,6 ms sur le
  fil du jeu (une demi-seconde avant). Aperçu d'une planète : identique texel par texel à celle du jeu sur huit départs, 4 ms par changement. Version 19 : les versions 2 à 18 se relisent aux mêmes empreintes, et un monde remis en place continue au bit près (écart ancien corrigé). Banc identique à `I34` (30 parties).
  Sur un écran étroit, l'annonce descend sous un but de trois lignes. Coût inchangé avec 2 000 animaux : 3,99 ms par image. Sauvegardes du propriétaire identiques.
- **23/12/2026, interface 4.2, mes planètes et le chargement.** Page des planètes gardées et de leurs moments (pause, menu, collection), écran de chargement avec l'image du monde quitté et une phrase de son histoire, lecture sur un autre fil, arrivée au même point de vue, « Partir sans garder » quand le disque refuse,
  « Toutes mes planètes » dans la collection. Contrôles : `interface_planets` 29, `interface_leave` 22, `interface_collection` 21, dans cinq formes d'écran ; vrai lancement depuis le menu sur des copies des anciennes parties. Avec l'allure de la planète, garder le monde de 44,5 Mo prend 0,8 ms sur le fil du jeu (pire image : 9,8 ms, 8,5 sans garde). Balayage : 28 suites sans échec. Sauvegardes du propriétaire identiques.
- **23/12/2026, interface 4.3, le menu principal.** Vitre à gauche, « Reprendre » avec le nom, l'âge et les espèces de la planète, et cette planète qui vit derrière, jamais gardée ni comptée. Contrôles : `interface_menu` 8 dans cinq formes d'écran, `interface_leave` 22, `interface_planets` 29, vrai lancement sur des copies.
  avec la sauvegarde de 44,5 Mo (1 328 animaux), la planète apparaît 1,9 s après l'ouverture du menu (1,5 s pour la jeune planète), remise en place en 5 ms, et prend 140 Mo de plus.
- **23/12/2026, interface 4.4, les options.** Une fenêtre à quatre onglets (Image, Touches, Jeu, Lecture), ouverte de la pause et du menu : qualité, affichage, images par seconde, herbe ; touches qui s'échangent, vitesse de la souris, bords ; langue, arrêt du temps, sauvegarde automatique, conseils, confirmation, annonces ; texte, interface, palettes, mouvements, contraste.
  Chaque choix s'applique et s'enregistre aussitôt (`UEvoOptions`, `EvoKeys`), sans toucher aux parties ni aux gènes. Mesure : avec 2 000 animaux en 2560 × 1440, la carte graphique passe de 4,1 ms en « Belle » à 3,4 en « Équilibrée » et 2,9 en « Légère ». Contrôles : `interface_options` 46 dans cinq formes d'écran, `evo.TestOptions` (valeurs, touches), balayage de 38 suites sans échec, deux vrais lancements dans un dossier à part, banc identique à I34 (30 graines). Sauvegardes et réglages du propriétaire intacts ; une partie de contrôle ne réécrit plus les réglages d'image du joueur.
- **23/12/2026, interface 4.5, créer sa planète et les défis.** Carte peinte au milieu de l'écran, qui suit trois curseurs (eau, chaleur, relief) et tourne sous la main ; premiers habitants avec la part des terres où ils seraient à l'aise ; code à partager ; modèles. Affiches des défis, records, défi repris en route. Deux mondes : Archipel, Calotte.
  Un curseur qui glisse : 4 ms par image, 9 au pire. La vraie planète, essayée à la place de la carte (28 à 55 ms), reste un réglage éteint : la note demande la carte. Survie du premier troupeau sans joueur, 20 min, 10 graines : mer intérieure 4, grandes plaines 10, archipel 9, calotte 9. Contrôles : `interface_newworld` 29, `interface_challenges` 18, cinq formes d'écran ; `setup.txt`, `start.txt` ; banc identique à I34.
- **23/12/2026, interface 4.5, la vraie planète sous les curseurs.** À la demande du propriétaire, elle remplace la carte peinte au milieu de la page (réglage `bRealPlanet`, allumé). en 2560 × 1440, un curseur qui glisse prend 26 à 35 ms par image, 41 au pire, pour une trentaine de planètes par seconde (`newworld_cost.txt`).
  Le sol se refait en 28 ms au lieu de 52 : sections du maillage gardées d'un monde à l'autre, sommets partagés entre les fils par groupes de seize cases ; empreinte identique sur les 7 planètes comparées, `camera_check.txt` et `edition.txt` sans changement.
- **23/12/2026, interface 4.6, clôture du lot 4.** Script `interface_boards4.txt` (neuf planches, un même soir de jeu). Corrigé : une planète neuve qui a vécu plus d'une minute est gardée en quittant, même si le joueur n'y a passé que quelques secondes (`player_newworld.txt`, vrai lancement dans un dossier à part).
  34 suites sans échec, `saves.txt`, `planets.txt`, `landmarks.txt`, banc identique à I34 ; livre ouvert : 3,4 à 3,6 ms par image. Sauvegardes du propriétaire identiques.
- **23/12/2026, interface 5.1, une espèce est née.** La scène dans le monde (ralenti, caméra de trois quarts, arbres écartés, anneaux), puis la rencontre (l'animal en grand, son nom à choisir, sa mère, trois différences en mots). `EvoNames::OfSpecies` : un autre nom sans toucher au hasard de la simulation.
  File de trois, attente derrière une page ouverte, scène qui passe seule quand le temps ne s'arrête pas. Scripts `interface_birth`, `birth_views`, `interface_birth_cost` ; banc identique à I34 ; 3,8 ms par image pendant la scène à 2 000 animaux.
- **23/12/2026, interface 5.2, la planète s'est tue.** Page en trois images et trois portes quand le dernier animal meurt ; récit tiré des événements et du registre des vies (`EvoEndTell`), identique après avoir quitté puis retrouvé la planète. Scripts `interface_silence`, `interface_silence_again`,
  commandes `evo.Winter`, `evo.EndBy`. Onze suites voisines sans échec.
- **23/12/2026, interface 5.3, la fin d'un défi.** Une scène, un chiffre, une phrase, et le tournant avec son lien vers la chronique (`EvoEndTell::ReadVerdict`, `UEvoVerdictPageWidget`). Vérifié sur de vraies parties : le long hiver perdu d'un animal (39 sur 40) et gagné (51), le refuge, l'archipel,
  une défaite où il ne reste personne. Scripts `interface_verdict`, `interface_verdict_others`.
- **23/12/2026, interface 5.4, clôture du lot 5.** Script `interface_boards5.txt` (cinq planches) et `interface_moments_cost.txt`. 43 suites sans échec, `saves.txt`, `planets.txt`, `landmarks.txt`, `setup.txt`, banc identique à I34 ; 3,8 ms par image avec la fin d'un défi. Sauvegardes du propriétaire identiques.
- **23/12/2026, interface 6.1, observer et photographier.** P ne laisse que le monde, un cadre, l'heure de la lumière, le temps et un déclencheur ; chaque photo est gardée seule et en carte postale (`UEvoObserveWidget`, `UEvoAlbumSubsystem`). Vérifié : `interface_photo` dans cinq formes d'écran,
  `camera_photo.txt` et `camera_check.txt` (empreinte 412f4481 avec et sans photos), douze suites voisines. 3,4 ms par image à 2 000 animaux, une image de 21 ms par photo. La génération des widgets échoue maintenant quand une pièce attendue manque dans l'arbre.
- **23/12/2026, interface 6.2, l'album.** « Mes photos » dans la collection, une photo en grand avec ses gestes, trois photos sur la fiche d'un animal (`UEvoAlbumViewWidget`, `EvoPostcard`). Une photo d'une autre planète mène à elle ; un numéro d'animal ne vaut que dans sa partie et à son époque.
  Vérifié : `interface_album` dans cinq formes d'écran, `interface_album_far`, seize suites voisines. 3,5 ms par image à 2 000 animaux. Corrigé : la fiche d'un mort gardait un titre au-dessus du vide.
- **23/12/2026, interface 6.3, clôture de la refonte.** Ancien style, douze fonctions, un pictogramme et 588 phrases sans usage retirés ; planches du lot 6 (`interface_boards6.txt`), partie d'un vrai joueur (`player_photo.txt`). Vérifié : dernier passage arrêté à 22 suites sans échec, le propriétaire devant partir ; toutes les suites que le lot 6 touche ont passé, les autres à la clôture du lot 5 (43 passages) ou depuis,
  `saves`, `planets`, `landmarks`, `setup`, `actions`, `fields`, `edition`, `research`, `chronicle`, `life`, `camera_check`, `camera_photo`, banc identique à I34. 2 000 animaux : 3,8 à 3,9 ms par image avec l'interface, 6,3 à 6,5 à ×100. Sauvegardes du propriétaire identiques.
- **23/12/2026, refonte de l'univers 3D : des propositions, rien dans le jeu.** Demande du propriétaire : garder le jouet, les couleurs et l'eau en dégradé, avec une nature plus détaillée et luxuriante, de belles lumières et
  des animaux texturés, toujours générés. Tout est construit à la graine dans Blender 5.3.1, piloté par son serveur MCP (`Tools/Art/Blender/univers`) : la même rive en trois directions et cinq lumières, la planète à deux hauteurs, huit
  biomes, trente modèles, douze animaux d'un seul générateur qui lit les formules du plan du corps. Note : `Docs/Art/UNIVERS.md` ; planches : `Docs/Art/Univers` ;
  quatre fichiers Blender à ouvrir (`modeles`, `rive`, `planete`, `biomes`, 129 Mo), rouverts et rendus scène par scène. Mesuré sur les maquettes : chêne 9 832 triangles, sapin 5 610 ; à la taille
  d'un arbre vu à mi-hauteur, la version à feuilles et la version peinte ne se distinguent plus ; un animal complet a 65 000 triangles, sa version pour le jeu 11 500. Lu dans la documentation 5.9 : Nanite Foliage et l'éditeur de
  végétation sont expérimentaux, le plan n'en dépend pas. L'essai de peau de la branche `claude/charming-newton-tbynam` a déjà les coordonnées qu'il faut pour les motifs. Pas mesuré : aucun coût dans Unreal, absent de cette session.
  Attend le choix du propriétaire (section 7 de la note), puis un essai mesuré avant tout le reste.
- 23/12/2026 — **Univers 3D : l'essai des arbres et de la mi-hauteur est écrit, à lancer sur le PC.** Le générateur d'Unreal pose maintenant de vraies feuilles pleines sur les mêmes arbres : 2 500 à 5 600 triangles
  de près, 900 à 1 500 à mi-distance, un volume peint au loin. Nouvelles plaques d'herbe et de fleurs pour la mi-hauteur, matière `M_Foliage`, trois jeux de flore à comparer (`evo.FloraSet`), le tout hors du jeu
  (`Content/Foliage`, ignoré par Git). Vérifié sans Unreal : les 84 modèles actuels sont identiques au bit près, le code de la matière compile et dessine les vrais modèles, l'étape de fabrication tourne avec des classes de
  remplacement (81 modèles, `DA_Flora` intact), le script du PC a été essayé sur un faux journal. Pas vérifié : la compilation avec le moteur, le coût, l'image en jeu. À lancer : `Tools\FoliageTrial.ps1`.
- 23/12/2026 — **Univers 3D : plan mis à jour, aucun code changé.** Animaux : une seule peau continue, tous les composants dedans (tableau complet, façon de faire, contrôles, lots A1 à A6). Essai hors d'Unreal : une
  peau faite pour un corps simple, étirée par 48 os sur cinq corps très différents, s'écarte de 0,1 à 6,3 % du rayon du corps d'une peau faite exprès ; mains, ailes et nageoires repliées pas encore testées. Arbres : vraies
  feuilles jusqu'à la vue d'orbite avec trois niveaux de feuilles et un volume caché de 130 triangles : 6 % de triangles en moins que l'essai précédent à 65 m, 17 % à 36 m ; vent léger et ombres figées, d'après la
  documentation 5.9. Consignes pour reprendre : `Docs/Art/UNIVERS.md`, section 9.
- 23/12/2026 — **Univers 3D : deux précisions du propriétaire dans le plan, aucun code changé.** Nanite reste dans l'essai des arbres, à côté de nos niveaux de détail, avec le même vent et les mêmes ombres figées (il avait été retiré par
  erreur). La direction et la force du vent des feuilles viennent de la simulation (`GetWind`, un vecteur par case) : chemin par une petite texture et le numéro de case de chaque plante (`Docs/Art/UNIVERS.md`, section 8).
- **23/12/2026, animation des corps : rien ne commence d'un coup.** `EvoSkeleton::Build` (une fonction de 580 lignes) est découpé en couches, un fichier chacune : posture, pas, gestes, pièces. Les chiffres des
  gestes passent dans l'apparence (`FEvoGestureLook`), et un geste nouveau s'y dessine en courbes, sans code (`FEvoGesture`). Chaque animal garde des ressorts d'une image à l'autre (`EvoMotion`) : il part,
  s'arrête, mange et s'alarme en douceur, la tête tourne avant le corps, la queue après lui. Chaque pièce dit où elle était à l'image d'avant, pour l'anti-crénelage. Écrit sans Unreal sous la main : code du
  corps, des pas et du rendu recompilé à part avec des types de remplacement, banc qui retrouve la référence 7C (230 lignes sur 252 au chiffre près, dernière décimale ailleurs). Découpage identique à
  l'original sur 124 000 poses tirées au hasard, corrections volontaires mises à part. `evo.TestGaits` 363/363. À-coup le plus fort quand l'animal passe d'une chose à l'autre : tête 1,2 → 0,03 à 0,08 épaisseur de
  corps, pieds 0,8 à 1,3 → 0,09 à 0,2 longueur de patte. Trouvé en chemin : un pied hors de portée sautait en avant pendant une image ; le balancement de la queue multipliait l'heure du jeu par l'allure (elle
  aurait vibré à chaque arrêt). À faire sur le PC : compiler, `gaits.txt`, `motion_views.txt`, `frames_motion.txt`, et refaire la référence `7C/gaits.csv` (les pas de rattrapage ont changé).
- **23/12/2026, essai de la peau sur des os retiré.** Choix du propriétaire : la peau des animaux sera traitée dans la refonte de leurs modèles 3D. Les animations restent. L'essai se retrouve dans le commit `07083bc`.
- 23/12/2026 — **Univers 3D : la peau des animaux conçue ici, essayée hors d'Unreal ; rien dans le jeu.** L'essai d'une peau du tronc (`07083bc`) est retiré de l'autre branche, le propriétaire confie la conception à celle-ci. Une
  seule peau contient tous les membres, mains, griffes, sabots, ailes, palmes, nageoires, cornes, oreilles, carapace et plaques. Six animaux très différents la portent, avec les limites d'un maillage à os d'Unreal (172 os, huit par
  sommet, poids fixes). Mesuré par `scene_skin.py CHECK=1` : 4 à 6 % du rayon du corps d'écart moyen avec une peau faite exprès, debout, en marche, ailes battues, pattes déplacées ou presque absentes ; moins de 0,4 % de surface
  retournée ; 2 à 6 % pour les peaux à zéro, une, trois et quatre paires. Essayés sans effet : os du tronc attachés aux pattes, os d'épaule. Pas essayé : mâchoire, paupières, bec, crocs, antennes, plané, pelage, et tout coût dans Unreal.
- 23/12/2026 — **Univers 3D : les animations et l'interface terminée sont fusionnées dans `claude/dreamy-rubin-0thzgd` ; rien n'est compilé.** Demande du propriétaire, qui ajoute l'animation à la liste des choses à vérifier. Deux conflits : ce
  journal, et le squelette, où le repère de la colonne demandé par les portraits est remis dans la version en couches. Contrôlé hors d'Unreal, les deux versions du squelette compilées côte à côte : portraits identiques au bit près sur 16 000
  corps au hasard ; 8 000 poses quelconques identiques à celles de `main` sauf pendant un départ, un arrêt ou une entrée dans l'eau, ce que les ressorts devaient changer ; 84 modèles de flore identiques au bit près ; aucun nom ni aucune
  commande disparus encore utilisés. À faire sur le PC avant tout le reste : lot P1 de `Docs/Art/UNIVERS.md`, section 9.
- 26/12/2026 — **Univers 3D : Blender produit les modèles, Unreal les assemble ; aucun code changé.** Décision du propriétaire, à la place de « Unreal fabrique tout » : pièces d'animaux et d'arbres faites dans Blender, animaux assemblés
  selon leurs gènes en une seule peau sans couture visible, arbres assemblés avec une graine, passage en une seule commande sans rien faire à la main. Plan refait (`Docs/Art/UNIVERS.md`, sections 4, 5, 7, 8 et 9) : lot B1 ajouté, lots V et A
  commencent dans Blender. Lu dans la documentation d'Epic : Mutable, qui compose des personnages, est sorti de bêta en 5.9 ; sa page ne dit pas s'il soude nos raccords, à vérifier au lot A2.
- 26/12/2026 — **Univers 3D : des pièces d'animaux sans limite de nombre, des arbres entiers, mesurer avant de modeler ; aucun code du jeu changé.** Trois décisions du propriétaire. Pour que le nombre de pièces ne soit pas une
  contrainte : toutes sont modelées sur un même mannequin et finissent par des raccords communs et verrouillés, donc une pièce de plus est un modèle de plus, sans combinaison à prévoir ni rien à souder. Essai dans Blender
  (`evo_pieces.py`, `scene_pieces.py`) : 25 pièces provisoires, 400 animaux tirés au hasard de zéro à quatre paires de pattes et dans toutes les postures, aucun bord ouvert, aucun écart aux raccords, 2 à 8 % d'écart moyen avec
  une peau faite exprès pour chaque corps, pièces abîmées refusées. L'image a montré un cratère sous un membre naissant que le contrôle ne voyait pas : corrigé, et mesuré depuis. Au passage, `evo_skin.py` perdait des os du cou
  quand un animal à cou court broutait : corrigé, ses mesures n'ont pas changé. Plan refait (`Docs/Art/UNIVERS.md`, sections 4, 5, 7, 8 et 9). Coût dans Unreal non mesuré : lots V1 et A1, qui demandent le PC.
- 26/12/2026 — **Univers 3D : une vraie identité pour les animaux, mignons ou « wtf » ; plan seulement.** Demande du propriétaire, qui les trouve trop ordinaires. Règles, proposition (mignon au départ, de plus en plus « wtf » en
  évoluant) et choix sur trois ébauches au lot A2 : `Docs/Art/UNIVERS.md`, sections 4, 7 et 9. Aucune image refaite, aucun code changé.
- 26/12/2026 — **Univers 3D : des animaux réalistes avec des têtes plus mignonnes ; aucun code du jeu changé.** Décision du propriétaire, qui a refusé un premier exemple trop jouet : l'aspect réaliste reste, seules les têtes
  s'adoucissent, ce n'est pas un jeu pour enfants. Dans Blender, `evo_heads.py` donne à chaque animal une tête réglée par une vingtaine de nombres et un pelage plus fin ; `scene_beasts.py` dessine six animaux mignons et, à sa
  demande, six « wtf » dans la même lumière. Planches et règles : `Docs/Art/UNIVERS.md`, section 4. À valider par le propriétaire ; pelage à alléger et à mesurer dans Unreal.
- 26/12/2026 — **Univers 3D : têtes réalistes et mignonnes validées, l'étrange laissé à l'évolution ; plan seulement.** Le propriétaire a validé la planche `mignons.jpg`, référence de toutes les têtes. Aucun modèle ne sera fait
  exprès pour être bizarre : les pièces doivent tenir aux extrêmes des gènes (lot A4). Relevé dans le code : quatre paires de pattes au plus (faux : c'est huit, voir la ligne suivante), un cou de 2,6 largeurs de corps (la moitié de celui de la planche étrange), des pattes de
  2,2 (moins de la moitié) ; élargir ces bornes serait un choix de jeu, à part.
- 26/12/2026 — **Univers 3D : la refonte ne retire aucune variante, de zéro à huit paires de membres ; aucun code du jeu changé.** Demande du propriétaire. Le plan disait « quatre paires de pattes au plus » : une erreur, lue dans
  l'ancien module `Legs`. Le graphe du corps en permet huit (`EvoCapAppendagePairs`), chacune libre : patte, bras, aile ou nageoire, avec sa place, sa croissance, ses griffes, ses doigts, son pouce et ses palmes. L'essai de pièces
  (`evo_pieces.py`, `scene_pieces.py`), qui s'arrêtait lui aussi à quatre, est refait avec huit places par côté et les têtes validées : 29 pièces, 180 animaux tirés au hasard, 20 pour chaque nombre de paires, aucun bord ouvert,
  aucun écart aux raccords, pièces abîmées refusées. Les six animaux de la planche validée sortent identiques, au pixel près. L'image a montré des bandes sans poils sur le dos : le pelage, planté d'après la direction que donnent
  les os, passait sous la peau étirée ; corrigé dans l'essai, et noté pour le jeu (la lumière lit la même direction). Relevé aussi : le dessin d'aujourd'hui montre au plus quatre des paires qui ne portent pas
  (`FEvoBodyPlan::MaxStubs`), à passer à huit au lot A4. Tableau des variantes : `Docs/Art/UNIVERS.md`, section 4. Autre précision du propriétaire : le C++ garde le cœur et la logique, les outils d'Unreal font le reste.
  Non vérifié : le jeu lui-même et le coût, qui demandent le PC.
