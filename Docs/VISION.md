> Document de référence du propriétaire (vision 2.0, reçu le 19/12/2026), sans les images web.
> L’état d’avancement et les arbitrages sont dans [ROADMAP.md](../ROADMAP.md) ; en cas d’écart, la roadmap prime.

# Nouvelle architecture de game design — Projet Évolution

VISION 2.0 · LABORATOIRE DE L'ÉVOLUTION · GAME DESIGN

Je vais prendre une direction assez ambitieuse : faire de ton jeu un véritable simulateur d'évolution ludique, dans lequel le joueur devient un expérimentateur de la vie.

Je ne veux pas simplement ajouter des fonctionnalités à ton cahier des charges. Je veux revoir l'architecture des mécaniques pour qu'elles forment un ensemble cohérent, où chaque système nourrit les autres.

Mon idée centrale est la suivante :

Le joueur ne crée pas des créatures. Il crée les conditions dans lesquelles certaines formes de vie deviennent possibles.

Il ne choisit pas qu'une espèce développe des ailes. Il crée un environnement dans lequel des organismes capables de planer ont un avantage. Il ne décide pas qu'un prédateur devient rapide. Il met en place un écosystème dans lequel la vitesse devient un facteur de survie.

Et surtout, le joueur doit pouvoir découvrir des évolutions auxquelles il n'avait jamais pensé.

## 1. La nouvelle architecture générale

Je structurerais le jeu autour de six grands systèmes interdépendants.

### Les six piliers systémiques

1\. Le monde vivant

Terrain, climat, ressources, biomes et niches écologiques

2\. L'évolution

Génétique, mutations, héritage, innovations

3\. L'écologie

Relations, compétition, prédation, symbiose

4\. Les phénomènes émergents

Spéciation, migrations, innovations, cascades évolutives

5\. Le dieu jardinier

Terraformation, pouvoirs et pressions sélectives

6\. La chronique vivante

Découvertes, histoires, collection et progression

Ces systèmes ne doivent pas fonctionner indépendamment.

Par exemple :

* Le joueur crée une chaîne de montagnes.

* Une population se retrouve isolée.

* Les ressources et le climat divergent de l'autre côté.

* Les mutations avantageuses ne sont plus les mêmes.

* Les deux populations développent des morphologies différentes.

* Une nouvelle espèce apparaît.

* Une nouvelle niche écologique est occupée.

* Le jeu enregistre une découverte et une nouvelle branche évolutive.

Une seule intervention produit ainsi plusieurs conséquences.

C'est cette profondeur systémique que je chercherais.

## 2. Système génétique : passer d'une liste de statistiques à un véritable organisme évolutif

C'est probablement le système le plus important du projet.

Actuellement, tes gènes sont surtout des paramètres numériques indépendants : taille, vitesse, vision, isolation, etc.

Je conserverais cette base pour la lisibilité, mais je la ferais évoluer vers une architecture en trois niveaux.

### 2.1 Les trois niveaux du génome

Niveau 1

Gènes fondamentaux

Ils déterminent les caractéristiques biologiques de l'organisme.

* Taille corporelle.

* Métabolisme.

* Sensibilité thermique.

* Force musculaire.

* Capacités sensorielles.

* Fécondité.

Niveau 2

Modules morphologiques

Ils déterminent les structures corporelles disponibles.

* Membres.

* Appendices.

* Ailes.

* Nageoires.

* Carapace.

* Cornes.

* Organes sensoriels.

Niveau 3

Régulation biologique

Elle détermine comment les caractéristiques sont exprimées.

* Développement des membres.

* Répartition de la masse.

* Densité du pelage.

* Répartition des pigments.

* Développement des organes.

* Plasticité phénotypique.

Cette séparation est importante.

Deux créatures peuvent avoir les mêmes modules morphologiques, mais présenter des proportions différentes en fonction de leurs gènes de développement.

Tu peux donc obtenir une grande diversité de silhouettes sans créer des centaines de modèles manuellement.

### 2.2 Les mutations deviennent contextuelles

Je propose quatre familles de mutations.

| Type          | Fonctionnement                                        |
| ------------- | ----------------------------------------------------- |
| Variation     | Petite modification d'un gène existant                |
| Régulation    | Un caractère s'exprime davantage ou moins             |
| Structurelle  | Apparition, transformation ou disparition d'un module |
| Recombinaison | Association de variantes provenant de deux parents    |

Mais il faut ajouter une règle fondamentale :

Les mutations apparaissent indépendamment de leur utilité. C'est l'environnement qui détermine leur intérêt.

Une mutation augmentant la densité du pelage ne devrait pas apparaître plus souvent parce que la planète refroidit. Elle devient simplement plus avantageuse lorsque la température baisse.

C'est important pour conserver une sélection naturelle crédible.

### 2.3 Les compromis génétiques

Je développerais un système de compromis beaucoup plus profond.

Exemples :

| Adaptation       | Avantage           | Inconvénient            |
| ---------------- | ------------------ | ----------------------- |
| Grande taille    | Force, défense     | Besoins énergétiques    |
| Longues pattes   | Vitesse            | Coût de déplacement     |
| Grandes ailes    | Portance           | Masse et métabolisme    |
| Gros yeux        | Vision             | Coût de développement   |
| Carapace         | Protection         | Mobilité réduite        |
| Métabolisme lent | Économie d'énergie | Croissance lente        |
| Forte fécondité  | Population rapide  | Petits plus vulnérables |

Il faut même permettre aux compromis d'interagir.

Une créature légère, avec de longues ailes et une faible densité corporelle, pourrait être excellente en vol plané, mais très vulnérable au vent et aux prédateurs terrestres.

Cela rend les combinaisons génétiques intéressantes plutôt que les statistiques maximales.

### 2.4 Le génotype et le phénotype doivent être séparés

Je ferais une distinction technique entre :

* Génotype : les informations génétiques héritées.

* Phénotype : la créature réellement produite par ces informations.

* Performance biologique : la capacité de cette créature à survivre dans un environnement donné.

Exemple :

Une créature possède :

* 0,75 en longueur de membre.

* 0,60 en masse musculaire.

* 0,35 en masse corporelle.

* 0,80 en endurance.

Le jeu calcule une créature relativement légère, avec de longues pattes et une bonne endurance.

Mais son avantage dépend de l'environnement : elle sera performante dans une plaine, moins dans une forêt dense et potentiellement mauvaise nageuse.

Cela permet de rendre l'évolution beaucoup plus riche sans avoir besoin de simuler la physique biologique réelle.

