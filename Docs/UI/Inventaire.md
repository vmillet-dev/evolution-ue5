# Inventaire de l’interface

## Depuis la refonte (six lots, 12/2026)

Ce que le joueur voit et fait aujourd’hui, écran par écran. Le chantier et ses règles : [INTERFACE.md](../INTERFACE.md). Les parties suivantes de ce document décrivent
l’interface d’avant et restent la référence des fonctions à ne pas perdre.

| Écran ou pièce | Accès | Données et commandes | Widget |
|---|---|---|---|
| Objectif | Haut gauche, toujours | Objectif et sa jauge, buts facultatifs en cours ; le survol en dit plus | `WBP_ObjectivePanel` |
| Saison et vitesses | Haut centre, toujours | Saison du lieu regardé et année ; pause, ×1, ×10, ×100 (Espace, + et −). Arrêté : « Le temps est arrêté » et un liseré autour de l’écran | `WBP_TimePanel` |
| Recherche ou livre, menu | Haut droite | Un point quand un choix attend ; le survol donne le prochain palier | `WBP_HUD` |
| Espèces | Bas gauche | Portrait 3D, effectif, tendance sur une minute, danger en braise ; « + 4 » mène à la collection | `WBP_SpeciesStrip` |
| Trouver | Clic sur un portrait, Tab | Repère par troupeau, troupeau suivant, **Fiche**, recherches Affamés, Jeunes, Chasseurs, Au hasard ; carte au bord pour ceux qu’on ne voit pas | `WBP_FindTray`, `WBP_EdgeCard` |
| Animal | Clic sur un animal ; double clic pour le suivre | Nom, âge de la vie, lieu, ce qu’il veut, besoins, proches ; **En savoir plus** ouvre sa fiche | `WBP_AnimalCard` |
| Fiche d’un animal | **En savoir plus**, un clic sur un proche ou sur un animal remarquable | Sa vie, son corps, sa famille, son milieu ; **Montrer les chiffres** : numéro, énergie, masse, tous les gènes et leur copie cachée | `WBP_AnimalPage` |
| Page d’une espèce | **Fiche** à côté des repères, **Son espèce**, collection | Effectif au fil des ans et ses grands moments, ce qui pèse, ce qu’ils mangent, ce qui a changé, renommer ; les chiffres : tout l’ancien inspecteur | `WBP_SpeciesPage` |
| Une espèce est née | Seule, à chaque naissance d’espèce | La scène dans le monde, puis la rencontre : son nom à choisir, sa mère, trois différences ; **Leur lignée** | `WBP_BirthPage` |
| La planète s’est tue | Seule, quand le dernier animal meurt ; puis en bas à gauche | Le dernier et son nom, trois images de la chute ; revenir à un moment gardé, semer une vie nouvelle, recommencer ici | `WBP_SilencePage` |
| Fin d’un défi | Seule, quand un défi est gagné ou perdu | Le chiffre qui a décidé, ce qui s’est passé, le tournant à revoir ; réessayer, continuer librement, un autre défi | `WBP_VerdictPage` |
| Arbre de la vie | **Leur lignée**, la rencontre d’une nouvelle espèce | Une branche par espèce, ce qui les a séparées, trois formes à la même échelle, comparer à une autre espèce | `WBP_LineagePage` |
| Comparaison | **Comparer** sur la page d’une espèce, carte du labo | Deux lieux photographiés, qui gagne, les lignes par écart, **Voir A**, **Voir B**, **Garder ce résultat** ; vide : poser des colonies jumelles | `WBP_ComparisonPage` |
| Recherche | Bouton **Recherche**, onglet du livre | Toutes les pistes sur un écran, sur quatre branches ; ce qu’une piste apporte, pourquoi elle servirait ici, son prix ; les deux paliers les plus proches | `WBP_Book`, `WBP_ResearchView` |
| Un palier atteint | **Recherche** quand un choix attend | Trois idées photographiées, **Plus tard**, tout l’arbre ; puis ce que la piste ouverte rend possible, **Me prévenir à la première naissance** | `WBP_IdeasPage`, `WBP_OpenedPage` |
| Chronique | Onglet du livre, **Pourquoi ?** d’une nouvelle | Une colline par espèce, les ères, les moments ; ce qui a suivi un geste, sûr, probable ou par hasard ; filtre, agrandir une ère, **Voir l’endroit** | `WBP_ChronicleView` |
| Collection | Onglet du livre, « + 4 » des espèces | Une vitrine par espèce, vivante ou disparue ; l’indice de ce qui manque ; les héros et les premières fois | `WBP_CollectionView` |
| Votre planète | Onglet du livre, un clic sur l’objectif | Son nom, ses buts, les parties jouées ici et leur chemin, les règles d’un défi ; garder comme modèle, recommencer | `WBP_PlanetView` |
| Outils | Six familles en bas, 1 à 6 puis 1 à 0 | Réglages à la place de la liste, prix, verrous de la recherche ; ce qui est en jeu près de la zone | `WBP_ToolTray`, `WBP_StakesCard` |
| Niveau marin, ciel et saisons | Terre, Climat | Préparer, appliquer, garder d’abord ce monde ; axe saisi à la souris, année qui vient | `WBP_ToolTray`, `WBP_YearCard` |
| Zone d’essai | Labo | Poser la zone, choisir une question ou régler, lancer | `WBP_LabCard` |
| Lentilles | Bas droite, H | 37 cartes en quatre familles, légende et tolérance des espèces ; lecture du lieu sous la souris | `WBP_LensTray`, `WBP_LensLegend`, `WBP_LensKey`, `WBP_PlaceCard` |
| Petite planète | Bas droite | Un point par troupeau, cadre de ce que montre l’écran ; un clic y mène | `WBP_MiniPlanet` |
| Nouvelles | Seules | Grande annonce, fil de vignettes à droite, ligne ; signes dans le monde ; **Aller voir**, **Pourquoi ?** | `WBP_Banner`, `WBP_NewsThread` |
| Pause | Échap quand rien n’est ouvert | Garder, mes planètes, recommencer, observer, options, menu principal | `WBP_PauseMenu` |
| Menu principal | Au lancement | Reprendre la planète quittée, qui vit derrière ; nouvelle planète, défis, mes planètes, options, quitter | `WBP_MainMenu` |
| Options | Pause, menu principal | Image, touches, jeu, lecture ; chaque choix s’applique aussitôt | `WBP_OptionsPage` |
| Nouvelle planète | Menu principal | Le monde de départ, trois curseurs, les premiers habitants, un code à partager ; modèles du joueur | `WBP_NewWorld` |
| Défis | Menu principal | Une affiche chacun, ce qu’il demande, le record ; relever, reprendre, toutes les règles | `WBP_ChallengesPage`, `WBP_ChallengeCard` |
| Mes planètes | Pause, menu principal, collection | Les planètes gardées et leurs moments : reprendre, copier, renommer, supprimer, remettre | `WBP_PlanetsPage`, `WBP_PlanetTile` |
| Chargement | Seul | Le monde tel qu’on l’a quitté, une phrase de son histoire | `WBP_Loading` |
| Observer | P, ou le menu de pause | Le monde seul ; un cadre, l’heure de la lumière, le temps et une photo légendée comme une carte postale ; tout s’efface en trois secondes, Échap ou P pour revenir | `WBP_Observe` |
| Mes photos | Collection, fiche d’un animal, annonce d’une prise | Les photos de toutes les planètes, une en grand, son animal ou sa planète, le dossier, la supprimer | `WBP_AlbumView` |

