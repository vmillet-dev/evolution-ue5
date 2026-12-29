# Refonte de l'interface : marche à suivre

Note de passation, écrite le 22/12/2026 (code `3ab27e0`). À lire en premier, avant les deux artefacts.
Elle dit quoi construire, dans quel ordre, et ce qu'il ne faut pas prendre au pied de la lettre dans les maquettes.

**État au 23/12/2026 :** les six lots sont terminés. Le premier est fusionné dans `main` (sections 3 à 7 : ce qui a été fait, et pourquoi). Les lots 2 à 6 (section 12) sont sur la branche `interface/suite` : rien n'est fusionné avant que le propriétaire ait joué.

**But du premier lot :** remplacer le HUD actuel par le HUD « Horizon » dans le style « Verre », faire une vraie pause,
corriger les bugs listés plus bas. Les autres écrans (livre, fiches, menus, grands moments) viennent ensuite.

## 1. Les sources, et laquelle l'emporte

| Source | Ce qu'on y trouve | Son rôle |
|---|---|---|
| [Maquettes](https://claude.ai/artifact/L778aLkrM1xAoT4jrgcXVZ) (canevas, `9ab7e012-2216-4d05-a9b8-90ea17a18d38`) | 69 planches : le résultat attendu, une fiche de besoin en face de chaque interface, les règles et les composants | **Fait foi** pour l'organisation et l'apparence |
| [Inventaire](https://claude.ai/artifact/GtxNnbn4TE4HA1Yxs6xpgz) (`80ba237b-fe4f-4055-92a5-e242b17e3b13`) | Chaque ancien écran : son widget, ses données, ses défauts, des captures | Dit d'où l'on part et quelles données ne pas perdre |
| [Docs/UI/Inventaire.md](UI/Inventaire.md) | Accès et commandes en phase 6, protocole de captures | Référence des fonctions existantes |

En cas de désaccord, dans l'ordre : cette note, puis les arbitrages de la [roadmap](../ROADMAP.md), puis les planches, puis les
fiches de besoin, puis l'inventaire.

**Ouvrir les maquettes.** Les deux artefacts sont privés : il faut les outils d'artefacts et le compte du propriétaire. Une planche est un
fichier `project/<Planche>.dc.html` du canevas (lister les fichiers, puis les lire un par un). Tout y est en styles en ligne sur un cadre
de 1920 × 1080 : positions, tailles, couleurs et pictogrammes (SVG) s'y lisent directement. C'est une référence visuelle, pas du code à
porter. Si l'accès manque, demander des captures au propriétaire plutôt que de deviner.

**À ignorer :** les deux pages « Essais » du canevas. Ce sont des pistes non retenues ou dépassées : planches `Verre*`, `Atlas*`, `Basalte*`,
`Horizon*`, `Marges*`, `Cadran*`. Le HUD retenu est la planche `Main`.

## 2. Exigences du propriétaire

Elles s'appliquent à tout écran, même quand une planche ne les rappelle pas.

- Aucun aperçu ni silhouette d'animal en 2D. Un animal se montre toujours en 3D.
- La barre d'outils ne change jamais de taille et rien n'y bouge sous la souris.
- Pas de panneaux partout : deux bords, le centre reste au monde. Rien n'est caché, tout a son étage (un regard, un clic, une page).
- L'individu compte : on clique un animal, une carte reliée à lui s'ouvre dans le monde, puis « En savoir plus » mène à sa fiche.
- On trouve les animaux sans faire tourner la planète.
- Échap fige vraiment tout : ni animation, ni interaction avec le monde.
- Style adulte, sobre et net. Refusés : le jaune, les polices rondes et grasses, les gros boutons en relief, l'air « années 2000 ».

## 3. Périmètre du premier lot

| Planches | Remplace | Données : déjà là ou à créer |
|---|---|---|
| `Main` | `WBP_HUD` (recensement), `WBP_ObjectivePanel`, `WBP_TimePanel` | Là : effectifs, objectif et buts facultatifs, énergie, vitesses, `GetYearPhase`, `GetSeason`. À créer : portraits 3D, petite planète |
| `Outils`, `OutilEnMain` | `WBP_PowerBar`, `WBP_PowerButton`, `WBP_Slider` | Là : outils, coûts, verrous, pinceau, conséquences (`FEvoStakes`). À créer : familles d'affichage, conséquences près du curseur |
| `CielSaisons`, `Vents`, `Reglages`, `ZoneEssai` | Curseurs de la barre, réglages du labo | Là : tous les leviers de la 7E-3 et de la zone d'essai. À créer : saisir l'axe à la souris, bandes de l'année à venir, questions toutes prêtes du labo |
| `Trouver` | Rien | Là : position, âge, énergie et régime de chaque animal, `FocusCell`. À créer : groupement en troupeaux, repères, flèches au bord |
| `Animal` | Étiquette de suivi (`FollowBadge`), clic sur un animal | Là : `GetCreatureView`, `GetNeeds`, famille, suivi. À créer : carte ancrée dans le monde, avec son fil |
| `Lentilles` | `WBP_HeatmapPanel`, lecture de case (`CellPanel`) | Là : `GetHeatmapLayers`, `DescribeFieldMap`, `GetCellInfo`. À créer : dégradé avec ses bornes, espèces posées dessus, lecture près du curseur |
| `Nouvelles` | `WBP_Journal`, `WBP_Banner` | Là : événements avec importance (`Minor`, `Notable`, `Major`), lieu et cause. À créer : trois tailles d'annonce, signes plantés dans le monde |
| `Pause`, `Confirmer`, `TempsArrete` | `WBP_PauseMenu`, pastille « PAUSE » | Là : sauvegarde, reprise, retour au menu. À créer : gel du monde, confirmation |

Fiches de besoin à lire avec : `FicheHud`, `FicheOutils`, `FicheLeviers`, `FicheTrouver`, `FicheRencontre`, `FicheLentilles`,
`FicheNouvelles`, `BesoinPause`. Règles communes : `Principes`, `Composants`, `OuEstPasse`.

**Hors du premier lot :** le mode photo (`Photo`), et les pages Fiches, Livre, Hors partie (sauf la pause) et Grands moments. Ces écrans gardent leur
apparence actuelle et restent accessibles. « En savoir plus » ouvre la fiche de vie du livre, « Fiche » la page du codex, « Pourquoi ? » la
chronique, « Comparer » la comparaison actuelle.

## 4. Ce que les maquettes montrent et qui n'existe pas

Les nombres, les noms et les lieux des planches sont des **exemples**. Rien ne doit être écrit en dur ni simulé pour ressembler à l'image.

| Sur les planches | Dans le jeu | Quoi faire dans ce lot |
|---|---|---|
| Un animal s'appelle Nima | Un animal n'a qu'un numéro | Titrer « Brioumi, jeune adulte ». Pas de nom, pas de numéro |
| Cœur pour garder un animal en favori | Rien | Ne pas l'afficher |
| « Entre les deux lacs », « le lac du nord » | Pas de noms de lieux | Biome et orientation (« forêt, au nord »). Jamais un numéro de case |
| « 6 Brioumis seront plus à l'aise », « les Haloubis suivront l'herbe » | `FEvoStakes` décrit qui est là, ce qui change et ce qui **peut** s'ensuivre | L'arbitrage tient : avant un geste, on montre ce qui est en jeu, jamais le résultat. Compter les tolérances est permis, prédire ne l'est pas |
| « Mes planètes », plusieurs sauvegardes, retour dans le temps | Un emplacement par type de partie, plus `EvolutionBefore` | Garder « Reprendre la dernière sauvegarde » et « Avant la transformation » |
| Bouton « Options » de la pause | Pas d'écran d'options | Ne pas l'afficher ; voir la section 5 |
| Couleurs du monde et des animaux adoucies | L'image du jeu est plus vive | Ne pas toucher au rendu : c'est un autre sujet, avec son arbitrage (« planète-jouet colorée ») |
| « Fin d'été, an 3 » | La saison dépend de la latitude, et l'inclinaison peut être nulle | Saison du lieu que regarde la caméra ; seulement l'année si l'inclinaison est nulle |

## 5. Fonctions actuelles à ne pas perdre

Elles n'ont pas de place évidente sur les planches du lot.

| Fonction | Où la mettre |
|---|---|
| Taille du texte, pause automatique sur les grands événements | Menu de pause, jusqu'à l'écran Options |
| Garder comme modèle | Livre, page Partie : le bouton y est déjà. Le retirer de la pause |
| Rétablir un trait (Ctrl+Maj+Z), Alt+clic pour prélever une altitude, double clic de confirmation, annulation remboursée sous 10 s | Inchangés ; l'aide tient dans le plateau de réglage |
| Appliquer, garder ce monde puis appliquer, renoncer (niveau marin, ciel) | Plateau de réglage de ces deux outils |
| Mode Observer | Garder le mode actuel, sans énergie ni effectifs. L'ouvrir par la touche P et par une ligne du menu de pause |
| Records, naissances, morts, extinctions du recensement | Livre, page Partie |
| Prochain palier et choix de recherche à faire | Point sur le bouton Recherche, détail dans le livre |
| Nom d'espèce modifiable, gènes, courbes de l'inspecteur | Page du codex. Vérifier que chaque donnée y est **avant** de retirer l'inspecteur |

Disparaissent avec la refonte : le mode Disposition (`LayoutPanel`), qui n'enregistre rien, et la page Favoris, remplacée par les touches de famille.

## 6. Bugs à corriger dans ce lot

« Lu dans le code » : la cause est vue, le bug reste à reproduire avant de corriger.

| # | Bug | Où | État |
|---|---|---|---|
| 1 | Le menu de pause ne fige pas le monde. Il met seulement la simulation à l'arrêt : nuages, eau, faune décorative, particules et caméra continuent | `AEvoPlayerController::TogglePauseMenu`, `AEvoOrbitCameraPawn` | Vu par le propriétaire, cause lue |
| 2 | Derrière ce menu, seul le clic est filtré (`UpdateHover`). Espace, +, −, les touches d'outils, H, Ctrl+Z, la rotation et le zoom agissent encore. Espace relance même le temps | `HandleTogglePause`, `HandleSpeedUp`, `HandlePowerSlot`, `HandleOrbit`, `HandleZoom`... | Lu dans le code |
| 3 | « Menu principal » et « Même planète, depuis le début » agissent sans confirmation ni sauvegarde. `RecordGame` ne garde que le record. Jusqu'à 2 minutes perdues | `UEvoPauseMenuWidget::HandleMainMenu`, `HandleRestart` ; même relance dans le livre, `UEvoBookWidget::RunGameAction` | Lu dans le code |
| 4 | Une extinction complète s'annonce « Une lignée est en danger ». Même titre pour un défi perdu et pour tout ce qui est rangé dans `Danger` (climat, épidémie, effondrement, arrivée d'un carnivore) | `UEvoHUDWidget::HandleJournalEntry` | Vu en jeu, cause lue |
| 5 | Les bannières passent sous la lignée et la comparaison, et sont perdues quand le livre est ouvert | Même fonction, ordre des enfants dans `EvoWidgetBuilder.cpp` | Vu en jeu, cause lue |
| 6 | Arbre de recherche coupé : 7 nœuds sur 33 hors du cadre de 620 × 464, dont « Membres retrouvés », qui ne peut pas être choisi | `TreeCanvas` dans `EvoWidgetBuilder.cpp`, `UEvoBookWidget::ShowTree` | Vu en jeu, **bloquant** |
| 7 | Inspecteur « Aucune espèce pour l'instant » alors que des animaux vivent, après un redémarrage. Piste : `InspectedSpecies` n'est pas remis à zéro par `RestartLevel` | `AEvoPlayerController`, `UEvoSpeciesInspectorWidget::Refresh` | Vu une fois, à reproduire |
| 8 | Planète morte : le recensement affiche « 0 · Stable » | `UEvoHUDWidget::RefreshCensus` | Vu en jeu |
| 9 | L'objectif annonce 35 quand le recensement dit 34 : deux relevés à des moments différents | `WBP_ObjectivePanel`, `RefreshCensus` | Vu en jeu |

Le bilan de défi qui affiche à la fois 40 et 39 animaux se corrigera avec la page du livre.

**Les neuf sont corrigés (étape 1).** Trouvés en chemin et corrigés aussi : une bannière affichée quand on ouvrait le livre bloquait toutes les
suivantes ; les annonces d'une planète passaient sur la suivante ; un long message après un court s'écrasait dans une colonne étroite. Contrôles :
`.\Tools\CaptureUI.ps1 -Checks interface` et `-Checks interface_leave` (touches simulées par `evo.Press`, boutons par `evo.Click`).
Une partie jouée par un script (`-EvoScript=`) a maintenant ses propres emplacements de sauvegarde : elle ne touche plus à ceux du joueur.

## 7. Marche à suivre

Une étape = un commit qui compile et se joue. Cocher une case seulement une fois l'étape vérifiée.

### Étape 0 : préparer
- [x] Lire cette note, puis les planches et fiches du périmètre, puis les fiches correspondantes de l'inventaire.
- [x] Partir d'une branche dédiée. S'assurer auprès du propriétaire qu'aucun autre agent ne touche à `Content/UI/Widgets` ni à
      `EvoWidgetBuilder.cpp` : les widgets sont des fichiers binaires, deux versions ne se fusionnent pas.
- [x] Inscrire le chantier dans la roadmap (chantier transversal « Refonte de l'interface »), avec les choix faits : style Verre, HUD Horizon.
- [x] Prendre les références « avant » : captures (`.\Tools\CaptureUI.ps1 -Height 1080 -Culture fr -Large`, puis `-Book` et `-Laboratory`) et coût
      de l'interface (`.\Tools\RunGame.ps1 -Script Tools\Scripts\frames_ui.txt`).

### Étape 1 : les bugs qui n'attendent pas le nouveau style
- [x] Bugs 1 et 2 : figer le monde entier pendant le menu. Piste : la pause du moteur (`UGameplayStatics::SetGamePaused`), qui arrête les
      composants et l'horloge des matériaux ; seule l'action Échap reste active (`bTriggerWhenPaused`). Vérifier le son, la reprise à la
      même vitesse, et lever cette pause avant de relancer ou de quitter une partie. Espace reste l'autre geste : la simulation s'arrête, tout le reste répond.
- [x] Bug 3 : garder la partie avant de quitter. Avant de recommencer, garder le monde dans `BeforeChangeSlot` : la nouvelle partie réutilise
      le même emplacement et sa sauvegarde automatique effacerait l'ancienne. Si la sauvegarde échoue, ne pas quitter et le dire.
- [x] Bugs 4, 5, 7, 8, 9. Pour le 4, choisir le titre d'après le type d'événement, pas d'après la catégorie du journal.
- [x] Bug 6 : agrandir la surface et la rendre défilable dans les deux sens, sans refaire la page.

*Vérifier :* deux captures à quelques secondes d'écart, menu ouvert, sont identiques ; chaque touche essayée menu ouvert ne change rien ; « Membres
retrouvés » se choisit ; quitter puis reprendre retrouve la même minute.

### Étape 2 : le socle du style
- [x] Un Data Asset de style (couleurs, tailles, rayons, police) lu par `EvoWidgetBuilder.cpp` **et** par les widgets C++. Aujourd'hui les couleurs sont
      des constantes du générateur, et une vingtaine d'autres sont écrites dans `Source/evolution/UI` (surtout le livre).
- [x] La police Jost (licence libre OFL, joindre le fichier de licence) en 400, 500 et 600. Vérifier les accents et les chiffres.
- [x] Les pièces communes de la planche `Composants` : vitre, bouton plein, bouton au trait, onglet souligné, curseur, jauge, touche, portrait rond.
- [x] Les pictogrammes au trait, un par outil, sans doublon. Les SVG des planches servent de modèle ; passer par le générateur d'icônes existant.
- [x] Mesurer tout de suite le flou de fond des vitres. S'il coûte trop, une vitre plus opaque et sans flou est acceptée.

*Fait :* `Content/UI/DA_UIStyle` (jamais recréé par `-Force`), `UEvoUIStyle` en C++, pièces dans `EvoGlass.h`, widgets du nouveau HUD dans
`EvoGlassBuilder.cpp`. `evo.Components board|signs|panes` montre les pièces (`-Checks interface_style`). Un signe se change dans
`Tools/Art/Icons/<Nom>.svg`, puis `BuildContent.ps1 "-Force -Only=Textures"`. Le texte de la licence de Jost (`Tools/Art/Fonts/Jost/OFL.txt`) devra
accompagner le jeu distribué.

### Étape 3 : les deux risques techniques, en petit
- [x] Le portrait 3D d'une espèce. Rien n'existe : `EvoPortrait` dessine un profil plat, à ne pas réutiliser. Piste : assembler le corps moyen avec
      `EvoSkeleton::Build`, le photographier une fois dans une texture, et recommencer seulement si l'espèce a vraiment changé.
- [x] La petite planète, avec un point par troupeau et un clic pour s'y rendre. Piste : une image rafraîchie rarement plutôt qu'une seconde vue en continu.

*Vérifier :* coût mesuré avec 10 espèces à l'écran et 2 000 animaux. Montrer le résultat au propriétaire avant de continuer : tout le HUD en dépend.

*Fait :* `UEvoPortraitSubsystem` photographie un vrai animal (l'adulte le plus proche de la moyenne de l'espèce) dans une petite scène à part, une photo par
image au plus, reprise seulement si l'apparence de l'espèce a bougé ; cadrage et lumière se règlent dans `DA_UIStyle > Portraits`. `UEvoPortraitDisc` est le
portrait rond des widgets. `UEvoMiniPlanetWidget` (`WBP_MiniPlanet`) enroule sur un globe une carte peinte de temps en temps sur un autre fil
(`FEvoGlobePainter`) ; `UEvoHerdSubsystem` groupe les troupeaux, une espèce par image. Les deux idées de la note ont changé en route : pas de corps « moyen »
(deux corps à pattes différentes n'ont pas de moyenne) et aucune seconde vue de la planète, même rare. Coût : `interface_cost.txt` ; contrôles :
`-Checks interface_portraits` ; dix espèces d'un coup : `evo.Menagerie`.
*À savoir :* à 320 px, le cou montre ses anneaux et l'œil ses facettes. Invisible aux tailles du HUD (36 à 72 px) ; à reprendre avec la fiche de l'animal.

### Étape 4 : le HUD au repos (`Main`)
- [x] En haut : objectif à gauche, saison et vitesse au centre, recherche et menu à droite, sur un simple dégradé.
- [x] En bas : une ligne de 124 px. Espèces, énergie et six familles, lentilles, petite planète.
- [x] Une espèce en danger passe en braise. Prévoir plus de cinq espèces : les plus nombreuses et celles en danger d'abord, puis « + 4 ».
- [x] Retirer de l'écran le journal permanent, le panneau de disposition et le recensement.

*Attention :* `UEvoHUDWidget::BlocksPlanetInput` bloque le clic sur la planète dès qu'un enfant direct du canevas est sous la souris, même transparent. Un
bandeau ou un calque plein écran posé là rendrait le monde inerte. Adapter ce test en même temps que la disposition.

*Fait :* arbres des widgets dans `FEvoContentBuilder::BuildGlass` (pièces) et `BuildHud` (`WBP_HUD`). `UEvoHUDWidget` tient ce qui est ouvert : une étagère (`EEvoShelf`)
à la fois au-dessus de la ligne, ou un dialogue. Seul ce qui répond à la souris l'arrête : un widget `HitTestInvisible` (voile, conseil, annonce)
laisse cliquer la planète ; un widget qui n'occupe pas tout son cadre redéfinit `UEvoUserWidget::CoversPoint`. Les explications au survol passent par
`ReadTip` (`WBP_Tip`), jamais par les infobulles du moteur. `UEvoCensusSubsystem` compte pour toute l'interface : effectif, tendance sur une minute, danger.
Contrôles : `-Checks interface_hud` et `-Checks interface_species` (`evo.Shelf` clique la ligne, `evo.Hover x y` pose la souris) ; autres formes d'écran :
`CaptureUI.ps1 -Width 1440`.
*Règles choisies :* danger = moins d'un cinquième des meilleurs jours de l'espèce (le seuil de l'annonce), et moins de 20 animaux ou en chute ; un
portrait change de place seulement si l'écart est net, jamais sous la souris ; les saisons sont centrées sur le jour le plus long, et la carte de la
lumière dit la même. Textes neutres (« On peut regarder... ») : le jeu dit « vous », les planches « tu ».
*En attendant la suite :* « Lentilles » ouvre l'ancien panneau (étape 7), l'étiquette de suivi reste (étape 6). Les messages du directeur et les nouvelles
ordinaires ne s'affichent plus nulle part avant l'étape 7.

### Étape 5 : la barre d'outils et les leviers
- [x] Six familles, un seul plateau de taille fixe au-dessus de la ligne : les outils, puis les réglages de l'outil choisi, à la même place.
- [x] Touches 1 à 6 pour la famille, puis 1 à 0 pour l'outil.
- [x] Un niveau ne propose pas forcément les 44 outils, et la recherche en verrouille : une famille incomplète garde sa place, sans trou ni saut.
- [x] Les conséquences près du curseur, tirées de `FEvoStakes`. La Météorite n'annonce ni cratère ni suite possible :
      `UEvoAction_Impact` n'a pas de `DescribeStakes`, l'écrire.
- [x] La lentille utile s'allume avec l'outil et s'éteint avec lui, sans écraser celle que le joueur avait choisie.
- [x] Ciel, vents, météo, sols, bruit, odeur, chaleur et zone d'essai sur ce même plateau.

| Famille | Outils (`Content/Data/Powers`) |
|---|---|
| Terre | `Power_Water` (Creuser), `Power_Raise`, `Tool_Flatten`, `Tool_Smooth`, `Tool_Ground`, `Tool_Enrich`, `Tool_Deplete`, `Tool_SeaLevel` |
| Climat | `Power_Cool`, `Power_Heat`, `Power_Rain`, `Power_Drought`, `Tool_Climate`, `Tool_Oasis`, `Tool_HotSpring`, `Tool_Wind`, `Tool_Weather`, `Tool_Sky` |
| Plantes | `Power_Seed`, `Power_Forest`, `Tool_Lichen`, `Tool_Mushrooms`, `Tool_Cacti`, `Tool_Thicket`, `Tool_Herbs`, `Tool_Willows`, `Tool_Reef` |
| Animaux | `Power_Life`, `Power_Predators`, `Tool_Manna`, `Power_Sanctuary`, `Power_Bless`, `Power_Mutation`, `Power_Epidemic` |
| Prodiges | `Tool_Plenty`, `Power_Volcano`, `Power_Meteor`, `Power_Dark`, `Power_Ice` |
| Labo | `Power_Lab`, `Power_Pair`, `Tool_Noise`, `Tool_Scent`, `Tool_Heat` |

*Attention :* ne pas ranger les outils en changeant leur `EEvoToolFamily`. `IsEditingTool` en dépend, et c'est lui qui rend un outil gratuit en édition
libre : la Manne ou la Bénédiction deviendraient gratuites. Ajouter une famille d'affichage à part. Les coûts affichés viennent des assets, pas des planches.

*Fait :* un outil dit lui-même sa place (`UEvoPowerDefinition` : `Shelf`, `Order`, `ShortName`, `Lens`) ; un nouvel outil apparaît donc sans code. Le plateau est
`UEvoToolTrayWidget` (`WBP_ToolTray`), une tuile `WBP_ToolTile`, un réglage `WBP_Setting` (curseur, ou tuiles `WBP_Pick`). Un réglage (`FEvoToolSetting`) a un nom,
une valeur en mots, un repère neutre, une échelle de couleurs ; trop nombreux, ils rétrécissent ensemble. Les enjeux (`FEvoStakes`) portent les changements
avant → après, les espèces de la zone et combien d'animaux la valeur visée dépasse (leur propre tolérance, comptée, jamais prédite) : `WBP_StakesCard` les dit. Toutes les
lignes tracées sur le monde passent par un seul widget (`UEvoAimWidget`), placé par `FEvoProjector` : à reprendre pour les repères de l'étape 6.
Contrôles : `-Checks interface_tools`, `-Checks interface_locked` ; coût : `interface_tools_cost.txt`.
*Règles choisies :* un outil qui vise une valeur (climat, vents, météo, sols) n'a que la taille du pinceau, comme sur les planches : sa force et son bord ne
jouent plus en cachette. Poser un outil sur la planète entière oublie ce qu'il préparait. « Garder d'abord ce monde » est une case à cocher, vide à chaque fois, parce qu'elle
remplace le monde gardé avant. Souris sur le plateau, la dernière zone visée reste tracée.
*Écarts avec les planches :* le plateau du ciel garde la taille et la place des autres (exigence du propriétaire), la ligne du bas reste ; « L'année qui vient » montre la pousse de
l'herbe, car les saisons du jeu ne changent pas la température ; l'axe incliné se lit par rapport à une année sans saisons.
*En attendant la suite :* la petite légende de la lentille (planche `Vents`) vient avec l'étape 7.

### Étape 6 : trouver et rencontrer
- [x] Un clic sur un portrait allume l'espèce : un repère par troupeau, une flèche au bord pour l'autre face. Un second clic, ou Tab, mène au suivant.
- [x] Les recherches Affamés, Jeunes, Chasseurs, Au hasard.
- [x] Un clic sur un animal ouvre sa carte, reliée à lui par un fil, avec un anneau à ses pieds. Le double clic pour suivre reste valable.
- [x] La carte suit l'animal, ne le couvre pas, reste dans l'écran, et se ferme proprement s'il meurt ou passe derrière la planète.

Un seul widget dessine tous les repères : pas un widget par animal. Le groupement se calcule à cadence lente.

*Fait :* le plateau qui trouve les animaux (`UEvoFindTrayWidget`, même place et même taille que celui des outils), les repères (`UEvoMarksWidget`, un seul
widget), la carte au bord (`UEvoEdgeCardWidget`) et la carte de l'animal (`UEvoAnimalCardWidget`). Le HUD les place à chaque image (`UpdateAnimal`,
`UpdateMarks`) avec `FEvoProjector` ; les mots viennent d'`EvoTell` (`Who`, `Want`, `Kin`). L'animal choisi est tenu par le contrôleur (`SelectCreature`,
`VisitCreature`) : la caméra ne suit jamais un animal dont la carte est fermée. Contrôles : `-Checks interface_find`, `-Checks interface_animal`
(`evo.Hover animal|ground|mark` pose la souris, `evo.Press LeftMouseButton` clique, `evo.Type Tab` passe par les fenêtres du moteur) ; coût : `interface_find_cost.txt`.
*Règles choisies :* un troupeau, ce sont les animaux à moins de 3 cases et demie d'un même lieu (5 et demie pour une espèce de mille), et son repère reste
parmi eux ; un animal seul n'en est pas un, sauf dans une espèce de 15 au plus. Affamé : moins de 35 % de sa réserve. La carte dit toujours la faim et la peur, puis le
besoin le plus fort des autres. Proches : mère, père, petits, frères et sœurs à moins de trois cases. Un animal qui sort du cadre garde sa carte au
bord 5 secondes. La caméra envoyée vers un animal le vise là où il est, jusqu'à la rencontre ; s'il meurt en chemin, le jeu le dit. Ordre d'Échap : fenêtre, confirmation, zone posée, outil, carte de l'animal, plateau, menu.
*Écarts avec les planches :* « Fiche » a rejoint « Y aller », car la page de l'espèce n'avait plus d'entrée ; les repères s'effacent pendant qu'une carte est ouverte.
La case sous la souris n'est plus peinte quand la main est vide, sauf sous une lentille.

### Étape 7 : lentilles et nouvelles
- [x] Les 37 cartes en quatre familles sur le plateau des outils, avec un vrai dégradé et ses bornes. Une carte presque vide garde le relief lisible.
- [x] La lecture du lieu près du curseur : une phrase, trois jauges, les aliments, qui pourrait y vivre.
- [x] Trois tailles d'annonce selon l'importance, dans un couloir réservé en haut, devant toute fenêtre. Un clic mène au lieu.

*Fait (lentilles) :* l'asset `DA_Lenses` (`UEvoLensSet`) range les cartes : famille, mot, phrase, bornes en mots, couleurs, pictogramme. Une nouvelle carte de la simulation
apparaît sans code, dans sa famille par défaut. Le plateau est `UEvoLensTrayWidget` (`WBP_LensTray`, tuile `WBP_LensTile`) ; la légende `UEvoLensLegendWidget` existe en grand
(`WBP_LensLegend`, plateau ouvert) et en petit (`WBP_LensKey`, au-dessus de la petite planète) ; la carte du lieu est `UEvoPlaceCardWidget` (`WBP_PlaceCard`), ses mots viennent
d'`EvoPlace::Read`. Toutes les cartes qui se posent près d'un lieu cherchent la hauteur libre la plus proche (`PlaceBeside`). Contrôles : `-Checks interface_lenses` (`evo.Lens <Id>` montre
une carte ; `evo.CheckUI places` lit toute la planète et compare avec les animaux qui y vivent).
*Règles choisies :* les couleurs d'une carte se posent sur un relief gris clair ; « Qui supporte quoi » place les cinq premières espèces sur l'échelle, avec la tolérance de leurs adultes ;
« Y vivrait » compte ce qu'un adulte typique de l'espèce encaisse et digère dans ce lieu, tel qu'il est, sans rien prédire ; le premier clic sur une carte l'allume, le second rend la planète.
*Écarts avec les planches :* les flèches changent de famille des deux côtés du nom ; « Forêts » a rejoint le terrain ; une ligne en glacier dit la carte allumée quand les jauges ne la disent pas.

*Fait (nouvelles) :* `UEvoNewsSubsystem` écoute le journal et donne à chaque événement un titre, une ligne et une taille (`Write`) ; il tient ce qui est à l'écran : une grande annonce à
la fois (`UEvoBannerWidget`, avec l'animal entier en 3D), un fil de trois vignettes à droite (`UEvoNewsThreadWidget`, `WBP_NewsCard`), une ligne. Les mêmes sont plantées dans le monde (second
`UEvoMarksWidget`, nommé `Signs`), une migration avec sa flèche. Durées et nombres : `DA_UIStyle > News`. Le journal garde les phrases entières pour la chronique, sans numéro de case. Contrôles :
`-Checks interface_news` (`evo.News <type> [major]` raconte un événement inventé, `evo.CheckUI words` relit tous les types et tout l'historique) ; coût des cartes et des nouvelles : `interface_news_cost.txt`.
*Règles choisies :* majeur = grande annonce, notable = vignette, mineur = ligne ; une première et une ère sont toujours grandes, une migration a toujours sa vignette ; une naissance d'espèce ouvre
son arbre, donc seulement une vignette ici. Une grande annonce reste 10 s (20 s si le temps est arrêté), rien ne part ni n'arrive sous la souris, puis elle rejoint le fil ; une vignette y reste 90 s. Quand le
joueur est occupé (fenêtre, outil, animal, carte du monde), l'annonce est un bandeau qui laisse passer la souris, et avec un outil ou un animal le fil se replie en « 3 nouvelles ». Une nouvelle
sur la forme d'un corps montre l'animal dont elle parle, et « Aller voir » mène à lui. Deux nouvelles de même sujet se remplacent.
*Écarts avec les planches :* le repère d'une migration est à l'arrivée, là où sont les animaux ; pas d'incendie parmi les nouvelles, car le jeu n'en fait pas un événement ; « 12 naissances » compte la dernière minute de la planète.

### Étape 8 : la pause en Verre
- [x] `Pause` : colonne à gauche, monde gris et flou. `Confirmer` : avant de recommencer. `TempsArrete` : HUD entier et liseré glacier.
- [x] La confirmation ne promet que ce qui est vrai : l'ancien monde se retrouve par « Avant la transformation », pas dans « Mes planètes ».

*Fait :* `UEvoPauseMenuWidget` a son propre fichier et son arbre en Verre ; ouvert, il cache le HUD, ôte ses couleurs au monde (`AEvoOrbitCameraPawn::SetFrozenLook`) et le floute. Les questions
(`EEvoPauseQuestion`) sont posées avant de recommencer, de reprendre la dernière sauvegarde et de retrouver le monde d'avant ; le livre pose la même. Taille du texte et arrêt aux grands
événements sont des lignes du menu, « Garder comme modèle » n'est plus que dans le livre. Temps arrêté (Espace) : dit à la place de la saison (elle passe dans l'explication au survol) et
par un liseré autour de l'écran. Contrôles : `-Checks interface_leave` (`evo.CheckUI menu|question <nom>`) et `-Checks interface_hud` (`stopped`).
*Règles choisies :* « Avant la transformation » est maintenant un échange : le monde quitté prend la place de celui qu'on retrouve, et on peut y revenir. Avant, la sauvegarde automatique
l'effaçait au bout de deux minutes. Un monde gardé dans un défi ne mène pas au bac à sable, et l'inverse. « Menu principal » ne demande rien : il garde la partie d'abord.

### Étape 9 : clore
- [x] Supprimer les widgets, classes et textes qui ne servent plus.
- [x] Mettre à jour [Docs/UI/Inventaire.md](UI/Inventaire.md), le `README.md` (commandes du joueur), la roadmap, le journal et `CLAUDE.md`.
- [x] Donner au propriétaire une capture par planche du lot, à côté de la planche.

*Fait :* le journal permanent et sa ligne ont rejoint les widgets retirés aux étapes 4 à 7 (inspecteur, barre d'outils, curseur, panneau des cartes) ; 12 phrases françaises sans usage sont
sorties du dictionnaire. Les 14 captures du lot sont dans [Docs/UI/Lot1](UI/Lot1), refaites d'un coup par `-Checks interface_boards` ; les paires planche et jeu sont dans `Saved/UI/lot-1`.
Français et anglais, 720, 1080 et 1440, texte normal et grand : `ui.txt` passe partout (12 passages de 21 contrôles), avec `-Book`, `-Menu` et `-Laboratory`. Le 1440 et l'anglais en 720 grand texte ont
montré deux débords d'un pixel que les autres formats cachaient.
Coût, seul sur la machine : `frames_ui.txt` 3,73 à 3,85 ms par image contre 3,95 à 4,05 avant le lot ; `frames_quick.txt` 4,28 / 3,95 / 3,64 ms en orbite, à mi-hauteur et au sol contre 4,06 / 4,09 / 3,83, et
6,4 à 6,6 ms à ×100 contre 6,3 à 6,4. `camera_check.txt` : le dessin ne change pas la simulation. Banc identique à `7E2` sur 30 graines.
*Reste au propriétaire :* jouer dix minutes à la main (section 10), et confirmer les choix de la section 11.

## 8. Repères de style

Valeurs des planches, en 1920 × 1080.

| Rôle | Valeur |
|---|---|
| Nuit (vitre) | `#0C181C` à 80 %, 90 % sous un texte long |
| Ivoire (texte, choix, bouton plein) | `#EEF3F2`, texte `#0C181C` par-dessus |
| Texte secondaire | `#B9C8C8` |
| Glacier (ce qui progresse, prix, onglet actif) | `#A9D6DF` |
| Braise (danger seulement) | `#F59A84` |
| Traits et survol | 1 px, `#E2F0F0` à 20 % ; `#EEF3F2` à 12 % |
| Rayons | 4 px pour un bouton, 6 px pour une vitre |
| Texte | Jost, jamais sous 16 px ; contraste d'au moins 4,5 pour 1 |
| Ligne du bas, plateau | 124 px de haut ; 1120 × 114 px, centré, posé dessus |
| Mouvement | Fondu de 180 ms, sans rebond |

Un seul bouton plein par écran. Un pictogramme accompagne toujours un mot. La phrase d'abord, le chiffre ensuite.

## 9. Règles techniques propres à ce chantier

Celles de `CLAUDE.md` s'appliquent. En particulier :

- La logique est en C++, la mise en page dans les `WBP_*`, reliés par les noms `BindWidget`. Les deux changent ensemble.
- `.\Tools\BuildContent.ps1 "-Force -Only=Widgets"` recrée **tout** le dossier des widgets. Demander avant s'il contient des retouches faites à la main.
- L'interface lit la simulation et n'y écrit que par ses commandes. Toute nouvelle requête est une observation : ni tirage aléatoire, ni changement de
  comportement. Si un fichier de `Simulation/` change, le banc doit rester identique à `Tools/Fixtures/Witness/I34` (`7E2` jusqu'à l'étape 3.3).
- Aucun texte en dur : `LOCTEXT` en anglais, français dans un nouveau `Tools/Localization/translations_fr_interface.json`, puis `.\Tools\LocalizeAll.ps1`.
- L'interface est redessinée à chaque image et coûte environ 1,3 ms ([PERFORMANCES.md](PERFORMANCES.md)). L'objectif est de 144 images par seconde, soit
  6,9 ms en tout : le nouveau HUD ne doit pas coûter plus que l'ancien.

## 10. Vérifier

À chaque étape :

```powershell
.\Tools\Build.ps1
```
```powershell
.\Tools\CaptureUI.ps1 -Height 1080 -Culture fr -Large
```

- `evo.CheckUI` (`geometry`, `observe`, `genes`, `census`, `maps`, `layout`, `tools`) et `ui.txt` contrôlent les **anciens** panneaux. Les adapter dans le même
  commit que l'écran remplacé, sans supprimer un contrôle qui garde un sens. Ajouter : la barre garde sa taille quel que soit l'outil, le centre de
  l'écran reste cliquable, le menu de pause bloque tout.
- En fin de lot : captures en français et en anglais, à 720, 1080 et 1440, avec et sans `-Large`, puis `-Book`, `-Menu` et `-Laboratory`.
- Coût : `frames_ui.txt` puis `frames_quick.txt`, seuls sur la machine, comparés aux chiffres de l'étape 0.
- L'affichage ne change pas la simulation : `camera_check.txt`.
- Jouer dix minutes à la main. Un HUD juste sur les captures peut rester pénible à la souris.

## 11. Choix faits par défaut, à confirmer par le propriétaire

Ne pas s'arrêter pour les attendre : appliquer le choix par défaut et le signaler dans le compte rendu. Fin du premier lot (22/12/2026) : présentés au
propriétaire, sans remarque de sa part. Ils sont gardés ; ceux des lots suivants sont à la section 12.

| Question | Par défaut |
|---|---|
| Donner un nom à chaque animal dès ce lot ? | Non : espèce et âge de la vie |
| Retirer la page Favoris ? | Oui |
| Où ouvrir le mode Observer ? | Touche P et menu de pause |
| Que devient la partie quand on recommence ? | Gardée dans « Avant la transformation », qui remplace la précédente |

## 12. Lots suivants

Écrit le 22/12/2026, à la fin du premier lot, après lecture des planches et du code. **Un lot = une branche partie de `main`** (`interface/lot-2`, `interface/lot-3`...),
une étape = un commit qui compile, se joue et passe ses contrôles. L'ordre compte : le livre reprend la frise des fiches, les grands moments ont besoin des moments gardés.

**Consigne du propriétaire (22/12/2026), qui remplace trois règles ci-dessous :** les lots 2 à 6 se font d'une traite, dans l'ordre, sur une seule branche `interface/suite` partie de `main` ; pas d'arrêt à la
fin d'un lot ; aux étapes « à montrer », envoyer les captures et continuer. Seule exception : l'étape 2.1 attend son accord. Rien n'est fusionné avant qu'il ait joué. Il confirme les décisions du
tableau « Décisions pour ces lots ». Copie et empreintes de ses sauvegardes, prises avant le premier essai : `Saved/SaveBackup/interface-suite`.

### Règles communes

- Les sections 2, 8, 9 et 10 valent pour tous les lots. Les tableaux ci-dessous l'emportent sur les planches.
- Avant de commencer un lot : lire ses planches et ses fiches de besoin, prendre les captures et les coûts « avant ». Une planche se voit en image en ôtant ses scripts et en l'ouvrant dans
  Chrome sans fenêtre, en 1920 × 1080 ; ses images (`/_blob/<id>`) sont dans les fichiers de l'artefact.
- Une étape marquée **à montrer** s'arrête là : captures au propriétaire, et on attend son accord avant de construire dessus.
- Écrans pleins : tout dans `EvoGlassBuilder.cpp` et `DA_UIStyle`, plus rien dans `EvoWidgetBuilder.cpp`. Une suite `interface_<écran>.txt` par écran. Les anciennes suites passent toujours, sinon elles
  changent dans le même commit que l'écran.
- Fin de lot : clore comme à l'étape 9 (retirer, documenter, une capture par planche à côté de la planche), puis s'arrêter. Le propriétaire joue, et on fusionne avant le lot suivant.

### Décisions pour ces lots

| Question | Choix par défaut |
|---|---|
| Un nom pour chaque animal ? | Oui, dès le lot 2. Il se calcule à partir du numéro de l'animal, à l'affichage : rien dans la sauvegarde, rien dans la simulation. Le même nom partout (carte, nouvelles, fiches). Le joueur ne le change pas ; il renomme les espèces, comme aujourd'hui |
| Un nom pour chaque planète ? | Oui, tiré de la graine, dès le lot 3. Le changer demande un champ de sauvegarde : au lot 4 |
| Plusieurs planètes gardées ? | Oui, au lot 4 : chaque planète a ses emplacements et quelques moments. La partie actuelle devient la première, sans rien effacer |
| Onglet Son des options | Absent tant que le jeu n'a aucun son |
| « Couleurs du monde » des options | Absent : le rendu du monde est un autre sujet |
| « Voir comme lui » | Absent : rien ne le permet dans le jeu |

### Lot 2 : les fiches

Planches de la page « 2. Fiches », avec `BesoinAnimal`, `BesoinEspece`, `BesoinComparer`.

| Planches | Remplace | Données : déjà là ou à créer |
|---|---|---|
| `FicheAnimal`, `FicheAnimalCorps`, `FicheAnimalFamille`, `FicheAnimalMilieu` (un écran, quatre onglets) | Fiche de vie du livre (`EvoBookLife.cpp`) et ses trois niveaux de lecture | Là : `GetNeeds`, `EvoTell`, `GetFamily`, `FEvoGeneOrigins`, `GetFactorFit`, `EvaluatePerformance`. À créer : l'animal en grand, l'écart à la moyenne de son espèce, le prix de chaque atout, son nom |
| `FicheEspece` | Page d'une espèce du codex (`EvoBookSpecies.cpp`) | Là : `SelectionReport`, part des aliments, `PopulationHistory`, `GetSpeciesEvents`, `RenameSpecies`. À créer : les phrases, les événements plantés sur la courbe |
| `FicheLignee` | `WBP_Lineage` | Là : `GetSpeciesAncestry`, `DescribeSplit`, `AncestorForms`, dates de naissance et de fin. À créer : l'arbre couché dans le temps, trois corps en 3D à la même échelle |
| `Comparer` | `ComparisonPanel` du HUD | Là : `ComparePopulations`. À créer : la phrase du résultat, les barres triées par écart |

Pièges :
- `UEvoPortraitSubsystem` ne photographie que des vivants, en 700 × 420. Il faut aussi photographier un **génome gardé** (ancêtres, animaux remarquables), plus grand, et à une échelle commune.
- Un parent mort n'a plus de génome : le registre garde ses parents, ses dates et la cause. Montrer le portrait gris de son espèce, jamais un corps inventé.
- « Échappé belle », « Sa première nuit » et les trois photos de la planche ne sont enregistrés nulle part. La frise de vie montre ce qui est su : naissance, âge adulte, petits, aujourd'hui, fin probable.
- Au niveau Détail, la fiche de vie actuelle relit un tiers des cases de la planète cinq fois par seconde. Compter une fois à l'ouverture, puis étaler.
- « Les chiffres » garde **toutes** les données de l'ancienne page de l'espèce : confort, dons, planage, parasites, routes, gènes, courbes. Faire la liste avant de la retirer.
- La même frise du temps sert à l'espèce, à la lignée, à la chronique et au bilan : un seul widget, écrit ici.

- [x] **2.1, à montrer.** L'animal en grand : anneaux du cou et facettes de l'œil corrigés, génome gardé photographié, trois formes à la même échelle, coût mesuré. *(captures envoyées et accord du
      propriétaire donné le 22/12/2026)*
- [x] 2.2 Les noms, puis la fiche de l'animal et ses quatre onglets.
- [x] 2.3 La frise du temps et la fiche de l'espèce.
- [x] 2.4 L'arbre de la vie.
- [x] 2.5 La comparaison ; vide, elle propose de poser les colonies jumelles.
- [x] 2.6 Clore.

*Fait (2.1) :* dans le monde, un corps est un collier de perles, de hanches et d'os emboîtés ; en grand, cela se voyait. Pour une photo, `EvoStillBody` fond les mêmes volumes en une seule peau (le monde ne
change pas) : la colonne est une somme lisse de ses sections, les membres ne se fondent que là où ils font un creux, l'ombre des creux est calculée au passage. La peau se fait sur les autres fils, trois photos
en préparation au plus, une prise par image. `UEvoPortraitSubsystem` connaît quatre cadrages (`EEvoPicture` : tête, annonce, grand, forme) et trois sujets : une espèce, un animal, ou un corps gardé par les
registres (`FEvoForm` : premier de l'espèce, forme ancestrale, animal remarquable). Les grands se tiennent sur un sol à hauteur fixe ; `MeasureForm` donne l'échelle commune à plusieurs formes. `UEvoFigure` est
le widget d'un animal entier, avec son ombre. Yeux, lèvres et becs : table `DA_UIStyle > Portraits > FineMeshes`. Contrôles : `-Checks interface_large` (`evo.Components animal|bodies|forms`) ; coût :
`interface_large_cost.txt`, avec 2 000 animaux : 3,34 ms par image avec ou sans la grande photo, 5,8 ms au plus quand tout est repris d'un coup ; 2 ms du fil du jeu par grande photo, peau en 0,05 s ailleurs.
*Règles choisies :* pas de corps moyen inventé pour une espèce, toujours un vrai animal ; une photo en grand rend sa mémoire (25 Mo) 20 s après la fermeture de la page.
*À savoir :* les membranes de planage restent des plaques à facettes, comme dans le monde.

*Fait (2.2) :* une page prend tout l'écran (`UEvoPageWidget`, arbres dans `EvoPagesBuilder.cpp`) : les deux bords du HUD s'effacent, le monde reste flou derrière et le temps continue. La fiche (`WBP_AnimalPage`)
s'ouvre par « En savoir plus », par un proche, ou depuis la page de l'espèce ; Échap rend le monde. *Sa vie* : ce qu'il fait en une phrase, trois besoins, les proches à portée, sa vie sur la frise du temps
(`UEvoTimeline`, qui servira aussi à l'espèce, à la lignée et à la chronique). *Son corps* : cinq aptitudes face à la moyenne de son espèce, sur l'échelle de la planète ; ce qu'il a de plus que le premier
de sa lignée et ce que cela lui coûte (`EvoTraitWords`, un gain et un prix pour chacun des 38 gènes et structures) ; de quel parent viennent ses gènes. *Sa famille* : trois générations, un clic passe d'une
fiche à l'autre, et ceux qui n'ont pas de place dans l'arbre viennent à tour de rôle. *Son milieu* : ce qu'il supporte et où il est, les terres où brouter le ferait vivre (comptées une fois, étalées sur les
images), ce qui le nourrit. « Montrer les chiffres » garde tout ce que disait la fiche du livre au niveau Expert : numéro, énergie, âge, masse, tous les gènes et leur copie cachée, coûts et parts.
Le nom (`EvoNames`) se calcule à partir du numéro : le même sur la carte, au survol, dans les nouvelles et les fiches. La fiche de vie quitte le livre avec ses trois niveaux. Contrôles : `-Checks interface_sheet`,
`evo.Sheet young|founder|gone|kept|<id>|same [life|body|family|place] [numbers|words]` ; `evo.CheckUI geometry` lit maintenant une page mot à mot (rien de coupé, rien de superposé). Coût :
`interface_pages_cost.txt`, 3,52 à 3,62 ms par image avec 2 000 animaux, page ouverte ou non.
*Règles choisies :* ni crayon (le joueur renomme les espèces, pas les animaux), ni « Voir comme lui », ni photos (elles viendront de l'album, au lot 6) : leur place revient aux proches qui l'entourent. Une vie dure
moins qu'une saison : la frise compte en parts de vie, jamais en saisons. La simulation n'a pas de sexe : « frère ou sœur », « son petit ». Un mort est gris ; son corps n'est montré que si les registres l'ont
gardé, sinon c'est celui de son espèce, et la fiche le dit.

*Fait (2.3) :* la page de l'espèce (`WBP_SpeciesPage`, `UEvoHUDWidget::ShowSpecies`) remplace celle du codex, qui n'est plus qu'une liste en attendant le lot 3. À gauche : le chemin du retour, le nom (le crayon le change, Échap rend l'ancien),
d'où elle vient, ses titres, un vrai animal en grand ; « Les trouver » allume l'espèce et mène à son plus grand troupeau. À droite : combien ils sont et combien de plus qu'il y a un an, la courbe avec ses grands moments plantés dessus (un
clic ouvre la chronique), ce qui pèse sur eux en trois degrés, ce qu'ils mangent, ce qui a changé depuis le premier jour de leur lignée. « Montrer les chiffres » donne, dans la même vitre, **tout** ce que l'ancienne page mesurait : poids de chaque
pression, morts par cause, confort, santé et parasites, terres et couches, traversées et routes, dons et planage avec ses conditions, histoire, animaux remarquables (un clic ouvre leur fiche), tous les gènes au début et maintenant avec leur
écart et l'animal suivi, et la courbe d'un gène au choix. Les mots d'une espèce sont dans `EvoSpeciesTell` (l'arbre, la planète morte et le bilan de défi s'en serviront). Les pages s'enchaînent : Échap ou la flèche reviennent d'un pas
(`OpenPage`, `GetBackName`), la croix rend le monde. Contrôles : `-Checks interface_kind`, `evo.Kind most|root|daughter|parent|extinct|hunter|<id>|same [numbers|words] [middle|end]`.
*Règles choisies :* une phrase dit ce qui est mesuré (« Herbe : il en reste peu », « 9 Rakoumi rôdent autour d'eux »), jamais une cause supposée. Neuf moments au plus sur une courbe, les plus forts, un seul de chaque sorte par période. Le mot à côté
d'un trait dit le chemin parcouru (« un peu », « nettement », « beaucoup »), car son nom dit déjà l'état d'aujourd'hui. Une espèce disparue est grise, avec le corps du dernier que les registres ont gardé.

*Fait (2.4) :* l'arbre d'une lignée, couché dans le temps (`UEvoTreeOfLife`, page `WBP_LineagePage`) : une branche par espèce, épaisse selon leur nombre, coupée par une croix là où le dernier est mort, avec les années (et les saisons
quand il y a peu d'années), ce qui a séparé une fille de sa mère, et le nom des vivantes au bout. À chaque instant les vivantes se partagent la hauteur à parts égales, dans un ordre fixé pour toujours : aucune branche n'en croise une autre
(200 arbres au hasard, 4 231 espèces, 0 croisement ; 0,06 ms), donc ni défilement ni regroupement. Un clic éclaire le chemin d'une espèce, un second ouvre sa fiche ; un portrait par lignée en haut, trois filtres à droite. En dessous, trois formes
photographiées à la même échelle : la première de la lignée, celle qui en dit le plus entre les deux (‹ › parcourent toutes celles que les registres ont gardées), aujourd'hui ; entre elles, ce qui a changé. « Comparer à une autre espèce » en met une
autre à gauche. « Montrer les chiffres » : générations, distances et tous les gènes des trois formes. Une naissance d'espèce ouvre cette page, avec la mère à gauche, en attendant la scène du lot 5. L'ancienne galerie et ses profils en 2D n'existent plus.
Contrôles : `-Checks interface_tree` (`evo.CheckUI treelayout|lifetree|reference`), `evo.Tree most|daughter|extinct|<id>|same [all|living|gone] [numbers|words]`.
*Règles choisies :* « Une montagne a coupé le troupeau » devient « Une barrière », car le jeu ne sait pas si c'est un relief ou la mer. Le gène qui diffère le plus entre deux espèces est dit comme un fait (« grandes oreilles d'un côté »), jamais comme
la cause. Le journal disait « un groupe vit dans les arbres, l'autre au sol » pour toute séparation écologique : corrigé.

*Fait (2.5) :* la comparaison (`WBP_ComparisonPage`, `UEvoHUDWidget::ShowComparison`) remplace le dernier panneau de l'ancien style. Les deux lieux se font face, photographiés pour de vrai ; en haut, qui gagne et deux faits ; en bas, une seule
colonne de lignes, du plus grand écart au plus petit, chaque barre du côté qu'elle favorise. Six lignes au plus, les autres se déplient : les treize de l'ancien panneau y sont toutes. « Voir A » et « Voir B » mènent à ceux qui y vivent ; « Garder ce
résultat » l'écrit dans la chronique. Sans deuxième population, la page explique les colonies jumelles et met l'outil en main. Les mots sont dans `EvoCompareTell`.
Les photos viennent d'un nouveau service, `UEvoPhotoSubsystem` : la caméra du joueur part derrière la page, attend que l'herbe pousse, cadre l'animal et revient exactement où elle était (1,2 s pour deux photos ; il servira au mode photo du lot 6).
Contrôles : `-Checks interface_compare`, `evo.Twins <minutes> [lieu A] [lieu B] [second]`, `evo.Compare most|lands|<id>|same [fold|unfold]`, `evo.CheckUI judge|compare|spot|result|twins`.
*Règles choisies :* seules des colonies posées ensemble ont un gagnant ; deux terres disent seulement à quel point leurs gènes s'écartent. Avant 40 s, ou avec moins de six naissances et morts, il est « trop tôt pour les départager ». Les morts se comptent
sur tous ceux qui ont vécu là (« 16 sur 21 ») : en brut, la colonie qui réussit en a souvent davantage. Deux faits côte à côte, jamais « parce que ». Le soleil des photos vient d'en haut à gauche, quelle que soit l'heure ; le reste du monde est tel quel.

*Fait (2.6) :* plus rien de l'ancien style hors du livre et des menus. Les sept planches du lot se refont d'un coup, dans le même monde, par `-Checks interface_boards2` ; elles sont dans [Docs/UI/Lot2](UI/Lot2), et les paires planche et jeu
dans `Saved/UI/lot-2`. Français et anglais, 720, 1080, 1440 et 4:3, texte normal et grand : 11 passages de 12 contrôles sans échec, puis toutes les suites `interface_*`, le livre, le menu et le labo. `TestSaves.ps1` relit les sauvegardes des
versions 2 à 17, `camera_check.txt` confirme que le dessin ne change pas la simulation, le banc est identique à `7E2` sur 30 graines. Coût, seul sur la machine, avec 2 000 animaux : de 3,71 à 3,84 ms par image, page ouverte ou non.
*Reste au propriétaire :* jouer avec les fiches (un animal, son espèce, sa lignée, une comparaison), et dire si le nom d'un animal, qu'on ne peut pas changer, lui va.

### Lot 3 : le livre

Planches de la page « 3. Livre », avec `BesoinRecherche`, `BesoinChronique`, `BesoinCollection`, `BesoinPartie`.

| Planches | Remplace | Données : déjà là ou à créer |
|---|---|---|
| `Recherche`, `ChoixPiste`, `PisteOuverte` | `EvoBookResearch.cpp` | Là : `DA_ResearchTree`, `CanChooseNode`, paliers, découvertes. À créer : la place de chaque piste dans l'arbre, sa raison « utile chez toi », trois propositions à chaque palier |
| `Chronique` | `EvoBookChronicle.cpp` | Là : gestes et suites (`FEvoFollowUp`), certitude (`EEvoLinkCertainty` : trois niveaux, trois traits), ères, premières fois, causes. À créer : les collines des populations |
| `Collection` | `EvoBookCodex.cpp` | Là : espèces connues et disparues, `FEvoSpecimenRecord`, premières fois de `DA_Chronicle` |
| `Partie` | `EvoBookGame.cpp` | Là : objectifs, `GetRecords`, choix de la partie |

Pièges :
- La planche `Collection` dessine les places vides en silhouettes : **refusé** (section 2). Une place vide porte un pictogramme et un indice, tirés des premières fois qui manquent encore.
- « 7 espèces sur 24 » n'existe pas : les espèces naissent en jouant. Compter les premières fois.
- Le registre ne connaît que six sortes de héros : premier, dernier, plus longue vie, plus grand, plus rapide, plus de petits. Ni captures, ni vallées survolées.
- Une raison « utile chez toi » compte ce qui est là, sans rien prédire. `FEvoWorldRule` mesure déjà la planète pour les ères : s'en inspirer, et ranger la raison dans l'asset avec la piste.
- La piste dit elle-même sa place (champs d'affichage, comme `Shelf` et `Order` des outils), et une nouvelle piste apparaît sans code. L'asset existant se complète par `UEvoResearchTree::Upgrade`.
- La planète au centre de `Partie` est le vrai monde vu de loin, derrière la page : pas de seconde vue.
- `FEvoGameRecord` ne garde que des résultats : des barres, pas des courbes. L'historique des événements est borné : un geste ancien peut mener à un événement oublié.
- « Toutes mes planètes » arrive avec le lot 4 et « Mes photos » avec le lot 6. Avant, ne pas montrer ces onglets.
- Reste du premier lot (section 6) : le bilan d'un défi affiche 40 et 39 animaux. Le nombre juste est celui de la fin.

- [x] **3.1, à montrer.** Le cadre du livre (quatre onglets) et l'arbre de recherche : toutes les pistes sur un écran, en 720 grand texte aussi. *(captures envoyées le 23/12/2026)*
- [x] 3.2 Un palier atteint : trois idées, puis la branche qui pousse. Un choix se reporte, l'arbre entier reste à un clic.
- [x] 3.3 La chronique : l'histoire en collines, et ce qui a suivi un geste.
- [x] 3.4 La collection : une case par espèce, les héros de la planète, les premières fois.
- [x] 3.5 Ta planète, avec son nom : le vrai monde vu de loin, les buts, les parties jouées ici.
- [x] 3.6 Clore.

*Fait (3.1) :* le livre est une page comme les autres (`UEvoBookWidget`, arbres dans `EvoBookBuilder.cpp`) : une barre, quatre onglets, une vue par onglet (`UEvoBookViewWidget`) qui garde ce qu'elle regardait. La recherche (`UEvoResearchViewWidget`)
montre les 22 pistes d'un seul coup, sur quatre branches autour d'un tronc, et les 11 découvertes sur l'horizon : une fibre par piste monte du sol, aucune n'en croise une autre, celle qu'on regarde est éclairée. Un disque plein est ouvert, un bord
pointillé peut se choisir, un bord fin attend quelque chose ; dès qu'un animal vivant porte ce que la piste a rendu possible, son vrai portrait prend la place du signe. À droite, la carte : ce que la piste apporte, pourquoi elle servirait ici,
aujourd'hui (« 25 hauts-fonds pleins de varech »), ce qu'elle coûte, et le bouton ; en dessous, les deux paliers les plus proches. Sur un écran étroit, la carte ne s'ouvre qu'au clic, du côté opposé.
Tout vient de l'asset : `FEvoResearchNode > Display` porte la branche, la place, le signe, le nom court, le prix et les raisons ; une piste ajoutée prend la première place libre, sans code. L'asset existant se complète au chargement
(`UEvoResearchTree::Dress`, version 4). `EvoResearchTell` lit la planète : chaque raison compte ce qui est là, au plus toutes les deux secondes. Douze pictogrammes nouveaux. Contrôles : `-Checks interface_research`, `evo.CheckUI tree [path]`,
`evo.Research <choix> [dépensés]` ; coût `interface_book_cost.txt`, 3,82 ms par image avec 2 000 animaux contre 3,94 sans page.
*Règles choisies :* les carapaces, antennes et mains de la planche montraient des animaux qui n'existent pas encore : un signe les remplace jusqu'à la première naissance. Deux liens de la planche étaient faux : Mains part de Canopée, et Pattes de Corps
longs. La carte dit « Utile face à » quand rien ne le demande aujourd'hui, jamais « inutile ». En évolution libre l'arbre reste, tout ouvert.

*Fait (3.2) :* quand un choix attend, le bouton Recherche ouvre trois idées (`UEvoIdeasPageWidget`) : les pistes qui serviraient le plus ici, maintenant, de branches différentes tant que c'est possible, la plus forte au milieu. Chacune montre un vrai lieu ou un vrai
animal derrière sa raison (« 22 forêts pleines de fruits » : l'une d'elles, photographiée), son prix, et un bouton. « Voir tout l'arbre » y mène et en revient ; « Plus tard » laisse le bouton aller droit à l'arbre jusqu'au palier suivant, le point reste.
Une piste ouverte donne « Une branche a poussé » (`UEvoOpenedPageWidget`) : ce qu'elle rend possible, rien de donné à personne. « Me prévenir à la première naissance » fait de la première naissance porteuse une grande annonce, avec ce nouveau-né ; une piste
qui n'ouvre qu'un outil propose de le prendre. Contrôles : `-Checks interface_ideas` (`evo.CheckUI ideas|opened|asked|book`), `evo.Ideas`.
*Règles choisies :* jamais ouverte toute seule (à ×100 les paliers se suivent). Aucun hasard dans les idées : la même planète donne les mêmes, et elles ne changent pas tant que ce palier attend. La vignette d'un premier porteur montrait l'adulte habituel de
l'espèce, qui n'a pas le trait : elle montre maintenant le nouveau-né lui-même.

*Fait (3.3) :* la chronique (`UEvoChronicleViewWidget`) montre toute l'histoire d'un regard : une colline par espèce, empilées, dont la hauteur est la population ; les ères au-dessus ; et, plantés dans la pente, les moments qui comptent (gestes, premières fois,
naissances et disparitions d'espèces, dangers), avec un portrait quand il y a un animal. Quand deux moments se gênent, le moins important reste un point sur la pente. Un clic sur une ère l'agrandit, un autre revient. Sous les collines, le moment choisi : un geste montre ce
qu'il a fait aussitôt, ce qui est venu après, puis ce qui en est sorti, relié par un trait plein (sûr), des tirets (probable) ou des points (un hasard ?) : les trois certitudes de la simulation, telles quelles. Un clic sur une carte continue l'histoire de là.
Les mots et les liens sont dans `EvoChronicleTell` ; la frise du temps (`UEvoTimeline`) a gagné les disques et les ères. Une naissance ou une disparition se lit dans le registre des espèces : elle reste même quand son événement est sorti de l'historique, et un geste
ancien garde ses suites mesurées. Contrôles : `-Checks interface_chronicle` (`evo.CheckUI history`), `evo.Chronicle gesture|first|birth|end|life|<événement> [filtre]`.
*Règles choisies :* une sécheresse disait seulement « L'air est plus humide » : la simulation compare au lendemain du geste, et l'air s'était remis. La page dit maintenant les deux temps, « L'air est plus sec, aussitôt » puis « L'humidité est revenue ». Un moment sans suite
montre l'animal dont il parle. Une ère trop étroite pour son titre le donne au survol. Une seule lignée a une seule couleur : les couches voisines se distinguent par leur clarté.

*Fait (3.4) :* la collection (`UEvoCollectionViewWidget`, mots dans `EvoCollectionTell`) donne une case à chaque espèce, vivante ou disparue, photographiée debout sur son sol : les plus nombreuses d'abord, puis les disparues, en gris, avec leurs dates. Une case restée vide
porte le signe et l'indice d'une première fois qui manque encore (« Une vie au-dessus du sol »), jamais une silhouette. À droite, les héros : le meilleur de chaque sorte sur toute la planète (plus longue vie, plus de petits, plus grand, plus rapide, tout premier, dernier d'une
espèce éteinte), vivants compris, puis les vingt premières fois, chacune à sa place : un disque plein mène à la chronique, un bord pointillé attend. Au-delà des cases de l'écran (10 en 1920, 6 en 1440), des pages. Le photographe a un cinquième cadrage, `EEvoPicture::Case`
(480 × 352, 16 au plus). Contrôles : `-Checks interface_collection` (`evo.CheckUI collection`, `evo.CheckUI pictures keep|same` : une page au repos ne reprend pas ses photos).
*Règles choisies :* « 9 premières fois sur 20 » au lieu de « 7 espèces sur 24 », qui n'existe pas. Fièvre, disparition et hécatombe n'ont pas d'indice : personne ne les cherche. « Toutes mes planètes » et « Mes photos » viendront avec les lots 4 et 6. Un bug du jeu corrigé en
passant : en évolution libre les espèces vivantes n'étaient jamais recomptées, et la première fois « trois espèces partagent la planète » n'arrivait pas ; d'où une nouvelle référence du banc (`Tools/Fixtures/Witness/I34`), où seule l'empreinte change.

*Fait (3.5) :* « Votre planète » (`UEvoPlanetViewWidget`, mots dans `EvoGameTell`) n'a pas de fond : la caméra recule jusqu'à montrer le monde entier (`SetWholeView`, partagé avec l'outil Ciel), sa face visible au jour, et retourne ensuite d'où elle vient, à l'animal qu'elle suivait. À gauche
les buts (atteints, en cours avec leur jauge, en bonus, à venir) ; à droite les parties jouées sur cette même planète, avec le chemin de recherche et les chiffres de celle qu'on choisit ; en bas le nom de la planète, ses minutes, ses espèces, ses habitants, sa graine, et les boutons
« Garder ce monde comme modèle » et « Recommencer ici ». Un défi dit le temps qui reste, ses règles, puis comment il s'est fini. Le nom se calcule (`EvoNames::OfPlanet` : graine, monde de départ, modèle ; 3 056 noms différents sur 20 000 graines), rien n'est gardé : la graine 64352 est Selthoire
pour tout le monde. Contrôles : `-Checks interface_planet` (`evo.CheckUI planet|planetnames|whole keep|far|back`), `evo.StartGame <graine> [free]`, `evo.KeepGame`.
*Règles choisies :* le bilan de défi à 40 et 39 animaux : le but garde le nombre du jour où le défi s'est décidé (39 sur 40), le bas de la page dit ceux de maintenant. Un défi décidé puis rechargé ne peut plus atteindre son but après coup. Un nom de planète n'est jamais un mot ni un prénom. Les
anciennes pages de texte du livre (`UEvoBookTextWidget`, `WBP_BookText`) sont supprimées. Chaque lancement de script a ses propres emplacements de sauvegarde, effacés à la fin.

*Fait (3.6) :* les six planches du lot se refont d'un coup, dans le même monde, par `-Checks interface_boards3` ; elles sont dans [Docs/UI/Lot3](UI/Lot3), et les paires planche et jeu dans `Saved/UI/lot-3`. Ce monde (graine 2026, douze espèces en 55 minutes) a montré ce que les précédents
cachaient dans la chronique, corrigé ici : des disques vides au-delà de quatorze portraits (48 maintenant) ; une disparition survenue par hasard dans la même seconde qu'un geste, prise pour son effet, et tout le reste accroché à elle (seul ce que le geste a changé lui-même ouvre la chaîne, et
chaque suite part de l'effet qui lui ressemble) ; dix ères à la file, un seul titre lisible (petits titres sur trois rangs). Une même barre de défilement, fine, pour toutes les pages. Contrôles : 27 passages sans échec avant ces corrections, puis de nouveau la chronique, la recherche, les idées et
les planches dans toutes les formes. `TestSaves.ps1` relit les versions 2 à 17, `camera_check.txt` confirme que le dessin ne change pas la simulation, le banc est identique à `I34` sur 30 parties. Coût, seul sur la machine, avec 2 000 animaux : 3,98 ms par image sans page, 4,25 recherche, 3,94 chronique, 3,91 collection, 4,66 votre planète (le monde entier est à l'écran).
*Reste au propriétaire :* jouer avec le livre, et dire si le nom calculé de sa planète lui va avant qu'on puisse le changer (étape 4.2).

### Lot 4 : hors partie

Planches de la page « 4. Hors partie » sauf la pause, avec `BesoinMenu`, `BesoinOptions`, `BesoinNouvelle`, `BesoinSauver`.

| Planches | Remplace | Données : déjà là ou à créer |
|---|---|---|
| `Sauvegardes`, `Chargement` | Rien | Là : un emplacement par type de partie, `EvolutionBefore`, `FEvoSaveSummary`. À créer : plusieurs planètes, leurs moments, l'écran de chargement |
| `MenuPrincipal` | `WBP_MainMenu` | Là : résumé de la dernière partie, planète de fond (`DA_Level_MenuBackground`). À créer : la planète quittée en fond |
| `Options`, `OptionsTouches`, `OptionsJeu`, `OptionsLecture` | Langue du menu, taille du texte et arrêt automatique de la pause | Rien n'existe : ni qualité, ni affichage, ni touches à changer, ni palettes |
| `NouveauMonde`, `Defis` | `WBP_NewGame` | Là : mondes de départ (`UEvoLevelDefinition::Starts`), modèles, records, règles des défis, réglages de `FEvoPlanetGenParams`. À créer : l'aperçu, trois curseurs, d'autres mondes |

Pièges :
- **Les sauvegardes du joueur d'abord.** Travailler sur des copies et des emplacements de test. L'ancien emplacement est copié et relu, jamais effacé. Vérifier leurs empreintes avant et après, et `TestSaves.ps1`.
- Le contenu d'une sauvegarde ne change pas pour ranger plusieurs planètes. Les curseurs d'une nouvelle planète, si : `FEvoGameSetup` ne les garde pas, or recommencer et comparer des records exigent la même planète.
  Champs neufs avec une valeur par défaut qui veut dire « inconnu », version 19, et d'abord un exemplaire de la version 18 dans `Tools/Fixtures/Saves`.
- Une sauvegarde s'écrit d'un coup, sur le fil du jeu, et celle du propriétaire pèse 44,5 Mo (les exemplaires de test : 1 à 11). Mesurer l'à-coup sur une copie de celle-là, chercher ce qui
  pèse, et borner le nombre de moments, avant d'en garder automatiquement.
- Curseurs : eau = `OceanCoverage`, chaleur = `GlobalTemperatureOffset`, relief = `LandHeight` et `RidgeStrength`. Aperçu : la carte peinte de `FEvoGlobePainter`, sur un autre fil. Elle peut aussi servir d'affiche aux défis.
  **Décision du propriétaire, 23/12/2026 :** la vraie planète à la place de la carte, plus détaillée et plus belle, puisque la performance suit. La carte peinte reste pour les vignettes et le chargement.
- La vraie planète quittée derrière le menu : mesurer le temps de chargement et la mémoire. Trop cher : la planète peinte.
- Des textes citent des touches (H, P, F, 1 à 6). Les lire dans les réglages avant de permettre d'en changer.
- La couleur d'une espèce vient de son génome : une palette pour daltoniens change l'affichage, jamais la valeur.
- Supprimer une planète demande confirmation et se défait.

- [x] **4.1, à montrer.** Plusieurs planètes et leurs moments, sans nouvel écran : passage de la partie actuelle, essais de panne (disque plein, arrêt au milieu), à-coup mesuré. En petit aussi, l'autre risque du lot : l'aperçu d'une nouvelle planète qui change avec ses curseurs.
- [x] 4.2 Mes planètes et le chargement.
- [x] 4.3 Le menu principal.
- [x] 4.4 Les options, ouvertes du menu et de la pause ; chaque réglage s'applique aussitôt.
- [x] 4.5 Créer sa planète, et les défis.
- [x] 4.6 Clore.

*Fait (4.1) :* chaque planète a son dossier (`Saved/SaveGames/Planets`) et chaque moment son fichier : écrit à côté, relu, puis renommé. Rien de bon n'est jamais réécrit, et la liste, en deux exemplaires, se refait toute seule si elle manque. Un fichier porte une fiche
(ce qu'une liste affiche sans ouvrir le monde), puis le monde exactement comme avant, compressé : 44,5 Mo deviennent 1,8. Le monde est copié sur le fil du jeu en moins d'une milliseconde, tout le reste part sur un autre : avec la sauvegarde de 44,5 Mo,
la pire image passe de 8,5 à 9,5 ms à ×1 et de 15,5 à 22,4 à ×100, au lieu d'une demi-seconde d'arrêt. Essais de panne (`evo.TestPlanets`) : le jeu coupé à chacune des sept étapes, le disque plein au début, au milieu et à la fin, un fichier abîmé ou tronqué, la liste perdue ;
le dernier bon moment revient toujours, au bit près. Les anciennes parties sont copiées au premier lancement, relues octet par octet, jamais touchées ; vérifié par un vrai lancement dans un dossier à part (`Tools/PlayCopy.ps1`), puis un second qui ne copie rien deux fois.
L'aperçu (`UEvoPlanetPreview`, trois curseurs dans `evo.Components planet`) façonne la planète par une simulation cachée, celle du jeu et aucune autre règle : la carte peinte est identique texel par texel à celle de la vraie planète, 64 fois par seconde pendant qu'un curseur
bouge, 4 ms au plus sur le fil du jeu, et la carte fine 0,17 s après que la main s'arrête.
*Règles choisies :* huit moments au plus par planète, dont trois qui tournent (toutes les deux minutes, au départ ; tant que le temps est arrêté ou que plus rien ne vit, le monde gardé de nouveau remplace le précédent, jamais un jour plus ancien) ; se gardent aussi tout seuls, une fois par minute au plus, une naissance d'espèce, une première, une ère et la veille du grand froid ; les plus légers partent
d'abord, jamais le dernier, ni le dernier monde « d'avant ». Le premier jour n'a pas de fichier : c'est « Recommencer ». Une planète supprimée reste trente jours. Disque plein : les plus anciens moments automatiques laissent leur place, autant qu'il en faut ou aucun ; sinon une carte le dit, une seule fois.
Commencer une partie ne remplace plus jamais l'autre. Un curseur que l'on n'a pas touché ne change rien, au bit près : mêmes records qu'avant. *Version 19 des sauvegardes :* les nombres de la planète aux curseurs, ceux du dernier jour d'un défi, et la capacité et le milieu
de chaque case, sans lesquels un monde remis en place partait un peu autrement (écart ancien, trouvé ici) : il continue maintenant exactement comme si on ne l'avait pas quitté.

*Fait (4.2) :* `UEvoPlanetsPageWidget` s'ouvre de la pause, du menu et de la collection : un globe par planète (peint d'après ce qu'elle était), son nom que l'on peut changer, ses habitants, et la frise de ses moments. Reprendre, copier, supprimer puis remettre. Chaque moment garde aussi l'allure de
son monde (`FEvoPlanetFace`) : globe, cinq animaux, quelques phrases, le point de vue, et, quand il est gardé depuis la pause, l'image du monde tel qu'on le quittait. L'écran de chargement (`UEvoLoadingWidget`) montre cette image et une phrase de l'histoire pendant qu'un autre fil lit le
monde ; on arrive là où l'on regardait. Sans image, le globe et un animal de la planète. « Toutes mes planètes » rejoint la collection : une vitrine par espèce, où qu'elle vive, et les premières fois de toutes les planètes.
*Règles choisies :* aller ailleurs garde toujours d'abord le monde en cours, sans question, puisque rien ne se perd ; « Dernière sauvegarde » et « Avant la transformation » quittent donc la pause. Un défi porte son nom et dit comment il s'est fini. Un moment abîmé dit pourquoi, et rien ne bouge.
Disque qui refuse : on peut partir quand même, une fois prévenu (« Partir sans garder »), ce qui manquait. Supprimer demande, et « Supprimées » garde trente jours. La planète que l'on joue ne peut pas être supprimée. *Écart avec la planche :* les globes sont peints, sans nuages ni arbres en volume ;
une page montre quatre planètes, trois sur un écran étroit. *Contrôles :* `interface_planets` 29, `interface_leave` 22, `interface_collection` 21, dans cinq formes d'écran ; vrai lancement sur des copies depuis le menu. Avec l'allure de la planète, garder le monde de 44,5 Mo prend 0,8 ms sur le fil du jeu (pire image : 9,8 ms, 8,5 sans garde). Balayage : 28 suites sans échec.

*Fait (4.3) :* une vitre à gauche, un seul bouton plein, « Reprendre », qui dit quelle planète l'attend ; à droite, cette planète elle-même, telle qu'elle a été quittée, qui vit et tourne devant une lumière fixe. Un voile de nuit la cache le temps qu'elle s'habille. La première fois, le bouton plein
crée une planète et une jeune planète vit derrière. *Règles choisies :* ce monde n'est qu'une image, rien n'en est gardé ni compté dans les records, quel que soit son niveau (`SetBackdrop`) ; le temps y passe, mais « Reprendre » rend le moment gardé. Une planète que l'on ne peut pas relire ouvre
« Mes planètes » avec la raison. *Mesuré :* avec la sauvegarde de 44,5 Mo (1 328 animaux), la planète apparaît 1,9 s après l'ouverture du menu (1,5 s pour la jeune planète), remise en place en 5 ms, et prend 140 Mo de plus. Langue et taille du texte restent dans le menu jusqu'aux options (4.4). Contrôles : `interface_menu` 8, dans cinq formes d'écran.

*Fait (4.4) :* une fenêtre, la même depuis la pause et le menu, quatre onglets : Image, Touches, Jeu, Lecture. Rien à valider : un choix s'applique et s'enregistre aussitôt, et il se voit. L'aperçu est une photo du vrai monde, refaite après chaque choix (derrière, la pause rend ses couleurs) ; l'exemple de lecture
est un animal de la planète. « Comme au début » ne remet qu'un onglet. `UEvoOptions` garde tout avec les réglages de l'application, jamais dans une partie, et chacun y lit sa valeur au moment de s'en servir. Les touches se lisent à un seul endroit (`EvoKeys`), pour le jeu comme pour les phrases qui les citent :
un clic, la nouvelle touche, et si elle servait déjà, les deux s'échangent et c'est dit. Deux touches de plus : F suit l'animal, L ouvre le livre.
*Règles choisies :* sans rien toucher, tout est comme avant. « Belle » est l'image d'avant ; les deux autres allègent les ombres et les reflets, « Légère » dessine deux fois moins de pixels, et aucune ne change les couleurs (comparées). Moins d'images par seconde laissent plus de temps à la simulation. La mer et
le ciel demandent toujours confirmation. Une planète qui ne se garde plus est toujours annoncée. Les couleurs des espèces changent à l'écran seulement, jamais dans les gènes. Texte normal ou grand, interface à 90 ou 100 % : plus grands, des panneaux déborderaient. Pas d'onglet Son, pas de couleurs du monde.
*Trouvé ici :* le moteur réécrit les réglages de l'image à chaque fermeture, donc une partie de contrôle changeait ceux du joueur ; elle n'écrit plus rien. *Mesuré :* avec 2 000 animaux en 2560 × 1440, la carte graphique passe de 4,1 ms en « Belle » à 3,4 en « Équilibrée » et 2,9 en « Légère ». Contrôles : `interface_options` 46, dans cinq formes d'écran ; deux vrais lancements dans un dossier à part, où tout est retrouvé
(touches, langue et fenêtre comprises) ; banc identique.

*Fait (4.5) :* la planète est le formulaire. La page emprunte celle du menu : la vraie, sur tout l'écran, immobile et vide, se transforme sous les trois curseurs, 25 à 30 fois par seconde, et tourne sous la main. En bas, les mondes de départ et les modèles du joueur, chacun peint tel qu'il commencerait ; passer de l'un
à l'autre ne perd rien de ce que l'on y a changé. À droite, les premiers habitants, ou personne, avec ce qu'ils mangent, ce qu'ils craignent et la part des terres où ils seraient à l'aise, comptée sur cette planète. « Partager ce monde » donne un code court (`Plain-8919-w57r40`) qui rend exactement la même planète. « Donner la vie »
s'ouvre sur l'image même que l'on quitte : même planète, même côté, même hauteur. Les défis ont leur affiche (les images de la planche, `Tools/Art/Posters`), leur phrase, ce qu'ils demandent d'après les nombres de leur fichier, et le record à battre ; « Toutes les règles » prend la place de l'affiche. Un défi en cours se reprend de là. Deux mondes de plus, Archipel et
Calotte. L'ancienne page et son petit bouton ont disparu.
*Règles choisies :* « Au hasard » ne tire qu'une autre graine. Un curseur remis où il était rend au monde ses propres nombres, donc ses records. Un modèle garde son relief : pas de curseurs, mais sa suppression, demandée deux fois. *Réglage :* `bRealPlanet` (`WBP_NewWorld`), éteint, met à sa place la carte
peinte de l'étape 4.1, plus simple, 4 ms par image, pour une machine qui ne suivrait pas. *Écart avec la planche :* la mer intérieure n'y est pas « facile à vivre » mais « des terres sèches » : sans joueur, le troupeau y survit vingt minutes 4 fois sur 10, contre 10 sur 10 dans les
grandes plaines, 9 dans l'archipel et 9 sur la calotte (`evo.BenchWorlds`).
*Mesuré :* en 2560 × 1440, un curseur qui glisse prend 26 à 35 ms par image, 41 au pire, pour une trentaine de planètes par seconde (`newworld_cost.txt`). Changer de planète à l'écran prend 28 ms au lieu de 52 : le sol garde son maillage et partage mieux son travail, au même résultat bit pour bit (7 planètes comparées), ce qui sert aussi quand on sculpte. Au repos, rien de plus que le menu. Contrôles : `interface_newworld` 29 et `interface_challenges` 18, dans cinq formes d'écran ; `setup.txt`, `start.txt` ; banc identique.

*Fait (4.6) :* les neuf planches du lot se refont d'un coup par `-Checks interface_boards4` ; elles sont dans [Docs/UI/Lot4](UI/Lot4), et les paires planche et jeu dans `Saved/UI/lot-4`. *Corrigé ici, par un vrai lancement :* une planète neuve quittée en moins d'une minute réelle n'était pas gardée, même après une heure
vécue en ×100 ; il suffit maintenant qu'elle, ou le joueur, ait passé une minute. Contrôles : 34 suites sans échec, dont les planches du lot dans cinq formes d'écran ; anciennes sauvegardes relues ; pannes de disque et repères (`planets.txt`, `landmarks.txt`) ; un vrai joueur dans un dossier à part, qui crée une planète, quitte, et la
retrouve derrière le menu ; banc identique à `I34`. *Mesuré :* 3,4 à 3,6 ms par image avec le livre ouvert, comme au lot 3.
*Reste au propriétaire :* lancer le jeu lui-même une première fois, qui copie ses anciennes parties comme planètes sans y toucher ; essayer le plein écran et les images par seconde sur son écran, que je n'ai vérifiés que par les réglages du moteur.

### Lot 5 : les grands moments

Planches de la page « 5. Grands moments », avec `BesoinNaissance`, `BesoinExtinction`, `BesoinDefi`.

| Planches | Remplace | Données : déjà là ou à créer |
|---|---|---|
| `NaissanceMonde`, `Naissance` | L'arbre ouvert par une naissance majeure | Là : ralenti de `PresentSplit`, premier de la lignée (`TypeSpecimen`), `DescribeSplit`. À créer : la caméra vers lui, la rencontre |
| `PlaneteMorte` | Une simple annonce | Là : courbes, causes des morts, outil Vie. À créer : trois images de la chute, trois suites |
| `DefiGagne`, `DefiPerdu` | Bilan écrit du livre | Là : issue, raison et heure de fin (`FEvoGameSetup`), records. À créer : le tournant |

Pièges :
- `GenerateSpeciesName` tire dans le hasard de la **simulation**. « Un autre » nom, demandé par l'interface, a besoin de son propre tirage, sinon regarder l'écran change la partie.
- À ×100, plusieurs espèces naissent d'affilée : une file, jamais deux rencontres. Seules les naissances majeures ouvrent la scène, et l'arrêt automatique reste au choix du joueur.
- Le tournant se mesure (plus haut, plus bas, événement fort le plus proche). Dire ce qui s'est passé alors ; n'écrire « à cause de » que si la chronique l'a établi.
- « Revenir à l'automne » mène à un moment gardé (lot 4). S'il n'y en a pas, ne pas proposer cette suite.

- [x] **5.1, à montrer.** Une espèce est née : la scène, puis la rencontre.
- [x] 5.2 La planète s'est tue.
- [x] 5.3 La fin d'un défi, gagné ou perdu.
- [x] 5.4 Clore.

*Fait (5.1) :* `UEvoBirthPageWidget` (`WBP_BirthPage`, arbre dans `EvoMomentsBuilder.cpp`), ouverte par `UEvoHUDWidget::ShowBirth` à chaque naissance majeure. **La scène** : le temps ralentit, la caméra va au premier de la lignée et tourne autour de lui jusqu'à le voir de trois quarts
(`AEvoOrbitCameraPawn::FollowClose`), les arbres qui le cacheraient s'écartent, trois anneaux se posent au sol. **La rencontre** : l'animal en grand, son nom à choisir (« Un autre » a son propre tirage, `EvoNames::OfSpecies`), sa mère à côté de lui, trois différences en mots. Entrée valide, le temps repart à la vitesse
d'avant ; la caméra remonte, ou retrouve l'animal qu'elle suivait. « Leur lignée » ouvre l'arbre.
*Règles choisies :* une naissance qui survient pendant la lecture d'une page attend qu'elle se ferme, et le temps s'arrête aussitôt ; trois au plus attendent, les autres ont leur annonce ; Échap garde le nom de naissance ; le joueur qui ne veut pas que le temps s'arrête n'a rien à faire : la scène dure huit secondes, et ne revient
pas avant vingt-cinq ; la nuit, un peu de jour pour cet animal seul ; il est vu du côté où aucun autre ne le cache. La carte « Naissance des… » ne redit pas ce que la scène a montré. Le cadre du temps arrêté se retire devant les grands moments.
*Écarts avec les planches :* la raison dite est celle que la simulation a mesurée (barrière, mer, climat, façon de vivre, choix des partenaires), jamais une histoire inventée ; les anneaux suivent le vrai relief, leur forme change donc avec la pente.
*Vérifié :* `-Checks interface_birth` dans cinq formes d'écran, `birth_views` (quatre autres lieux et heures), les suites des pages voisines, `edition` et `camera_check` ; banc identique à `I34`, alors que les noms des espèces passent par une fonction partagée. *Mesuré* à 2 000 animaux, au même endroit (`interface_birth_cost`) :
4,2 ms par image avant, 3,8 pendant la scène, 3,7 pendant la rencontre ; quatre images isolées de 21 à 37 ms côté rendu au début de la scène.

*Fait (5.2) :* `UEvoSilencePageWidget` (`WBP_SilencePage`), ouverte 1,6 s après la mort du dernier animal : la planète recule et perd ses couleurs, le dernier est nommé, trois images vont de la première cause aux derniers, puis les portes. Le récit vient de `EvoEndTell` : la chaîne des causes que la simulation a enregistrées,
et le registre des naissances et des morts (sauvegardé : une planète retrouvée raconte la même chose). **Trois suites** : revenir au dernier moment gardé avant la chute, dans cette partie-ci seulement (elle n'est pas proposée s'il n'y en a pas) ; semer une vie nouvelle, qui met l'outil en main ; recommencer ici.
*Règles choisies :* la page s'ouvre une fois par silence, et revient d'un clic sur « Plus rien ne vit ici. Et maintenant ? », à la place des espèces ; si l'énergie manque pour un premier troupeau, ce qui manque est donné, car une porte qui ne s'ouvre pas n'en est pas une ; une page ouverte n'est jamais interrompue ; un défi dit d'abord comment il a fini ;
la première porte qui existe est la seule lumière.
*Écart avec la planche :* la deuxième image donne la cause mesurée et son nombre de morts (« Plus rien à manger, 17 des 28 morts »), pas un lieu : le registre ne garde pas où chacun est mort. Un retour « La planète » s'ajoute en haut à gauche, comme sur les autres pages.
*Vérifié :* `-Checks interface_silence` (cinq formes d'écran) et `interface_silence_again` (planète quittée puis retrouvée, catastrophe, chasseurs) recomptent les morts, les naissances et le dernier à part ; onze suites voisines sans échec.

*Fait (5.3) :* `UEvoVerdictPageWidget` (`WBP_VerdictPage`) remplace le bilan écrit : l'un des animaux de cette planète derrière la page, en plein jour ou le soir, presque sans couleurs ; un seul chiffre, celui de la fin ; ce qui s'est passé, quand c'est perdu ; puis le départ, le pire moment ou le sommet, le tournant et la fin.
**Réessayer** et **Continuer librement** sont à un clic, le record à battre est dit, **Un autre défi** garde la planète et ouvre les affiches. Le cadrage de l'animal est partagé avec la naissance (`FEvoScene`), les mots avec la planète silencieuse (`EvoEndTell`).
*Le tournant* est l'événement le plus fort juste après le pire moment (gagné) ou le sommet (perdu), dans l'histoire de la lignée du joueur ; un geste y pèse plus lourd dans une victoire, un danger dans une défaite. La page dit ce qui s'est passé alors, jamais que c'en est la raison ; un clic l'ouvre dans la chronique, et le retour ramène au même verdict.
*Chaque but dit ce qu'il compte* (`UEvoObjective::Measure`, `GetCounted`, `GetMissing`) : animaux, descendants, terres, espèces. Les mots d'une victoire sont des données du défi (`WonTitle`, `WonLine`).
*Écarts avec les planches :* « Le printemps est revenu » serait faux, le froid de ce défi ne repart pas : « Le froid n'a pas gagné ». La raison d'une défaite est mesurée (dernière minute, naissances et morts depuis le sommet, nombre qui montait encore), et la piste concrète est l'endroit où les survivants tiennent le mieux. « Continuer librement » s'ajoute en haut à gauche d'une défaite, comme la fiche le demande.
*Vérifié* sur de vraies parties : `-Checks interface_verdict` (cinq formes d'écran) rejoue le long hiver perdu d'un animal, 39 sur 40, puis gagné ; `interface_verdict_others` les deux autres défis et une défaite où il ne reste personne. Les nombres sont recomptés à part, contre les courbes des espèces. Treize suites voisines passent, comme `setup.txt` et `edition`.

*Fait (5.4) :* les cinq planches du lot se refont d'un coup par `-Checks interface_boards5` ; elles sont dans [Docs/UI/Lot5](UI/Lot5), et les paires planche et jeu dans `Saved/UI/lot-5`. Contrôles : 43 suites sans échec, dont les planches du lot dans cinq formes d'écran ; anciennes sauvegardes, pannes de disque et repères ; `setup`, `edition`,
`camera_check` ; banc identique à `I34`. *Mesuré* (`interface_moments_cost`) : 3,8 ms par image avec la fin d'un défi, 3,7 au même endroit une fois fermée, 3,2 avec la planète silencieuse.
*Reste au propriétaire :* dire si la scène d'une naissance lui convient à ×100, où elles se suivent : elle s'arrête sur chacune quand l'option « Arrêter le temps » est active, et passe seule sinon.

### Lot 6 : Observer et les photos

Planche `Photo`, fiche `FichePhoto` (page « 1. En jeu »). Remplace le mode Observer actuel (touche P).

Pièges :
- L'heure de la photo ne change que la lumière affichée, et revient en sortant : les êtres vivants lisent le soleil de la simulation. `camera_check.txt` doit rester identique.
- « Prairie du lac » n'existe pas : milieu, orientation, saison et année.
- Les photos vont dans un dossier du joueur, avec une petite fiche. Borner leur nombre ; en supprimer une demande confirmation.

- [x] **6.1, à montrer.** Cadre, lumière, temps arrêté ou non, prise sans interface. *(captures envoyées le 23/12)*
- [x] 6.2 L'album : onglet « Mes photos » de la collection, photos sur la fiche de l'animal.
- [x] 6.3 Clore la refonte.

*Fait (6.1) :* **P** ne laisse que le monde (`UEvoObserveWidget`, `WBP_Observe`) : plus d'énergie, de recensement, de nouvelles ni de fiche. En bas, trois cadres (libre, 16:9, carré), le déclencheur (ou Entrée), l'heure de la lumière et le temps ; dans le cadre, la légende telle qu'elle
sera sur la carte postale. Tout s'efface après trois secondes sans la souris, pointeur compris, et revient dès qu'elle bouge ; tourner la planète ne ramène rien. Échap rend le jeu d'un seul geste, à tout moment.
L'heure choisie ne tourne que le soleil affiché (`AEvoSkyEnvironment::HoldHour`) : elle reste celle du lieu regardé quand la caméra fait le tour, et celle du jeu revient en sortant. Une photo est prise sans l'interface, coupée au cadre, et gardée deux fois dans `Saved/Photos` (`UEvoAlbumSubsystem`) : l'image
seule avec sa petite fiche (animal, espèce, lieu, date, planète), et une carte postale en JPG que le joueur peut envoyer. Ses mots : « Ziskavia, au petit matin », « Plaine près de l'équateur, fin d'hiver, an 1 ».
*Règles choisies :* l'animal nommé est celui qu'on a choisi s'il est dans le cadre, sinon le plus proche du centre parmi ceux qu'on reconnaît ; sans animal, le lieu prend sa place. Pendant l'observation, une lentille allumée, l'anneau de perception et les traces de migration s'écartent, puis reviennent : rien de
l'interface ne tombe sur une photo. Demander un outil, une lentille ou le livre rend le jeu. 200 photos au plus ; à l'album plein, le jeu le dit et n'efface rien. Une naissance attend la fin de l'observation si l'on observe, puis l'observation reprend.
*Écarts :* l'annonce « Gardée dans vos photos » n'est pas sur la planche ; elle passe au-dessus du cadre, cinq secondes. La photo a la finesse de l'écran : 1368 × 770 en 16:9 sur un écran 1080, l'écran entier en cadre libre.
*Vérifié :* `-Checks interface_photo` dans cinq formes d'écran (`evo.CheckPhoto` : ce qui reste à l'écran, le soleil à l'heure demandée, les deux fichiers relus et comparés, tout rendu en sortant, l'album relu depuis le disque) ; `camera_photo.txt` et `camera_check.txt` : une partie photographiée sous toutes les
heures finit avec l'empreinte d'une partie sans image. *Mesuré* (`interface_photo_cost.txt`, 2 000 animaux) : 3,4 ms par image en observant, 3,7 dans le jeu ; une photo coûte une seule image de 21 ms, l'écriture se fait ailleurs.

*Fait (6.2) :* troisième choix au bas de la collection, « Mes photos » (`UEvoAlbumViewWidget`, `WBP_AlbumView`) : celles de toutes les planètes, les dernières d'abord, quinze par page sur un écran 1920. Un clic l'ouvre en grand, telle que sa carte postale. De là : voir l'animal, ouvrir le dossier, la supprimer après une question. Un album
vide dit comment prendre la première photo et y mène. La fiche d'un animal montre ses trois dernières photos, dans l'ordre de sa vie (planche `FicheAnimal`) ; un clic les ouvre dans l'album.
*Règles choisies :* sur la fiche, les photos prennent la place de « Tout près de lui », que l'onglet « Sa famille » dit aussi. Une photo prise sur une autre planète mène à cette planète. Un numéro d'animal ne vaut que dans sa partie et à son époque : après un retour en arrière, le même numéro peut être celui d'un autre, et la photo ne le nomme pas
(`UEvoAlbumViewWidget::IsKnown`). Un pas en arrière ramène d'où l'on vient : la liste, la fiche, ou l'observation avec la même lumière.
*Corrigé en route :* la fiche d'un animal mort gardait le titre « Tout près de lui » au-dessus du vide ; elle montre ceux qu'il laisse, ou rien.
*Vérifié :* `-Checks interface_album` dans cinq formes d'écran (album vide, photo en grand, question, fichiers retirés du disque, fiche, plusieurs pages, album plein à 200) et `-Checks interface_album_far` (d'une planète à l'autre) ; seize suites voisines. *Mesuré* (`interface_photo_cost`) : 3,5 ms par image, album ou photo en grand, à 2 000 animaux.

*Fait (6.3) :* l'ancien style est sorti du générateur (`EvoStyle`), avec douze fonctions que rien n'appelait, un pictogramme et 588 phrases françaises de l'ancienne interface ; la traduction du jeu n'a pas changé d'un mot. Les planches du lot se refont par `-Checks interface_boards6` ; elles sont dans [Docs/UI/Lot6](UI/Lot6), et les paires planche
et jeu de chaque lot dans `Saved/UI/lot-2` à `lot-6`. Chaque ligne de la planche « Où est passé quoi » a son écran dans le jeu. Un arbre de widgets à qui il manque une pièce fait maintenant échouer la génération, au lieu d'arrêter le jeu à l'ouverture.
*Vérifié :* dernier passage arrêté à 22 suites sans échec, le propriétaire devant partir ; toutes les suites que le lot 6 touche ont passé, les autres à la clôture du lot 5 (43 passages) ou depuis ; banc identique à `I34` sur 30 graines ; anciennes sauvegardes (10 contrôles), pannes de disque (8), repères, règles des défis, `actions`, `fields`, `edition`, `research`, `chronicle`, `life`, `camera_check`, `camera_photo` ; une vraie partie lancée à part (`PlayCopy`), ses photos retrouvées au lancement suivant ;
sauvegardes du propriétaire identiques à leur copie d'avant le chantier.
*Mesuré*, seul sur la machine, à 2 000 animaux : `frames_ui` 3,8 à 3,9 ms par image (3,95 à 4,05 avant la refonte) ; `frames_quick` 4,3 / 4,0 / 3,7 ms en orbite, à mi-hauteur et au sol (4,1 / 4,1 / 3,8 avant) et 6,3 à 6,5 ms à ×100 (6,3 à 6,4 avant).
*Reste au propriétaire :* jouer, à la souris, avec le livre, les fiches, les grands moments et les photos ; essayer le plein écran, les images par seconde et « Ouvrir le dossier » sur son écran ; puis dire si `interface/suite` peut rejoindre `main`.
