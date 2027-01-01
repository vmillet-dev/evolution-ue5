# Evolution — Feuille de route

**Prochain travail · Organes sensoriels et lecture des signaux (7F-1).** Avant de modifier les sens,
trancher le compromis thermique décrit ci-dessous. Le monde calcule déjà les champs. Les animaux ne les
utilisent pas encore tous pour décider.

**En parallèle · [Refonte de l’univers 3D](#univers)**, sur la branche `claude/refonte-3d`. Les arbres et la prairie sont mesurés (V1), et le propriétaire a
choisi **Nanite, à 10 000 triangles par arbre**. Les arbres sont modelés et validés (V2) : [quatre par essence](Docs/Art/UNIVERS.md#variantes), et un grand chêne pour la canopée. Ils sont [dans le jeu](Docs/Art/UNIVERS.md#semer), avec leur vent, et la
[scène d’essai](Docs/Art/PASSAGE.md#scene) montre un modèle dès qu’il est mis à jour (V3). Les petites plantes, les pierres et les récifs y sont aussi (V4). V5 est en cours, ce qui se mange et ce que le joueur plante : il a validé [la façon de montrer ce qu’il en reste](Docs/Art/FLORE.md#reste), et tout est [dans un essai](Docs/Art/UNIVERS.md#ce-que-les-animaux-mangent), à valider par lui avant de passer dans le jeu. Les animaux sont mesurés aussi (A1) : le propriétaire a validé [Nanite et des pièces côte à côte](Docs/Art/UNIVERS.md#mesure-a1), avec toutes leurs mèches. Ensuite A2 : le gabarit, puis
une première tête finie, à lui montrer avant de continuer.

[Travail prévu](#travail) · [Univers 3D](#univers) · [Autres sujets ouverts](#ouverts) · [Décisions](#decisions) · [Guides du projet](README.md#documentation)

<a id="travail"></a>

## Travail prévu

### Avant les sens

- [ ] **Régulation thermique.** Distinguer gain d’énergie et survie. La sobriété aide en milieu pauvre,
  mais une forte régulation reste défavorable dans les essais de survie, même au froid avec un chasseur.
  Partir du [prix de chaque niveau](Docs/MONDE.md#thermique) et comparer les variantes à conditions identiques
  (`Evolution.Experiences.Voies`) avant de toucher aux coûts ou à la sélection.

### Perception

- [ ] **Organes et indices (7F-1).** Développer les cinq [profils sensoriels](Docs/MONDE.md#perception).
  Rendre chaque organe visible et coûteux. Partager le budget neural avec la dextérité.
  Produire un relevé borné par décision, sans recherche entre toutes les paires d’animaux.
- [ ] **Décisions (7F-2).** Faire dépendre déplacement, alerte, chasse, fuite et reproduction des indices
  réellement accessibles. Vérifier la détection selon la distance et l’angle, de nuit et de jour,
  avec bruit, odeurs, couleur, chaleur et brouillard. Une piste permet de chercher. Une attaque exige un contact ou une détection précise.
- [ ] **Effets du milieu.** Fournir un effet visible et un témoin par champ. Vérifier notamment
  l’embuscade, la poursuite, l’activité nocturne, l’alerte par le son et le pistage. Mesurer le coût par pas.

### Comprendre un individu

- [ ] **Décisions et vue subjective (7G-1).** Afficher les trois raisons principales du dernier choix,
  les besoins et les perceptions réelles de l’animal. Vérifier qu’un joueur découvre en deux minutes
  pourquoi un prédateur a trouvé ou raté sa proie. Voir [la présentation prévue](Docs/INTERFACE.md#individu).
- [ ] **Livre et filiation (7G-2).** Montrer la famille, l’origine des gènes, le confort par facteur et par biome,
  les faits marquants de la vie, les premières et l’arbre morphologique. Préserver les informations aux trois niveaux de lecture.

### Musée commun aux parties

- [ ] **Conservation (7H).** Une fois le format du génome stabilisé, conserver fossiles, espèces disparues,
  spécimens, innovations et événements après la suppression d’une partie. Suivre les [règles d’archivage](Docs/ARCHITECTURE.md#musee).
  Dans deux parties de même graine, retrouver depuis la seconde le dernier représentant d’une espèce disparue de la première,
  ses ancêtres et ses événements. Rejouer après un retour en arrière, une divergence et une interruption d’écriture.

### Conditions de clôture

- [ ] Observer sur plusieurs parties des pattes retrouvées, une posture dressée et des mains préhensiles.
  Conserver graine, pas, individu et ascendance. Ces innovations peuvent apparaître dans des lignées différentes.
  Comparer chaque étape au témoin avec le [protocole des expériences](Docs/TESTS.md#experiences).
- [ ] Vérifier la lecture des perceptions, du ressenti et de l’hérédité. Recontrôler le développement,
  les mouvements, les reprises et les [performances](Docs/PERFORMANCES.md).

<a id="univers"></a>

## Refonte de l’univers 3D

Demande du propriétaire (23/12/2026) : garder le côté jouet, les couleurs vives et l’eau en dégradé, avec une nature plus détaillée, texturée et
luxuriante, de belles lumières et des animaux texturés et détaillés, toujours générés. Planches, règles, technique et consignes pour reprendre :
[UNIVERS.md](Docs/Art/UNIVERS.md). Les [animations des corps](Docs/PLANS_DU_CORPS.md#mouvement), les [vrais arbres](Docs/Art/UNIVERS.md#semer), les [petites plantes, les pierres et les fonds marins](Docs/Art/UNIVERS.md#aucune-plante-du-jeu-ne-disparaît) sont dans le jeu et validés, le reste n’y est pas encore. Les modèles passent
de Blender à Unreal [en une seule commande](Docs/Art/PASSAGE.md), tous de la même façon, avec leurs textures.

- [ ] **V1 à V5 · Végétation.** Mesurer avec des formes provisoires (V1), modeler des arbres entiers dans Blender (V2), les semer dans le jeu (V3) avec de vraies
  feuilles, un vent léger et une prairie visible à mi-hauteur ; petites plantes, pierres et fonds marins (V4) ; plantes à manger, pleines et mangées, et
  plantes du joueur (V5). *V1 à V3 faits et validés le 31/12/2026 : [quatre arbres par essence](Docs/Art/UNIVERS.md#variantes) sont [semés dans le jeu](Docs/Art/UNIVERS.md#semer), chacun dans son climat, avec le vent
  de la simulation. La [scène d’essai](Docs/Art/PASSAGE.md#scene) montre un modèle dès qu’il est mis à jour. V4 fait et validé le 1/1/2027 : petites plantes, pierres, fonds marins et [récifs](Docs/Art/UNIVERS.md#recifs) sont dans le jeu, les anciens modèles n’y sont plus. V5 en cours : la façon de montrer ce qu’il reste à manger est validée, tous les aliments et toutes les plantations sont [dans un essai](Docs/Art/UNIVERS.md#ce-que-les-animaux-mangent), à valider par le propriétaire. Ensuite : passer l’essai dans `DA_Flora`, où un récif planté et les laminaires des eaux basses ne se voient pas encore (`EvoFoodDisplayTests.cpp` les épargne d’ici là), puis retirer les anciens modèles et le générateur.*
- [ ] **A1 à A6 · Animaux.** Mesurer avec des pièces provisoires (A1), gabarit et première tête (A2), pièces dans Blender (A3), assemblage selon les gènes (A4),
  couleurs (A5), foule (A6). *A1 fait et décidé le 31/12/2026 : [les mesures](Docs/Art/UNIVERS.md#mesure-a1), puis Nanite, des pièces côte à côte avec toutes leurs mèches, et 40 000 triangles
  au plus par pièce. 35 pièces provisoires habillent les animaux du jeu d'une seule peau, avec tous leurs gestes. Éteint dans le jeu, `evo.WholeSkin 1` le montre. Ensuite A2, le gabarit et une
  première tête finie.*
- [ ] **Monde cohérent.** Demandé par le propriétaire le 31/12/2026 : le monde, les biomes et les espèces au bon endroit, et un éditeur lisible. *Fait le 1/1/2027, à regarder par lui : [chaque arbre dans son
  climat](Docs/Art/UNIVERS.md#semer), [des régions humides et sèches](Docs/MONDE.md#climat) où les forêts entrent dans les terres, la vraie planète dans la fenêtre de l’éditeur, une planète d’accueil choisie parmi 3 000, et une
  nouvelle partie qui s’ouvre, un matin, sur son premier troupeau, né au milieu des terres les plus vertes. Les défis gardent leur ancien climat : leur donner la pluie demande de régler leur difficulté à nouveau. Avec son accord, la branche rejoint `main` : elle y corrige aussi deux arrêts du jeu à la création
  d’une planète, celui du paquet Development, que `main` a encore, et la [carte graphique qui se fige](Docs/PERFORMANCES.md#carte), vue avec ce monde seulement.*
- [ ] **M1 à M3 · Monde.** Sol et mi-hauteur ; lumière, ciel et eau ; les huit biomes un par un, comparés à leur image de référence, puis saisons, météo et nuit.

<a id="ouverts"></a>

## Autres sujets ouverts

| Sujet | Ce qui reste à prouver ou à décider |
|---|---|
| Deux rives | Observer des joueurs sans les guider. Une conséquence visible en deux minutes, une nouvelle hypothèse en cinq minutes. L’essai automatisé ne répond pas à cette question. |
| Organisation du HUD | Vérifier les gestes avec des joueurs, les repères de temps, d’énergie, d’objectif et d’effectifs, la place du monde et les clics bloqués. L’ancien mode Disposition a été retiré. Confirmer le besoin de déplacer, redimensionner, épingler et réinitialiser les panneaux avant de le réintroduire. |
| Animaux et animation | Les modèles relèvent de la [refonte 3D](#univers). Il manque une allure qui change avec la vitesse : au pas du jeu, un quadrupède fait plus de trois foulées par seconde, toujours les mêmes. |
| Vent des arbres | Il s’arrête à une quinzaine de mètres de la caméra, au lieu de faiblir entre 30 et 48 m. Cause trouvée, une ligne à changer, sans retoucher les arbres : [à corriger plus tard](Docs/Art/UNIVERS.md#reste-arbres), décidé par le propriétaire le 1/1/2027. |
| Préhension et sélection | Isoler l’apport du transport, du repas et de la lutte dans `FreeHands`. Revoir la griffe et le pouce sur les graines réservées. Expliquer la hausse des spéciations observée avec les extrémités, qui ne comptent pas dans la distance génétique. |
| Vitesse | Cible de 144 images/s à 2 000 individus avec ×100 effectif. L’affichage la tient, la planète avance entre ×49 et ×74. Le [calcul sur un autre fil](Docs/PERFORMANCES.md#parallele) reste reporté sur décision du propriétaire. |
| Même graine, même planète | Entre l’éditeur et le jeu livré, le relief d’une graine diffère d’un arrondi : le bruit d’Unreal est compilé avec le moteur. Un bruit écrit chez nous les rendrait identiques, mais changerait toutes les planètes, défis compris. |
| Manette | Menus et pages se parcourent à la manette, vérifiés par des touches envoyées au jeu. Les essayer manette en main. |

<a id="decisions"></a>

## Décisions qui précisent la vision

Ces arbitrages priment en cas d’écart avec la [vision du jeu](Docs/VISION.md). Les règles de mise en œuvre
restent dans le guide du sujet concerné.

- **Évolution.** Départ terrestre, huit biomes. La sélection agit sur des mutations sans orientation cachée.
  Une portée est décidée sur ses parents, puis tirée une seule fois : jamais retirée parce qu’elle serait trop lourde.
  Une bénédiction est une pression temporaire, coûteuse et affichée. La diversité n’est jamais maintenue artificiellement.
- **Écologie.** Le couvert arboré définit la forêt. L’ombre limite l’herbe et favorise la canopée.
  La chasse relève d’un archétype. Les traits de digestion autorisent un changement de régime sans devenir chasseur.
  Un aliment n’est mangé que s’il couvre la dépense de base (`MinFoodIntake`). Les malus d’un gène de régime n’agissent qu’au-delà
  d’un seuil de 0,15 : la dérive seule ne coûte presque rien, la spécialisation coûte cher.
  Un apport du joueur suit les mêmes règles de stock, de croissance et de repousse que les autres ressources.
- **Espèces.** Sur terrain continu, une paire compatible de groupes voisins dans la même couche ou un hybride vivant
  suffit à empêcher la séparation, même si l’un de ses parents est mort. Le seuil `MaxHybridShare` reste facultatif et désactivé.
  Mesurer la divergence morphologique avant de renforcer son rôle dans la compatibilité.
- **Défis.** Chacun a sa planète. Elle se perd sans joueur et se gagne avec un joueur simple : le vérifier après tout changement
  de biologie. Un défi rééquilibré change de planète ou de but, jamais les règles du vivant.
- **Progression.** L’arbre complet reste visible. Le choix sauvegardé détermine l’ordre des déblocages.
  Les autres pistes restent disponibles. Les paliers utilisent les espèces et individus vivants, la durée simulée
  et les descendants nés sur place. Les phénomènes naturels existent dès le départ. La recherche donne le contrôle au joueur.
- **Corps.** Les formes émergent d’un [graphe bilatéral](Docs/PLANS_DU_CORPS.md). La classification vient après le développement.
  Toute innovation a un effet, un coût et un signe visible. Préserver les capacités initiales des anciens corps.
- **Présentation.** Planète-jouet colorée, animaux en 3D et [interface Verre](Docs/INTERFACE.md).
  Avant un geste, montrer les enjeux sans prédire le résultat. Échap suspend le jeu, Espace arrête le temps.
- **Univers 3D** (23 au 31/12/2026). Des feuilles et des mèches pleines. Nanite allège les arbres au loin, 10 000 triangles au plus chacun : à temps égal, laisser faire le moteur. Animaux en « grandes mèches » : pelage sculpté
  comme les feuilles, corps adulte, regard doux, pupilles rondes, pigments naturels, motif de lignée sans effet sur la survie. L’étrange vient de l’évolution.
  Blender produit les modèles : des arbres entiers qu’Unreal sème, des pièces sans limite de nombre qu’il assemble en une seule peau. Aucune forme permise par les
  gènes n’est retirée. La nature s’enrichit autant que les animaux, dans chacun des huit biomes. Arbres environ une fois et demie plus grands, nuit lumineuse.
  La règle est 144 images/s avec 2 000 animaux. Nanite allège aussi leurs pièces, posées côte à côte avec toutes leurs mèches : [40 000 triangles au plus chacune](Docs/Art/UNIVERS.md#6-budget-et-ordre). [Détail](Docs/Art/UNIVERS.md).
- **Technique.** Deux modules, `evolution` et `evolutionEditor`, organisés par dossiers. Le C++ garde le cœur et la logique, les outils d’Unreal font le reste.
  La simulation est indépendante de la caméra. Garder les cadences par système. Mesurer avant d’introduire
  des niveaux de détail. Préserver les [choix de fluidité et de rendu](Docs/PERFORMANCES.md).
- **Tests.** Uniquement ceux d’Unreal, lancés depuis l’éditeur. Pas d’outil de test maison sans justification écrite ici.
  Le [guide](Docs/TESTS.md) dit lesquels lancer. Laisser ouverte toute tâche de code qui n’a pas été compilée et vérifiée.
- **Contenu.** Les assets de `Content` sont la référence. Aucun script ne les réécrit.
- **Traduction.** L’anglais est dans le code et les assets, chaque traduction dans un `.po`, par clé, avec les seuls [outils d’Unreal](Docs/CONTENU.md#traduire).
  Pas de String Tables : elles ne tiennent que l’anglais.
- **Commandes.** Menus et pages au clavier et à la manette, planète à la souris et au clavier.

## En réserve

Intelligence, civilisation, outils et culture des animaux, constructions, cavernes complexes, écosystèmes nocturnes complexes,
hibernation, métamorphose, symétrie radiale, formes à plusieurs axes, eau et sel, gravité variable, écholocation et magnétoréception.