Ont disparu : le mode Disposition, qui n’enregistrait rien, la page Favoris, remplacée par les deux chiffres d’un outil, le journal permanent et
l’inspecteur, dont chaque donnée est dans la page de l’espèce.

Captures du lot, une par planche, français 1920 × 1080 : [au repos](Lot1/Main.jpg) · [une famille d’outils](Lot1/Outils.jpg) · [un outil en main](Lot1/OutilEnMain.jpg) · [ciel et saisons](Lot1/CielSaisons.jpg) ·
[vents](Lot1/Vents.jpg) · [sols](Lot1/Reglages.jpg) · [zone d’essai](Lot1/ZoneEssai.jpg) · [trouver](Lot1/Trouver.jpg) · [un animal](Lot1/Animal.jpg) · [lentilles](Lot1/Lentilles.jpg) · [nouvelles](Lot1/Nouvelles.jpg) ·
[pause](Lot1/Pause.jpg) · [confirmer](Lot1/Confirmer.jpg) · [temps arrêté](Lot1/TempsArrete.jpg).

Deuxième lot : [sa vie](Lot2/FicheAnimal.jpg) · [son corps](Lot2/FicheAnimalCorps.jpg) · [sa famille](Lot2/FicheAnimalFamille.jpg) · [son milieu](Lot2/FicheAnimalMilieu.jpg) · [une espèce](Lot2/FicheEspece.jpg) ·
[l’arbre de la vie](Lot2/FicheLignee.jpg) · [comparer](Lot2/Comparer.jpg).

