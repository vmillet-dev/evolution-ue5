# Evolution *(titre provisoire)*

Un jeu de dieu jardinier sur une petite planète vivante. Vous ne contrôlez pas les créatures :
vous façonnez leur monde (l'eau, le relief, le climat, les catastrophes) et la sélection naturelle
fait le reste. Génération après génération, les espèces s'adaptent à ce que vous leur faites vivre,
se séparent en nouvelles espèces, chassent ou se font chasser.

> Prototype réalisé avec Unreal Engine 5.9.

## Commencer une partie

Dans **Nouvelle partie**, choisissez une planète générée, une plaine ou un océan. La graine
permet de retrouver le même terrain. Vous pouvez commencer avec des herbivores si le monde
offre des terres, ou partir d’un monde sans vie et introduire vous-même les premières espèces.
L’option **Évolution libre** donne accès aux gènes et aux outils dès le départ.

Dans le menu de pause, **Garder comme modèle** conserve le relief, le niveau de la mer, le
climat et le sol. Retrouvez ce modèle dans **Nouvelle partie** avec **Repartir de ce monde**
pour essayer un nouveau peuplement. **Continuer** reprend la partie sauvegardée.

## Le principe

La planète est une sphère découpée en environ 2 500 cases. Chaque case a une altitude, une
température, une humidité et une quantité de plantes. Des herbivores et des prédateurs y vivent,
mangent, se reproduisent et meurent. Chaque individu porte des **gènes** qui se transmettent à ses
petits avec de légères mutations :

| Gène | Ce qu'il apporte | Son prix |
|---|---|---|
| Taille | stocke plus d'énergie, résiste au froid, domine à la mangeoire | mange plus, plus lent |
| Vitesse | trouve sa nourriture plus loin, distance les prédateurs | dépense plus d'énergie |
| Vision | repère nourriture, bons climats et prédateurs de plus loin | coûte de l'énergie |
| Résistance au froid | fourrure épaisse, à l'aise sous 0 °C | souffre de la chaleur |
| Résistance à la chaleur | grandes oreilles, à l'aise dans le désert | souffre du froid |
| Métabolisme | grandit et se reproduit vite | vit moins longtemps |
| Réserve d'eau | une bosse qui stocke l'eau : supporte la sécheresse | lourde à porter |
| Poumons | respire l'air rare des hautes montagnes | coûte de l'énergie |
| Fécondité | plusieurs petits par portée | chaque petit démarre plus faible |
| Cornes | repoussent et blessent les prédateurs | ralentissent |
| Escalade | atteint la canopée des forêts denses : fruits et abri | coûte de l'énergie, marche plus lente, gênée par la taille |
| Régime fruitier | tire plus d'énergie des fruits | digère moins bien l'herbe |
| Charognage | mange les cadavres (à partir d'un certain seuil) | digère moins bien l'herbe |
| Broutage | mange le feuillage des bois, d'autant mieux que le corps est grand | herbe un peu moins bien digérée une fois développé |
| Insectivorie | attrape les insectes des terres chaudes et humides, mieux si le corps est petit | herbe nettement moins bien digérée une fois développé |
| Granivorie | casse les graines des prairies sèches, mieux si le corps est petit | herbe nettement moins bien digérée une fois développé |
| Résistance | limite la fièvre et les pertes dues aux parasites | entretien des défenses immunitaires |
| Digestion des algues | permet de se nourrir en surface et sur les fonds | réduit le rendement de l’herbe |

Aucun gène n'est « le meilleur » : tout est compromis. C'est l'environnement que **vous** créez qui
décide quels individus survivent. Les créatures changent d'apparence avec leurs gènes : plus
grosses, pattes plus longues, gros yeux, fourrure claire, grandes oreilles, bosse, cornes…

## Trois pressions de l'environnement

- **La température** : froid aux pôles et en montagne, chaleur à l'équateur.
- **L'humidité** : l'eau rend les terres vivables ; loin des mers il faut savoir stocker l'eau.
- **L'altitude** : au-dessus de 2 000 m l'air se raréfie, seuls les grands poumons s'y installent.

Chaque pression a sa carte, et vos pouvoirs les modifient toutes.

## Forêts et canopée

Les forêts poussent là où l'air est humide et le climat doux ; elles mettent quelques minutes à
s'installer et brûlent avec le feu, les volcans et les météorites (carte « Forêts »). Sous leur
couvert l'herbe se fait rare, mais des fruits poussent dans la canopée. Seules les créatures qui ont
évolué assez d'escalade y montent : elles y trouvent une nourriture que les brouteurs ne touchent pas,
et un abri contre les prédateurs qui ne savent pas grimper. Certaines espèces finissent par vivre
dans les arbres ; c'est le premier pas vers le planage.

## Prédateurs et proies

Les carnivores chassent les herbivores : ils les repèrent, bondissent, et se reposent une fois
rassasiés. Les proies fuient les prédateurs qu'elles voient. Avec des prédateurs, les troupeaux
deviennent plus rapides, plus vigilants, se couvrent de cornes… ou disparaissent. Les prédateurs,
eux, meurent de faim si leurs proies leur échappent.

Rien ne se perd : un animal mort laisse un cadavre (des ossements sur la planète, carte « Cadavres »).
Les charognards s'en nourrissent, chasseurs comme herbivores devenus opportunistes, puis les
décomposeurs rendent le reste au sol, plus vite au chaud et à l'humidité. Les sols ainsi enrichis
nourrissent de nouvelles plantes.

Le sol ne nourrit pas que les brouteurs d'herbe : le feuillage pousse avec les arbres, les insectes
dans les terres chaudes et humides, les graines dans les prairies sèches (cartes « Feuillage »,
« Insectes », « Graines »). Chaque nourriture demande son corps : un grand estomac pour les feuilles,
un museau fin pour les insectes, un bec dur pour les graines, visibles sur les créatures et dans la
galerie des ancêtres. L'inspecteur indique ce que mange chaque espèce. Plusieurs espèces finissent
ainsi par se partager un même territoire : l'une broute, l'autre grimpe aux fruits, une troisième
vit de graines.

## Explorer les sept habitats

Une même case peut accueillir des animaux à plusieurs hauteurs. Ils se disputent la nourriture et
chassent dans leur couche. Les petits corps peuvent chercher des insectes dans le sous-bois. Sous
terre, les griffes donnent accès aux tubercules des plantes épineuses. Les nageoires permettent
de gagner les eaux de surface et de plonger vers les laminaires des fonds peu profonds. Les animaux
légers et rapides munis d’une membrane assez développée peuvent voler et attraper des insectes en
plein air. La carapace ralentit son porteur et protège des attaques. À la tombée de la nuit,
les créatures à la perception fine dotées d’antennes conservent leur portée de vision.

Les animaux sociables rejoignent des congénères. Une sentinelle réduit les risques d’une attaque,
et deux chasseurs peuvent se partager une prise. Les rassemblements favorisent aussi la propagation
de la fièvre. La carte **Santé** montre les malades en rouge et les porteurs de parasites en violet.
La carte **Migrations** relie, du bleu au doré, les cases du dernier trajet collectif de chaque espèce.

Dans l’inspecteur, la **dépendance aux arbres** indique la part de l’énergie tirée des fruits au
dernier bilan. En retour, les frugivores transportent des graines et accélèrent la reconquête du
terrain par les arbres. Survolez les détails de l’espèce pour voir les semis réussis, les habitats
occupés, les innovations, les interactions et les huit derniers trajets. Faites défiler le panneau
pour consulter les gènes et la courbe de population.

## Naissance de nouvelles espèces

Une population devient une **espèce fille** quand trois conditions sont réunies. Ses gènes ont
divergé, elle ne se reproduit plus avec le reste de son espèce et son corps, son climat ou sa niche
l'en distinguent. Le jeu dit comment elle est née : une montagne, une île, deux climats, une vie dans
les arbres plutôt qu'au sol, ou des préférences de reproduction qui ont divergé. À sa naissance, le temps ralentit et
la caméra rejoint la population. La galerie compare alors la nouvelle espèce à son espèce mère et
propose un nom, que vous pouvez changer dans l'inspecteur.

**La galerie des ancêtres** s'ouvre par le bouton « Ancêtres et comparaison » de l'inspecteur et se
ferme avec Échap. Elle montre l'arbre des espèces, où une croix marque les espèces éteintes. Trois
portraits y figurent : l'ancêtre originel ou une espèce fixée comme référence, une forme
intermédiaire de la lignée et l'espèce actuelle. Les gènes sont classés selon leur écart.

## Vos pouvoirs

**Édition** rassemble le relief, le climat, la végétation et les lâchers. **Pouvoirs** regroupe
les interventions exceptionnelles. **Labo** sert à régler une zone et à comparer deux colonies.
Sélectionnez un outil puis cliquez sur **Épingler** pour le retrouver dans **Favoris**.
Quand le niveau utilise l’énergie divine, le prix indiqué est celui d’une application du pinceau.

Pour créer une île, choisissez **Élever** (2) et maintenez le clic gauche sur la mer. Suivez
l’altitude en mètres dans **Case**, en bas à gauche. Réglez la taille, la force et la douceur du
pinceau avant de peindre. Avec **Aplanir**, Alt+clic prélève une altitude de référence.
Le réglage du niveau marin montre quelles cases seraient submergées avant de l’appliquer.
En bac à sable, **Annuler** (Ctrl+Z) revient sur les derniers traits de relief et Ctrl+Maj+Z les
rétablit. Quand l’édition coûte de l’énergie, le dernier trait peut être annulé et remboursé
pendant dix secondes réelles.

| Accès | Outil | Effet |
|---|---|---|
| 1 | Creuser | creuse mers et lacs ; les rivages verdissent |
| 2 | Élever | soulève collines et montagnes |
| 3 / 4 | Refroidir / Réchauffer | change le climat d'une zone |
| 5 | Pluie | humidifie une région, les plantes reprennent |
| 6 | Sécheresse | assèche une région |
| 7 | Semer | fait pousser des plantes |
| 8 | Herbivores | introduit une nouvelle espèce d'herbivores |
| 9 | Prédateurs | lâche une meute de carnivores |
| 0 | Rayons cosmiques | les naissances mutent beaucoup plus pendant une minute |
| Pouvoirs | Épidémie | frappe les troupeaux denses et les espèces peu diversifiées |
| Pouvoirs | Volcan | lave, destruction, puis les sols les plus fertiles de la planète |
| Pouvoirs | Météorite | cratère, incendie, extinction partielle |
| Pouvoirs | Éclipse | impose la nuit pendant 3 minutes |
| Pouvoirs | Sanctuaire | empêche les captures pendant 3 minutes |
| Pouvoirs | Glaciation | abaisse la température cible de 18 °C au centre pendant 5 minutes |
| Édition | Forêt dense | fait pousser des arbres dont le maintien dépend du climat |
| Labo | Zone expérimentale | règle le climat, la repousse, la chasse, la concurrence, le rayon et la durée |
| Pouvoirs | Bénédiction | favorise pendant 4 minutes la reproduction selon un caractère déjà présent |
| Labo | Colonies jumelles | installe deux groupes de la même espèce sur deux sites au choix |

Les pouvoirs les plus destructeurs demandent un second clic de confirmation sur la zone.

## L'expérience des deux îles

1. Mettez le jeu en pause et choisissez une espèce vivante dans la fiche de droite.
2. Ouvrez **Labo → Colonies jumelles**. Cliquez sur une rive, puis sur une autre.
   Chaque colonie reçoit dix individus avec les mêmes génomes de départ. Le second clic
   coûte 24 unités d'énergie. Échap annule le premier point.
3. Sélectionnez **Zone expérimentale**. Cliquez sur les réglages pour faire défiler les valeurs.
   Laissez l'humidité à +30 % et cliquez sur la première rive. Laissez la seconde intacte.
   Les animaux restent libres de partir. Les durées suivent le temps de la simulation.
4. Reprenez à ×1 ou ×10. Observez la végétation, puis ouvrez **Comparer les populations**.
   **Voir A** et **Voir B** ramènent la caméra aux sites de départ. Comparez les repas, les décès,
   les naissances et les gènes. Une différence entre les groupes peut aussi venir du hasard.
   Un nouveau lâcher remplace le suivi précédent et laisse les animaux sur la planète.

La carte **Potentiels** montre la meilleure couche de chaque case. Survolez-la pour lire les
scores des différentes couches et les conditions d'accès. Avant un lâcher de chasseurs, consultez
**Refuges** et **Famine**. Ces cartes donnent des indices à partir du milieu et des proies disponibles.

Dans le journal, **Découvertes et repas** retrouve les innovations et les aliments qui ont
atteint pour la première fois 10 % des apports énergétiques d'une espèce sur un bilan.
Le bouton **Voir** ramène à la case du repas, même après un passage à ×100.

## Un monde vivant

Les biomes se couvrent de pins, de feuillus, de palmiers, de buissons, de cactus, d'herbes, de
fleurs, de champignons, de roseaux et de rochers. Algues et coraux tapissent les mers peu
profondes. Des vols d'oiseaux survolent les terres et des bancs de poissons croisent sous la
surface. La végétation pousse ou dépérit avec les plantes de la simulation : arrosez un désert et
il verdit sous vos yeux.

## Lire et disposer les panneaux

Pour profiter de la planète, cliquez sur **Observer** en bas de l’écran. L’outil actif est
désélectionné. L’heure, la vitesse et les effectifs restent visibles. Double-cliquez sur une
créature pour suivre ses déplacements et lire sa génération, son énergie et son âge. **Échap**
ou **Afficher l’interface** restitue les panneaux. Un raccourci d’outil les réaffiche aussi.

La fiche d’espèce présente d’abord les causes de décès, la nourriture et le confort. **Besoins**,
**Biologie** et **Gènes** permettent de rejoindre directement une section. La molette parcourt
la fiche entière, jusqu’aux observations sur l’écologie et les migrations.

Dans **Carte**, choisissez **Terrain**, **Ressources** ou **Faune** pour voir les calques du
groupe. La planète garde sa carte jusqu’au choix d’un calque. **H** parcourt toutes les cartes.

Le bandeau distingue les effectifs de leur variation sur la dernière minute simulée ou depuis
le début de la partie si elle est plus récente. « 18  −33 en 59 s » signifie que 18 individus
sont en vie et qu’il y en avait 51 il y a 59 secondes. La ligne du dessous distingue les naissances
des lâchers, compte les décès et extinctions et compare le stock mondial d’herbe en début et en
fin de période. Les records sont mesurés depuis le début de la session ou le chargement.
La fiche d’espèce compte les individus en vie, y compris en pause. Le « Dernier relevé »
de l’objectif correspond au dernier décompte utilisé pour valider sa progression.
Les découvertes comprennent les espèces éteintes. Cliquez sur **Livre de la planète** dans
le bandeau des effectifs pour consulter le prochain palier dans **Recherche**.

**Texte ±** change la taille dans les menus et en jeu. Cliquez sur **Disposition**, faites glisser
un panneau pour le déplacer et maintenez Maj en le faisant glisser horizontalement pour régler sa
taille. Le clic droit verrouille ou déverrouille le panneau. **Terminer** rend la main à la planète,
**Par défaut** restaure la disposition d’origine. La disposition est propre à la partie en cours.

## Le livre de la planète

- **Recherche** montre l’arbre entier, les prérequis et les paliers de population et de diversité.
  Chaque palier accorde un choix. Les autres branches restent accessibles aux paliers suivants.
  Un nœud augmente la capacité d’accueil et peut ouvrir un outil d’édition ou rendre un gène
  possible pour les prochaines naissances. Son apparition dépend des mutations.
- **Chronique** retrouve les interventions, leurs suites observées, les premières historiques
  et les ères. Les entrées situées permettent de revenir sur la planète au lieu de l’événement.
- **Codex** rassemble les espèces vivantes et éteintes, leur histoire et leurs spécimens
  remarquables. Ouvrez-le aussi depuis la fiche d’espèce.
- **Fiche de vie** suit un individu, ses besoins, son activité, sa famille et l’origine de ses
  gènes quand elle est connue. Choisissez **Résumé**, **Détail** ou **Expert**.
- **Partie** réunit le bilan du monde, le suivi du défi en cours et les records associés à la
  graine et au mode de jeu.

## Ce que vous pouvez observer

- **Le temps** : pause, ×1, ×10, ×100, pour des siècles d'évolution en quelques minutes.
- **Les cartes** : biomes, température, humidité, altitude, plantes, densité, prédateurs, mutations.
- **L'inspecteur d'espèce** : régime, moyenne de chaque gène, plage de confort, cause principale de
  mortalité, courbe de population. Double-cliquez sur une créature pour la suivre.
- **Le journal** : naissances d'espèces, spéciations, adaptations, explosions et effondrements de
  population, nouvelles menaces, colonisations de biomes, changements de climat, extinctions et
  conséquences de vos pouvoirs. Chaque événement garde sa cause (« Cause principale : la faim »,
  « chassés par les Krelafang »), son contexte et sa conséquence ; l'historique est sauvegardé.

## Objectifs et défis

1. **Premier souffle** : amenez la vie à 300 individus.
2. **Le grand froid** demande dix individus d'une même espèce vivant à −10 °C ou moins.
   Parmi eux, trois doivent être nés dans le froid après le début du défi et y avoir atteint
   l'âge adulte. Vérifiez la température réelle sur la carte.

Le directeur d'évolution propose aussi des défis facultatifs selon les habitats, les espèces
et les événements de la partie. Il signale les occasions et les dangers sans modifier les gènes.

Le menu **Nouvelle partie** propose aussi **L’archipel**, **Le long hiver** et **Le dernier refuge**.
Leurs objectifs, restrictions, coûts et éventuels plafonds de recherche
s’affichent avant le départ. Consultez **Partie** pour le résultat et les records par graine.

## Commandes

| Action | Commande |
|---|---|
| Tourner la planète | clic droit glissé (ou flèches) |
| Zoomer | molette |
| Choisir un pouvoir | touches 1 à 0 ou barre de pouvoirs |
| Utiliser le pouvoir | clic gauche (maintenu pour les pinceaux) |
| Suivre une créature | double-clic |
| Annuler | Ctrl+Z |
| Rétablir un trait de relief en bac à sable | Ctrl+Maj+Z |
| Pause / vitesse | Espace, + / - |
| Changer de carte | H |
| Fermer le panneau actif, quitter un outil ou ouvrir la pause | Échap |

## Autres fonctionnalités

- Sauvegarde, chargement et sauvegarde automatique.
- Menu principal et menu pause.
- Jeu en français et en anglais.
- Cycle jour/nuit, nuages, atmosphère, mer translucide.

## Modifier le jeu sans toucher au code

Tout se règle dans l'éditeur, dans `Content/` :

- **Modèles 3D des créatures** : `Data/Creatures/DA_Visuals_Herbivore` et `DA_Visuals_Carnivore`
  listent les parties du corps (maillage, matériau, position, gène qui les fait grandir). Pour de
  vrais modèles animés, créez un Blueprint enfant de `BP_CreatureCloseUp` et branchez-le dans
  *Close Up Actor Class* : il remplace les créatures proches de la caméra et reçoit gènes et
  posture.
- **Espèces** : `DA_Archetype_Herbivore` / `DA_Archetype_Carnivore` (régime, corps, chasse, gènes
  des fondateurs). Dupliquez-en un pour inventer un nouveau type d'animal.
- **Gènes** : `Data/DA_Genome` ; un nouveau gène s'ajoute en une ligne (jusqu'à 64), un nouveau module
  corporel aussi (jusqu'à 16, comme les pattes). Les sauvegardes retrouvent les gènes par leur nom.
  La section *Phenotype* décrit ce que les gènes font du corps : chaque trait (taille, locomotion...)
  combine des gènes et des modules, et c'est lui que lisent les règles du jeu.
- **Facteurs d'environnement** : `Data/DA_SimulationConfig`, section *Environment* ; ajoutez par
  exemple un « Custom factor » (toxicité, salinité…) relié à un gène de tolérance.
- **Pouvoirs** : `Data/Powers/DA_Power_*` ; chaque pouvoir est une liste d'actions à combiner, ou
  à écrire en Blueprint.
- **Édition, recherche et scénarios** : `Data/Powers/DA_Tool_*`, `Data/DA_ResearchTree`,
  `Data/DA_Chronicle` et `Data/Levels/DA_Challenge_*`.
- **Flore** : `Data/DA_Flora` (maillages, biomes, densités) ; **faune décorative** : composant
  *Ambient Life* de `Blueprints/BP_Planet`.

## Lancer le jeu

Ouvrez `evolution.uproject` avec Unreal Engine 5.9 puis cliquez sur *Play* (la carte du jeu est
`L_Planet`, le menu principal `L_MainMenu`). Le dossier `Tools/` contient des scripts pour compiler,
générer le contenu, traduire et lancer le jeu en ligne de commande.

Depuis la racine du projet, en PowerShell et avec l’éditeur fermé :

```powershell
.\Tools\Build.ps1
.\Tools\RunGame.ps1 -Map /Game/Maps/L_MainMenu
```

Les panneaux et le parcours de vérification sont détaillés dans l’[inventaire de l’interface](Docs/UI/Inventaire.md).

Les créatures, plantes et effets sont des modèles provisoires, faits pour être remplacés.
