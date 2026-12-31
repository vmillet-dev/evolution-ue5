# Evolution *(titre provisoire)*

Un jeu de dieu jardinier sur une petite planète vivante. Vous ne contrôlez pas les créatures :
vous façonnez leur monde (l'eau, le relief, le climat, les catastrophes) et la sélection naturelle
fait le reste. Génération après génération, les espèces s'adaptent à ce que vous leur faites vivre,
se séparent en nouvelles espèces, chassent ou se font chasser.

> Prototype réalisé avec Unreal Engine 5.9.

[Installer et lancer](#lancer) · [Commandes du joueur](#commandes) · [Documentation du projet](#documentation) · [Travail en cours](ROADMAP.md)

## Commencer une partie

Dans **Nouvelle planète**, choisissez un monde de départ (mer intérieure, grandes plaines, archipel, calotte ou océan),
puis changez son eau, sa chaleur et son relief : la planète se transforme sous vos yeux et se tourne à la souris.
**Au hasard** en donne une autre. **Partager ce monde** donne un code court qui rend exactement la même planète.
On peut commencer avec les premiers herbivores, ou sans personne, et choisir l'**Évolution libre**, où tout est ouvert
dès le départ.

Dans le livre, page **Votre planète**, **Garder cette planète comme modèle** conserve le relief, le niveau de la
mer, le climat et le sol. Ce modèle rejoint ensuite les mondes de départ de **Nouvelle planète**.
**Reprendre**, dans le menu principal, rend la planète quittée, qui vit derrière lui.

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
- **L'humidité** : la mer et la pluie rendent les terres vivables ; dans les régions sèches il faut savoir stocker l'eau.
- **L'altitude** : au-dessus de 2 000 m l'air se raréfie, seuls les grands poumons s'y installent.

Chaque pression a sa carte, et vos pouvoirs les modifient toutes.

## Forêts et canopée

Les forêts poussent là où l'air est humide et le climat doux, au bord de l'eau comme à l'intérieur des
terres bien arrosées ; elles mettent quelques minutes à s'installer et brûlent avec le feu, les volcans et les météorites (lentille « Forêts »). Sous leur
couvert l'herbe se fait rare, mais des fruits poussent dans la canopée. Seules les créatures qui ont
évolué assez d'escalade y montent : elles y trouvent une nourriture que les brouteurs ne touchent pas,
et un abri contre les prédateurs qui ne savent pas grimper. Certaines espèces finissent par vivre
dans les arbres ; c'est le premier pas vers le planage.

## Prédateurs et proies

Les carnivores chassent les herbivores : ils les repèrent, bondissent, et se reposent une fois
rassasiés. Les proies fuient les prédateurs qu'elles voient. Avec des prédateurs, les troupeaux
deviennent plus rapides, plus vigilants, se couvrent de cornes… ou disparaissent. Les prédateurs,
eux, meurent de faim si leurs proies leur échappent.

Rien ne se perd : un animal mort laisse un cadavre (des ossements sur la planète, lentille « Cadavres »).
Les charognards s'en nourrissent, chasseurs comme herbivores devenus opportunistes, puis les
décomposeurs rendent le reste au sol, plus vite au chaud et à l'humidité. Les sols ainsi enrichis
nourrissent de nouvelles plantes.

Le sol ne nourrit pas que les brouteurs d'herbe : le feuillage pousse avec les arbres, les insectes
dans les terres chaudes et humides, les graines dans les prairies sèches (lentilles « Feuillage »,
« Insectes », « Graines »). Chaque nourriture demande son corps : un grand estomac pour les feuilles,
un museau fin pour les insectes, un bec dur pour les graines, visibles sur les créatures et dans la
galerie des ancêtres. La page d'une espèce, dans le Codex, indique ce qu'elle mange. Plusieurs espèces finissent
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
de la fièvre. La lentille **Santé** montre les malades en rouge et les porteurs de parasites en violet.
La lentille **Migrations** montre les derniers trajets collectifs, du départ à l’arrivée.

La page d’une espèce, dans le **Codex**, dit la part de l’énergie tirée des fruits au dernier bilan. En
retour, les frugivores transportent des graines et accélèrent la reconquête du terrain par les arbres.
La même page donne les semis réussis, les habitats occupés, les innovations, les interactions et les
derniers trajets, puis les gènes et la courbe de population.

## Naissance de nouvelles espèces

Une population devient une **espèce fille** quand trois conditions sont réunies. Ses gènes ont
divergé, elle ne se reproduit plus avec le reste de son espèce et son corps, son climat ou sa niche
l'en distinguent. Le jeu dit comment elle est née : une montagne, une île, deux climats, une vie dans
les arbres plutôt qu'au sol, ou des préférences de reproduction qui ont divergé. À sa naissance, le temps ralentit et
la caméra rejoint le premier de la lignée. **Faire connaissance** le montre en grand, à côté de sa mère, avec ce qui les
sépare en trois idées. C'est là que vous choisissez son nom : le jeu en propose un, **Un autre** en tire un nouveau, Entrée
valide et le temps repart. Vous pourrez toujours le changer dans la page de l'espèce.

**La galerie des ancêtres** s'ouvre depuis la page de l'espèce, dans le Codex, et se ferme avec Échap. Elle montre l'arbre des espèces, où une croix marque les espèces éteintes. Trois
portraits y figurent : l'ancêtre originel ou une espèce fixée comme référence, une forme
intermédiaire de la lignée et l'espèce actuelle. Les gènes sont classés selon leur écart.

## Vos outils

La ligne du bas range les outils en six familles. Un clic, ou une touche de 1 à 6, ouvre une famille
au-dessus de la ligne ; une seconde touche, de 1 à 0, prend l’outil. Deux chiffres mènent donc toujours
au même outil : 1 puis 2 pour **Élever**. Ses réglages prennent la place de la liste, et la planète se
peint au clic gauche.

| Famille | Outils, dans l’ordre des touches |
|---|---|
| 1 · Terre | Creuser, Élever, Aplanir, Lisser, Sols, Sol riche, Sol pauvre, Niveau marin |
| 2 · Climat | Refroidir, Réchauffer, Pluie, Sécheresse, Climat local, Oasis, Source chaude, Vents, Météo, Ciel et saisons |
| 3 · Plantes | Semer, Forêt, Lichens, Champignons, Cactus, Fourrés, Herbes, Saules nains, Récif |
| 4 · Animaux | Herbivores, Prédateurs, Manne, Sanctuaire, Bénédiction, Rayons, Épidémie |
| 5 · Prodiges | Abondance, Volcan, Météorite, Éclipse, Glaciation |
| 6 · Labo | Zone d’essai, Jumelles, Grondement, Leurre, Chaleur |

Avant chaque geste, une carte près de la zone visée dit ce qui est en jeu : ce qui change, qui vit là,
combien d’animaux la valeur visée dépasse, et ce qui peut suivre. Elle ne prédit jamais le résultat. Les
outils les plus destructeurs demandent un second clic sur la zone. Quand le niveau utilise l’énergie
divine, le prix indiqué est celui d’une application du pinceau.

Pour créer une île, choisissez **Élever** et maintenez le clic gauche sur la mer ; l’altitude s’affiche en
mètres. Avec **Aplanir**, Alt+clic prélève une altitude de référence. **Niveau marin** et **Ciel, saisons**
touchent toute la planète : on prépare, on regarde, puis on applique, avec une case pour garder d’abord ce
monde. En évolution libre, Ctrl+Z revient sur les derniers traits de relief et Ctrl+Maj+Z les rétablit.
Quand l’édition coûte de l’énergie, le dernier trait peut être annulé et remboursé pendant dix secondes
réelles.

## L'expérience des deux îles

1. Arrêtez le temps (Espace) et cliquez sur le portrait d’une espèce, en bas à gauche.
2. Ouvrez **Labo**, puis **Jumelles**. Cliquez sur une rive, puis sur une autre. Chaque colonie reçoit dix
   individus avec les mêmes génomes de départ. Échap annule le premier point.
3. Prenez **Zone d’essai** et cliquez sur la première rive : la zone se pose, et une carte propose des
   questions toutes prêtes (« Survivent-ils au froid ? », « Et sans chasseurs ? »), ou vos propres réglages.
   Laissez la seconde rive intacte. Les animaux restent libres de partir. Les durées suivent le temps de
   la planète.
4. Reprenez à ×1 ou ×10. Observez la végétation, puis ouvrez la fiche de l’espèce et **Comparer** : une phrase
   dit qui gagne, et les lignes vont du plus grand écart au plus petit. **Voir A** et **Voir B** mènent à ceux
   qui vivent là. **Garder ce résultat** l’écrit dans la chronique. Une différence entre les groupes peut aussi venir
   du hasard. Un nouveau lâcher remplace le suivi précédent et laisse les animaux sur la planète.

La lentille **Potentiels** montre où la vie trouverait de la place. Survolez un lieu pour lire ce que vaut
chaque couche. Avant un lâcher de chasseurs, consultez **Refuges** et **Famine**. Ces lentilles donnent des
indices à partir du milieu et des proies disponibles.

## Un monde vivant

Les biomes se couvrent de pins, de feuillus, de palmiers, de buissons, de cactus, d'herbes, de
fleurs, de champignons, de roseaux et de rochers. Algues et coraux tapissent les mers peu
profondes. Des vols d'oiseaux survolent les terres et des bancs de poissons croisent sous la
surface. La végétation pousse ou dépérit avec les plantes de la simulation : arrosez un désert et
il verdit sous vos yeux.

## L’écran

Tout tient sur deux bords, le milieu reste au monde. En haut : l’objectif, la saison du lieu que vous
regardez et les vitesses, le livre (ou la **Recherche**) et le menu. En bas : les espèces, l’énergie, les
six familles d’outils, les lentilles et la petite planète. Une seule chose s’ouvre à la fois, et Échap la
referme.

**Trouver les animaux.** Un clic sur un portrait allume l’espèce : un repère se pose sur chaque troupeau, et
une carte au bord de l’écran compte ceux qui sont hors de vue. Un second clic, ou Tab, mène au troupeau suivant.
**Affamés**, **Jeunes**, **Chasseurs** et **Au hasard** cherchent un animal pour vous. La petite planète montre
tous les troupeaux : un clic y conduit la caméra. Un portrait cerclé de braise signale une espèce en danger.

**Rencontrer un animal.** Un clic sur un animal ouvre sa carte, reliée à lui par un fil : ce qu’il veut, ce qui
lui manque, qui l’entoure. **Suivre** ou un double clic attache la caméra à ses pas.

**Sa fiche.** Chaque animal a un nom. **En savoir plus** ouvre sa fiche : sa vie jusqu’ici, son corps comparé aux
siens et le prix de chaque atout, sa famille sur trois générations, les terres où il pourrait vivre. Un clic sur un
proche passe à l’autre fiche. **Montrer les chiffres** donne le détail, jusqu’au dernier gène.

**La page d’une espèce.** **Fiche**, à côté des repères d’une espèce, ouvre sa page : leur nombre au fil des ans et les
grands moments de leur histoire, ce qui pèse sur eux, ce qu’ils mangent, ce qui a changé depuis le premier jour. Le crayon
change leur nom ; **Les trouver** mène au troupeau.

**L’arbre de la vie.** **Leur lignée** montre toute la famille couchée dans le temps : une branche par espèce, épaisse
selon leur nombre, coupée là où le dernier est mort. En dessous, trois animaux à la même échelle disent comment ils
ont changé.

**Comparer deux populations.** **Comparer** met face à face deux populations d’une espèce : colonies jumelles du laboratoire, deux terres,
ou une zone d’essai et ses environs. Une phrase dit qui gagne, puis les lignes vont du plus grand écart au plus petit.
S’il n’y a qu’une population, la page propose de poser des colonies jumelles.

**Les lentilles.** 37 cartes en quatre familles colorent la planète : terrain, à manger, animaux, air.
La légende donne les bornes de l’échelle et, pour la température ou l’humidité, ce que chaque espèce
supporte. Survolez un lieu : une phrase, trois jauges, ce qu’on y mange et qui pourrait y vivre. **H** passe à la
lentille suivante, un second clic rend la planète telle qu’elle est. Beaucoup d’outils allument la lentille qui
leur est utile.

**Les nouvelles.** Une première sur la planète ou une espèce qui disparaît prend le haut de l’écran ; une
migration, une fièvre ou un nouveau menu se lisent à droite ; le reste passe sur une ligne. Chacune est plantée
là où elle a lieu, et un clic y mène. **Pourquoi ?** ouvre sa page dans la chronique.

**Arrêter le temps.** Espace arrête le temps et rien d’autre : on peut regarder, viser et agir, et un fin
liseré le rappelle. Échap fige tout et ouvre le menu : garder la partie, **Mes planètes**, recommencer.

**Observer et photographier.** **P** ne laisse que la planète. Choisissez un cadre, l’heure de la lumière, arrêtez le temps ou non, et
appuyez sur le déclencheur (ou Entrée) : l’image est gardée sans interface, avec une carte postale au nom de l’animal, prête à envoyer.
Sans la souris, tout s’efface en trois secondes. L’heure choisie n’éclaire que la photo : la vie de la planète n’en sait rien.
**Mes photos**, dans la collection, les garde toutes, avec un clic vers l’animal ou vers sa planète ; sa fiche montre les siennes.
Le dossier `Saved/Photos` contient les cartes postales.

**Options.** Depuis le menu ou la pause : qualité de l’image et images par seconde, touches et vitesse de la souris, langue, sauvegarde automatique,
annonces, taille du texte, couleurs des espèces pour les daltoniens, mouvements réduits, contraste. Chaque choix se voit aussitôt.

**Mes planètes.** Chaque partie est une planète, avec son nom, son âge et ses habitants ; en commencer une n’en
efface aucune. Une frise permet de remonter le temps : le premier jour, la naissance d’une espèce, la veille du
grand froid, le monde d’avant une transformation. Revenir en arrière garde d’abord le monde que l’on quitte.
Une planète supprimée peut être remise pendant trente jours.

## Le livre de la planète

- **Recherche** montre toutes les pistes à la fois : quatre branches autour d’un tronc, et sur l’horizon ce
  que la planète offre d’elle-même. Un clic sur une piste dit ce qu’elle apporte, pourquoi elle servirait ici
  aujourd’hui, et ce qu’elle coûte. Chaque palier de population ou de diversité accorde un choix : trois idées
  pour cette planète, l’arbre entier à un clic, et **Plus tard** si vous préférez attendre. Une piste
  augmente la capacité d’accueil, peut ouvrir un outil, ou rend un gène possible pour les prochaines naissances :
  son apparition dépend du hasard, et le portrait du premier qui l’a prend alors la place du signe.
- **Chronique** raconte toute l’histoire d’un regard : une colline par espèce, les ères, et les moments qui ont
  compté. Un clic sur l’un de vos gestes dit ce qu’il a fait aussitôt, ce qui a suivi, et si le lien est sûr,
  probable, ou peut-être un hasard. **Voir l’endroit** y mène.
- **Collection** donne une vitrine à chaque espèce, vivante ou disparue ; chacune ouvre sa page. Les vitrines vides
  portent l’indice de ce qui n’est pas encore arrivé ici. À côté, les héros de la planète et ses premières fois.
- **Votre planète** la montre de loin, avec son nom (le même pour tous ceux qui jouent cette graine), vos buts, et
  les parties déjà jouées ici : leur chemin de recherche, leurs chiffres. On peut y garder ce monde comme modèle,
  ou recommencer depuis le premier jour.

## Ce que vous pouvez observer

- **Le temps** : pause, ×1, ×10, ×100, pour des siècles d'évolution en quelques minutes.
- **Les lentilles** : climat, relief, chaque nourriture, foule, chasseurs, santé, vent, bruits, odeurs…
- **La page d’une espèce** : régime, moyenne de chaque gène, plage de confort, cause principale de
  mortalité, courbe de population.
- **Les nouvelles et la chronique** : naissances d'espèces, adaptations, explosions et effondrements de
  population, nouvelles menaces, colonisations, changements de climat, extinctions et conséquences de
  vos gestes. Chaque événement garde sa cause (« Cause principale : la faim », « chassés par les
  Krelafang »), son contexte et sa conséquence ; l'historique est sauvegardé.

## Objectifs et défis

1. **Premier souffle** : amenez la vie à 300 individus.
2. **Le grand froid** demande dix individus d'une même espèce vivant à −10 °C ou moins.
   Parmi eux, trois doivent être nés dans le froid après le début du défi et y avoir atteint
   l'âge adulte. La lentille **Température** montre où il fait assez froid.

Le directeur d'évolution propose aussi des défis facultatifs selon les habitats, les espèces
et les événements de la partie. Il signale les occasions et les dangers sans modifier les gènes.

La page **Défis** du menu propose **Le long hiver**, **L’archipel** et **Le dernier refuge**, avec leur record à battre.
Leurs objectifs, restrictions, coûts et éventuels plafonds de recherche
s’affichent avant le départ. À la fin, un seul chiffre dit s’il est gagné, une phrase ce qui a manqué, et **Revoir le
tournant** ouvre la chronique au moment où tout s’est joué. Réessayer ou continuer librement est à un clic.

**Quand le dernier animal meurt**, la planète se tait. Le jeu nomme le dernier, montre la chute de sa première cause à la
fin, et laisse toujours une porte : revenir à un moment gardé avant elle, semer une vie nouvelle, ou recommencer ici.

## Commandes

| Action | Commande |
|---|---|
| Tourner la planète | clic droit ou milieu glissé, ou flèches |
| Zoomer | molette |
| Ouvrir une famille d’outils, puis prendre un outil | 1 à 6, puis 1 à 0 |
| Utiliser l’outil | clic gauche (maintenu pour les pinceaux) |
| Rencontrer un animal, le suivre | clic, double clic ou F |
| Ouvrir le livre de la planète | L |
| Espèce allumée : troupeau suivant | second clic sur le portrait, ou Tab |
| Lentille suivante | H |
| Annuler un trait de relief, le rétablir | Ctrl+Z, Ctrl+Maj+Z |
| Prélever une altitude (Aplanir) | Alt+clic |
| Arrêter le temps, changer de vitesse | Espace, + / - |
| Observer sans interface | P |
| Prendre une photo, en observant | Entrée |
| Fermer ce qui est ouvert, poser l’outil, puis ouvrir la pause | Échap |

Les touches se changent dans les options, sauf Échap, les chiffres et les flèches.

Les menus et les pages se parcourent aussi sans souris : flèches ou Tab, Entrée pour valider, Échap pour revenir. À la
manette, la croix, le bouton du bas et celui de droite.

## Autres fonctionnalités

- Plusieurs planètes gardées, chacune avec ses moments ; sauvegarde automatique, sans à-coup.
- Menu principal, et pause qui fige vraiment tout.
- Jeu en français et en anglais ; options d’image, de touches, de jeu et de lecture.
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

<a id="lancer"></a>

## Lancer le jeu

Ouvrez `evolution.uproject` avec Unreal Engine 5.9 puis cliquez sur *Play* (la carte du jeu est
`L_Planet`, le menu principal `L_MainMenu`). `L_Planet` montre déjà une planète, avec ses biomes et ses
arbres, avant que l’on joue. Si le code C++ a changé, l’éditeur propose de le compiler.
On peut aussi le faire depuis la racine du projet, en PowerShell et avec l’éditeur fermé :

```powershell
.\Tools\Build.ps1
```

Pour un jeu autonome, choisissez **Platforms → Windows → Package Project** dans l’éditeur. Les cartes, les langues et
la version viennent des réglages du projet. **Platforms → Project Launcher** donne le détail de chaque étape.

Les créatures, plantes et effets sont des modèles provisoires, faits pour être remplacés.

<a id="documentation"></a>

## Documentation du projet

Pour reprendre le développement, commencer par **[la feuille de route](ROADMAP.md)**.
Elle indique le travail en cours, les questions ouvertes et les décisions qui précisent la [vision du jeu](Docs/VISION.md).

| Je veux… | Point de départ |
|---|---|
| Trouver le code d’un système ou comprendre une sauvegarde | [Architecture](Docs/ARCHITECTURE.md) |
| Comprendre l’hérédité, la forme ou les gestes d’un animal | [Du génome au mouvement](Docs/PLANS_DU_CORPS.md) |
| Comprendre le climat, la chaleur ou les sens | [Milieu et perception](Docs/MONDE.md) |
| Retrouver un écran, son widget ou une capture | [Interface](Docs/INTERFACE.md) |
| Modifier une ressource ou traduire un texte | [Contenu](Docs/CONTENU.md) · [Animaux dans Blender](Docs/Art/CREATURES.md) · [Flore](Docs/Art/FLORE.md) |
| Reprendre la refonte des animaux, des plantes et des biomes | [Univers 3D](Docs/Art/UNIVERS.md) · [De Blender à Unreal](Docs/Art/PASSAGE.md) |
| Vérifier une modification ou mesurer son coût | [Tests](Docs/TESTS.md) · [Performances](Docs/PERFORMANCES.md) |
| Comprendre une partie depuis la console | [Commandes](Docs/COMMANDES.md) |
| Savoir ce qui a été corrigé, et comment c’est prouvé | [Audit de code](Docs/AUDIT.md#index) |
| Configurer le travail d’un agent | [Consignes du dépôt](CLAUDE.md) |

Mettre à jour le guide du sujet quand une règle change. Les commits et les rapports de vérification conservent
l’historique. Une session, une phase ou une livraison ne justifie pas à elle seule un nouveau document.