Troisième lot, le livre : [recherche](Lot3/Recherche.jpg) · [un palier atteint](Lot3/ChoixPiste.jpg) · [une piste ouverte](Lot3/PisteOuverte.jpg) · [chronique](Lot3/Chronique.jpg) ·
[collection](Lot3/Collection.jpg) · [votre planète](Lot3/Partie.jpg).

Quatrième lot, hors partie : [mes planètes](Lot4/Sauvegardes.jpg) · [chargement](Lot4/Chargement.jpg) · [menu principal](Lot4/MenuPrincipal.jpg) · options : [image](Lot4/Options.jpg), [touches](Lot4/OptionsTouches.jpg),
[jeu](Lot4/OptionsJeu.jpg), [lecture](Lot4/OptionsLecture.jpg) · [nouvelle planète](Lot4/NouveauMonde.jpg) · [défis](Lot4/Defis.jpg).

Cinquième lot, les grands moments : une espèce est née, [la scène](Lot5/NaissanceMonde.jpg) puis [la rencontre](Lot5/Naissance.jpg) · [la planète s’est tue](Lot5/PlaneteMorte.jpg) · fin d’un défi, [gagné](Lot5/DefiGagne.jpg) ou [perdu](Lot5/DefiPerdu.jpg).

Sixième lot, observer : [le mode photo](Lot6/Photo.jpg) et [sa carte postale](Lot6/CartePostale.jpg) · [mes photos](Lot6/MesPhotos.jpg), [une en grand](Lot6/PhotoGrande.jpg) · [la fiche d’un animal photographié](Lot6/FichePhotos.jpg).

Contrôles et captures : `.\Tools\CaptureUI.ps1 -Checks interface_hud` (et `interface_tools`, `interface_find`, `interface_animal`, `interface_lenses`, `interface_news`, `interface_leave`,
`interface`, `interface_species`, `interface_locked`, `interface_portraits`, `interface_sheet`, `interface_kind`, `interface_tree`, `interface_compare`, `interface_research`, `interface_ideas`,
`interface_chronicle`, `interface_collection`, `interface_planet`, `interface_planets`, `interface_menu`, `interface_options`, `interface_newworld`, `interface_challenges`, `interface_birth`, `interface_silence`, `interface_silence_again`, `interface_verdict`, `interface_verdict_others`, `interface_photo`, `interface_album`, `interface_album_far`), avec `-Large`, `-Width 1440` ou `-Culture en -Height 720`.

# De la 5D à la phase 6

## Accès et informations en phase 6

| Écran ou panneau | Accès | Données et commandes |
|---|---|---|
| Nouvelle planète, défis | Menu principal | Cinq mondes et les modèles. Curseurs, graine, vie de départ, Évolution libre ; règles, outils autorisés, coûts et records selon le départ |
| Sauvegarde et modèle | Échap, menu de pause | Garder la partie ou **Garder comme modèle**. **Mes planètes** reprend n’importe quel moment. Un modèle relance le terrain, le niveau de la mer, le climat et le sol depuis **Nouvelle planète** |
| Édition | Barre du bas | Outils groupés par famille, taille du pinceau en cases, force, douceur et aperçu sur le terrain. Le survol indique le geste, les bénéfices, les risques et les conditions de déblocage |
| Relief et niveau marin | Édition, Terrain | **Creuser**, **Élever**, **Lisser**, **Aplanir**. Alt+clic prélève une altitude en mètres. Le niveau marin propose un aperçu, l’application, la conservation du monde avant application ou l’abandon |
| Annulation et favoris | Barre du bas | Ctrl+Z ou **Annuler** pour le relief. Ctrl+Maj+Z pour rétablir les traits en édition libre. En édition payante, délai de dix secondes réelles et remboursement du dernier trait. **Épingler** ajoute l’outil aux **Favoris** |
| Recherche | **Livre de la planète**, dans le bandeau des effectifs | Prochain palier, critères et compteurs, arbre complet, choix disponibles, prérequis, capacité d’accueil, gènes et éléments de palette |
| Chronique | Onglet du livre | Interventions, premières, ères et événements datés. Filtres et accès au lieu. Le détail distingue suites établies, hypothèses locales et événements contemporains |
| Codex | Livre ou **Page du codex** dans l’inspecteur | Espèces vivantes ou éteintes, lignée, effectifs, habitats, alimentation, traits, histoire et spécimens remarquables. Accès à la galerie des ancêtres |
| Fiche de vie | Livre ou **Fiche de vie** dans l’inspecteur | Animal suivi, besoins, santé, activité, milieu, famille et origine connue des gènes. Résumé, détail et niveau expert |
| Partie | Onglet du livre | Bilan de la planète, progression et issue du défi, records par graine et mode |

