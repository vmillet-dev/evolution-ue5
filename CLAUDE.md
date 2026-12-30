# Travailler sur Evolution

Evolution est un laboratoire d’évolution sur une planète sphérique. Le joueur agit sur le milieu.
Il doit pouvoir comprendre comment une forme de vie imprévue est apparue.

## Commencer une tâche

1. Lire [la feuille de route](ROADMAP.md) pour le travail en cours et les arbitrages, sauf demande différente du propriétaire.
2. Trouver le guide concerné dans [le sommaire du projet](README.md#documentation). Lire uniquement les sections utiles.
   La [vision](Docs/VISION.md) décrit le jeu. Les décisions actées dans la feuille de route priment en cas d’écart.
3. Vérifier les hypothèses dans le code et les données de la révision utilisée. Corriger un défaut reproduit ou démontré,
   jamais une simple hypothèse.

## Entretenir la documentation

- Une information a un emplacement de référence. Corriger le guide du sujet et faire un lien depuis les autres pages.
  Ne créer ni fichier par phase ou session, ni compte rendu de passation, ni journal parallèle à Git.
- Garder dans la feuille de route les décisions, le prochain travail et les questions ouvertes. À la clôture, retirer
  la tâche vérifiée et intégrer uniquement les règles durables au guide concerné. Supprimer les pages devenues inutiles
  après mise à jour des références. Toute nouvelle page durable doit être accessible depuis le sommaire.

## Clore un travail

- Compiler, lancer [les tests du sujet](Docs/TESTS.md#choisir), relire le diff indexé. Avant une livraison, suivre
  [la liste complète](Docs/TESTS.md#livrer).
- Un commit compile seul et réunit le code, sa preuve et sa documentation. Utiliser Git LFS pour les `.uasset` et `.umap`.
- N’annoncer dans un commit ou un rapport que des résultats vus sur la révision concernée, avec leurs limites. Distinguer lecture,
  exécution et mesure. Garder une tâche incomplète ouverte avec ce qui manque.

## Tests automatisés

- Tout nouveau test passe par l’**Automation Test Framework** d’Unreal : une Automation Spec pour une règle, `FEvoScreen` pour un geste
  à l’écran, un test fonctionnel de `Content/Tests` pour ce que le jeu offre aux Blueprints. Suivre le [guide des tests](Docs/TESTS.md).
- **Ne jamais jouer un test, une mesure ou un commandlet dans l’espace du joueur.** Hors de l’éditeur, donner un dossier jetable
  avec `-UserDir` ([comment](Docs/TESTS.md#ligne)). Un test ouvre son profil avant toute partie.
- **Ne pas recréer d’infrastructure de test maison** : ni scénario en texte, ni lanceur, ni commande qui rend un verdict, ni analyse
  de journal, ni système d’assertions. Une exception se justifie d’abord dans la feuille de route.
- Une règle changée et son test vont dans le même commit. Fausser la règle et voir le test échouer avant de le garder.
  Ne jamais modifier une règle du vivant, une tolérance ou un témoin pour faire passer un test.
- Regrouper les cas équivalents, sans viser un nombre. Une [commande de la console](Docs/COMMANDES.md) aide à comprendre une partie :
  documenter son usage, ses paramètres, ses effets de bord et sa sortie dans son aide C++.

## Règles du jeu et du code

- Aucune mutation orientée par son utilité, aucune diversité entretenue artificiellement. Chaque adaptation a un coût,
  chaque innovation est visible. Les pouvoirs changent les pressions de sélection. Une extinction peut être un résultat valable.
- Cœur et logique du jeu en C++. Pour le reste, prendre ce qu’Unreal fournit déjà plutôt que d’écrire notre code : c’est plus
  facile à maintenir. Exposer réglages, apparence et mise en page via Blueprint, Widget Blueprint et Data Asset
  (`EditAnywhere`). Ajouter gènes, facteurs, espèces, pouvoirs et flore par données ou petit Blueprint.
- Simulation à pas fixe, indépendante de la caméra et du rendu, sans acteur par animal. À graine égale, mêmes résultats.
  Utiliser le flux aléatoire du sous-système, jamais `FMath::Rand`. Mesurer avant d’optimiser ou d’ajouter des niveaux de détail.
- Conserver les modules `evolution` et `evolutionEditor`, organiser par dossiers. Chaque état a [un propriétaire](Docs/ARCHITECTURE.md#etats),
  et un dossier n’inclut que ceux [qui le précèdent](Docs/ARCHITECTURE.md#dossiers). Étendre un propriétaire plutôt que d’ajouter un intermédiaire.
- Suivre les conventions C++ d’Epic dans les lignes écrites, accolades comprises, sans reformater le reste du fichier. Un fichier inclut
  lui-même ce qu’il utilise.
- Sauvegardes différentielles. Ne jamais changer le défaut d’un champ sauvegardé (`Version` reste à 2 par défaut).
  Avant tout changement de format, [garder un témoin](Docs/TESTS.md#format) de la version précédente, puis incrémenter
  `FEvoSimulationSnapshot::CurrentVersion`. Prévoir pour les nouveaux champs une valeur par défaut qui signifie « inconnu »
  dans les anciennes parties. Un ancien réglage ou une ancienne touche ne s’efface qu’une fois sa reprise relue sur le disque.
- Les assets de `Content` sont la référence. Les modifier dans l’éditeur, jamais par un script qui les réécrit.
  Lire les [règles de contenu](Docs/CONTENU.md) et, pour un écran, [INTERFACE.md](Docs/INTERFACE.md). Une nouvelle règle de cohérence
  s’ajoute à [leur contrôle](Docs/CONTENU.md#controler).
- Textes visibles via `LOCTEXT` ou `NSLOCTEXT` en anglais, avec leur traduction française.

## Refonte de l’univers 3D

Direction, règles du propriétaire et lots sont dans [UNIVERS.md](Docs/Art/UNIVERS.md). Le lire avant de toucher à l’allure des animaux,
des plantes, du sol ou de la lumière. À ne jamais perdre de vue :

- Blender fait les modèles, [une seule commande](Docs/Art/PASSAGE.md) les passe dans Unreal (`.\Tools\Models.ps1`), et aucun script ne réécrit un modèle gardé dans un `.blend`.
  Mesurer avec des formes provisoires avant de modeler. Rien ne remplace le rendu du jeu avant l’accord du propriétaire.
- Un animal est une seule peau continue, assemblée selon ses gènes, dans une seule direction, « grandes mèches » : adulte, regard doux,
  pupilles rondes. Ni modèle unique, ni couture visible, ni dessin animé. L’étrange vient de l’évolution.
- La refonte ne retire aucune forme que les gènes permettent, ni aucune plante de `DA_Flora`. Un aliment montre toujours ce qu’il en reste.

## Environnement

Unreal Engine 5.9 sous Windows. Installation par défaut dans `%USERPROFILE%\Epic Games\UE_5.9`, surcharge par `$env:UE_ROOT`.
Depuis la racine en PowerShell, éditeur fermé, `.\Tools\Build.ps1` compile la cible éditeur. Avec `-Strict`, l’éditeur puis le jeu, chaque
fichier seul.
Pour les mesures, voir [PERFORMANCES.md](Docs/PERFORMANCES.md). Pour le jeu et ses commandes, voir [README.md](README.md).