### 2.5 L'héritage génétique et la mémoire des lignées

Je rajouterais un véritable système d'héritage.

Chaque individu possède :

* Un identifiant génétique.

* Deux parents.

* Un génome hérité.

* Des mutations propres.

* Une génération.

* Une appartenance à une lignée.

Lors de la reproduction sexuée, les gènes sont recombinés.

Tu peux également introduire une notion de dominance simplifiée pour certains caractères.

Par exemple, une pigmentation peut être dominante tandis qu'une autre ne s'exprime que lorsque les deux parents transmettent une variante particulière.

Cela permettra de voir réapparaître des caractères qui étaient devenus rares.

Mécanique intéressante : les caractères ancestraux.

Une caractéristique peut rester présente à faible fréquence dans une population, puis redevenir fréquente lorsque l'environnement change.

Exemple : une ancienne lignée possédait une bonne résistance au froid. Après plusieurs dizaines de générations dans un climat chaud, cette caractéristique devient rare. Une glaciation survient et les individus qui la possèdent retrouvent un avantage.

Le joueur assiste alors à une forme de retour évolutif.

C'est une mécanique beaucoup plus intéressante qu'une évolution qui ne ferait que progresser dans une direction.

## 3. Système d'innovation : faire apparaître de nouvelles formes de vie

C'est ici que ton jeu peut vraiment se différencier de ses inspirations.

Je créerais un système appelé Innovations biologiques.

Une innovation est une nouvelle capacité ou structure qui devient accessible à une lignée grâce à une combinaison génétique.

Elle n'est pas directement débloquée par le joueur.

### 3.1 Un arbre d'innovations dynamique

Je ne ferais pas un arbre technologique classique avec des cases à débloquer.

Je ferais un réseau de possibilités biologiques.

Voici des exemples de chemins possibles :

Locomotion terrestre

* Organisme à déplacement rampant.

* Développement de membres.

* Amélioration de la coordination.

* Spécialisation de la locomotion : course, saut ou escalade.

Locomotion aérienne

* Organisme capable de grimper.

* Développement de membranes corporelles.

* Capacité de planer.

* Développement d'une propulsion aérienne.

* Vol actif.

Défense biologique

* Peau épaisse.

* Renforcement de certaines zones corporelles.

* Apparition de plaques protectrices.

* Carapace ou armure spécialisée.

Ces chemins ne doivent pas être obligatoires ni linéaires.

Une espèce peut développer une membrane de planage sans jamais devenir capable de vol actif.

Une autre peut développer une carapace sans avoir besoin de développer des cornes.

Une troisième peut devenir extrêmement rapide sans développer de membres supplémentaires.

### 3.2 Les conditions d'innovation

Chaque innovation possède trois éléments :

* Des prérequis morphologiques.

* Des prérequis génétiques.

* Des conditions écologiques favorables.

Exemple : capacité de vol actif.

| Condition     | Exemple                                     |
| ------------- | ------------------------------------------- |
| Morphologie   | Ailes suffisamment développées              |
| Génétique     | Force musculaire et coordination            |
| Masse         | Rapport puissance/poids suffisant           |
| Énergie       | Métabolisme capable de financer le vol      |
| Environnement | Espace permettant de décoller et d'atterrir |

Le système ne donne pas automatiquement des ailes à une espèce qui en aurait besoin.

Il vérifie si les mutations disponibles et les structures héritées permettent l'émergence de cette capacité.

### 3.3 Les innovations peuvent ouvrir de nouvelles branches

C'est le point le plus intéressant.

Une innovation peut modifier les possibilités futures d'une lignée.

Par exemple :

* L'apparition de nageoires ouvre de nouveaux habitats.

* L'apparition d'ailes permet de coloniser les falaises et les îles.

* Une meilleure perception nocturne permet d'exploiter une niche nocturne.

* Une capacité de creusement permet de vivre sous terre.

* Des organes spécialisés permettent de survivre dans des environnements extrêmes.

Je veux que le joueur découvre progressivement des possibilités qu'il ne connaissait pas.

Et je rajouterais une fonctionnalité de prévisualisation des potentiels évolutifs.

Quand il inspecte une espèce, il peut voir :

* Ses adaptations actuelles.

* Ses faiblesses.

* Les innovations dont elle possède déjà certains prérequis.

* Les niches qu'elle pourrait potentiellement exploiter.

Il ne voit pas le futur exact, seulement des possibilités.

Cela donne envie de suivre une lignée pendant longtemps.

## 4. Système écologique : transformer les espèces en réseau vivant

Je modifierais profondément la logique de la chaîne alimentaire.

Au lieu de considérer simplement :

Plantes → Herbivores → Carnivores → Décomposeurs.

Je créerais un réseau écologique dynamique.

### 4.1 Les interactions entre espèces

Chaque espèce peut entretenir plusieurs types de relations avec les autres.

Prédation

Une espèce capture et consomme une autre espèce.

Conséquence : pression sélective sur les proies.

Compétition

Deux espèces utilisent les mêmes ressources.

Conséquence : spécialisation alimentaire ou territoriale.

Mutualisme

Deux espèces tirent un bénéfice de leur relation.

Conséquence : dépendance écologique possible.

Parasitisme

Une espèce utilise une autre comme ressource.

Conséquence : évolution des défenses et résistances.

Commensalisme et charognage

Une espèce profite des restes ou des activités d'une autre.

Conséquence : nouvelles sources de nourriture.

Une même espèce pourrait entretenir différentes relations selon les circonstances.

Un organisme omnivore peut être en compétition avec un herbivore dans une région et devenir charognard dans une autre.

C'est ce qui rendra le réseau intéressant.

### 4.2 La spécialisation alimentaire

Je ferais évoluer le régime alimentaire au lieu de le représenter uniquement par une valeur entre herbivore et carnivore.

Chaque espèce possède une efficacité digestive pour différentes ressources :

| Ressource         | Exemple de spécialisation |
| ----------------- | ------------------------- |
| Herbes            | Herbivore terrestre       |
| Feuilles          | Brouteur arboricole       |
| Fruits            | Frugivore                 |
| Graines           | Granivore                 |
| Insectes          | Insectivore               |
| Petites créatures | Prédateur                 |
| Cadavres          | Charognard                |
| Algues            | Organisme aquatique       |

Une créature peut être omnivore, mais cela ne veut pas dire qu'elle est excellente partout.

Elle possède un rendement énergétique spécifique pour chaque catégorie.

### Nouvelle mécanique : la spécialisation opportuniste