En mode **Observer**, les commandes du temps et les effectifs restent à l’écran. Le repère de
l’animal suivi garde sa génération, son énergie et son âge. Échap ou **Afficher l’interface**
ramène les panneaux. En mode **Disposition**, glissez un panneau pour le déplacer, glissez
avec Maj pour le redimensionner, faites un clic droit pour le verrouiller. **Par défaut** restaure
la disposition d’origine.

## Captures de référence 5D et 6A

Référence du 19 décembre 2026, code `84ddd91`, français, 1920 × 1080.
[Menu](5D/menu.png) · [Planète](5D/Orbit.png) · [Terre](5D/Island.png) · [Suivi](5D/Follow.png) · [Galerie](5D/Tree.png) · [Labo](5D/Lab.png) · [Rives](5D/Shores.png) · [Accélération](5D/Rush.png).

Version 6A du 20 décembre 2026, français, 1920 × 1080 avec texte agrandi.

- Comparer le même animal en pause [avec les réglages du laboratoire](6A/Lab.png) et [en mode Observer](6A/LabObserve.png).
- Explorer la planète [depuis l’orbite](6A/Planet.png), [suivre une créature](6A/Follow.png) et [replier les panneaux](6A/Observe.png).
- Examiner les [gènes](6A/Genes.png), la [galerie](6A/Tree.png) et les [deux rives](6A/Shores.png).
- Vérifier le [menu](6A/menu.png), [Terre et altitude](6A/Island.png) et l’[accélération à ×100](6A/Rush.png).

Le rendu du vivant a évolué entre les deux séries. Pour comparer l’interface, regarder notamment
la place laissée à la planète, le regroupement des calques et la hiérarchie des informations
dans la fiche d’espèce. La capture Terre montre le cas où une naissance a eu
lieu depuis le dernier relevé de l’objectif.

Rejouer `Tools/CaptureUI.ps1 -Culture fr -Height 1080 -Large`, puis avec `-Menu`. Images et logs dans
`Saved/UI`. Le scénario fixe la graine de départ et les expériences. Le temps réel, le survol,
le nom initial du journal et le nombre de pas pendant l’accélération peuvent varier. Dans ce
scénario, la commande de redémarrage conserve dans le journal une entrée du monde précédent.
Seule l’espèce du nouveau monde entre dans le bilan.
Les captures illustrent des états, les lignes suivantes couvrent aussi les contenus défilants.

## Correspondance des lectures et des gestes

