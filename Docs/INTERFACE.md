# Interface du jeu

[Modifier un écran](#modifier) · [Écrans et widgets](#ecrans) · [Captures](#captures) · [Vérifications](#verification) · [Évolutions prévues](#individu)

## Règles communes

- Le HUD « Horizon » réserve deux bords aux commandes et le centre à la planète. La barre d’outils garde sa taille.
  Un contrôle ne se déplace pas sous la souris. Bloquer les clics sur le monde uniquement là où la surface est interactive.
- Montrer chaque animal en 3D, y compris les portraits. Le joueur doit pouvoir retrouver un animal sans faire tourner la planète.
  Un clic affiche la carte reliée à l’individu, puis **En savoir plus** ouvre sa fiche.
  La caméra envoyée vers un animal le vise là où il est, jusqu’à la rencontre. S’il meurt en chemin, le jeu dit qui et de quoi.
- Présenter d’abord une phrase, ensuite les valeurs détaillées. Expliquer les enjeux d’un outil avant son emploi.
  Associer les pictogrammes aux mots. La couleur seule ne doit pas indiquer le danger ou l’état sélectionné.
- Échap revient d’un niveau. En pause, aucune animation ni interaction du monde. Espace suspend uniquement la simulation.
  Les textes de touches suivent les réglages du joueur. Afficher des lieux compréhensibles plutôt que des numéros de case.

### Charte Verre

Repères des maquettes en 1920 × 1080. Vérifier les valeurs réellement appliquées dans `DA_UIStyle` et dans les widgets.
Un seul bouton plein par écran. Garder des formes simples, sans boutons en relief, ni jaune, ni typographie ronde et grasse.

| Rôle | Valeur |
|---|---|
| Nuit (vitre) | `#0C181C` à 80 %, 90 % sous un texte long |
| Ivoire (texte, choix, bouton plein) | `#EEF3F2`, texte `#0C181C` par-dessus |
| Texte secondaire | `#B9C8C8` |
| Glacier (ce qui progresse, prix, onglet actif) | `#A9D6DF` |
| Braise (danger seulement) | `#F59A84` |
| Traits et survol | 1 px, `#E2F0F0` à 20 %. `#EEF3F2` à 12 % |
| Rayons | 4 px pour un bouton, 6 px pour une vitre |
| Texte | Jost, jamais sous 16 px. Contraste d'au moins 4,5 pour 1 |
| Ligne du bas, plateau | 124 px de haut. 1120 × 114 px, centré, posé dessus |
| Mouvement | Fondu de 180 ms, sans rebond |

<a id="modifier"></a>

## Modifier un écran

Chaque écran est un Widget Blueprint de `Content/UI/Widgets`, modifiable dans le Designer. Le code écrit dans les pièces
liées par leur nom (`BindWidget`) : le compilateur du Widget Blueprint signale celle qui manque.

- **Pièces.** Prendre celles du groupe **Evolution** de la palette (`Evo Text`, `Evo Picture`, `Evo Pane`, `Evo Button`…).
  Elles portent un rôle, par exemple « secondaire » ou « danger ». `DA_UIStyle` dit à quoi ce rôle ressemble. Changer le style
  change tous les écrans, y compris en grand texte et en contraste renforcé. Le rôle `Own` garde une couleur propre à la pièce.
- **Lignes répétées.** Une rangée, une vignette ou un onglet est un `WBP_Row_*` de `Widgets/Rows`, placé autant de fois que nécessaire.
  La page les prend dans l’ordre du Designer sous le panneau qui les tient, et déclare dans `DeclareLayout` combien elle en attend.
  S’il en manque, la compilation du Widget Blueprint échoue et dit sous quel panneau les remettre. Une partie déjà lancée continue
  sans elles, et le journal le dit.
- **Pièces que le code déplace.** Le HUD et la couche du monde partent de la place donnée dans le Designer, et ne s’en écartent que pour
  laisser la place à une autre pièce : déplacer `Banner` ou `News` dans `WBP_HUD` les déplace dans le jeu. Ces pièces restent posées sur un
  `Canvas Panel`, sinon la compilation le dit. Les écarts laissés entre elles sont dans la catégorie **Layout** des réglages de `WBP_HUD`.
- **Dégradés.** Instances de `M_UIFade`, `M_UIGlow` et `M_UIVeil` dans `Content/UI/Fades`, teintées par le rôle de l’image.
- **Une page de plus.** Dériver une classe de `UEvoPageWidget`, dessiner son Widget Blueprint, puis l’ajouter à `Classes` dans `WBP_Pages`.
  Le jeu l’ouvre avec `Pages->Open(Pages->Make<MaPage>(), Sujet)`.
- **Un réglage de plus.** Déposer un `WBP_Row_Option` dans l’onglet voulu de `WBP_OptionsPage`, remplir son nom, sa note et ses réponses
  (aucune réponse donne un interrupteur), puis décrire l’option du même nom dans [`EvoOptionChoices`](../Source/evolution/Core/EvoOptionChoices.cpp) :
  ses réponses permises et ce que chacune change. Un nom inconnu ou un nombre de réponses différent fait échouer la compilation de la page.
  Les langues font exception : le jeu propose celles où il est [traduit](CONTENU.md#traduire), quoi que dise la page.
- **Clavier et manette.** Dans un menu ou une page, cocher `Is Focusable` sur les boutons et choisir le premier dans `Desired Focus Widget`.
  Les flèches, Tab ou la croix de la manette vont de l’un à l’autre, Entrée ou le bouton du bas valide, Échap ou celui de droite revient.
  Un bouton du HUD garde `Is Focusable` décoché, sinon il prendrait les touches du jeu.
- **Une touche de plus.** Dans l’Input Action, remplir **Player Mappable Key Settings** (nom et libellé), donner la touche dans `IMC_Planet`,
  puis déposer un `WBP_Row_Key` de même nom dans l’onglet Touches.

<a id="ecrans"></a>

## Écrans et widgets

| Écran ou pièce | Accès | Données et commandes | Widget |
|---|---|---|---|
| Objectif | Haut gauche, toujours | Objectif et sa jauge, buts facultatifs en cours. Le survol en dit plus | `WBP_ObjectivePanel` |
| Saison et vitesses | Haut centre, toujours | Saison du lieu regardé et année. Pause, ×1, ×10, ×100 (Espace, + et −). Arrêté : « Le temps est arrêté » et un liseré autour de l’écran | `WBP_TimePanel` |
| Recherche ou livre, menu | Haut droite | Un point quand un choix attend. Le survol donne le prochain palier | `WBP_HUD` |
| Espèces | Bas gauche | Portrait 3D, effectif, tendance sur une minute, danger en braise. « + 4 » mène à la collection | `WBP_SpeciesStrip` |
| Trouver | Clic sur un portrait, Tab | Repère par troupeau, troupeau suivant, **Fiche**, recherches Affamés, Jeunes, Chasseurs, Au hasard. Carte au bord pour ceux qu’on ne voit pas | `WBP_FindTray`, `WBP_EdgeCard` |
| Animal | Clic sur un animal. Double clic pour le suivre | Nom, âge de la vie, lieu, ce qu’il veut, besoins, proches. **En savoir plus** ouvre sa fiche | `WBP_AnimalCard` |
| Fiche d’un animal | **En savoir plus**, un clic sur un proche ou sur un animal remarquable | Sa vie, son corps, sa famille, son milieu. **Montrer les chiffres** : numéro, énergie, masse, tous les gènes et leur copie cachée | `WBP_AnimalPage` |
| Page d’une espèce | **Fiche** à côté des repères, **Son espèce**, collection | Effectif au fil des ans et ses grands moments, ce qui pèse, ce qu’ils mangent, ce qui a changé, renommer. Les chiffres : tout l’ancien inspecteur | `WBP_SpeciesPage` |
| Une espèce est née | Seule, à chaque naissance d’espèce | La scène dans le monde, puis la rencontre : son nom à choisir, sa mère, trois différences. **Leur lignée** | `WBP_BirthPage` |
| La planète s’est tue | Seule, quand le dernier animal meurt. Puis en bas à gauche | Le dernier et son nom, trois images de la chute. Revenir à un moment gardé, semer une vie nouvelle, recommencer ici | `WBP_SilencePage` |
| Fin d’un défi | Seule, quand un défi est gagné ou perdu | Le chiffre qui a décidé, ce qui s’est passé, le tournant à revoir. Réessayer, continuer librement, un autre défi | `WBP_VerdictPage` |
| Arbre de la vie | **Leur lignée**, la rencontre d’une nouvelle espèce | Une branche par espèce, ce qui les a séparées, trois formes à la même échelle, comparer à une autre espèce | `WBP_LineagePage` |
| Comparaison | **Comparer** sur la page d’une espèce, carte du labo | Deux lieux photographiés, qui gagne, les lignes par écart, **Voir A**, **Voir B**, **Garder ce résultat**. Vide : poser des colonies jumelles | `WBP_ComparisonPage` |
| Recherche | Bouton **Recherche**, onglet du livre | Toutes les pistes sur un écran, sur quatre branches. Ce qu’une piste apporte, pourquoi elle servirait ici, son prix. Les deux paliers les plus proches | `WBP_Book`, `WBP_ResearchView` |
| Un palier atteint | **Recherche** quand un choix attend | Trois idées photographiées, **Plus tard**, tout l’arbre. Puis ce que la piste ouverte rend possible, **Me prévenir à la première naissance** | `WBP_IdeasPage`, `WBP_OpenedPage` |
| Chronique | Onglet du livre, **Pourquoi ?** d’une nouvelle | Une colline par espèce, les ères, les moments. Ce qui a suivi un geste, sûr, probable ou par hasard. Filtre, agrandir une ère, **Voir l’endroit** | `WBP_ChronicleView` |
| Collection | Onglet du livre, « + 4 » des espèces | Une vitrine par espèce, vivante ou disparue. L’indice de ce qui manque. Les héros et les premières fois | `WBP_CollectionView` |
| Votre planète | Onglet du livre, un clic sur l’objectif | Son nom, ses buts, les parties jouées ici et leur chemin, les règles d’un défi. Garder comme modèle, recommencer | `WBP_PlanetView` |
| Outils | Six familles en bas, 1 à 6 puis 1 à 0 | Réglages à la place de la liste, prix, verrous de la recherche. Ce qui est en jeu près de la zone | `WBP_ToolTray`, `WBP_StakesCard` |
| Niveau marin, ciel et saisons | Terre, Climat | Préparer, appliquer, garder d’abord ce monde. Axe saisi à la souris, année qui vient | `WBP_ToolTray`, `WBP_YearCard` |
| Zone d’essai | Labo | Poser la zone, choisir une question ou régler, lancer | `WBP_LabCard` |
| Lentilles | Bas droite, H | 37 cartes en quatre familles, légende et tolérance des espèces. Lecture du lieu sous la souris | `WBP_LensTray`, `WBP_LensLegend`, `WBP_LensKey`, `WBP_PlaceCard` |
| Petite planète | Bas droite | Un point par troupeau, cadre de ce que montre l’écran. Un clic y mène | `WBP_MiniPlanet` |
| Nouvelles | Seules | Grande annonce, fil de vignettes à droite, ligne. Signes dans le monde. **Aller voir**, **Pourquoi ?** | `WBP_Banner`, `WBP_NewsThread` |
| Pause | Échap quand rien n’est ouvert | Garder, mes planètes, recommencer, observer, options, menu principal | `WBP_PauseMenu` |
| Menu principal | Au lancement | Reprendre la planète quittée, qui vit derrière. Nouvelle planète, défis, mes planètes, options, quitter | `WBP_MainMenu` |
| Options | Pause, menu principal | Image, touches, jeu, lecture. Chaque choix s’applique aussitôt | `WBP_OptionsPage` |
| Nouvelle planète | Menu principal | Le monde de départ, trois curseurs, les premiers habitants, un code à partager. Modèles du joueur | `WBP_NewWorld` |
| Défis | Menu principal | Une affiche chacun, ce qu’il demande, le record. Relever, reprendre, toutes les règles | `WBP_ChallengesPage`, `WBP_ChallengeCard` |
| Mes planètes | Pause, menu principal, collection | Les planètes gardées et leurs moments à reprendre, copier, renommer, supprimer, remettre | `WBP_PlanetsPage`, `WBP_PlanetTile` |
| Chargement | Seul | Le monde tel qu’on l’a quitté, une phrase de son histoire | `WBP_Loading` |
| Observer | P, ou le menu de pause | Le monde seul. Un cadre, l’heure de la lumière, le temps et une photo légendée comme une carte postale. Tout s’efface en trois secondes, Échap ou P pour revenir | `WBP_Observe` |
| Mes photos | Collection, fiche d’un animal, annonce d’une prise | Les photos de toutes les planètes, une en grand, son animal ou sa planète, le dossier, la supprimer | `WBP_AlbumView` |

<a id="captures"></a>

## Captures de référence

Les images en français sont conservées dans [UI](UI), rangées par famille d’écrans.

**HUD et outils** · [au repos](UI/Lot1/Main.jpg) · [une famille d’outils](UI/Lot1/Outils.jpg) · [un outil en main](UI/Lot1/OutilEnMain.jpg) · [ciel et saisons](UI/Lot1/CielSaisons.jpg) ·
[vents](UI/Lot1/Vents.jpg) · [sols](UI/Lot1/Reglages.jpg) · [zone d’essai](UI/Lot1/ZoneEssai.jpg) · [trouver](UI/Lot1/Trouver.jpg) · [un animal](UI/Lot1/Animal.jpg) · [lentilles](UI/Lot1/Lentilles.jpg) · [nouvelles](UI/Lot1/Nouvelles.jpg) ·
[pause](UI/Lot1/Pause.jpg) · [confirmer](UI/Lot1/Confirmer.jpg) · [temps arrêté](UI/Lot1/TempsArrete.jpg).

**Fiches et lignées** · [sa vie](UI/Lot2/FicheAnimal.jpg) · [son corps](UI/Lot2/FicheAnimalCorps.jpg) · [sa famille](UI/Lot2/FicheAnimalFamille.jpg) · [son milieu](UI/Lot2/FicheAnimalMilieu.jpg) · [une espèce](UI/Lot2/FicheEspece.jpg) ·
[l’arbre de la vie](UI/Lot2/FicheLignee.jpg) · [comparer](UI/Lot2/Comparer.jpg).

**Livre** · [recherche](UI/Lot3/Recherche.jpg) · [un palier atteint](UI/Lot3/ChoixPiste.jpg) · [une piste ouverte](UI/Lot3/PisteOuverte.jpg) · [chronique](UI/Lot3/Chronique.jpg) ·
[collection](UI/Lot3/Collection.jpg) · [votre planète](UI/Lot3/Partie.jpg).

**Menus et planètes** · [mes planètes](UI/Lot4/Sauvegardes.jpg) · [chargement](UI/Lot4/Chargement.jpg) · [menu principal](UI/Lot4/MenuPrincipal.jpg) · options : [image](UI/Lot4/Options.jpg), [touches](UI/Lot4/OptionsTouches.jpg),
[jeu](UI/Lot4/OptionsJeu.jpg), [lecture](UI/Lot4/OptionsLecture.jpg) · [nouvelle planète](UI/Lot4/NouveauMonde.jpg) · [défis](UI/Lot4/Defis.jpg).

**Grands moments** · une espèce est née, [la scène](UI/Lot5/NaissanceMonde.jpg) puis [la rencontre](UI/Lot5/Naissance.jpg) · [la planète s’est tue](UI/Lot5/PlaneteMorte.jpg) · fin d’un défi, [gagné](UI/Lot5/DefiGagne.jpg) ou [perdu](UI/Lot5/DefiPerdu.jpg).

**Observation et photos** · [le mode photo](UI/Lot6/Photo.jpg) et [sa carte postale](UI/Lot6/CartePostale.jpg) · [mes photos](UI/Lot6/MesPhotos.jpg), [une en grand](UI/Lot6/PhotoGrande.jpg) · [la fiche d’un animal photographié](UI/Lot6/FichePhotos.jpg).

<a id="verification"></a>

## Vérifications

Les tests `Evolution.Interface` jouent ces écrans à la souris, au clavier et à la manette ([lancer](TESTS.md#lancer)).

| Suite | Ce qu’elle joue |
|---|---|
| `Parcours`, `Pause`, `Menus` | Du menu à la planète et retour, reprise, options, touches, mes planètes, défis, nouvelle planète |
| `Outils`, `Monde` | Choisir, régler, viser, appliquer, annuler. Aucun clic sur un panneau ne touche la planète. Lieux, troupeaux, annonces |
| `Animaux`, `Pages`, `Moments` | Trouver, suivre, lire une fiche, le livre, une naissance d’espèce, une fin de défi, une photo |
| `MiseEnPage` | Tous les écrans en français et en anglais, en 1600 × 900, en 1280 × 720 et dans une fenêtre large, en grand texte et à 90 % : aucun texte coupé, aucune pièce hors de l’écran |

Ce qu’un test ne dit pas, et qu’il faut regarder en jouant : est-ce lisible, est-ce beau, comprend-on quoi faire ? Pour une observation sans
guidage, relever si le joueur crée une île, annule et lit l’altitude sans aide ([essai sur deux rives](../ROADMAP.md#ouverts)).
Après une retouche, comparer aux [captures](#captures).

<a id="individu"></a>

## Évolution prévue de la fiche individuelle

Les fonctions ci-dessous dépendent du [modèle de perception](MONDE.md#perception).
Le tableau des écrans ci-dessus décrit l’existant.

- **Pourquoi cette décision ?** À l’instant du choix, garder l’état, les meilleurs indices et un rejet représentatif,
  l’option retenue, l’alternative et les trois contributions principales. Distinguer détection, décision, action et issue.
  Un échec de capture ne prouve pas une absence de détection.
- **Voir comme lui.** Restituer cône de vue, source sonore, piste et secteur détecté à partir du relevé daté.
  Les filtres de contraste, obscurité, couleur ou flou relèvent du rendu. Limiter le rafraîchissement à grande vitesse.
  Revenir à la vue normale au changement d’animal, de partie ou de carte, à la mort et à la fin du suivi.
- **Trois niveaux de lecture.** Le résumé montre l’intention et les besoins urgents. Le détail donne famille,
  raisons du choix, confort par facteur et comparaison des milieux. La vue experte montre organes, allèles,
  origine et dormance, budget neural, appuis, charge, chiffres et limites des estimations.
- **Vie et famille.** Conserver naissance, repas, fuite, accouplement, migration et blessure au moment des faits.
  Distinguer une information inconnue d’une valeur nulle. Garder les liens après élagage des historiques,
  la taxonomie et les premières dans l’arbre. Vérifier les règles de [conservation](ARCHITECTURE.md#musee).
- **Habitat.** Signaler les limites d’un échantillonnage partiel et d’un bilan réduit à la pâture.
  Vérifier les capacités d’accès à chaque aliment avant de conseiller un biome.