Imagine une espèce omnivore qui se nourrit principalement de fruits.

Une sécheresse fait disparaître une grande partie de la végétation fruitière.

Certains individus, qui consomment davantage d'insectes, survivent mieux.

Leur descendance hérite de caractéristiques favorisant ce régime.

La population évolue progressivement vers une nouvelle spécialisation.

C'est une évolution compréhensible et observable.

### 4.3 La coévolution devient un système complet

Je créerais des boucles évolutives entre espèces.

Exemple :

### Course évolutive

Espèce A : la proie

Adaptation

Développe une vitesse supérieure et un camouflage plus performant.

Espèce B : le prédateur

Contre-adaptation

Développe une meilleure endurance et une meilleure perception.

Nouvelle pression de sélection

Les proies les plus lentes disparaissent davantage. Les prédateurs les plus endurants sont favorisés.

Il faudrait néanmoins empêcher une course infinie aux statistiques.

Les coûts énergétiques, les rendements décroissants et les contraintes morphologiques sont indispensables.

### 4.4 Les réseaux de dépendance

Voici une mécanique que je trouve particulièrement intéressante.

Certaines espèces pourraient devenir dépendantes d'autres espèces.

Par exemple :

Une plante développe des fruits dont les graines doivent être transportées par un animal pour coloniser de nouvelles régions.

L'animal développe une préférence alimentaire pour ces fruits.

Les deux espèces deviennent progressivement interdépendantes.

Si l'animal disparaît, la plante peut encore survivre localement, mais sa dispersion devient beaucoup plus faible.

Le joueur découvre alors que son écosystème est composé de relations fragiles.

Je rajouterais un indicateur de dépendance écologique dans l'inspecteur d'espèce.

## 5. Système de comportements : les créatures ne doivent pas être de simples robots statistiques

C'est un point sur lequel je mettrais beaucoup d'efforts.

Ton jeu repose sur l'observation. Les comportements doivent donc être intéressants visuellement.

Mais il ne faut pas simuler une intelligence artificielle complexe pour chaque individu.

Je recommande une IA comportementale modulaire.

### 5.1 Les besoins fondamentaux

Chaque créature évalue quelques besoins :

* Énergie.

* Sécurité.

* Reproduction.

* Confort thermique.

* Hydratation, si nécessaire.

* Interaction sociale.

Ces besoins influencent ses décisions.

Exemple :

Une créature affamée privilégie la recherche de nourriture.

Une créature menacée privilégie la fuite.

Une créature en période de reproduction recherche un partenaire.

Un individu ayant besoin de repos rejoint une zone adaptée.

### 5.2 Les comportements émergents

Les comportements ne seraient pas tous directement codés comme des traits génétiques.

Je distinguerais :

Les prédispositions génétiques

* Sociabilité.

* Agressivité.

* Prudence.

* Curiosité.

* Territorialité.

* Coopération.

Les comportements résultants

* Formation de troupeaux.

* Défense collective.

* Chasse en groupe.

* Surveillance.

* Migration.

* Recherche collective de nourriture.

Cette distinction permet à une même prédisposition d'avoir des conséquences différentes selon l'environnement.

### 5.3 Les migrations saisonnières

Je rajouterais un système de migration très important.

Une population peut migrer lorsque son habitat devient défavorable.

Les migrations seraient influencées par :

* La disponibilité alimentaire.

* La température.

* La densité de population.

* Les prédateurs.

* La présence de barrières géographiques.

* Les prédispositions génétiques.

Le joueur pourrait visualiser les routes migratoires sur la planète.

Cela aurait plusieurs conséquences :

* Colonisation de nouvelles régions.

* Mélange de populations.

* Isolement de certains groupes.

* Apparition de nouvelles pressions de sélection.

* Spéciation éventuelle.

### Mécanique supplémentaire : les migrations historiques

Le jeu pourrait conserver les grandes migrations dans la fiche d'une espèce.

Exemple :

« La lignée des Aurores a quitté les plaines occidentales pour coloniser les îles du sud, il y a 84 générations. »

C'est exactement le genre de détail qui donne une histoire à l'écosystème.

## 6. Système de spéciation : rendre la naissance des espèces spectaculaire et compréhensible

Je modifierais légèrement ton système actuel.

La distance génétique seule ne devrait pas suffire pour définir une espèce.

Sinon, deux populations très différentes mais encore capables de se reproduire pourraient être séparées artificiellement.

Je propose un modèle ludique avec trois critères :

* Différenciation génétique.

* Isolement reproductif.

* Différenciation écologique ou morphologique.

La spéciation pourrait être considérée comme probable lorsque plusieurs de ces critères sont réunis.

### 6.1 Les différentes formes de spéciation

| Type            | Mécanisme                                                  |
| --------------- | ---------------------------------------------------------- |
| Géographique    | Une barrière sépare deux populations                       |
| Écologique      | Deux groupes exploitent des niches différentes             |
| Climatique      | Deux populations s'adaptent à des températures différentes |
| Comportementale | Les individus ne se reproduisent plus facilement entre eux |
| Insulaire       | Une petite population évolue isolément sur une île         |

### 6.2 La naissance d'une nouvelle espèce devient un événement

Je ferais de la spéciation une véritable récompense audiovisuelle.

Lorsque le système détecte une nouvelle espèce :

* Le temps ralentit.

* La caméra rejoint la population.

* L'ancienne espèce et la nouvelle sont présentées.

* Le joueur voit leurs différences.

* Le jeu propose un nom.

* L'arbre phylogénétique se met à jour.

* Une entrée est ajoutée au codex.

Le joueur peut comparer les deux espèces.

Nouvelle espèce découverte

### Les Sylvaires

Nouvelle espèce issue de la lignée des Verdants.

Différences avec l'ancêtre

* Membres plus longs.

* Meilleure capacité d'escalade.

* Queue plus développée.

* Alimentation davantage orientée vers les fruits.

Nouvelle branche phylogénétique

Je pense que ce moment devrait être l'un des événements les plus gratifiants du jeu.

## 7. Système de terraformation : le joueur devient un architecte des possibilités évolutives

Je conserverais tes pouvoirs actuels, mais je les organiserais autour d'une logique plus profonde.

Le joueur ne doit pas seulement pouvoir améliorer une planète.

Il doit pouvoir créer des environnements qui provoquent des phénomènes biologiques.

### 7.1 Les pouvoirs deviennent des outils d'expérimentation