| Données et commandes | En 5D | Destination 6A par défaut |
|---|---|---|
| Nouvelle partie, continuer si sauvegarde, langue FR/EN, quitter, conseil de rotation | Menu principal | Même menu |
| Reprendre, sauvegarder et retour d’état, charger si sauvegarde, recommencer, pause automatique, menu principal | Échap en observation | Même menu de pause |
| Numéro et total des objectifs, texte, barre, compte exact et défis facultatifs | Haut gauche | Objectifs, avec le dernier relevé pour la progression de population |
| Heure simulée, génération maximale, énergie divine courante / maximum et jauge si activée | Haut droit | Temps |
| Pause et reprise (Espace), ×1, ×10, ×100, accélérer (+ ou =), ralentir (−), pavé inclus | Temps et témoin central | Temps et témoin central |
| Aide contextuelle, erreurs, confirmation, événement majeur et éventuelle pause | Centre | Centre |
| Heure, catégorie, récit, replier, filtrer Découvertes et repas, défiler, Voir vers la case et l’espèce | Journal gauche | Journal raccourci, avec catégorie et heure par entrée |
| Clic droit ou milieu glissé, flèches, molette, survol, contour de zone | Planète | Planète |
| Clic gauche sans outil pour inspecter, double clic pour suivre, marques blanches, génération, énergie (%) et âge (s) | Planète et fiche d’espèce | Repère au-dessus de l’animal suivi et valeurs dans la section Gènes |
| Espèce précédente/suivante, renommer, effectif et génération ou extinction et pic, comparaison | Inspecteur droit | En-tête fixe et section Besoins, effectif en direct |
| Régime, pattes, portée, parent, parts énergétiques par aliment, captures/tentatives et masse ou attaques/fuites, cause de décès, confort par facteur et unité | Détails de la fiche | Besoins et Biologie |
| Bénédiction et secondes restantes, fruits, fièvre, parasites, planage potentiel ou observé, atterrissages, membrane, escalade, canopée et conditions au survol | Fiche | Besoins et Biologie, conditions de planage au survol |
| Courbes historiques population + gène, légende, gène suivant, barres de chaque gène et valeurs (%) | Fiche défilante | Section Gènes, avec raccourci dans l’en-tête |
| Graines déposées, restes de chasse, pertes aux rivaux et parasites, chasse collective, veille, guérisons, migrations, croisements, jeunes, couches et capacités | Notes de la fiche | Écologie et migrations sous les gènes |
| Arbre, raison du partage, référence épinglée, premier ancêtre, formes précédente/suivante, trois portraits, caractères et valeurs triés, fermer | Ancêtres et comparaison | Identique |
| Sites A/B et accès caméra, effectifs, biome, °C, humidité, âge, énergie, malades, génération, jeunes/adulte, exposition, fondateurs, morts et cause, naissances et taux/min, repas ≥ 5 %, écarts génétiques, durée et méthode | Comparer les populations | Identique |
| Biomes, température, humidité, altitude, plantes, forêts, densité, prédateurs, mutations, cadavres, feuillage, insectes, graines, algues, laminaires, tubercules, migrations, santé, potentiels, refuges, famine, légende active, H pour avancer | Cartes en bas à droite | Terrain, Ressources et Faune. Un clic sur la famille pour voir ses calques. H conserve l’ordre 5D |
| Biome, tendance thermique, facteurs avec unités dont altitude en m, herbe et arbres (%), animaux dont prédateurs, mutations ×, aliments, stocks/capacités, couche et accès | Survol de case sous les cartes | Panneau Case sous le journal, au survol |
| Zone, secondes restantes, écarts °C et humidité, multiplicateurs de repousse, chasse et concurrence, scores par couche ou risque de famine des prédateurs | Même survol selon carte et outil | Même panneau Case |

Par défaut, on peut lire la fiche entière par défilement. Les raccourcis déplacent le défilement
sans remplacer le contenu. La carte et sa légende restent en place pendant la consultation d’une
autre famille. En mode **Observer**, les panneaux latéraux se replient à la demande. Les effectifs
et leurs tendances restent visibles avec les commandes du temps.

Échap ferme le menu de pause, la comparaison, le livre, Disposition, Observer ou la galerie selon l’état.
Sur la planète, il annule une confirmation, quitte l’outil, cesse le suivi ou ouvre la pause. Cliquer à nouveau sur l’outil le désélectionne.

## Outils du niveau de départ en 5D et 6A

Les touches 1 à 0 et leurs équivalents du pavé numérique restent liés aux emplacements d’origine.
Les rayons (en cases) et coûts (en énergie par application) ci-dessous sont ceux de la référence
6A. En phase 6, le pinceau commun règle le rayon des outils compatibles et les coûts suivent
les règles du monde ou du défi. Le geste se fait au clic gauche sur la planète.

