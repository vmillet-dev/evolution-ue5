# Evolution — Feuille de route

**Prochain travail · Organes sensoriels et lecture des signaux (7F-1).** Avant de modifier les sens,
trancher le compromis thermique décrit ci-dessous. Le monde calcule déjà les champs. Les animaux ne les
utilisent pas encore tous pour décider.

[Travail prévu](#travail) · [Autres sujets ouverts](#ouverts) · [Décisions](#decisions) · [Guides du projet](README.md#documentation)

<a id="travail"></a>

## Travail prévu

### Des vies qui comptent, un monde sans filet

Demande du propriétaire (30/12/2026). On a le temps de s’attacher à un animal, et il peut lui arriver des choses terribles.
Le dieu est libre de tout faire, sur des principes d’évolution justes. Rien n’est commencé.
La place de ce travail par rapport aux sens (7F) reste à décider.

- [ ] **Durée des vies.** Un herbivore vit au moins 3 à 4 minutes à ×1, contre 70 secondes. L’évolution ralentit avec lui.
  Allonger ensemble le corps et les plantes, sans ralentir les gestes ni le ciel. La conception est écrite, avec l’inventaire des durées
  et les réglages à reprendre (branche `claude/eloquent-hypatia-cw2il9`, `git show e9752c3:Docs/VIES_ET_APPRENTISSAGE.md`).
  `LifePace` y vaudrait 3, et non 5.
- [ ] **Équilibre sans joueur.** Une planète que personne ne touche garde ses herbivores et ses chasseurs.
  Les dix planètes témoins vivent toutes à 30 minutes, mais les chasseurs n’ont tenu que sur une. Juger sur 60 graines.
  Cet équilibre ne protège pas du joueur, qui peut tout ruiner.
- [ ] **Naître cassé.** Un petit malformé, malade ou qui titube naît, vit ce qu’il peut et meurt. Retirer le filtre `IsViable`.
  Il n’arrête presque personne : les corps naissent sains parce qu’aucune mutation ne casse un organe et que les membres vont par paires.
  Prévoir des défauts héréditaires, un membre absent d’un seul côté avec sa boiterie, et des tumeurs. Chaque défaut se voit.
- [ ] **Deux génomes entiers.** Demandé pour plus tard. Chaque parent transmet une copie complète, et les deux s’additionnent.
  Une copie abîmée reste cachée tant que l’autre fonctionne : les défauts naissent de parents porteurs, plus souvent dans un petit groupe isolé.
  Proposition à trancher : le faire avec « Naître cassé », puisque c’est ce qui produit les défauts.
- [ ] **Donner un gène.** Le joueur peut offrir un gène à un animal. L’hérédité et la sélection décident de la suite.
  Recenser ensuite les autres pouvoirs qui manquent.
- [ ] **Le sommet.** Dans une même lignée, un serpent retrouve deux pieds, se lève et va cueillir des fruits.
  Chaque étape doit rapporter assez pour que cela reste possible dans une longue partie, sans que rien ne le garantisse.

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

<a id="ouverts"></a>

## Autres sujets ouverts

| Sujet | Ce qui reste à prouver ou à décider |
|---|---|
| Deux rives | Observer des joueurs sans les guider. Une conséquence visible en deux minutes, une nouvelle hypothèse en cinq minutes. L’essai automatisé ne répond pas à cette question. |
| Organisation du HUD | Vérifier les gestes avec des joueurs, les repères de temps, d’énergie, d’objectif et d’effectifs, la place du monde et les clics bloqués. L’ancien mode Disposition a été retiré. Confirmer le besoin de déplacer, redimensionner, épingler et réinitialiser les panneaux avant de le réintroduire. |
| Animaux et animation | Poursuivre les modèles d’après les [planches](Docs/Art/CREATURES.md). Examiner en mouvement la montée le long du tronc, les passages entre branches, la marche, la reptation, le plané et la nage. Les images fixes ne suffisent pas. |
| Préhension et sélection | Isoler l’apport du transport, du repas et de la lutte dans `FreeHands`. Revoir la griffe et le pouce sur les graines réservées. Expliquer la hausse des spéciations observée avec les extrémités, qui ne comptent pas dans la distance génétique. |
| Vitesse | Cible de 144 images/s à 2 000 individus avec ×100 effectif. L’affichage la tient, la planète avance entre ×45 et ×65. Le [calcul sur un autre fil](Docs/PERFORMANCES.md#parallele) reste reporté sur décision du propriétaire. |
| Manette | Menus et pages se parcourent à la manette, vérifiés par des touches envoyées au jeu. Les essayer manette en main. |
| Catastrophes | Décider si les pires arrivent d’elles-mêmes ou seulement par la main du joueur. Une planète laissée seule doit rester en équilibre. |
| Échelle des modèles | Animaux, arbres et relief doivent sembler à la même échelle. À juger en jeu pendant la refonte 3D. |

<a id="decisions"></a>

## Décisions qui précisent la vision

Ces arbitrages priment en cas d’écart avec la [vision du jeu](Docs/VISION.md). Les règles de mise en œuvre
restent dans le guide du sujet concerné.

- **Évolution.** Départ terrestre, huit biomes. La sélection agit sur des mutations sans orientation cachée.
  Une portée est décidée sur ses parents, puis tirée une seule fois : jamais retirée parce qu’elle serait trop lourde.
  Une bénédiction est une pression temporaire, coûteuse et affichée. La diversité n’est jamais maintenue artificiellement.
  Un animal mal formé ou malade naît quand même : sa vie le juge, pas un filtre. Le joueur peut donner un gène, jamais son succès (30/12/2026).
- **Écologie.** Le couvert arboré définit la forêt. L’ombre limite l’herbe et favorise la canopée.
  La chasse relève d’un archétype. Les traits de digestion autorisent un changement de régime sans devenir chasseur.
  Un aliment n’est mangé que s’il couvre la dépense de base (`MinFoodIntake`). Les malus d’un gène de régime n’agissent qu’au-delà
  d’un seuil de 0,15 : la dérive seule ne coûte presque rien, la spécialisation coûte cher.
  Un apport du joueur suit les mêmes règles de stock, de croissance et de repousse que les autres ressources.
  Une planète laissée seule reste en équilibre. Le joueur garde le droit de la ruiner (30/12/2026).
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
- **Technique.** Deux modules, `evolution` et `evolutionEditor`, organisés par dossiers.
  La simulation est indépendante de la caméra. Garder les cadences par système. Mesurer avant d’introduire
  des niveaux de détail. Préserver les [choix de fluidité et de rendu](Docs/PERFORMANCES.md).
- **Tests.** Uniquement ceux d’Unreal, lancés depuis l’éditeur. Pas d’outil de test maison sans justification écrite ici.
  Le [guide](Docs/TESTS.md) dit lesquels lancer. Laisser ouverte toute tâche de code qui n’a pas été compilée et vérifiée.
- **Contenu.** Les assets de `Content` sont la référence. Aucun script ne les réécrit.
- **Commandes.** Menus et pages au clavier et à la manette, planète à la souris et au clavier.

## En réserve

Intelligence, civilisation, outils et culture des animaux, constructions, cavernes complexes, écosystèmes nocturnes complexes,
hibernation, métamorphose, symétrie radiale, formes à plusieurs axes, eau et sel, gravité variable, écholocation et magnétoréception.
