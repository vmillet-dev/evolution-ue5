# Evolution *(titre provisoire)*

Un jeu de dieu jardinier sur une petite planète vivante. Vous ne contrôlez pas les créatures :
vous façonnez leur monde — l'eau, le relief, le climat, les catastrophes — et la sélection naturelle
fait le reste. Génération après génération, les espèces s'adaptent à ce que vous leur faites vivre.

> Prototype réalisé avec Unreal Engine 5.9.

## Le principe

La planète est une sphère découpée en environ 2 500 cases hexagonales. Chaque case a une altitude,
une température, une humidité et une quantité de plantes. Des herbivores y vivent, mangent, se
reproduisent et meurent. Chaque individu porte des **gènes** qui se transmettent à ses petits avec de
légères mutations :

| Gène | Ce qu'il change | Son prix |
|---|---|---|
| Taille | résiste mieux au froid, domine à la mangeoire | mange plus, plus lent |
| Vitesse | trouve sa nourriture plus loin | dépense plus d'énergie |
| Vision | repère les meilleures cases | coûte un peu d'énergie |
| Résistance au froid | fourrure épaisse, à l'aise sous 0 °C | souffre de la chaleur |
| Résistance à la chaleur | grandes oreilles, à l'aise dans le désert | souffre du froid |
| Métabolisme | grandit et se reproduit vite | vit moins longtemps |

Aucun gène n'est « le meilleur » : tout est compromis. C'est l'environnement que **vous** créez qui
décide quels individus survivent, et donc à quoi ressembleront leurs descendants. Les créatures
changent d'ailleurs d'apparence avec leurs gènes : plus grosses, pattes plus longues, gros yeux,
fourrure, grandes oreilles…

## Vos pouvoirs

Chaque pouvoir coûte de l'**énergie divine**, qui se recharge avec le temps et grâce aux objectifs.

- **Eau** — creuse le sol pour créer mers et lacs ; les rivages verdissent.
- **Terre** — soulève collines et montagnes (plus froides en altitude).
- **Refroidir / Réchauffer** — change le climat d'une zone, qui évolue lentement vers la cible.
- **Pluie** — humidifie une région : les plantes reprennent sur les terres sèches.
- **Semer** — fait pousser des plantes là où le climat leur convient.
- **Introduire la vie** — dépose un groupe d'une nouvelle espèce d'herbivores.
- **Météorite** — extinction partielle : cratère, incendie, puis cendres fertiles et niches libres.

Ctrl+Z annule une modification du relief pendant quelques secondes.

## Ce que vous pouvez observer

- **Le temps** : pause, ×1, ×10, ×100 — des siècles d'évolution en quelques minutes.
- **Les cartes** : température, humidité, végétation, densité de population.
- **L'inspecteur d'espèce** : moyenne de chaque gène, courbe de population, nombre d'individus.
  Double-cliquez sur une créature pour la suivre caméra à l'épaule.
- **Le journal** : il raconte les naissances d'espèces, les adaptations, les espèces menacées, les
  extinctions et vos coups d'éclat.

## Objectifs du prototype

1. **Premier souffle** — amenez la vie à 300 individus.
2. **Le grand froid** — la planète se refroidit : aidez une espèce à supporter -10 °C.

Des conseils apparaissent au fil de la partie pour guider les premiers pas.

## Commandes

| Action | Commande |
|---|---|
| Tourner la planète | clic droit glissé (ou flèches) |
| Zoomer | molette |
| Choisir un pouvoir | touches 1 à 8 ou barre de pouvoirs |
| Utiliser le pouvoir | clic gauche (maintenu pour les pinceaux) |
| Suivre une créature | double-clic |
| Annuler | Ctrl+Z |
| Pause / vitesse | Espace, + / - |
| Changer de carte | H |
| Menu | Échap |

## Autres fonctionnalités

- Sauvegarde, chargement et sauvegarde automatique.
- Menu principal et menu pause.
- Jeu en français et en anglais.
- Cycle jour/nuit, nuages, atmosphère, mer translucide, arbres qui poussent avec la végétation.

## Lancer le jeu

Ouvrez `evolution.uproject` avec Unreal Engine 5.9 puis cliquez sur *Play* (la carte du jeu est
`L_Planet`, le menu principal `L_MainMenu`). Le dossier `Tools/` contient des scripts pour compiler,
générer le contenu et lancer le jeu en ligne de commande.

Les créatures, plantes et effets sont des modèles provisoires : ils se remplacent directement dans les
Blueprints et DataAssets du dossier `Content/`, sans toucher au code.