| Outil | Accès 5D | Accès 6A | Rayon / coût | Geste ou particularité |
|---|---|---|---|---|
| Eau | 1 | Édition | 2 / 4 | Maintenir, Ctrl+Z 10 s |
| Terre | 2 | Édition | 2 / 3 | Maintenir, Ctrl+Z 10 s |
| Refroidir | 3 | Édition | 3 / 3 | Maintenir, cible |
| Réchauffer | 4 | Édition | 3 / 3 | Maintenir, cible |
| Pluie | 5 | Édition | 3 / 4 | Maintenir |
| Sécheresse | 6 | Édition | 3 / 4 | Maintenir |
| Semer | 7 | Édition | 2 / 3 | Maintenir |
| Herbivores | 8 | Édition | 1,5 / 25 | Clic |
| Prédateurs | 9 | Édition | 1,5 / 30 | Clic |
| Rayons cosmiques | 0 | Pouvoirs et rappel Édition | 3 / 12 | Clic |
| Épidémie | Labo 11 | Pouvoirs | 3 / 15 | Clic |
| Volcan | Labo 12 | Pouvoirs | 2,5 / 35 | Confirmer sur la zone |
| Météorite | Labo 13 | Pouvoirs | 3 / 40 | Confirmer, impact après 1,6 s réelles |
| Éclipse | Labo 14 | Pouvoirs | 4 / 8 | Clic, 180 s |
| Sanctuaire | Labo 15 | Pouvoirs | 3 / 15 | Clic, 180 s |
| Glaciation | Labo 16 | Pouvoirs | 6 / 18 | Clic, 300 s |
| Forêt dense | Labo 17 | Édition | 3 / 10 | Clic |
| Zone expérimentale | Labo 18 | Labo | 4 / 12 | Régler Δ °C, Δ humidité, repousse, chasse, concurrence, durée, rayon puis cliquer |
| Bénédiction | Labo 19 | Pouvoirs | 1,5 / 20 | Choisir le gène, cliquer, 240 s |
| Colonies jumelles | Labo 20 | Labo | 0 / 24 | Cliquer sur deux terres pour l’espèce inspectée |

## Contrôles de l’interface

Le parcours inclut un nom long dans la galerie et le journal, le détail d’une case sous plusieurs
effets, une météorite sélectionnée, Recherche, Disposition et le menu de pause. Il couvre aussi
l’aperçu d’un outil, le changement de niveau marin et la palette. L’option `-Large`
agrandit le texte sans modifier les préférences du joueur. Les contrôles portent sur le cadrage
et les intersections des panneaux du HUD, le déplacement, le verrouillage, la taille et la remise
à zéro, l’ordre des dix raccourcis, le choix d’un favori et l’annulation du relief avec remboursement.
Le test vérifie aussi la répartition des calques, la présence du repère de suivi en observation
et le défilement jusqu’aux gènes.
En pause avec une seule espèce, la fiche et le bandeau doivent afficher le nombre de créatures
présentes. L’objectif précise le dernier relevé qui a servi à sa progression.
La vérification des panneaux externes ne détecte pas un débordement à l’intérieur d’un bouton.
Comparer aussi les images.

Pour rejouer les contrôles avec le texte agrandi depuis la racine du projet, après compilation du jeu
et génération des widgets, lancer les commandes suivantes dans PowerShell.

```powershell
foreach ($height in 720,1080,1440) {
    foreach ($culture in "fr","en") {
        .\Tools\CaptureUI.ps1 -Height $height -Culture $culture -Large
        .\Tools\CaptureUI.ps1 -Height $height -Culture $culture -Large -Menu
        .\Tools\CaptureUI.ps1 -Height $height -Culture $culture -Large -Book
    }
}
.\Tools\CaptureUI.ps1 -Height 1080 -Culture fr -Laboratory
```

Le scénario de laboratoire complet ajoute la sauvegarde et le rechargement, l’expiration des
effets, les signets du journal et l’objectif de froid. Il crée une sauvegarde de test distincte
`EvoUITest_<identifiant>` dans `Saved/SaveGames`.
Le scénario `-Book` parcourt la recherche avant et après un palier, la chronique et le détail
d’un geste, le codex et un spécimen, les trois niveaux de la fiche de vie et le bilan d’un défi.

## Essais joueur

La validation joueur de la ligne 6A « Organiser les commandes autour de la planète » reste
ouverte. Sur une partie neuve, observer si le joueur trouve de lui-même comment créer une île,
annuler le geste et lire l’altitude. Pendant l’essai, vérifier que les panneaux laissent la zone
visée visible et qu’un clic sur un panneau ne peint pas le terrain. Faire essayer Observer,
le retour aux outils et la remise à zéro de la disposition. Rejouer ensuite l’essai des deux
rives de la 5D. Relever à deux minutes les changements visibles et à cinq minutes l’hypothèse,
le témoin et les aides reçues.
