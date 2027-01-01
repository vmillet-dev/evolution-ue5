# Milieu et perception

[Architecture](ARCHITECTURE.md) · [Climat d’un lieu](#climat) · [Température et survie](#thermique) · [Perception prévue](#perception)

Un **facteur** intervient dans la tolérance de l’animal et peut expliquer sa mort. Un **champ** décrit une
grandeur locale que plusieurs systèmes peuvent lire. Ajouter un bruit ou une piste ne crée donc aucune nouvelle
cause de mort. Les champs sont calculés dans la simulation, indépendamment de la caméra.

<a id="climat"></a>

## Climat d’un lieu

- **Température** : la latitude, moins l’altitude, adoucie près de l’eau. Les saisons ne la changent pas : elles règlent la pousse, les fruits et les naissances.
- **Humidité** : ce que donne la mer, de moins en moins loin d’elle et moins encore au-dessus de 26 °C, puis la pluie du lieu.
- **Biome** : `DA_Biomes` le déduit de l’altitude, de la température, de l’humidité et du couvert d’arbres.

**Il ne pleut pas partout pareil.** Le réglage **Rain Contrast** d’une planète (`DA_Level_Prototype > Starts`) dit de combien la région la plus arrosée dépasse l’humidité que donne la mer, et de combien la plus sèche en manque.
Les régions sont tirées de la graine, autant humides que sèches. À zéro, l’humidité ne dépend que de la distance à l’eau : les forêts font un collier autour de chaque mer, jamais plus loin qu’une case. Tous les mondes en
étaient là avant le 1/1/2027, et les défis y sont restés, car leur difficulté est réglée sur ce climat.

**Le premier troupeau naît au milieu des terres les plus vertes**, à découvert : là où l’herbe est la meilleure à neuf cases à la ronde, le pays que parcourent ses premières générations. Ni le bord de l’eau ni l’herbe du point
de départ ne comptent. Un même troupeau posé à 600 endroits de 40 planètes l’a montré : sa survie suit l’herbe à neuf cases (corrélation de 0,76), bien moins celle à quatre cases (0,45) ou à vingt (0,38). La caméra se tourne vers
lui à l’ouverture de la planète, et **le jour commence au milieu de sa matinée** : l’heure était la même partout, et une nouvelle partie sur deux s’ouvrait de nuit. Dans les défis, le lieu et l’heure n’ont pas changé.

La pluie est tirée à l’ouverture d’une planète, puis enregistrée avec elle. Une partie ou un modèle d’avant garde donc son climat. La même graine recommencée depuis le début garde son relief et reçoit la pluie.

Compté sur les graines 8919, 64352, 1000 et 77 du monde par défaut, avec un contraste de 0,8 : de 156 à 202 cases de forêt au lieu de 27 à 35, et de 110 à 142 cases boisées à deux cases de l’eau ou plus, contre aucune. Les déserts restent (277 à 396 cases au lieu de 230 à 379), et il y a 11 à 23 % d’herbe possible en plus.
Avec la pluie et ce lieu de naissance, le début d’une partie est plus sûr. Sur 128 planètes de quatre mondes, sans joueur et pendant cinq minutes, aucun troupeau ne s’éteint et un seul tombe sous cinq animaux ; avant, 5 s’éteignaient
et 33 passaient sous cinq. Ensuite l’écart se referme : à vingt minutes, 165 animaux en médiane au lieu de 142 sur 40 planètes, et avec des chasseurs le lieu de naissance ne compte plus à trente minutes. Pluie éteinte, rien ne change.

**La planète proposée d’abord** (`Seed` de `DA_Level_Prototype`, 35782) a été choisie parmi 3 000 : ses huit biomes se voient dès l’ouverture, au printemps. La vie y démarre bien dans les quatre mondes qui ont des terres, même l’archipel : en cinq parties,
132 animaux en médiane à cinq minutes et 212 à douze, contre une quarantaine pour la précédente (64352).
Avec 2 000 animaux et la forêt au plus haut, une image demande 6,12 ms au plus en moyenne, pour un repère de 6,94 ([mesure](PERFORMANCES.md#carte)).

## Ce que calcule le jeu

Les réglages sont dans `DA_SimulationConfig > Fields`. Les définitions se trouvent dans
[EvoWorldFields.h](../Source/evolution/Simulation/EvoWorldFields.h) et les cadences dans
[EvoSimulationFields.cpp](../Source/evolution/Simulation/EvoSimulationFields.cpp).
Les fréquences suivantes sont exprimées en pas simulés.

| Champ | Fréquence | Comportement utile à connaître |
|---|---|---|
| Lumière | Chaque pas | Le soleil, la saison et les nuages donnent la lumière du ciel. Sous le couvert, dans l’eau et dans un terrier, lire la lumière de la couche correspondante. |
| Vent | 10 pas | Vecteur tangent au globe, issu de la graine, du temps et du relief. Influence planage, feu, odeurs et froid ressenti. L’aperçu du feu doit suivre la même règle que son application. |
| Météo | 10 pas | Fronts déterministes de pluie, brouillard et orage. Une averse ne remplace pas le réglage permanent d’humidité. Le brouillard et la pluie gênent déjà la chasse. |
| Bruit | Chaque pas | Séparer les émissions par case et couche du bruit ambiant lié au milieu. Le mouvement dépend de la masse et de la vitesse. Les cris d’une action alimentent le pas suivant. |
| Odeurs | 4 pas | Intégrer les émissions à chaque pas, puis transporter avec le vent, diffuser, dégrader et lessiver avec la pluie. Les canaux séparent proies, charognes, partenaires et territoire. |
| Sol | 30 pas et à chaque modification du relief | Mélanger les substrats par ordre de priorité. Le sol affecte vitesse, dépense, fouille et conservation des traces. |
| Chaleur | Ressenti tous les 3 pas, émission à chaque pas | Distinguer température de l’air, ressenti du lieu et chaleur émise par les occupants de chaque couche. |

Les champs lus au début des décisions doivent être les mêmes pour tous les animaux du pas.
Pour le transport, répartir depuis l’état précédent et publier une fois les contributions reçues.
Contrôler la conservation sans pertes, l’air immobile, l’inversion du vent et le passage aux pôles.

### Interventions et reprise

Le ciel et les saisons ont un réglage global. Le vent, la météo et la peinture du sol persistent par case.
Les zones d’expérience peuvent temporairement produire bruit, odeur ou chaleur.
Un levier neutre doit conserver la trajectoire initiale. Un changement de calendrier ne doit pas faire sauter le soleil.
Voir [EvoSimulationLevers.cpp](../Source/evolution/Simulation/EvoSimulationLevers.cpp).

Conserver par identifiant de champ et de canal le dernier pas, les valeurs non déductibles, les accumulateurs
d’odeurs et les impulsions en attente. Restaurer les réglages du ciel et des cases. Recalculer vent, lumière et bruit ambiant
au pas approprié, sans avancer le temps, émettre, diffuser ou tirer un nombre aléatoire.
`RefreshTerrain` doit aussi fonctionner en pause. Comparer les empreintes des champs et de la simulation séparément.

<a id="thermique"></a>

## Régulation thermique et survie

`Thermoregulation` alimente le trait `Regulation`. La valeur de référence des fondateurs est 0,5.
`EvaluateThermal` calcule l’activité et l’entretien avant la première décision du pas, `EvaluateThermalAt` la même chose pour une température donnée.
Les valeurs transitoires `Activity` et `ThermalUpkeep` sont recalculées au chargement.
Les réglages se trouvent dans `DA_SimulationConfig > Thermoregulation`.

Une forte régulation maintient l’activité dans le froid et augmente l’entretien. Une faible régulation économise l’énergie
quand la nourriture manque. Une source de chaleur réchauffe le corps entier dès la pose, activité, entretien et santé : c’est un refuge.

Pour un animal sans abri, 6 °C sous son confort, avec les réglages du projet au 30 décembre 2026 :

| Régulation | Activité | Entretien ajouté au métabolisme de base | Blessure du froid |
|---:|---:|---:|---:|
| 0,10 | 73 % | −24 % | × 1,32 |
| 0,60 | 88 % | +6 % | × 0,92 |
| 0,90 | 97 % | +24 % | × 0,68 |

Passer de 0,60 à 0,90 achète 9 points d’activité contre 18 % du métabolisme de base. Il faut donc manger plus du double de ce
métabolisme pour y gagner, avant de compter la santé. Les essais y trouvent un désavantage de survie, même au froid avec un chasseur.
Ce compromis reste [à trancher](../ROADMAP.md#travail).

Pour trancher, comparer un milieu froid riche et un milieu doux pauvre avec et sans prédateur.
Relever activité, dépense, stress, dégâts et descendance. Distinguer les corps nus des fondateurs déjà isolés.
Faire varier un seul paramètre parmi `FixedCost`, `ColdSlowdown` et `ColdRelief` à la fois.
Conserver le témoin et les graines réservées du [protocole de comparaison](TESTS.md#experiences).

<a id="perception"></a>

## Perception prévue

**Conception à implémenter.** Les emplacements de la tête existent. Les étapes suivantes décrivent la cible validée
dans la [feuille de route](../ROADMAP.md#travail). La présence d’un champ ne signifie pas que l’animal le perçoit.

### Développer les organes

Définir pour chaque sens un organe, sa taille, son orientation, sa portée, son seuil, sa sensibilité, sa précision,
son coût et son signe visible. Réserver la part de coordination de la dextérité puis partager le budget neural restant.
Quand le budget sature, augmenter la demande visuelle doit réduire la part disponible pour l’ouïe.
Les tissus exprimés coûtent de l’énergie même en l’absence de signal.

| Sens | Ce qui donne l’indice | Situation révélatrice |
|---|---|---|
| Vue | De la tache à la fossette puis à la lentille. Orientation latérale ou recouvrement frontal. Contraste pigment et fond. | Sans œil, aucun indice visuel, même avec des antennes. Comparer jour, nuit, brouillard, vision nocturne et angle mort. |
| Ouïe | Oreilles, intensité de la source, bruit ambiant chez le récepteur. | Alerte brève de nuit, côte bruyante, pluie. Éviter la double atténuation et le double coût thermique des oreilles. |
| Odorat | Museau, intensité locale, gradient et âge de la piste. | Inversion du vent et trace persistante après le départ de l’animal. |
| Toucher et vibration | Moustaches, antennes ou ligne latérale. | Tester le contact, la courte portée et la séparation eau, sol et cime. |
| Chaleur | Fossettes thermiques et contraste avec le fond. | Comparer la même proie chaude puis à température du milieu. Ne pas lire son génome. |

Conserver une correspondance pour les anciens corps. Examiner `Vision`, `Eye`, `HeatTolerance`, `Ear`, `Sensors`,
`Perception` et `NightVision` pour éviter de compter deux fois une capacité. `VisionRings` peut servir de résumé de compatibilité.

### Lire une fois par décision

1. Agréger les signaux en ordre stable par case, couche et, si nécessaire, espèce. Exclure sa propre contribution.
   Un petit porté ou un repas emporté ne doit pas apparaître une seconde fois comme cible indépendante.
2. Appeler [`GatherRings`](../Source/evolution/Simulation/EvoHexGrid.cpp) une seule fois jusqu’à la portée maximale active.
   Réutiliser les tableaux temporaires sans appel imbriqué. Filtrer par sens, angle et couche. Sur la case centrale,
   la distance est nulle. Un organe absent ne reçoit aucune portée minimale.
3. Conserver une direction biologique tangentielle avec repli stable au repos. `FacingCell` peut désigner la case
   actuelle après l’arrivée. Sauvegarder la direction et la comparer au rejeu. Ne jamais lire la rotation interpolée du rendu.
4. Comparer l’émission pondérée par la distance, le milieu, l’orientation et la sensibilité au masque local.
   Conserver dans `FEvoPercept` le sens, le secteur, la distance estimée et la certitude. Départager les égalités de façon déterministe.
   Une incertitude sur une case ne permet pas de déduire qu’elle est sûre.

### Utiliser les indices

- `UpdateCreatures` doit fournir le même relevé à la menace, à la chasse et au déplacement. Si la chasse est prête
  avant `ThinkTimer`, déclencher la lecture à temps.
- `ChooseDestination` estime l’intérêt des ressources et les risques à partir des indices. Conserver les besoins internes,
  la mémoire et l’exploration. `Flee`, les vigies et les meutes ont besoin d’un contact ou d’un signal recevable.
- `TryHunt` vérifie portée, couche et certitude avant la résolution physique locale. Une trace seule autorise la poursuite.
  Ne pas réappliquer les effets de nuit ou de camouflage déjà utilisés pour détecter. `FindMate` vérifie la compatibilité au contact.
- Mesurer la première détection, les faux positifs, le délai d’alerte, la fuite et le coût par pas.
  Revérifier la présence de la cible, sa couche et sa portée avant de résoudre le contact. Tester le départ de la cible entre détection et action.
  Pour la perte de vision en grotte, comparer sur plusieurs générations les mêmes mutations en lumière et dans le noir.
  Neutraliser ensuite le coût oculaire dans une copie pour isoler son effet.
  La [vue de l’individu](INTERFACE.md#individu) devra restituer le relevé réellement utilisé.