| Domaine     | Pouvoir                   | Conséquence évolutive possible |
| ----------- | ------------------------- | ------------------------------ |
| Relief      | Créer une montagne        | Isolement des populations      |
| Eau         | Créer un archipel         | Spéciation insulaire           |
| Climat      | Refroidir une région      | Adaptation thermique           |
| Végétation  | Créer une forêt dense     | Adaptation arboricole          |
| Lumière     | Assombrir une région      | Adaptation nocturne            |
| Ressources  | Créer une zone fertile    | Explosion démographique        |
| Pression    | Introduire un prédateur   | Course évolutive               |
| Protection  | Créer un sanctuaire       | Préservation de lignées        |
| Catastrophe | Déclencher une glaciation | Redistribution des niches      |

### 7.2 Nouveau pouvoir : le laboratoire écologique

Je rajouterais un pouvoir très intéressant : le joueur peut délimiter une zone et modifier temporairement ses conditions expérimentales.

Exemple :

Une zone de sélection peut recevoir :

* Une température cible.

* Une disponibilité alimentaire.

* Un niveau d'humidité.

* Une pression de prédation.

* Un niveau de compétition.

Mais ce ne serait pas une salle artificielle où les animaux sont enfermés.

Ce serait une zone naturelle dont les paramètres sont temporairement influencés par le joueur.

Le joueur peut ainsi créer des expériences à l'échelle planétaire.

Exemple :

Il crée deux îles similaires, introduit la même espèce sur les deux, puis refroidit une île et laisse l'autre dans son état initial.

Il peut ensuite comparer leurs évolutions.

C'est une mécanique qui pourrait devenir particulièrement addictive.

### 7.3 Les bénédictions deviennent des expériences ciblées

Je conserverais la mutation guidée, mais je la rendrais plus subtile.

Au lieu de dire :

« Augmenter la vitesse de cette espèce. »

Le joueur pourrait dire :

« Favoriser les individus rapides dans cette lignée. »

La bénédiction agit temporairement sur la pression de sélection, sans garantir une mutation précise.

Une autre forme de bénédiction pourrait accélérer la transmission d'un caractère déjà présent dans une population.

Il faut bien distinguer cela d'une mutation dirigée : sinon, on détruit le principe de sélection naturelle.

## 8. Système de biodiversité : créer un monde qui ne cesse de se complexifier

Je pense qu'il faut aller plus loin que les neuf biomes prévus dans ton cahier des charges.

Je conserverais les grands biomes, mais je rajouterais une notion de microhabitats.

### 8.1 Les microhabitats

Un biome n'est pas un environnement uniforme.

Une forêt peut contenir :

* La canopée.

* Le sous-bois.

* Le sol forestier.

* Les zones humides.

* Les cavités.

* Les troncs morts.

Un océan peut contenir :

* Les eaux de surface.

* Les récifs.

* Les fonds marins.

* Les abysses.

* Les zones côtières.

Ces microhabitats pourraient avoir leurs propres ressources et contraintes.

Une espèce vivant dans la canopée ne serait pas en compétition directe avec toutes les espèces vivant au sol.

Cela permettrait de faire coexister davantage d'espèces dans un même biome.

### 8.2 Les étages écologiques

Je créerais un paramètre supplémentaire : la couche d'habitat.

| Couche            | Opportunités                         |
| ----------------- | ------------------------------------ |
| Sol               | Marche, fouissage, broutage          |
| Sous-sol          | Protection, ressources souterraines  |
| Végétation basse  | Petites espèces, insectivores        |
| Canopée           | Escalade, planage                    |
| Air               | Vol, chasse aérienne                 |
| Surface aquatique | Nage, chasse aquatique               |
| Fond marin        | Organismes benthiques                |
| Profondeurs       | Obscurité, pression, bioluminescence |

Cela ouvre énormément de possibilités évolutives.

Et cela résout un problème important : si toutes les créatures exploitent les mêmes ressources sur une même case, l'écosystème risque d'être artificiellement limité.

### 8.3 Les plantes deviennent de véritables acteurs évolutifs

Actuellement, les plantes sont une simple couche de biomasse.

Je conserverais cette abstraction pour les herbes communes, mais je développerais plusieurs catégories de végétaux.

Végétation basse

Croissance rapide, nourriture pour les herbivores, résistance variable au climat.

Arbres

Croissance lente, production de fruits, création d'habitats arboricoles.

Plantes aquatiques

Production de biomasse, habitats pour les organismes aquatiques.

Plantes spécialisées

Défenses, toxines, pièges, dispersion particulière des graines.

Les plantes pourraient elles aussi posséder des lignées, des mutations et des espèces.

Je ferais toutefois attention à ne pas leur appliquer exactement le même système que les animaux.

Leur génétique doit être plus légère au départ.

### 8.4 La boucle de la matière

Je renforcerais également les interactions entre sol, végétation et décomposition.

Une mort ne devrait pas simplement produire de la fertilité.

Elle devrait alimenter plusieurs processus :

* Décomposition.

* Libération de nutriments.

* Consommation par les charognards.

* Recyclage par les décomposeurs.

* Croissance végétale.

Cela donne une cohérence écologique à l'ensemble.

Tu pourrais également ajouter un cycle simplifié de l'eau et des nutriments.

Le but n'est pas de faire un simulateur chimique, mais de rendre les conséquences des transformations environnementales compréhensibles.

## 9. Système de santé, maladies et parasites

C'est un domaine que je développerais progressivement.

Il apporte une pression de sélection différente de la prédation.

Une maladie ne choisit pas nécessairement les individus les plus lents ou les plus faibles. Elle favorise les organismes possédant certaines résistances biologiques.

### 9.1 Les maladies évolutives

Chaque maladie pourrait posséder quelques caractéristiques :

* Contagiosité.

* Durée d'infection.

* Gravité.

* Résistance environnementale.

* Capacité de transmission.

* Spécificité d'hôte.

Les créatures possèdent de leur côté :

* Résistance immunitaire.

* Capacité de récupération.

* Tolérance aux infections.

* Comportements d'évitement.

Cela crée une nouvelle course évolutive : hôtes contre agents pathogènes.

### 9.2 Les épidémies

Une maladie pourrait apparaître et se propager dans une population dense.

Le joueur pourrait observer :

* Une infection dans une petite population.

* Une propagation progressive.

* Une diminution de la population.

* Une sélection des individus résistants.

* Une récupération ou une extinction.

Mais je recommande de commencer avec des maladies abstraites plutôt que de simuler des virus individuellement.

### 9.3 Les parasites spécialisés

