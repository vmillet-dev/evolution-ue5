# Refonte de l'interface : marche à suivre

Note de passation, écrite le 22/12/2026 (code `3ab27e0`). À lire en premier, avant les deux artefacts.
Elle dit quoi construire, dans quel ordre, et ce qu'il ne faut pas prendre au pied de la lettre dans les maquettes.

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
bord 5 secondes. Ordre d'Échap : fenêtre, confirmation, zone posée, outil, carte de l'animal, plateau, menu.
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
  comportement. Si un fichier de `Simulation/` change, le banc doit rester identique à `Tools/Fixtures/Witness/7E2`.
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

Ne pas s'arrêter pour les attendre : appliquer le choix par défaut et le signaler dans le compte rendu.

| Question | Par défaut |
|---|---|
| Donner un nom à chaque animal dès ce lot ? | Non : espèce et âge de la vie |
| Retirer la page Favoris ? | Oui |
| Où ouvrir le mode Observer ? | Touche P et menu de pause |
| Que devient la partie quand on recommence ? | Gardée dans « Avant la transformation », qui remplace la précédente |

## 12. Lots suivants

Ordre proposé, chacun avec sa page du canevas : fiches de l'animal et de l'espèce ; livre (recherche, chronique, collection, partie) ; menu, options, nouvelle
planète et sauvegardes ; grands moments ; mode photo. Les noms d'animaux et les sauvegardes multiples demandent un changement de format de sauvegarde : les
décider avant de commencer leur lot.