À plus long terme, certains parasites pourraient devenir dépendants d'une seule espèce.

Cela créerait des relations écologiques très intéressantes.

Par exemple, une lignée développe une résistance à un parasite, tandis que le parasite évolue pour contourner cette résistance.

On obtient une nouvelle forme de coévolution.

## 10. Système d'événements émergents : la planète doit raconter une histoire

Je pense que c'est l'un des systèmes qui aura le plus d'impact sur la sensation de jeu.

Ton journal d'événements est une bonne idée, mais je le transformerais en véritable système narratif.

### 10.1 Les événements ne doivent pas être de simples notifications

Je créerais cinq catégories :

| Catégorie      | Exemples                                                   |
| -------------- | ---------------------------------------------------------- |
| Biologique     | Nouvelle mutation, naissance d'une espèce                  |
| Écologique     | Explosion démographique, rupture alimentaire               |
| Géographique   | Colonisation d'une île, migration                          |
| Catastrophique | Extinction, maladie, glaciation                            |
| Historique     | Première espèce volante, apparition d'une lignée dominante |

Chaque événement possède :

* Une cause.

* Un contexte.

* Une conséquence.

* Les espèces impliquées.

* Un niveau d'importance.

Cela permet de générer des événements beaucoup plus intéressants que des messages aléatoires.

### 10.2 Les événements en cascade

Voici un exemple de système narratif :

Chronique de la planète

### La grande migration australe

Événement majeur · Ère de diversification

* Changement climatique

    Le refroidissement des plaines du nord réduit les ressources alimentaires.

* Migration

    Une partie de la population des Verdants se déplace vers le sud.

* Isolement

    Une population colonise une île et cesse progressivement d'échanger des individus avec le continent.

* Spéciation

    Après plusieurs générations, une nouvelle espèce apparaît.

* Conséquence écologique

    La nouvelle espèce exploite une niche jusque-là inoccupée et modifie le réseau alimentaire local.

Le joueur peut cliquer sur chaque étape pour retrouver les endroits, les espèces et les données associées.

Cela transforme le journal en histoire consultable.

### 10.3 Le système de moments historiques

Je créerais également des événements qui ne peuvent arriver qu'une seule fois dans une partie :

* Première espèce aquatique.

* Première espèce terrestre.

* Première migration intercontinentale.

* Première extinction de masse.

* Première symbiose.

* Première espèce volante.

* Première espèce sociale.

* Première espèce intelligente.

Ces moments pourraient alimenter une chronologie permanente.

### 10.4 Les titres attribués aux espèces

Les espèces pourraient recevoir automatiquement des titres selon leur histoire.

Exemples :

* Première espèce volante.

* Plus ancienne lignée encore vivante.

* Espèce la plus répandue.

* Plus grand prédateur.

* Espèce ayant survécu à trois catastrophes.

* Plus grande diversification génétique.

* Espèce ayant colonisé le plus de biomes.

Ces titres seraient calculés à partir des données réelles de la simulation.

Cela ajoute une dimension de collection sans inventer des objectifs artificiels.

## 11. Système de progression : donner un objectif sans enfermer le joueur

Je modifierais la progression de campagne.

Actuellement, tes six niveaux sont organisés autour de grandes capacités à faire émerger.

C'est une bonne base, mais je ferais une progression en trois dimensions.

### 11.1 Les trois arbres de progression

Arbre biologique

Débloque des possibilités évolutives.

* Nouvelles structures corporelles.

* Nouveaux types de locomotion.

* Nouveaux comportements.

* Nouveaux systèmes reproductifs.

* Innovations complexes.

Arbre planétaire

Débloque de nouveaux environnements.

* Biomes.

* Saisons.

* Microhabitats.

* Reliefs avancés.

* Écosystèmes aquatiques complexes.

Arbre divin

Débloque de nouveaux moyens d'intervention.

* Contrôle climatique avancé.

* Sanctuaires.

* Pressions sélectives.

* Catastrophes.

* Expériences écologiques.

Je ferais en sorte que ces trois arbres progressent principalement grâce aux découvertes et aux objectifs accomplis.

Ainsi, le joueur n'est pas obligé de suivre une seule manière de jouer.

### 11.2 Les objectifs dynamiques

Je conserverais un objectif principal par planète, mais je rajouterais des missions secondaires générées à partir de l'écosystème.

Exemples :

* Faire émerger une espèce arboricole.

* Maintenir une lignée pendant 100 générations.

* Faire coexister deux prédateurs.

* Permettre à une espèce de coloniser trois biomes.

* Provoquer une spéciation sans utiliser de bénédiction.

* Maintenir une relation symbiotique.

* Faire survivre une espèce pendant une glaciation.

Ces objectifs ne devraient pas tous être obligatoires.

Ils sont là pour donner des idées au joueur.

### 11.3 Les défis évolutifs

Je créerais un mode dédié avec des contraintes particulières.

Le monde isolé

Faire émerger cinq espèces sur une planète composée de petites îles.

La grande glaciation

Maintenir un écosystème pendant une longue période de refroidissement.

Le dernier refuge

Faire survivre une espèce menacée dans un environnement désertique.

Le règne des océans

Développer une biodiversité aquatique sans introduire de vie terrestre.

Cela donnera une bonne rejouabilité sans devoir créer des planètes entièrement scénarisées à chaque fois.

## 12. Système d'attachement et de collection : donner une identité à chaque planète

Je renforcerais considérablement ton codex.

Il ne doit pas être uniquement une bibliothèque de créatures.

Il doit devenir le patrimoine biologique de chaque partie, puis progressivement de l'ensemble des parties.

### 12.1 Le codex vivant

Chaque espèce possède une fiche complète.

Fiche biologique

Espèce vivante

### Sylvaris montanus

Famille des Sylvaridés · Lignée 04

Population

248 individus

Génération

Génération 136

Habitat principal

Forêt

Régime

Omnivore

Caractéristiques remarquables

* Excellente capacité d'escalade.

* Queue préhensile.

* Forte résistance au froid.

* Comportement social modéré.

    Historique

* Apparition : génération 52.

* Colonisation des montagnes : génération 84.

* Première mutation de la queue préhensile : génération 101.

* Expansion démographique : génération 119.

### 12.2 La galerie des ancêtres

Je ferais de cette fonctionnalité un véritable outil d'observation.

Le joueur sélectionne une espèce et remonte sa lignée.

Il peut comparer visuellement :

* L'ancêtre originel.

* Une forme intermédiaire.

* L'espèce actuelle.

Il voit les changements de taille, de couleur, de membres et de proportions.

Il peut également observer les gènes qui ont changé.

### 12.3 Les spécimens exceptionnels

Chaque planète devrait conserver quelques individus historiques.

Par exemple :

* Le premier représentant d'une espèce.

* Le premier individu à avoir volé.

* Le plus grand spécimen.

* Le dernier individu d'une espèce disparue.

* Un individu ayant survécu à une catastrophe.

Le joueur pourrait les retrouver dans une galerie.

Il pourrait même créer des captures et des comparaisons.

### 12.4 Le musée de l'évolution

C'est une fonctionnalité que je trouve très prometteuse pour la rejouabilité.

À mesure que le joueur découvre des espèces, il remplit un musée virtuel.

Il peut y retrouver :

* Les espèces vivantes.

* Les espèces éteintes.

* Les fossiles.

* Les grandes innovations.

* Les lignées.

* Les événements historiques.

* Les différentes formes de locomotion.

* Les relations écologiques découvertes.

Chaque nouvelle partie enrichit progressivement cette collection.

## 13. Nouvelle mécanique centrale : le potentiel évolutif

Je voudrais maintenant introduire une mécanique qui pourrait devenir la signature du jeu.

Je l'appellerais le potentiel évolutif.

L'idée : chaque environnement possède des possibilités biologiques encore inexploitées.

Le joueur peut les découvrir en observant les espèces et leur environnement.

### 13.1 Les opportunités évolutives

Exemple : une planète possède une grande forêt avec beaucoup de nourriture en hauteur.

Le jeu détecte plusieurs opportunités :

* Exploitation de la canopée.

* Développement de capacités d'escalade.

* Apparition de prédateurs arboricoles.

* Développement de capacités de planage.

* Spécialisation dans les fruits.

Ces opportunités sont calculées en fonction des ressources, des habitats, des espèces présentes et des pressions écologiques.

Elles ne garantissent pas qu'une innovation apparaîtra.

Elles indiquent simplement qu'une possibilité biologique existe.

### 13.2 La carte des potentiels

Je créerais un mode d'inspection spécifique.

Le joueur peut visualiser :

* Les habitats sous-exploités.

* Les zones à forte pression de prédation.

* Les niches alimentaires disponibles.

* Les zones de diversification potentielle.

* Les populations isolées.

* Les régions favorables à certaines capacités.

Cela ajoute une nouvelle couche stratégique sans transformer le joueur en contrôleur direct des animaux.

### 13.3 Le système d'expérimentation comparative

Autre idée très intéressante : permettre au joueur de suivre deux populations d'une même espèce.

Il peut observer :

* Leurs environnements respectifs.

* Leur génétique.

* Leurs adaptations.

* Leur taux de reproduction.

* Leur survie.

* Leur divergence génétique.

Par exemple, il introduit une même espèce sur deux îles.

Il laisse l'une évoluer dans un climat chaud et l'autre dans un climat froid.

Il peut ensuite ouvrir un écran de comparaison.

Expérience comparative

Population A

Île tropicale

* Membres plus courts.

* Faible isolation.

* Métabolisme élevé.

Population B

Île froide

* Isolation élevée.

* Corps plus compact.

* Métabolisme adapté au froid.

Résultat de l'expérience

Deux populations issues de la même espèce présentent des adaptations différentes après leur isolement.

Le joueur ne fait pas simplement progresser une partie.

Il mène de véritables expériences à l'échelle d'une planète.

## 14. Les nouvelles boucles de gameplay

Avec tous ces systèmes, il faut éviter que le jeu devienne trop passif.

Je construirais quatre boucles qui se complètent.

### 14.1 La boucle de découverte — 30 secondes à 3 minutes

C'est la boucle qui doit donner envie de rester devant la planète.

* Le joueur observe une créature.

* Il remarque un comportement inhabituel.

* Il inspecte son espèce.

* Il découvre une mutation ou une adaptation.

* Il suit cette lignée pour voir ce qui va arriver.

Exemple : une créature commence à passer beaucoup de temps dans les arbres.

Le joueur découvre qu'une partie de sa population présente des membres plus adaptés à l'escalade.

Il décide de suivre cette population.

### 14.2 La boucle expérimentale — 5 à 15 minutes

* Le joueur identifie une opportunité écologique.

* Il modifie une région.

* Il observe les conséquences.

* Il compare plusieurs populations.

* Il découvre une adaptation ou une divergence.

C'est la boucle du laboratoire de l'évolution.

### 14.3 La boucle écologique — 10 à 30 minutes

* Le joueur observe une population qui se développe.

* Une autre espèce commence à exploiter la même ressource.

* La compétition augmente.

* Les comportements et les adaptations évoluent.

* Le réseau alimentaire change.

* De nouvelles espèces peuvent apparaître.

C'est la boucle qui crée la profondeur.

### 14.4 La boucle historique — 30 à 90 minutes

* Le joueur façonne sa planète.

* Plusieurs lignées évoluent.

* Des espèces apparaissent et disparaissent.

* Des innovations transforment l'écosystème.

* Une catastrophe ou une transformation climatique modifie l'équilibre.

* Le joueur découvre une nouvelle ère biologique.

* Il termine avec une histoire unique et une collection enrichie.

C'est la boucle qui donne envie de recommencer.

## 15. Une fonctionnalité majeure : le directeur d'évolution

Voici une mécanique qui pourrait résoudre plusieurs problèmes de rythme.

Je créerais un système interne appelé Directeur d'évolution.

Ce n'est pas une intelligence artificielle qui invente arbitrairement des mutations.

C'est un système qui surveille l'état global de la simulation et identifie les moments intéressants.

Il analyse notamment :

* Les populations en croissance ou en déclin.

* Les niches disponibles.

* Les espèces isolées.

* Les pressions de sélection.

* Les nouvelles innovations.

* Les relations écologiques.

* Les événements rares.

* Les périodes de stagnation.

### 15.1 Son rôle

Il ne doit jamais décider qu'une espèce doit évoluer.

Il doit simplement identifier les opportunités de rendre la simulation plus intéressante.

Par exemple :

| Situation détectée                      | Action du directeur                                      |
| --------------------------------------- | -------------------------------------------------------- |
| Population très stable depuis longtemps | Identifier les nouvelles pressions écologiques possibles |
| Niche écologique disponible             | Signaler une opportunité de découverte                   |
| Espèce proche de l'extinction           | Proposer une alerte informative                          |
| Nouvelle innovation                     | Préparer un événement de découverte                      |
| Plusieurs populations isolées           | Surveiller leur divergence                               |
| Extinction récente                      | Suivre la recomposition de l'écosystème                  |

Il peut également proposer des objectifs secondaires pertinents.

### 15.2 Éviter la stagnation sans tricher

Je déconseille fortement de maintenir artificiellement une diversité génétique minimale comme tu le prévois actuellement.

Cela risque de donner l'impression que le jeu manipule la sélection naturelle.

Je préfère trois solutions :

* Des variations génétiques naturelles suffisantes.

* Des environnements diversifiés qui créent plusieurs pressions de sélection.

* Des événements climatiques et écologiques qui renouvellent les opportunités.

Le directeur peut aider à présenter ces opportunités au joueur, mais ne doit pas modifier secrètement les gènes pour fabriquer de la diversité.

Une planète peut aussi devenir stable pendant longtemps. Ce n'est pas forcément un problème : cette stabilité peut elle-même être intéressante à observer.

## 16. Architecture technique recommandée pour Unreal Engine 5

Je veux également que ces idées restent réalistes techniquement.

Il faut éviter de construire une simulation tellement ambitieuse qu'elle devienne impossible à optimiser.

Je recommande une architecture avec des systèmes indépendants, communiquant par des données partagées.

### 16.1 Les modules principaux

| Module C++       | Responsabilité                     |
| ---------------- | ---------------------------------- |
| PlanetSystem     | Grille sphérique, relief, biomes   |
| ClimateSystem    | Température, humidité, saisons     |
| ResourceSystem   | Biomasse, nutriments, eau          |
| GeneticsSystem   | Génomes, mutations, héritage       |
| OrganismSystem   | Individus, besoins, métabolisme    |
| BehaviorSystem   | Déplacements et comportements      |
| EcologySystem    | Prédation, compétition, symbiose   |
| EvolutionSystem  | Sélection, populations, spéciation |
| InnovationSystem | Modules et capacités biologiques   |
| EventSystem      | Détection des événements           |
| HistorySystem    | Chroniques et phylogénie           |
| DivineSystem     | Pouvoirs et énergie divine         |

Je garderais également une séparation stricte entre simulation et rendu.

Un individu n'a pas besoin d'être un véritable `AActor` Unreal.

### 16.2 Architecture des données

Je recommande trois niveaux de données.

Données de planète

Stockées dans des tableaux compacts :

* Température.

* Humidité.

* Altitude.

* Biomasse.

* Fertilité.

* Biome.

* Voisinage.

Données de population

Agrégées par espèce et par région :

* Effectif.

* Distribution génétique.

* Naissances.

* Décès.

* Ressources consommées.

* Pressions de sélection.

Données individuelles

Stockées dans des structures compactes :

* Identifiant.

* Génome.

* Âge.

* Énergie.

* Position logique.

* Parents.

* État comportemental.

Il faut également conserver une distinction entre :

* Les individus réellement simulés.

* Les individus visualisés.

* Les populations agrégées.

C'est fondamental pour atteindre ton objectif de performance.

### 16.3 Une simulation à plusieurs niveaux de détail

Je recommande trois niveaux de simulation.

| Niveau | Simulation                                       | Utilisation                 |
| ------ | ------------------------------------------------ | --------------------------- |
| LOD 0  | Individus et comportements détaillés             | Zone observée par la caméra |
| LOD 1  | Individus simplifiés, décisions moins fréquentes | Régions proches             |
| LOD 2  | Populations agrégées et évolution statistique    | Régions éloignées           |

Mais attention : la simulation agrégée doit conserver les mêmes grandes règles de sélection.

On ne doit pas faire disparaître artificiellement les mutations et la reproduction lorsqu'une zone est éloignée de la caméra.

### 16.4 La simulation ne doit pas dépendre du rendu

Je conserverais ton pas fixe, mais je rajouterais des fréquences distinctes pour chaque système.

Exemple de configuration initiale à tester :

| Système                      | Fréquence indicative         |
| ---------------------------- | ---------------------------- |
| Déplacement et comportements | 5 à 10 Hz                    |
| Métabolisme                  | 2 à 5 Hz                     |
| Prédation                    | 2 à 5 Hz                     |
| Croissance végétale          | 0,5 à 1 Hz                   |
| Climat                       | 0,2 à 1 Hz                   |
| Reproduction                 | Selon les événements         |
| Mutation                     | À chaque naissance           |
| Spéciation                   | Toutes les quelques secondes |

Ces fréquences sont des points de départ, pas des valeurs définitives.

Le point important est de ne pas recalculer l'ensemble de la planète à chaque image.

### 16.5 Un système de sélection réellement lisible

Je rajouterais un outil technique qui pourrait devenir une fonctionnalité du jeu : le bilan de sélection.

Pour chaque espèce, le système enregistre les causes principales de réussite ou d'échec des individus.

Par exemple :

| Facteur                   | Impact sur la survie |
| ------------------------- | -------------------- |
| Température               | Favorable            |
| Disponibilité alimentaire | Défavorable          |
| Prédation                 | Très défavorable     |
| Compétition               | Neutre               |
| Capacité de reproduction  | Favorable            |

Cela permet de montrer au joueur pourquoi une population change.

Il faut cependant distinguer corrélation et causalité : une caractéristique qui augmente chez les survivants n'est pas forcément la cause de leur survie.

Pour conserver une bonne lisibilité, je présenterais les facteurs effectivement utilisés par le calcul de fitness et leur contribution estimée.

## 17. Les mécaniques supplémentaires que je garderais en réserve

Il y a encore plusieurs idées intéressantes que je ne mettrais pas dans le cœur du premier jeu, mais qui pourraient devenir des extensions naturelles.

Intelligence et transmission culturelle

Des espèces capables d'apprendre, de transmettre des comportements et d'utiliser des outils.

Écosystèmes souterrains

Apparition de créatures fouisseuses, spécialisations sensorielles et réseaux de cavernes.

Écosystèmes nocturnes complexes

Communication lumineuse, prédateurs nocturnes et rythmes biologiques.

Construction de structures

Nids, terriers, barrages et abris pouvant modifier localement l'environnement.

Cycles biologiques avancés

Hibernation, métamorphose, dormance, reproduction saisonnière et migrations complexes.

Ces mécaniques pourraient progressivement enrichir le jeu sans remettre en question son architecture initiale.

## 18. Nouvelle organisation de la feuille de route

Je te déconseille de développer tous ces systèmes en même temps.

Je restructurerais ton projet en cinq phases.

Phase 1 — Le vivant

Priorité absolue

Objectif : prouver que l'évolution est amusante.

* Planète sphérique fonctionnelle.

* 4 biomes.

* Biomasse végétale.

* Créatures génétiques.

* Reproduction et mutations.

* Herbivores et carnivores.

* Première spéciation.

* Inspecteur génétique.

* Premiers événements.

    Livrable : une planète qui évolue sans intervention constante du joueur.

Phase 2 — L'évolution profonde

Objectif : rendre chaque lignée intéressante.

* Génétique sexuée et recombinaison.

* Modules morphologiques.

* Innovations biologiques.

* Compromis génétiques.

* Nouvelles spécialisations alimentaires.

* Isolement et spéciation avancée.

* Galerie des ancêtres.

* Comparaison des espèces.

    Livrable : des créatures qui changent réellement de forme et de capacités.

Phase 3 — L'écosystème complexe

Objectif : créer des interactions émergentes.

* Nouvelles catégories végétales.

* Microhabitats.

* Migrations.

* Comportements collectifs.

* Compétition et mutualisme.

* Maladies et parasites.

* Réseaux de dépendance.

    Livrable : des écosystèmes avec des relations et des équilibres complexes.

Phase 4 — L'expérience divine

Objectif : approfondir les possibilités d'intervention.

* Pouvoirs avancés.

* Zones expérimentales.

* Carte des potentiels évolutifs.

* Expériences comparatives.

* Catastrophes évolutives.

* Objectifs dynamiques.

    Livrable : un véritable laboratoire de l'évolution à l'échelle planétaire.

Phase 5 — La chronique vivante

Objectif : rendre chaque partie mémorable.

* Fossiles.

* Musée évolutif.

* Chronologie historique.

* Individus remarquables.

* Ères biologiques.

* Intelligence et civilisation.

* Défis évolutifs avancés.

    Livrable : une expérience complète, riche en découvertes et rejouable.

## 19. Les cinq décisions de conception que je prendrais définitivement

Avant de continuer ton cahier des charges, je fixerais ces règles.

| Décision            | Règle de conception                                                    |
| ------------------- | ---------------------------------------------------------------------- |
| Évolution           | Aucune mutation n'est garantie par l'environnement                     |
| Morphologie         | Chaque innovation doit avoir une expression visuelle                   |
| Écologie            | Les espèces doivent interagir au-delà de la prédation                  |
| Intervention divine | Le joueur influence les pressions, pas les résultats                   |
| Narration           | Chaque événement important doit pouvoir être expliqué par les systèmes |

J'ajouterais également trois règles d'équilibrage :

* Une espèce ne doit jamais être meilleure partout.

* Une adaptation avantageuse dans un environnement peut devenir un handicap ailleurs.

* Une extinction n'est pas nécessairement un échec du joueur : elle peut être une conséquence naturelle de l'histoire de la planète.

## 20. Le véritable potentiel du jeu : un exemple de partie idéale

Pour vérifier que toutes ces mécaniques fonctionnent ensemble, imaginons une partie.

Début de partie

Le joueur possède une planète avec deux continents, quelques plantes et une espèce herbivore.

Il crée une forêt sur le continent occidental.

La population se développe rapidement.

Première évolution

Une partie des créatures commence à exploiter les ressources en hauteur.

Certaines possèdent des membres légèrement plus longs et une meilleure capacité d'escalade.

Le joueur remarque ce comportement et suit cette population.

Première diversification

Une chaîne de montagnes sépare les populations.

À l'ouest, les individus évoluent dans une forêt dense.

À l'est, ils vivent dans des plaines ouvertes.

Les deux populations développent des morphologies différentes.

Après suffisamment de générations, une nouvelle espèce apparaît.

Nouvelle pression écologique

Un prédateur arrive sur le continent occidental.

Les herbivores développent des stratégies de fuite et des comportements collectifs.

Certains prédateurs commencent à chasser en groupe.

Une course évolutive apparaît.

Innovation inattendue

Une population isolée commence à développer des membranes entre ses membres.

Elle acquiert progressivement une capacité de planage.

Le joueur découvre une nouvelle innovation biologique.

Il décide de laisser cette lignée évoluer sans intervenir.

Catastrophe

Une glaciation touche la planète.

Plusieurs espèces disparaissent.

Une petite population ayant développé une bonne isolation thermique survit.

Elle colonise les régions montagneuses.

Nouvelle ère

La planète retrouve un équilibre.

Les espèces survivantes occupent des niches différentes.

Le joueur découvre une nouvelle branche phylogénétique et complète plusieurs entrées du musée.

Il vient de créer une histoire qui n'existait dans aucune autre partie.

C'est cette expérience que je chercherais à produire.

## 21. Ma recommandation finale : ce qui doit devenir la signature du jeu

Si je devais retenir une seule idée de toute cette architecture, ce serait celle-ci :

Le jeu doit permettre de découvrir des formes de vie que le joueur n'avait pas imaginées, mais dont il peut comprendre l'origine.

Pour y parvenir, je construirais une boucle très précise :

### La boucle de l'évolution émergente

Le joueur transforme l'environnement

Les ressources et les niches changent

Les populations évoluent par sélection naturelle

De nouvelles adaptations et espèces apparaissent

Le joueur découvre, comprend et collectionne

De nouvelles possibilités s'ouvrent

### Les trois fonctionnalités qui pourraient véritablement différencier ton jeu

1\. Les innovations morphologiques émergentes : des organismes qui développent progressivement de nouvelles structures et capacités, avec des conséquences visuelles fortes.

2\. Le laboratoire évolutif : le joueur peut créer des conditions différentes, isoler des populations, comparer leurs génomes et observer des trajectoires évolutives divergentes.

3\. La chronique généalogique vivante : chaque espèce possède une histoire, des ancêtres, des descendants, des innovations et éventuellement une extinction.

Ces trois systèmes, combinés à une simulation écologique solide, peuvent constituer une identité très forte.

Une dernière recommandation technique : ne cherche pas à simuler toute la complexité de la biologie. Simule quelques mécanismes fondamentaux avec suffisamment de cohérence pour que leurs interactions produisent une grande variété de résultats. C'est la profondeur des interactions, pas le nombre de variables, qui fera la richesse de ton jeu.

À mon avis, ton projet doit viser quelque chose entre un bac à sable évolutif, un laboratoire scientifique accessible et un jeu de découverte et de collection. C'est cette combinaison qui mérite de guider toutes les prochaines décisions de conception.
