<a id="debut"></a>

# Evolution UE5 · Audit de code consolidé

Unreal Engine 5.9 · Revues des 23 et 24 décembre 2026 · Décision du 26 décembre · [Révision 1d7ff28](https://github.com/vmillet-dev/evolution-ue5/tree/1d7ff28676456b3e9d500df0d0dc229ac3022935)

<a id="synthese"></a>

## Synthèse et priorités

> **Priorité à la continuité des parties.** Avant une refonte générale, vérifier qu’un pouvoir payé produit son effet une seule fois, qu’une planète évolue de la même façon à commandes identiques pour un même nombre de pas, et qu’un ancien animal garde son génome après une mise à jour.

**Décision sur les tests.** [La migration vers Unreal](#dernier-chantier) clôturera les travaux retenus dans cet audit. Dès maintenant, conserver les vérifications disponibles, ne plus étendre les scripts et contrôler chaque résultat. Les corrections du jeu peuvent avancer sans attendre la réécriture.

| Échéance | Travail | Critère de réussite |
|---|---|---|
| Dès maintenant | Protéger les dossiers générés, vérifier les écritures et examiner les résultats des contrôles existants. | Aucun fichier manuel perdu. Une erreur, une interruption ou une étape sans verdict laisse la tâche ouverte. |
| Premier lot de corrections | Conserver les actions en cours et les durées restantes. Comparer les parties continues aux parties reprises. | Même coût, même nombre d’impacts, même droit d’annuler et même énergie à la même étape. |
| Avant les nouveaux organes sensoriels de 7F | Vérifier sur des copies les génomes historiques et l’horloge des objectifs. Établir ce que la chaleur modifie. | Un témoin ancien conserve ses caractères. Le froid commence au même pas. L’effet thermique annoncé correspond aux mesures. |
| En parallèle | Produire une version **Development** empaquetée, puis vérifier une **Shipping** sur un profil vierge. | Créer, quitter, reprendre, ouvrir une autre planète à son premier jour et retrouver ses records sans l’éditeur. |
| Après ces preuves | Décider du découpage de la simulation et migrer les écrans qui posent effectivement problème. | Chaque modification garde les mêmes résultats de référence ou documente le changement voulu. |
| **Dernier chantier** | [Réécrire les vérifications utiles avec l’Automation Test Framework](#dernier-chantier). | Les tests courants sont découvrables et compréhensibles depuis l’éditeur. Chaque retrait est justifié. |

[Accéder aux 34 constats](#index) · [Voir la décision de migration](#dernier-chantier) · [Lire les limites](#perimetre)

**Niveau de preuve.** « Code » indique une différence de traitement lisible dans la révision. « Calcul » indique une formule extraite et exécutée séparément en C++17. « Archive » indique un résultat recalculé à partir de fichiers déjà présents. Les cas de jeu proposés restent à exécuter sous Unreal. Les valeurs du générateur et les valeurs C++ par défaut peuvent différer des assets utilisés par une installation.

<a id="index"></a>

## Index des 34 constats

Chaque entrée mène au constat détaillé. Les numéros 1 à 15 viennent de l’audit d’origine, 16 à 19 de la première relecture et 20 à 34 de la revue approfondie. Les détails sont regroupés par thème. Un point peut être une décision de conception, une anomalie identifiée dans le code ou une hypothèse à vérifier.

**Gravité.** Forte désigne un risque pour la livraison, la progression, les données ou la façon de travailler. Moyenne correspond à un coût récurrent ou à un effet circonscrit. Faible désigne une amélioration locale. **Ampleur.** Les estimations initiales vont de quelques lignes à un chantier transversal. Le tiret indique une charge non estimée.

| N° | Constat | Gravité | Ampleur | Échéance |
|---|---|---|---|---|
| [01](#c1) | [Jeu empaqueté et cible de livraison](#c1) | Forte | Moyenne | Dès maintenant |
| [02](#c2) | [Chargement des lentilles après collecte](#c2) | Moyenne | Petite | Mesurer maintenant |
| [03](#c3) | [Erreur de sauvegarde d’un asset](#c3) | Faible | Petite | Dès maintenant |
| [04](#c4) | [Source des écrans et des données](#c4) | Forte | Grande | Avant le prochain écran |
| [05](#c5) | [Rangées retrouvées par leur nom](#c5) | Moyenne | Grande | Écran par écran |
| [06](#c6) | [Contraste et grand texte](#c6) | Moyenne | Moyenne | Prochains travaux UI |
| [07](#c7) | [Placement, survol et infobulles du HUD](#c7) | Moyenne | Grande | Avant de nouvelles pages |
| [08](#c8) | [Options et touches en double](#c8) | Moyenne | Moyenne | Avant publication |
| [09](#c9) | [Navigation sans souris](#c9) | Décision | Grande | Avant le choix du HUD |
| [10](#c10) | [Simulation créée hors du monde](#c10) | Moyenne | Moyenne | Découpage du modèle |
| [11](#c11) | [Intégration des tests dans Unreal](#c11) | Moyenne | Grande | Dernier chantier |
| [12](#c12) | [Dépendances du module de jeu](#c12) | Faible | Moyenne | Découpage du modèle |
| [13](#c13) | [Quatre dépendances au moteur](#c13) | Moyenne | Moyenne | À chaque mise à jour |
| [14](#c14) | [Effets, matériaux et dégradés](#c14) | Faible | Moyenne | Refonte 3D |
| [15](#c15) | [Diagnostics et profilage](#c15) | Faible | Petite | Au fil des changements |
| [16](#c16) | [Restauration depuis la corbeille](#c16) | Forte | — | Dès maintenant |
| [17](#c17) | [Faux succès des tests automatisés](#c17) | Forte | — | Lecture immédiate, réécriture en dernier |
| [18](#c18) | [Empreinte incomplète de la simulation](#c18) | Forte | — | Dernier chantier |
| [19](#c19) | [Suppression des dossiers avec -Force](#c19) | Forte | — | Avant toute régénération |
| [20](#c20) | [Météorite débitée avant l’impact](#c20) | Forte | — | Premier lot de corrections |
| [21](#c21) | [Délai d’annulation après reprise](#c21) | Forte | — | Premier lot de corrections |
| [22](#c22) | [Génomes historiques non migrés](#c22) | Forte | — | Avant un changement de gènes |
| [23](#c23) | [Déclenchement du refroidissement](#c23) | Forte | — | Avant 7F |
| [24](#c24) | [Dérive initiale de Glaciation](#c24) | Moyenne | — | Réglage des défis |
| [25](#c25) | [Versement de la biodiversité](#c25) | Moyenne | — | Réglage des défis |
| [26](#c26) | [Reste du bonus de mutation](#c26) | Faible | — | Tests de reprise |
| [27](#c27) | [Fenêtre des rapports de sélection](#c27) | Moyenne | — | Règles de reprise |
| [28](#c28) | [Chaleur ressentie et dégâts de froid](#c28) | Moyenne | — | Avant 7F |
| [29](#c29) | [Sélection avant la naissance](#c29) | À mesurer | — | Bancs biologiques |
| [30](#c30) | [Hybride dont un parent a disparu](#c30) | Moyenne | — | Validation de la spéciation |
| [31](#c31) | [Premier jour sans écran de chargement](#c31) | Moyenne | — | Premier paquet |
| [32](#c32) | [Records des modèles personnalisés](#c32) | Moyenne | — | Premier paquet |
| [33](#c33) | [Estimation des territoires habitables](#c33) | Moyenne | — | Prochain travail sur l’aperçu |
| [34](#c34) | [Tests des compromis génétiques](#c34) | Moyenne | — | Dernier chantier |

## Livraison et génération du contenu

<a id="c1"></a>

### 1. Vérifier le jeu empaqueté

`Tools/Build.ps1` construit la cible `evolutionEditor` en Development. Les scripts consultés lancent ensuite `UnrealEditor.exe` avec `-game`. Cela exerce le jeu dans un processus distinct, avec l’exécutable de l’éditeur. Aucun compte rendu de test sur une distribution autonome n’a été identifié dans les documents examinés. Une distribution produite ailleurs reste possible.

Dans un paquet, la cuisson transforme les ressources. Une carte ou une classe chargée uniquement par un chemin de configuration peut manquer. Les commandes de diagnostic disponibles changent aussi selon la configuration. Les mesures de performances faites avec l’éditeur ne suffisent donc pas à valider le jeu reçu par le joueur.

**Marche à suivre.** Créer un profil Win64 Development dans **Project Launcher**. Utiliser la cible Test si la distribution du moteur la propose. Terminer par un essai du paquet Shipping sans dépendre de `evo.*`. Conserver le profil et les résultats de cuisson.

1. Installer sur un profil vierge. Ouvrir le menu, la carte, les lentilles et chaque grande page. Contrôler les ressources chargées depuis `DefaultGame.ini` et l’absence d’erreurs de cuisson.
2. Refaire manuellement les gestes essentiels des parcours `interface_*`. Reproduire les conditions de `frames_quick.txt` et mesurer la version de développement avec Unreal Insights. Identifier les éventuelles différences de configuration.
3. Créer une planète, sauvegarder, fermer réellement le programme puis reprendre. Couvrir les [trois parcours du joueur](#parcours). Refaire l’essai à chaque fin de phase.

La localisation dispose de son propre chantier. L’audit d’origine relève l’absence de `CulturesToStage` pour le français dans `DefaultGame.ini`. Vérifier la culture réellement incluse. Il estime aussi qu’environ 1 700 lignes de `EvoDevSubsystem` et `EvoBodyProbe` restent dans la cible de livraison. Vérifier le binaire et les options de compilation avant de chiffrer leur coût.

[Build.ps1 L1–13](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Build.ps1#L1-L13) · [EvoEnv.ps1 L4–9](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/EvoEnv.ps1#L4-L9) · [RunGame.ps1 L9–18](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/RunGame.ps1#L9-L18) · [DefaultGame.ini L13–29](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Config/DefaultGame.ini#L13-L29) · [EvoDevSubsystem.cpp L820–836](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L820-L836)

<a id="c2"></a>

### 2. Conserver les lentilles en mémoire

`UEvoLensSet::Get()` appelle `LoadSynchronous()` via une référence souple à `DA_Lenses`. Le terrain consulte les lentilles lors du rafraîchissement des couleurs, dont l’intervalle par défaut vaut 0,35 seconde. Si plus aucune référence forte ne retient la ressource, le ramasse-miettes peut la libérer. Le prochain accès risque de la recharger sur le fil du jeu.

L’audit initial présente ce rechargement comme systématique après chaque collecte. La seule lecture du code ne permet pas de confirmer sa fréquence, le rechargement des pictogrammes ni la durée d’un éventuel à-coup. Les images déjà affichées peuvent rester référencées.

**Correction et contrôle.** Conserver une référence forte suivie par Unreal dans `UEvoGameInstance`, sur le modèle de `DA_UIStyle`. Dans le paquet de développement, fermer les menus, déclencher une collecte puis changer de lentille. Comparer les chargements et le temps de l’image avant et après correction.

[EvoSettings.h L59–64](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoSettings.h#L59-L64) · [EvoLensSet.cpp L88–92](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Planet/EvoLensSet.cpp#L88-L92) · [EvoPlanetTerrainComponent.h L76–80](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Planet/EvoPlanetTerrainComponent.h#L76-L80) · [EvoPlanetTerrainComponent.cpp L470–487](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Planet/EvoPlanetTerrainComponent.cpp#L470-L487) · [EvoGameInstance.h L86–91](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameInstance.h#L86-L91) · [EvoGameInstance.cpp L18–25](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameInstance.cpp#L18-L25)

<a id="c3"></a>

### 3. Faire échouer la génération si une ressource ne peut pas être enregistrée

`FEvoContentBuilder::SaveAsset` reçoit le booléen de `UPackage::SavePackage`. En cas d’échec, il écrit « FAILED to save » au niveau Display sans incrémenter `Errors`. Le résultat de `Run` dépend pourtant des compteurs `Errors` et `Missing`. Un échec isolé peut donc laisser le code de sortie à zéro.

**Correction et contrôle.** Incrémenter le compteur, identifier le paquet en erreur et transmettre l’échec au script appelant. Simuler une destination non inscriptible sur une copie de travail. Le test réussit si la commande retourne un code non nul et nomme le fichier concerné. Compléter cette protection par le [contrôle de la régénération forcée](#c19).

[EvoContentBuilder.cpp L190–194](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoContentBuilder.cpp#L190-L194) · [EvoContentBuilder.cpp L235–253](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoContentBuilder.cpp#L235-L253)

<a id="c19"></a>

### 19. Protéger les fichiers avant une régénération forcée

**Génération.** Avec `-Force`, le générateur peut supprimer un dossier entier avant de recréer son contenu. Les cartes, données et Blueprints sont aussi concernés. Je limiterais le nettoyage aux fichiers explicitement générés, avec arrêt sur fichier modifié ou inconnu. Compter les échecs de suppression et de sauvegarde dans le code de sortie. Ensuite, choisir pour chaque catégorie si sa source est le générateur ou l’éditeur. Les composants visuels fréquemment retouchés sont un bon premier candidat pour l’éditeur.

Le projet prévoit déjà une inspection des arbres de widgets. Comparer les relevés avant toute reconstruction, dresser la liste des fichiers touchés et essayer le refus d’un fichier manuel sur une copie isolée. Aucun test destructif n’est nécessaire dans le projet de travail.

[EvoContentBuilder.cpp L151–193](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoContentBuilder.cpp#L151-L193) · [EvoContentBuilder.cpp L244–254](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoContentBuilder.cpp#L244-L254)

## Interface, accessibilité et commandes

<a id="c4"></a>

### 4. Choisir la source des écrans et des données

Le dépôt comporte 55 Widget Blueprints dans `Content/UI/Widgets`. Selon le premier audit, environ 4 500 lignes de C++ en fabriquent les arbres. Au moment de la génération, le code applique les couleurs, tailles et polices de `DA_UIStyle` aux composants. Modifier l’asset ne met donc pas à jour toutes les valeurs déjà copiées. Une reconstruction avec `-Force -Only=Widgets` peut effacer les retouches du Designer. Les données de jeu posent une question similaire, avec une fonction `BuildGameplayData` estimée à 2 314 lignes pour les gènes, pouvoirs et niveaux.

**Décision.** Si l’équipe veut régler les écrans dans UMG, faire des assets la référence pour les écrans concernés et limiter le générateur à la création des éléments absents. Pour le contenu que l’équipe souhaite reproduire automatiquement, le générateur peut rester la référence. Définir les fichiers concernés et interdire leur écrasement silencieux. Le modèle d’Epic dans Common UI fournit un exemple de styles réutilisables indépendants de la structure des pages.

**Essai sur un écran.** Retoucher un composant, faire évoluer son style puis relancer la génération. Les changements manuels doivent survivre et les nouvelles valeurs de style rester applicables. L’audit d’origine évoque aussi un essai d’Unreal MCP dans l’éditeur. Vérifier la disponibilité et les fonctions du plugin expérimental sur l’installation utilisée avant de l’intégrer au processus.

[EvoWidgetBuilder.cpp L5–16](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoWidgetBuilder.cpp#L5-L16) · [EvoGlass.h L20–33](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGlass.h#L20-L33) · [EvoStyleBuilder.cpp L118–135](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoStyleBuilder.cpp#L118-L135) · [EvoGameplayDataBuilder.cpp L64–80](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp#L64-L80) · [EvoContentBuilder.cpp L34–42](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoContentBuilder.cpp#L34-L42)

<a id="c5"></a>

### 5. Remplacer les rangées retrouvées par leur nom

Les listes cherchent des noms composés à partir d’un préfixe et d’un numéro, par exemple `Need0`, `Need1` et `Need2`. Le premier audit relève 227 familles dans 20 classes et 283 recherches en dehors de la construction. Un renommage dans le Designer peut laisser une rangée vide sans erreur visible. Le contrôle des liaisons `BindWidget` ne couvre pas ces recherches.

Quatre onglets peuvent demander quatre fonctions `HandleTab0` à `HandleTab3`. Le premier relevé donne environ 1,1 Mo pour `WBP_CollectionView` et 0,9 Mo pour `WBP_AnimalPage`. Ces tailles signalent l’ampleur de la duplication et ne mesurent pas son coût à l’exécution.

**Proposition.** Commencer par la collection et la fiche de l’animal. Réutiliser le modèle de `WBP_ToolTile`, `WBP_LensTile` et `WBP_SpeciesCell` avec une rangée qui reçoit ses données et son identifiant. En attendant, ajouter une validation des noms requis. Tester les listes vides, complètes et réordonnées.

[EvoUserWidget.h L88–92](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoUserWidget.h#L88-L92) · [EvoAnimalPageWidget.cpp L43–54](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoAnimalPageWidget.cpp#L43-L54) · [EvoBookWidget.h L65–73](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoBookWidget.h#L65-L73)

<a id="c6"></a>

### 6. Donner un rôle explicite au texte et aux surfaces

`RefreshContrast` identifie le rôle des couleurs en les comparant au style. Pour retrouver la transparence d’une surface au retour au mode normal, il encode l’opacité initiale dans les décimales de la nouvelle. Le mode grand texte ajoute deux points aux polices parcourues. Une simple retouche de couleur peut faire sortir un élément de ces règles.

**Proposition.** Créer des composants réutilisables de texte et de surface avec un rôle explicite, par exemple titre, légende, danger ou vitre. Relire le style lors du changement de préférence. Vérifier deux allers-retours entre les modes, la restauration exacte de l’opacité, les libellés longs, les débordements et la lisibilité à plusieurs résolutions.

[EvoUserWidget.cpp L40–63](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoUserWidget.cpp#L40-L63) · [EvoUserWidget.cpp L64–102](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoUserWidget.cpp#L64-L102)

<a id="c7"></a>

### 7. Répartir les responsabilités du HUD

Le premier audit dénombre 1 467 lignes dans `UEvoHUDWidget`. `Arrange` utilise de nombreuses coordonnées fixes, dont 108, 150, 218, 390 et 430. `BlocksPlanetAt` recalcule ce qui intercepte la souris et `UpdateTip` gère les infobulles. Le rapport relève dix pages construites avec le HUD et 25 widgets dotés de leur propre `NativeTick`. Leur coût réel dépend de leur présence, de leur visibilité et de la cadence de mise à jour.

**Proposition.** Mesurer l’ouverture du HUD et la consommation mémoire. Construire une première page à son ouverture et comparer le démarrage au délai du premier clic. Utiliser ensuite les conteneurs UMG, les superpositions et les événements pour les éléments peu changeants. Vérifier qu’aucun geste de planète ne passe à travers une page. Conserver les mises à jour régulières utiles aux valeurs biologiques qui évoluent en permanence.

Common UI devient particulièrement pertinent pour les couches d’écrans, le retour arrière et la répartition des entrées entre le jeu et les menus. Le choix de navigation du [point 9](#c9) oriente cet investissement.

[EvoHUDWidget.cpp L638–660](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoHUDWidget.cpp#L638-L660) · [EvoHUDWidget.cpp L756–782](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoHUDWidget.cpp#L756-L782) · [EvoHUDWidget.cpp L1377–1404](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoHUDWidget.cpp#L1377-L1404)

<a id="c8"></a>

### 8. Aligner les touches affichées et les actions réelles

`UEvoOptions` applique de l’extérieur certains réglages de `UGameUserSettings`. `EvoKeys` conserve ses propres valeurs par défaut alors que `UEvoInputConfig` renvoie aussi à l’asset Enhanced Input. Une touche modifiée uniquement dans l’asset peut donc fonctionner en jeu tout en restant annoncée sous son ancien libellé.

**Correction immédiate.** Lire l’affectation effective pour le texte, les infobulles et la réinitialisation. Modifier un raccourci dans l’asset, le redéfinir en jeu, relancer et restaurer les valeurs par défaut. Les indications et l’action doivent toujours coïncider.

**Avant publication.** Étudier, comme dans Lyra, une sous-classe de `UGameUserSettings` et l’emploi de `UEnhancedInputUserSettings`. Séparer les préférences propres à Evolution de celles gérées par le moteur. Prévoir la migration des valeurs existantes si leur format change.

[EvoOptions.cpp L35–56](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoOptions.cpp#L35-L56) · [EvoInputConfig.h L12–24](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoInputConfig.h#L12-L24) · [EvoKeys.cpp L11–40](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoKeys.cpp#L11-L40)

<a id="c9"></a>

### 9. Décider de la navigation au clavier et à la manette

Les boutons générés par `Press` ont `IsFocusable` à faux pour laisser Échap, Espace et les flèches au jeu. Ce choix favorise la souris et limite la navigation standard dans les menus au clavier ou à la manette. Les raccourcis du jeu restent un sujet distinct.

**Décision de produit.** Si une navigation complète est prévue, définir le focus initial, les déplacements, le retour arrière et la restauration du focus avant de construire d’autres pages. Tester le chemin du menu principal à la reprise puis au retour au menu sans souris. Si la souris reste le périphérique cible, le HUD actuel peut évoluer progressivement.

[EvoGlass.h L108–119](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGlass.h#L108-L119) · [EvoInputConfig.h L26–42](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoInputConfig.h#L26-L42)

## Architecture, tests et rendu

<a id="c10"></a>

### 10. Séparer le modèle de simulation du service Unreal

Les aperçus et les globes de « Mes planètes » créent un `UEvoSimulationSubsystem` à la main dans le paquet temporaire, hors du cycle ordinaire d’un sous-système de monde. Un mode d’aperçu adapte son comportement. Le premier audit relève aussi un en-tête de 1 406 lignes inclus par 123 fichiers. Cette concentration rend les changements coûteux à compiler et à vérifier.

**Proposition.** Extraire progressivement l’état, l’initialisation et le calcul d’un pas dans un modèle utilisé à la fois par l’aperçu et le jeu. Laisser au service Unreal le cycle de vie, les notifications et les liens au monde. Contrôler les accès aux objets Unreal et au fil du jeu avant toute exécution parallèle. Coordonner ce découpage avec l’étape 2 du plan existant. Comparer les résultats à graine, configuration et nombre de pas identiques.

[EvoPlanetPreview.cpp L31–44](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Planet/EvoPlanetPreview.cpp#L31-L44) · [EvoFaceSubsystem.cpp L110–123](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoFaceSubsystem.cpp#L110-L123) · [EvoSimulationSubsystem.cpp L474–506](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationSubsystem.cpp#L474-L506) · [Étude du parallélisme L80–85](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Docs/PLAN_FIL_SIMULATION.md#L80-L85)

<a id="c11"></a>

### 11. Remplacer les contrôles maison par des tests Unreal

Les 164 fichiers de `Tools/Scripts` contiennent aussi des mesures, captures et mises en place. Parmi les 143 commandes internes, 28 commencent par `evo.Test` et cinq autres contrôlent un résultat sous un nom `evo.Check…`, hors `evo.Checksum`. Le nom seul ne garantit aucune assertion. L’audit initial estime le code de contrôle à environ 15 200 lignes. Les commandes de console ne sont pas découvertes comme tests par le panneau Automation.

Le mode scripté modifie la recherche et la sauvegarde à la fermeture. Un test de reprise peut ainsi contourner la règle qu’il veut vérifier. PowerShell interprète aussi le journal, avec le [risque de faux succès du point 17](#c17).

**Décision.** [Réécrire les comportements utiles en dernier](#dernier-chantier). Les résultats par graine et les anciennes sauvegardes ont une valeur indépendante de leur lanceur. La migration ne consiste pas à appeler les 164 fichiers depuis Unreal.

[ChecksParallel.ps1 L13–38](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/ChecksParallel.ps1#L13-L38) · [EvoSimulationResearch.cpp L25–34](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationResearch.cpp#L25-L34) · [EvoGameMode.cpp L115–125](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameMode.cpp#L115-L125) · [EvoDevSubsystem.cpp L75–87](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L75-L87)

<a id="c12"></a>

### 12. Réduire les dépendances du jeu envers l’interface

Le projet distingue bien un module d’exécution et un module d’éditeur. Les quelque 90 000 lignes du jeu estimées par le premier audit partagent toutefois le même module d’exécution. Des composants de `Save`, `Narrative`, `Creatures` et `Powers` incluent des en-têtes de `UI` pour les noms, les textes, le style ou le classement des outils.

**Proposition.** Extraire les types et services partagés vers des composants indépendants de l’interface, puis faire consommer les données du jeu par la présentation. Conserver le découpage par dossiers décidé dans la feuille de route. Un changement de modules nécessiterait un nouvel arbitrage. Contrôler le graphe des dépendances et la compilation de chaque cible à chaque étape.

[evolution.Build.cs L5–28](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/evolution.Build.cs#L5-L28) · [EvoPlanetSubsystem.cpp L18–24](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoPlanetSubsystem.cpp#L18-L24) · [EvoDirectorSubsystem.cpp L8–13](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Narrative/EvoDirectorSubsystem.cpp#L8-L13) · [EvoPortraitSubsystem.cpp L6–11](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Creatures/EvoPortraitSubsystem.cpp#L6-L11) · [EvoPowerDefinition.h L5–11](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerDefinition.h#L5-L11)

<a id="c13"></a>

### 13. Surveiller quatre dépendances au fonctionnement interne du moteur

| Zone | Mécanisme actuel | Contrôle à chaque montée de version |
|---|---|---|
| Géométrie procédurale | Accès par réflexion à un champ privé de `UProceduralMeshComponent` pour écarter la géométrie générée lors de la sérialisation. | Vérifier la présence et le type du champ, la taille du fichier sauvegardé et la reconstruction du relief. Essayer `UDynamicMeshComponent` sur un cas isolé. |
| Couleurs du terrain | Certaines mises à jour évitent de renvoyer la transformation au rendu pour limiter le recalcul des ombres. | Tester une rotation, une modification de relief et une recoloration. Évaluer `FastNotifyColorsUpdated()` à charge comparable. |
| Corps immobiles | Remplissage direct des tampons graphiques du maillage. Le commentaire du code annonce un gain d’un facteur dix. | Isoler cette optimisation, mesurer le gain et vérifier la durée de vie des ressources sur les configurations graphiques ciblées. |
| Sauvegarde | `SaveGameToMemory` est appelé depuis une tâche de fond sur un objet préparé par le fil du jeu. | Revoir les garanties de la version d’Unreal et les champs sérialisés. Tester les collectes mémoire, la fermeture et les écritures successives. |

L’absence de références d’objets dans les données, rapportée par l’audit d’origine, ne garantit pas à elle seule que tous les chemins de sérialisation sont utilisables hors du fil principal. Vérifier aussi la durée de vie de l’objet et les accès concurrents. Si les garanties restent insuffisantes, comparer une sérialisation sur le fil du jeu suivie de la compression et de l’écriture en arrière-plan.

**Critère de choix.** Garder les optimisations dont les gains sont établis et dont les risques sont couverts. Mesurer la variante avec maillage dynamique avant de remplacer le terrain.

[EvoGeneratedMeshComponent.cpp L8–31](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Planet/EvoGeneratedMeshComponent.cpp#L8-L31) · [EvoPlanetTerrainComponent.cpp L651–665](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Planet/EvoPlanetTerrainComponent.cpp#L651-L665) · [EvoStillBody.cpp L378–402](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Creatures/EvoStillBody.cpp#L378-L402) · [EvoPlanetSubsystem.cpp L173–207](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoPlanetSubsystem.cpp#L173-L207)

<a id="c14"></a>

### 14. Faciliter la création des effets et des matériaux

L’audit initial relève des particules de pouvoirs, de cellules et de comportements mises à jour par le processeur, 21 matériaux générés avec 34 blocs de code graphique personnalisé et 17 dégradés d’interface calculés en C++. Ces approches limitent les réglages visuels hors du code. Certaines expressions personnalisées peuvent aussi restreindre les optimisations du compilateur de matériaux.

**Proposition.** Pendant la refonte 3D, créer un nouvel effet dans Niagara, privilégier les nœuds de matériau courants quand ils expriment le calcul et essayer un matériau d’interface paramétrable pour les dégradés. Comparer le temps processeur, le temps graphique et le travail d’édition avant d’étendre la solution. Conserver les effets existants dont le coût et le rendu conviennent.

[EvoPowerEffect.cpp L125–164](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerEffect.cpp#L125-L164) · [EvoMaterialBuilder.cpp L115–128](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoMaterialBuilder.cpp#L115-L128) · [EvoMaterialBuilder.cpp L236–247](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoMaterialBuilder.cpp#L236-L247) · [EvoPageWidget.cpp L79–102](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoPageWidget.cpp#L79-L102)

<a id="c15"></a>

### 15. Ajouter des diagnostics aux bons endroits

Le premier audit dénombre deux contrôles `ensure` ou `check` dans le module du jeu et environ 390 retours silencieux face à une valeur absente. Une absence peut être un cas normal, par exemple pour un widget facultatif. Réserver les diagnostics aux invariants rompus, aux ressources obligatoires manquantes et aux erreurs de migration. Donner le contexte utile sans répéter le même message à chaque image.

**Mesure.** Le premier audit suggère une vingtaine de repères `TRACE_CPUPROFILER_EVENT_SCOPE` pour relier les phases principales aux traces Unreal Insights. Mesurer avec Unreal Insights et sauvegarder une trace. Garder les compteurs métier utiles. Évaluer le retrait de `evo.StepSamples` si les traces couvrent ses usages. Le [plan de mesure](#mesures) distingue déjà les coûts par minute, par pas et par image.

**Entretien courant.** Revoir les réglages Common UI alors que le plugin n’est pas déclaré dans le projet, compléter le nom et la version du jeu et vérifier l’origine des trois en-têtes de copyright signalés avant toute modification. Le premier relevé mentionne des lignes d’interface atteignant 485 caractères. Appliquer les conventions de lisibilité d’Epic au code touché.

[DefaultGame.ini L3–13](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Config/DefaultGame.ini#L3-L13) · [evolution.uproject L1–14](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/evolution.uproject#L1-L14) · [EvoWitness.cpp L185–225](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoWitness.cpp#L185-L225) · [EvoFrameBench.cpp L83–92](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoFrameBench.cpp#L83-L92)

<a id="sauvegardes"></a>

## Sauvegardes et continuité des parties

<a id="c16"></a>

### 16. Attendre la confirmation de la restauration d’une planète

**Restauration depuis la corbeille.** Le stockage écrit d’abord l’index avant de retirer des fichiers, ce qui protège contre une suppression prématurée. En revanche, `Restore` annonce son succès dès la mise en file de l’écriture. Si celle-ci échoue et qu’aucune autre écriture ne réussit avant la fermeture, l’ancien état « corbeille » peut réapparaître au démarrage et rester soumis à l’expiration. Simuler l’échec du seul index sur un jeu de données jetable, fermer et redémarrer. Afficher l’échec ou confirmer après écriture effective. Cette lacune ne remet pas en cause tout le format des moments.

[EvoPlanetSubsystem.cpp L382–395](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoPlanetSubsystem.cpp#L382-L395) · [EvoPlanetSubsystem.cpp L682–692](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoPlanetSubsystem.cpp#L682-L692) · [EvoPlanetSubsystem.cpp L935–951](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoPlanetSubsystem.cpp#L935-L951)

<a id="c20"></a>

### 20. Une météorite déjà payée peut disparaître

**Code · priorité haute.** La définition générée donne à la météorite un coût de 40 et un délai de 1,6 seconde. Le clic confirmé ajoute une entrée dans `PendingImpacts`, puis le jeu débite le coût applicable. Le cratère vient plus tard. La capture conserve l’énergie et les piles d’annulation. À la reprise, l’initialisation vide les impacts en attente. La condition qui autorise une sauvegarde ne vérifie pas cette file.

Le cas intéressant est un défi où le joueur paie le pouvoir. Une sauvegarde qui tombe dans cet intervalle peut conserver la dépense et perdre le cratère. La sauvegarde automatique à la fermeture mérite un essai à part, car le mode scripté la désactive.

**Essai décisif.** Dans une partie où l’enregistrement est permis, lancer la météorite et capturer après 0,8 seconde. Recharger deux fois la même capture dans deux essais indépendants. Chacun doit produire un impact unique sans deuxième débit. Répéter après l’impact et avec deux météorites. Neutraliser la régénération ou la soustraire pour contrôler le solde. Conserver l’identifiant du pouvoir, la cible et le temps restant permet de respecter le délai réel choisi pour l’animation.

[EvoGameplayDataBuilder.cpp L1362–1369](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp#L1362-L1369) · [EvoPowerSubsystem.cpp L367–393](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L367-L393) · [EvoPowerSubsystem.cpp L308–322](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L308-L322) · [EvoSaveSubsystem.cpp L64–86](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoSaveSubsystem.cpp#L64-L86) · [EvoSaveSubsystem.cpp L104–116](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoSaveSubsystem.cpp#L104-L116) · [EvoPowerSubsystem.cpp L70–82](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L70-L82) · [EvoPlanetSubsystem.cpp L507–511](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoPlanetSubsystem.cpp#L507-L511) · [EvoGameMode.cpp L115–125](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameMode.cpp#L115-L125)

<a id="c21"></a>

### 21. Le droit d’annuler un relief peut changer après reprise

**Code · priorité haute dans les défis.** Hors édition libre, l’annulation dépend d’une fenêtre de dix secondes. Les cellules, le relief et le remboursement sont sérialisés. Le champ `Time` qui date le geste n’est pas une `UPROPERTY`. Les piles restaurées sont simplement recopiées et l’annulation consulte l’heure du monde courant. Même enregistrée telle quelle, l’heure absolue d’un autre monde ne conviendrait pas.

Un geste expiré peut redevenir annulable juste après l’ouverture d’une carte. Un geste encore valide peut aussi être refusé sur un monde déjà ancien. L’annulation rend de l’énergie, ce qui affecte le défi.

**Essai.** Capturer à 2 puis 12 secondes du geste. Avec une règle où la fermeture suspend le délai, la première capture doit laisser environ 8 secondes et la seconde aucune. Répéter après changement de carte. Décider explicitement du traitement des anciennes sauvegardes dépourvues de durée.

[EvoWorldEditTypes.h L76–95](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoWorldEditTypes.h#L76-L95) · [EvoPowerSubsystem.h L149–165](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.h#L149-L165) · [EvoPowerSubsystem.cpp L360–365](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L360-L365) · [EvoPowerSubsystem.cpp L570–582](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L570-L582) · [EvoPowerSubsystem.cpp L609–620](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L609-L620) · [EvoGameplayDataBuilder.cpp L2155–2162](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp#L2155-L2162)

<a id="c22"></a>

### 22. Des génomes historiques échappent à la migration

**Code · priorité haute avant de modifier les gènes.** Une migration remet les gènes et les modules dans l’ordre actuel à partir de leurs identifiants. Elle traite les créatures, les fondateurs, les spécimens et les moyennes. Deux autres séries conservent aussi un génome complet, les changements de forme `Life.BodyChanges` et les jalons `Life.Milestones`. Elles ne sont pas parcourues. Le chargement reprend ensuite `Snapshot.Life` directement.

Si « taille » et « vision » changent de position, le descendant vivant peut être correctement converti alors que le témoin historique garde les deux anciennes positions. Le risque existe dès qu’un lecteur interprète ces valeurs dans le nouvel ordre. L’affichage actuel de chaque écran reste à vérifier.

**Pourquoi le test peut passer.** `evo.SaveRemapped` utilise la fonction de migration elle-même pour inverser l’ordre avant de le rétablir au chargement. Un champ ignoré deux fois peut terminer exactement comme il a commencé.

**Essai indépendant.** Partir d’un fichier produit par une ancienne configuration, avec un jalon et un changement de forme connus. Inverser deux gènes aux valeurs distinctes et en ajouter un dans la nouvelle configuration. Comparer les valeurs **par identifiant** chez le vivant, l’ancêtre et le témoin, puis sauvegarder et rouvrir. Corriger à la fois le parcours et l’objet effectivement affecté à `Life`.

[EvoLifeTypes.h L60–75](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoLifeTypes.h#L60-L75) · [EvoLifeTypes.h L93–119](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoLifeTypes.h#L93-L119) · [EvoSimulationStats.cpp L942–995](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L942-L995) · [EvoSimulationStats.cpp L1358–1375](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L1358-L1375) · [EvoSimulationStats.cpp L1534–1539](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L1534-L1539) · [EvoDevSubsystem.cpp L353–379](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L353-L379)

<a id="c26"></a>

### 26. Un très petit écart reproductible sur les mutations

**Calcul · faible effet attendu, excellent test de reprise.** La décroissance teste le seuil de 0,01 avant la multiplication. Avec la demi-vie de 60 secondes et un calcul climatique de 0,3 seconde, un bonus de 0,01001 devient environ **0,00997537**. En continu, ce reste subsiste jusqu’au prochain calcul des facteurs. À la reprise, la couche est recopiée puis `UpdateFactors(0)` repasse le seuil et donne **0** sans faire avancer le temps.

Avec un bonus initial de 2,5 et sans autre intervention, la formule isolée atteint cette fenêtre au 1 594ᵉ calcul, vers 478,2 secondes. Une naissance intercalée peut lire une autre échelle de mutation. Cela ne prouve pas qu’un animal différent naîtra. Je séparerais la reconstruction des données dérivées de l’avancement des effets temporaires. Un temps écoulé nul doit préserver les bonus enregistrés.

[EvoSimulationClimate.cpp L252–256](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationClimate.cpp#L252-L256) · [EvoSimulationStats.cpp L1310–1316](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L1310-L1316) · [EvoSimulationStats.cpp L1352–1356](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L1352-L1356) · [EvoSimulationCreatures.cpp L1508–1532](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L1508-L1532) · [EvoGameplayDataBuilder.cpp L1329–1332](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp#L1329-L1332)

<a id="c27"></a>

### 27. Le récit peut diverger alors que les animaux restent identiques

**Code · décision de conception.** Le chargement reprend les échéances des statistiques, de l’historique et de la spéciation. Il redémarre volontairement la mesure de sélection. Avec une fenêtre de 60 secondes et une sauvegarde à la seconde 59, le prochain bilan peut passer d’environ 60 à 119 secondes. Or le bilan nourrit des événements.

Je conserverais cette simplification si une mesure partielle peut être abandonnée. Si la promesse est de retrouver aussi le même récit, il faut garder les cumuls et l’échéance. Deux contrôles séparés permettent de distinguer immédiatement une différence de récit d’une différence biologique.

[EvoSimulationStats.cpp L1283–1292](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L1283-L1292) · [EvoSimulationStats.cpp L1584–1590](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L1584-L1590) · [EvoSimulationConfig.h L625–629](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationConfig.h#L625-L629) · [EvoSimulationStats.cpp L602–624](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L602-L624) · [EvoSimulationEvents.cpp L422–487](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationEvents.cpp#L422-L487)

<a id="temps"></a>

## Horloges, climat et récompenses

<a id="c23"></a>

### 23. Quand débute le refroidissement du monde standard ?

**Code · risque de divergence à reproduire.** Le pas fixe et le budget de calcul par image sont de bons choix. Quand la machine ralentit, le jeu limite le retard accumulé. Pour comparer deux exécutions, il faut donc les arrêter au même **numéro de pas**.

Dans le scénario standard généré, une espèce doit atteindre 300 individus. L’objectif suivant impose une dérive de −1,6 °C par minute. La vérification parcourt les animaux vivants, mais son déclenchement vient du `Tick` des objectifs toutes les 0,25 seconde du monde Unreal. Si la vitesse effective atteint ×100, environ 25 secondes simulées peuvent séparer deux lectures. Le budget par image et la cadence réelle modifient cet intervalle.

Imaginons qu’après la durée minimale d’activation, une espèce passe de 299 à 300 puis revienne à 299. Une lecture pendant ce bref passage peut déclencher le froid et la récompense. Une autre peut le manquer. Les défis disposent déjà d’un autre mécanisme, lié aux statistiques de la simulation. Les bancs de référence exécutent quant à eux des blocs de 60 secondes sans laisser le monde Unreal intercaler ses mises à jour normales.

**Je choisirais une règle explicite.** Si « atteindre » suffit, détecter le franchissement à la fin de chaque pas, à partir d’un compteur fiable. Si la population doit se maintenir, demander une durée simulée précise et la sauvegarder. L’interface peut continuer à rafraîchir le texte quatre fois par seconde.

**Essai.** Rejouer le même franchissement à 30, 60 et 120 images/s, à ×1 puis ×100. Ajouter un passage sous budget contraint et une reprise juste avant le seuil. Contrôler le pas de validation, le premier changement de dérive, le versement unique de la récompense et la population aux pas suivants. Exécuter un témoin avec recherche active, explicitement demandée dans les scripts.

[EvoSimulationSubsystem.cpp L422–485](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationSubsystem.cpp#L422-L485) · [EvoObjectiveSubsystem.cpp L44–61](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Objectives/EvoObjectiveSubsystem.cpp#L44-L61) · [EvoObjectiveSubsystem.cpp L123–181](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Objectives/EvoObjectiveSubsystem.cpp#L123-L181) · [EvoObjective.cpp L25–43](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Objectives/EvoObjective.cpp#L25-L43) · [EvoGameplayDataBuilder.cpp L2073–2088](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp#L2073-L2088) · [EvoDevSubsystem.cpp L1940–1982](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L1940-L1982) · [EvoSimulationResearch.cpp L25–34](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationResearch.cpp#L25-L34)

<a id="c24"></a>

### 24. Glaciation commence avec une partie de la dérive déjà appliquée

**Calcul · conséquence certaine avec les valeurs lues.** Le démarrage met le compteur et la dérive à zéro, active la dérive du niveau et stabilise ensuite le climat. Chaque itération de stabilisation réutilise la mise à jour qui avance aussi le refroidissement.

| Valeur par défaut ou générée | Résultat |
|---|---:|
| 4 itérations × 3 × 4 secondes de réponse de l’humidité | 48 s |
| 48 s × −0,9 °C / 60 s | **−0,72 °C** |
| Temps de partie indiqué à cette étape | 0 s |

C’est la dérive globale accumulée. La température locale dépend aussi du relief et des autres composantes du climat. Le couplage gênant est qu’un réglage d’humidité modifie le départ du défi. Si cette avance est voulue, je l’inscrirais dans le niveau. Sinon je neutraliserais la dérive pendant la stabilisation, puis je vérifierais le climat initial et les stocks de végétation sur la graine 64352. Remettre seulement le compteur à zéro après coup laisserait des effets déjà calculés.

[EvoSimulationSubsystem.cpp L341–365](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationSubsystem.cpp#L341-L365) · [EvoSimulationClimate.cpp L126–156](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationClimate.cpp#L126-L156) · [EvoSimulationConfig.h L295–298](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationConfig.h#L295-L298) · [EvoGameplayDataBuilder.cpp L2207–2224](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp#L2207-L2224)

<a id="c25"></a>

### 25. La récompense de biodiversité dépend de la fréquence de lecture

**Code · à tester dans les défis.** À partir de dix secondes cumulées, le nombre d’espèces comptabilisées à la fin de l’intervalle est appliqué à toute sa durée. La reprise remet le compteur à zéro. Un essai automatisé de défi appelle la régénération par minute. Si une nouvelle espèce atteint le seuil d’effectif juste avant la fin d’une minute, ces cadences peuvent donner des soldes différents.

À taux de 1 par espèce et par minute, sans plafond ni dépense, cinq intervalles à une espèce puis un à deux espèces donnent 7/6 d’unité. Une lecture unique à deux espèces donne 2 unités. Je fixerais les dates de versement sur la planète et conserverais le reliquat. Vérifier une reprise à neuf secondes et un versement au voisinage d’une extinction.

[EvoPowerSubsystem.cpp L276–306](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L276-L306) · [EvoPowerSubsystem.cpp L75–82](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Powers/EvoPowerSubsystem.cpp#L75-L82) · [EvoSetupTests.cpp L345–351](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoSetupTests.cpp#L345-L351) · [EvoGameplayDataBuilder.cpp L2157–2162](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolutionEditor/Private/EvoGameplayDataBuilder.cpp#L2157-L2162)

<a id="genetique"></a>

## Génétique et écologie avant 7F

### Quelle dépense la régulation thermique doit-elle justifier ?

Le suivi du projet place la question thermique avant les organes sensoriels. Les expériences publiées pour le passage de 0,60 à 0,90 donnent des résultats défavorables dans le froid avec chasseur sur les deux lots de graines, −0,30 et −0,41. La « sobriété » est déjà favorable en milieu doux et pauvre. Je préserverais ce résultat pendant le réglage de l’autre voie.

**Calcul.** Prenons un animal sans abri, à 6 °C sous sa limite basse de confort, avec les paramètres par défaut. La fraction de froid vaut 0,5. Les valeurs d’entretien ci-dessous s’ajoutent au métabolisme de base.

| Régulation | Activité | Entretien supplémentaire | Multiplicateur du stress de froid |
|---:|---:|---:|---:|
| 0,10 | 73 % | −24 % | 1,32 |
| 0,60 | 88 % | +6 % | 0,92 |
| 0,90 | 97 % | +24 % | 0,68 |

Le passage de 0,60 à 0,90 achète **9 points d’activité contre 18 % du métabolisme de base**. Pour compenser ce seul surcoût en mangeant, si le débit alimentaire avant ralentissement vaut R et le métabolisme de base B, il faut que `0,09 × R > 0,18 × B`, donc **R > 2 × B**. Ce seuil simplifié suppose une alimentation continue, sans compétition ni limite de stock et des multiplicateurs généraux unitaires. Les gains de survie, le stress, les déplacements et la chasse changent le bilan complet.

**Mon expérimentation prioritaire.** Relever, pour chaque animal, le temps réellement passé au froid et le temps passé à manger, le gain d’énergie, l’entretien, les dégâts et le nombre de descendants viables. Comparer à ressources identiques avec puis sans prédateur. Si le gain d’activité est rarement utilisable, augmenter le ralentissement peut aggraver la situation des moins régulés sans créer une niche durable pour les autres. Ne modifier qu’un coefficient à la fois. Garder les lots historiques pour la comparaison et réserver de nouvelles graines pour confirmer la décision.

[Archives du suivi L7–13](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Docs/PHASE_7_SUIVI.md#L7-L13) · [Archives du milieu L325–352](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Docs/PHASE_7_MONDE.md#L325-L352) · [EvoWorldFields.h L493–526](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoWorldFields.h#L493-L526) · [EvoSimulationFields.cpp L611–628](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationFields.cpp#L611-L628) · [EvoSimulationCreatures.cpp L642–648](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L642-L648) · [EvoSimulationCreatures.cpp L772–785](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L772-L785) · [paths_warmth.txt L1–17](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Scripts/paths_warmth.txt#L1-L17)

<a id="c28"></a>

### 28. Une source de chaleur soulage-t-elle les dégâts de froid ?

**Code · arbitrage de conception.** Le ressenti reçoit la chaleur locale, le vent, la pluie et le soleil. Il pilote l’activité et l’entretien. Le calcul du stress et des dégâts lit la température du facteur environnemental, modulée par la régulation et l’abri. À température de l’air, animal et abri constants, relever uniquement le ressenti peut donc rendre un animal plus actif tout en lui laissant les mêmes dégâts directs de froid.

Le document de la phase 7E indique un effet immédiat sur le stress. Le champ de ressenti est normalement actualisé tous les trois pas. Le test d’édition force son recalcul juste après la pose. Il vérifie bien le supplément de 12 °C mais ne démontre ni le délai réel ni l’effet sur la santé.

**Décision à prendre.** Si une source est un refuge contre le froid, tester aussi les dégâts. Si elle aide uniquement l’activité et le coût de chauffage, l’annoncer au joueur. Faire la mesure en pause, puis après un et trois pas, sans appel de rafraîchissement réservé aux tests.

[EvoSimulationFields.cpp L214–221](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationFields.cpp#L214-L221) · [EvoSimulationFields.cpp L544–556](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationFields.cpp#L544-L556) · [EvoSimulationFields.cpp L591–604](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationFields.cpp#L591-L604) · [EvoSimulationCreatures.cpp L240–254](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L240-L254) · [EvoSimulationCreatures.cpp L272–305](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L272-L305) · [EvoSimulationSubsystem.cpp L1541–1549](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationSubsystem.cpp#L1541-L1549) · [EvoEditionTests.cpp L611–620](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoEditionTests.cpp#L611-L620) · [Archives du milieu L287–289](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Docs/PHASE_7_MONDE.md#L287-L289) · [EvoWorldFields.h L446–453](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoWorldFields.h#L446-L453)

<a id="c29"></a>

### 29. Les descendants qui n’entrent jamais dans la population

**Code · effet statistique à mesurer.** La recombinaison et les mutations sont distinctes de la sélection. Un filtre supplémentaire intervient avant la naissance. Quand le coût de la portée, calculé à partir de la masse moyenne des jeunes, dépasse le budget parental, le jeu réduit la portée et tire de nouveaux génomes. Les génomes écartés ne figurent pas dans les conceptions comptées. Puis, une fois le coût payé, la viabilité, la place locale et le plafond global peuvent encore limiter les naissances.

Ce mécanisme peut favoriser certains gabarits avant leur première interaction avec le milieu. Son ampleur reste inconnue. Je compterais séparément les tirages refusés pour coût, les conceptions retenues, les échecs de développement, les places introuvables, les jeunes écartés par le plafond et les naissances. Comparer des parents proches du seuil énergétique avec des parents bien nourris. Les compteurs de diagnostic doivent s’abstenir de tout tirage aléatoire supplémentaire.

[EvoGenomeConfig.cpp L818–886](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Genetics/EvoGenomeConfig.cpp#L818-L886) · [EvoGenomeConfig.cpp L1059–1106](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Genetics/EvoGenomeConfig.cpp#L1059-L1106) · [EvoSimulationCreatures.cpp L1512–1547](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L1512-L1547) · [EvoSimulationCreatures.cpp L1555–1609](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L1555-L1609)

<a id="c30"></a>

### 30. Un hybride reste-t-il un obstacle après la mort d’un parent ?

**Code · différence avec la règle écrite.** Sur terrain continu, la feuille de route indique qu’un seul hybride vivant empêche la séparation. Dans le mode strict par défaut, le code retrouve les deux parents dans la table des membres du groupe actuel. Lorsqu’un parent en sort, le test ne peut plus reconnaître cette preuve d’hybridation. Le contrôle distinct des voisins compatibles peut toujours empêcher la séparation.

**Essai.** Préparer deux groupes sans voisins compatibles, avec un hybride vivant et deux parents identifiables. Retirer un parent, conserver les autres critères de séparation et relever la raison de la décision. Soit la règle porte sur les familles encore observables et il faut la nommer ainsi, soit il faut conserver assez d’information pour évaluer un parent absent. Une simple étiquette de groupe à la naissance serait fragile si les groupes sont recalculés différemment plus tard.

[ROADMAP.md L28](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/ROADMAP.md#L28) · [EvoSimulationConfig.h L567–571](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationConfig.h#L567-L571) · [EvoSimulationStats.cpp L456–505](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L456-L505)

<a id="parcours"></a>

## Trois parcours du joueur à tester

<a id="c31"></a>

### 31. « Premier jour » dépend de l’écran de chargement

**Code · anomalie conditionnelle.** Pour une autre planète, le jeu demande son dernier moment afin de récupérer le modèle initial. Le drapeau « premier jour » est posé après l’appel à `TravelTo`. Avec l’écran normal, le traitement différé de `HoldRead` a le temps de voir ce drapeau. Si l’écran ne peut pas être créé, le chemin direct prépare aussitôt la sauvegarde du dernier moment et demande le changement de carte. Il ne passe pas par la branche qui reconstruit le premier jour.

**Essai.** Depuis la planète A, demander le premier jour de B, qui possède déjà une longue histoire. Forcer l’absence de la classe du widget dans une configuration de développement. Vérifier la graine, le relief d’origine et un temps de partie proche de zéro. Comparer au chemin normal. L’action sur la planète déjà ouverte utilise une autre fonction.

Je transmettrais le type de voyage dès l’entrée et ferais traiter la préparation par la même fonction avec ou sans écran. De même, si `LoadModel` échoue au départ d’une nouvelle partie, signaler le refus avant de charger la carte. Actuellement sa valeur de retour est ignorée.

[EvoPlayerController.cpp L1001–1012](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoPlayerController.cpp#L1001-L1012) · [EvoGameInstance.cpp L80–88](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameInstance.cpp#L80-L88) · [EvoGameInstance.cpp L104–125](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameInstance.cpp#L104-L125) · [EvoGameInstance.cpp L135–162](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameInstance.cpp#L135-L162) · [EvoLoadingWidget.cpp L124–151](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoLoadingWidget.cpp#L124-L151) · [EvoGameMode.cpp L62–87](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameMode.cpp#L62-L87) · [EvoGameInstance.cpp L42–50](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Core/EvoGameInstance.cpp#L42-L50) · [EvoSaveSubsystem.cpp L179–185](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoSaveSubsystem.cpp#L179-L185)

<a id="c32"></a>

### 32. Un record existe, mais « Votre meilleur résultat ici » peut rester vide

**Code · désaccord entre écriture et lecture.** Prendre une planète créée avec les curseurs, l’enregistrer comme modèle, lancer une partie avec ce modèle et retrouver ce même départ. En jeu, le modèle conserve `bOwnPlanet`. La clé écrite additionne l’empreinte du modèle et celle des paramètres des curseurs. Le menu utilise l’empreinte du modèle seule. Celle des paramètres vaut au moins 1. Les clés diffèrent donc pour ce cas, même à graine et options identiques. La comparaison exige leur égalité.

**Correction ciblée.** Employer la même fonction de calcul de la clé au moment de lister et d’enregistrer. Tester les quatre cas, monde standard, curseurs seuls, modèle simple et modèle issu des curseurs. Préserver la lecture des records existants. Séparément, décider si deux modèles de même relief mais de fertilité différente doivent partager un record. La fertilité est restaurée sans entrer dans l’empreinte du modèle.

[EvoSimulationSubsystem.cpp L199–247](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationSubsystem.cpp#L199-L247) · [EvoSimulationSubsystem.cpp L298–338](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationSubsystem.cpp#L298-L338) · [EvoGameSetup.h L56–65](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoGameSetup.h#L56-L65) · [EvoSaveSubsystem.cpp L138–147](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoSaveSubsystem.cpp#L138-L147) · [EvoSaveSubsystem.cpp L224–233](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoSaveSubsystem.cpp#L224-L233) · [EvoNewWorldPageWidget.cpp L635–644](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoNewWorldPageWidget.cpp#L635-L644) · [EvoRecords.h L71–74](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Save/EvoRecords.h#L71-L74)

<a id="c33"></a>

### 33. L’aperçu d’habitabilité peut mal conseiller le joueur

**Code · approximation.** L’écran « Nouveau monde » crée un animal pour estimer les terres favorables. Il lui donne un génome, un phénotype et un régime. La création réelle calcule également ses capacités, qui contrôlent l’accès à certains habitats. `CouldLive` utilise une estimation du repas et applique le coefficient de l’habitat à la dépense au sol. En jeu, le froid réduit le débit du repas, la manipulation peut coûter de l’énergie et seule la dépense basale reçoit directement ce coefficient.

Je garderais une estimation rapide et la présenterais comme telle. Je partagerais au minimum le calcul des capacités et du bilan sans concurrence. Comparer l’aperçu au bilan d’un seul animal immobile, avec nourriture disponible, au sol, dans un habitat spécialisé et au froid. Mesurer les faux avis favorables et défavorables avant d’alourdir l’aperçu.

[EvoNewWorldPageWidget.cpp L330–357](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoNewWorldPageWidget.cpp#L330-L357) · [EvoNewWorldPageWidget.cpp L620–627](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoNewWorldPageWidget.cpp#L620-L627) · [EvoSimulationCreatures.cpp L428–433](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L428-L433) · [EvoSimulationTypes.h L377–380](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationTypes.h#L377-L380) · [EvoSimulationHabitats.cpp L53–59](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationHabitats.cpp#L53-L59) · [EvoPlaceReading.cpp L272–289](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/UI/EvoPlaceReading.cpp#L272-L289) · [EvoSimulationCreatures.cpp L307–347](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L307-L347) · [EvoSimulationCreatures.cpp L645–648](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L645-L648) · [EvoSimulationCreatures.cpp L772–785](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationCreatures.cpp#L772-L785)

<a id="tests"></a>

## Fiabilité des tests et résultats archivés

<a id="c17"></a>

### 17. Refuser les faux succès

**Dès maintenant**, contrôler les preuves disponibles pour chaque cas attendu. En cas de doute, garder la tâche ouverte. Les assertions et le rapport natifs viendront au [dernier chantier](#dernier-chantier).

- **Bancs.** `CompareBench.ps1` compte les relectures réussies mais écarte `deterministic` du verdict. `Witness.ps1` archive les échecs et la fin de script. `BenchParallel.ps1` contrôle déjà `MISMATCH`. Une sortie anormale, une commande attendue absente ou un journal incomplet doivent bloquer la validation.
- **Scénarios.** Dans `ChecksParallel.ps1`, un premier `PASSED` peut suffire si le processus s’arrête ensuite sans motif d’échec reconnu. Examiner la fin du processus et les verdicts de cette exécution. Lors de la migration, simuler une interruption juste après le premier succès.
- **Anciennes parties.** Les 17 fichiers de V2 à V18 commencent par `GVAS` et les 17 noms figurent dans `saves.txt`. Ce contrôle porte sur l’inventaire et l’en-tête. Le script PowerShell filtre le journal sans imposer une assertion par version. Exiger une ouverture réussie, un monde identifiable, un avancement du temps et une seconde lecture après conversion. La version courante de la simulation est 19.

[CompareBench.ps1 L24–37](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/CompareBench.ps1#L24-L37) · [Witness.ps1 L48–54](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Witness.ps1#L48-L54) · [BenchParallel.ps1 L24–38](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/BenchParallel.ps1#L24-L38) · [ChecksParallel.ps1 L23–38](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/ChecksParallel.ps1#L23-L38) · [TestSaves.ps1 L1–9](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/TestSaves.ps1#L1-L9) · [saves.txt L1–25](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Scripts/saves.txt#L1-L25) · [EvoSimulationTypes.h L1666–1674](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationTypes.h#L1666-L1674)

<a id="c18"></a>

### 18. Localiser la première divergence de simulation

L’empreinte actuelle inclut des éléments du récit, dont le nombre d’événements. Elle compte les emplacements sensoriels sans lire le contenu de chacun. Elle laisse également de côté l’âge, certains délais de décision ou de reproduction et le bonus de mutation. Une égalité finale ne suffit donc pas à établir l’identité de toutes les trajectoires. Une différence peut aussi provenir du journal seul.

Conserver la mesure historique pour comparer les archives. Au dernier chantier, porter les assertions dans trois groupes natifs, **biologie**, **règles de partie** et **récit**. En cas d’écart, retrouver le premier intervalle différent puis afficher l’identifiant de la créature, de la cellule ou de l’événement avec la première valeur différente. Pour valider le contrôle, modifier séparément un sens, un délai et un événement dans trois copies de test. Chaque changement doit être reconnu dans la bonne catégorie.

Pour les futurs organes sensoriels, deux animaux peuvent avoir autant d’emplacements avec des types, positions, hauteurs ou symétries différents. Reprendre les champs déjà comparés par le code d’égalité du graphe corporel. Une modification de ces données doit faire varier le contrôle biologique tout en laissant inchangé celui du récit.

[EvoSimulationStats.cpp L997–1115](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L997-L1115) · [EvoBodyGraph.cpp L63–67](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Genetics/EvoBodyGraph.cpp#L63-L67) · [EvoDevSubsystem.cpp L2160–2168](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L2160-L2168)

<a id="c34"></a>

### 34. Distinguer les compromis génétiques mesurés et documentés

Dans `TestTradeoffs`, une annotation suffit à valider la sociabilité, la prudence et l’agressivité. Dès maintenant, signaler cette limite lorsqu’on présente les résultats. Lors de la migration, séparer les résultats « documenté » et « mesuré ». Pour la prudence, mesurer par exemple les attaques évitées et la nourriture laissée en présence puis en absence de prédateur.

[EvoEvolutionTests.cpp L26–30](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoEvolutionTests.cpp#L26-L30) · [EvoEvolutionTests.cpp L95–123](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoEvolutionTests.cpp#L95-L123)

### Les résultats archivés

**Archive.** J’ai relu les 21 CSV de bancs répartis dans sept lots. Leurs 210 lignes portent toutes `deterministic=1`. Les lots réemploient des graines. Ils ne représentent donc pas 210 scénarios indépendants. Pour les deux dernières références, j’ai apparié les lignes par configuration et par graine et comparé toutes les colonnes hors coûts de calcul.

| Durée et introduction possible des prédateurs | Parties encore peuplées, I34 | Population finale moyenne [min–max] | Empreintes différentes de 7E2 |
|---|---:|---:|---:|
| 10 min, sans introduction | 10/10 | 39,3 [5–72] | 0/10 |
| 12 min, à partir de la 3ᵉ minute | 10/10 | 41,8 [1–97] | 3/10 |
| 30 min, à partir de la 5ᵉ minute | 8/10 | 257,6 [0–723] | 7/10 |

Le banc attend aussi au moins 60 animaux pour introduire les prédateurs. **Toutes les autres valeurs comparées concordent.** La notice initiale d’I34 place les dix différences à 30 minutes. Sa correction documentaire du 26 décembre reprend la répartition du tableau. À 12 minutes, elles concernent pourtant les graines 1000, 32676 et 64352. Le changement d’événement décrit dans le document est compatible avec le code. Les CSV seuls ne suffisent pas à confirmer sa cause.

À 30 minutes, trois graines concentrent 1 758 des 2 576 animaux finaux, soit environ 68 %. La médiane est de 199,5 animaux. Deux mondes sont éteints et un autre n’a que 25 animaux. La moyenne seule serait un mauvais indicateur d’équilibrage. Je conserverais les dix graines fixes pour détecter les régressions et publierais aussi, sur un lot distinct plus large, le taux d’extinction, la médiane, les extrêmes et les écarts graine par graine. Les trois durées emploient des conditions différentes et ne constituent pas une courbe de croissance.

[I34 / LISEZMOI.md L3–9](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Fixtures/Witness/I34/LISEZMOI.md#L3-L9) · [bench_witness.txt L1–8](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Scripts/bench_witness.txt#L1-L8) · [EvoDevSubsystem.cpp L1940–1956](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L1940-L1956) · [EvoDevSubsystem.cpp L2160–2168](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L2160-L2168) · [I34 / bench_s10_m12_p3.csv L1–11](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Fixtures/Witness/I34/bench_s10_m12_p3.csv#L1-L11) · [I34 / bench_s10_m30_p5.csv L1–11](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Fixtures/Witness/I34/bench_s10_m30_p5.csv#L1-L11)

## Acquis et décisions de conception

### Appréciation d’ensemble

| Domaine | Appréciation et suite proposée |
|---|---|
| Architecture de la simulation | Base solide. Séparer progressivement le calcul des services du monde. |
| Génétique et hérédité | Mécanismes structurés. Vérifier la migration de toutes les archives de génomes. |
| Simulation environnementale | Interactions riches. Clarifier ce qui dépend du ressenti et de la température de l’air. |
| Performance | Mesures par système déjà utiles. Confirmer les pointes dans une version empaquetée. |
| Couverture des tests | Conserver les cas distincts et les données par graine. |
| Fiabilité des verdicts | Exiger la fin de chaque scénario et le passage de toutes les assertions attendues. |
| Sauvegardes | Stockage robuste dans sa conception. La reprise de plusieurs états temporaires reste à sécuriser. |
| Interface | La duplication et les liaisons par nom rendent les retouches coûteuses. |
| Maintenabilité | Progresser par composants indépendants et comparer les résultats à chaque étape. |
| Distribution | La validation du jeu installé reste à documenter. |

### Ce qu’il faut conserver

- **Simulation.** Le pas fixe, la séparation entre calcul et affichage, les listes par cellule et l’absence d’un acteur Unreal par animal conviennent à la cible de 2 000 individus. Les essais reproductibles par graine et les mesures avant optimisation sont particulièrement précieux.
- **Mémoire et tâches.** Le premier audit a recensé 22 pointeurs nus dont les cibles étaient retenues ailleurs. Il a relevé l’usage des tâches et files d’attente d’Unreal, le retour des résultats au fil du jeu et l’attente à la fermeture. Garder les contrôles ciblés des [lentilles](#c2) et de la [sérialisation](#c13).
- **Structure.** Enhanced Input, les assets de données, les réglages de projet, la vraie pause du moteur et la séparation des modules de jeu et d’éditeur sont de bonnes bases. Les dépendances du [point 12](#c12) sont internes au jeu.
- **Présentation.** Slate est adapté à l’arbre de la vie, à la frise et aux lignes sur le monde. Une lecture des chiffres cinq fois par seconde se justifie lorsque presque toutes les valeurs changent. Réserver les événements aux changements ponctuels. Le statut bêta du Viewmodel UMG signalé dans l’audit d’origine invite à l’essayer sur un périmètre réduit.
- **Conservation des parties.** Les moments distincts, l’écriture protégée et les essais de panne rendent le format maison utile. Conserver cette architecture et traiter les erreurs de l’index ainsi que le contenu de la reprise avant d’envisager un remplacement par `AsyncSaveGameToSlot`.
- **Animaux et photographies.** Les maillages instanciés servent une population aux corps variés. Pour la future peau continue, comparer les solutions de maillages squelettiques instanciés sur une population représentative. La caméra du joueur reste cohérente pour les photos lorsque l’herbe et l’éclairage ne sont préparés qu’autour d’une caméra.

### Arbitrages à conserver dans le suivi

1. **Quelles retouches doivent survivre à la génération ?** Désigner la source de chaque famille de fichiers, avec un essai sur une page UMG avant toute migration générale.
2. **Quels périphériques doivent parcourir tous les menus ?** Le choix du clavier ou de la manette détermine le besoin de focus, de retour arrière et de partage des entrées.
3. **Que signifie reprendre à l’identique ?** Préciser le sort des effets, des fenêtres temporelles, des récompenses et du récit. Comparer les règles et la biologie au même pas.
4. **Que promettent les règles biologiques ?** Définir les effets de la chaleur et le rôle d’un hybride vivant avant de régler les paramètres. Les critères observés par les tests doivent correspondre à la règle annoncée.

Les décisions du 22 décembre sur le rafraîchissement de l’interface et le report du calcul sur un autre fil sont conservées. La feuille de route réserve la réécriture des tests au dernier chantier. Le README donne accès aux guides par sujet. Les décisions actives sont séparées de l’historique des sessions.

<a id="mesures"></a>

### Mesurer avant de déplacer le calcul sur un autre fil

La boucle à pas fixe, les listes par cellule, les bancs et les rapports par système constituent une base solide. Je garderais ces outils en les complétant par des traces Unreal Insights. Le champ `step_ms_max` du banc est la plus grande **moyenne sur une minute simulée**. Un pas lent peut y être invisible. De même, `peak` échantillonne la population en fin de minute. Pour les pointes, les mesures par pas de `evo.StepCost` et celles par image de `EvoFrameBench` sont mieux adaptées.

Deux cas méritent une trace avant toute réécriture. La spéciation sur terrain continu peut parcourir de nombreuses paires après ses filtres. Le registre généalogique protège les vivants et trois générations d’ascendants. Si cette population protégée dépasse durablement le seuil de nettoyage, une nouvelle tentative peut se produire à chaque naissance. Mesurer la fréquence, le nombre de comparaisons, les entrées réellement libérées et les 95ᵉ et 99ᵉ centiles de durée. Aucun ralentissement de ces fonctions n’a été mesuré ici.

[EvoDevSubsystem.cpp L1972–1982](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoDevSubsystem.cpp#L1972-L1982) · [EvoWitness.cpp L185–225](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoWitness.cpp#L185-L225) · [EvoFrameBench.cpp L83–92](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoFrameBench.cpp#L83-L92) · [EvoSimulationStats.cpp L485–505](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationStats.cpp#L485-L505) · [EvoSimulationLife.cpp L56–95](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationLife.cpp#L56-L95) · [EvoSimulationLife.cpp L257–263](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationLife.cpp#L257-L263)

<a id="dernier-chantier"></a>

## Dernier chantier — Réécrire les tests avec Unreal

> **Décision du 26 décembre 2026.** La réécriture interviendra après les autres travaux retenus dans cet audit. Les points [11](#c11), [17](#c17), [18](#c18) et [34](#c34) seront traités ensemble. Le risque de faux succès impose dès aujourd’hui une lecture complète des résultats. Aucune migration n’a commencé.

**But.** Une personne qui ouvre le projet doit pouvoir sélectionner un comportement, lancer le test et comprendre l’échec dans Unreal, sans terminal ni assistance d’une IA. Les 164 fichiers texte mélangent préparations, captures, mesures et vérifications. Le nombre de tests finaux dépendra des comportements distincts.

### 1 · Décider quoi garder

Au début du chantier, relever pour chaque parcours son état initial, l’action, l’effet attendu et le risque couvert. Regrouper les variantes qui partagent une règle. Distinguer une action de préparation, une observation, une expérience d’équilibrage et un test avec une attente vérifiable. Reporter la décision dans la tâche de migration correspondante et la fermer avec sa preuve.

| Existant | Décision proposée | Preuve attendue |
|---|---|---|
| `paths.txt` | Séparer le calcul rapide des verdicts de l’expérience biologique longue. | Sept exemples synthétiques et un refus de saturation ont chacun une assertion identifiable. |
| `saves.txt` et `TestSaves.ps1` | Paramétrer le même parcours par version. | Une erreur identifie la version et l’étape. Chaque copie V2 à V18 avance, est convertie puis relue en V19 pour cette révision. |
| `planets.txt`, reprise et pannes d’écriture | Isoler les cas de perte de données, dont la restauration depuis la corbeille. | Aucun succès avant confirmation de l’écriture. Une reprise retrouve le bon monde et un pouvoir payé agit une seule fois. |
| `interface_*` | Regrouper par geste du joueur. Conserver les résolutions qui révèlent des défauts distincts. | Un clic sur une page ne modifie pas la planète. Une capture de référence vérifie séparément le rendu. |
| `evo.Stats`, `evo.Checksum`, bancs et captures de direction artistique | Conserver les diagnostics métier utiles et les témoins. Distinguer les mesures des verdicts automatiques. | La comparaison explique un écart de comportement. Une capture sans résultat attendu reste une référence visuelle. |

### 2 · Choisir la fonction d’Unreal adaptée

| Question | Outil et règle d’écriture |
|---|---|
| Un calcul respecte-t-il sa règle ? | **Automation Test Framework**, test simple ou **Automation Spec**. Appeler la logique du jeu directement. Décrire le cas et employer les assertions du moteur, par exemple `TestEqual`. Limiter le C++ de test à ce qui exprime et vérifie le comportement. |
| Le joueur peut-il réaliser une action sur une carte ? | **Functional Testing** dans une carte dédiée. Privilégier un test fonctionnel Blueprint. Attendre un état observable avec une limite de temps. Pour l’asynchrone, employer les mécanismes latents natifs. |
| Le rendu a-t-il changé ? | **Screenshot Comparison** avec caméra, graine, langue, taille d’écran et tolérance connues. Une image ne prouve pas l’état de la simulation. |
| La partie survit-elle à une fermeture réelle ? | D’abord vérifier le paquet via **Project Launcher**. Pour automatiser plusieurs processus, évaluer **Gauntlet** sur ce seul besoin. Garder une recette manuelle explicite si le coût dépasse le bénéfice. |
| Où le jeu perd-il du temps ? | **Unreal Insights** pour les traces. Conserver les mesures biologiques par graine et les conditions d’essai. Un chronométrage isolé ne constitue pas un test de non-régression. |

Le code du jeu reste en C++. Garder le code et les cartes de test hors du paquet Shipping. Exclure les lanceurs maison, l’exécution d’un script par une enveloppe Unreal, les appels à `evo.Test*` pour obtenir un verdict et la recherche de `PASSED` dans un journal. La découverte des tests, les assertions et les rapports relèvent du moteur.

### 3 · Prouver la couverture avant de retirer l’ancien dispositif

1. **Commencer par un cas sans carte.** Reprendre les données de `evo.TestPathStats` dans un premier test natif, par exemple `Evolution.Rapide.Verdicts`. Vérifier sa découverte, provoquer un écart contrôlé sur une copie de travail, lire l’attendu et l’obtenu dans **Results**, rétablir les données et le relancer. Ce pilote appartient au dernier chantier.
2. **Protéger les cas critiques.** Tester d’abord les sauvegardes et les reprises, puis la simulation et les interactions. Utiliser un monde, un profil et des fichiers temporaires propres au cas. Restaurer les réglages même en cas d’échec. Exécuter chaque cas seul puis en groupe. Vérifier que les fichiers du joueur restent intacts et que les règles visées sont actives sans `IsScriptedRun`.
3. **Vérifier la qualité du verdict.** Une donnée requise absente doit produire une erreur contextualisée. Tester une interruption après un premier succès. Une exécution vide, partielle, expirée ou sans rapport exploitable reste non validée. Comparer les résultats à conditions identiques et documenter tout ancien faux succès.
4. **Retirer les anciens contrôles un à un.** Pour chaque remplacement, joindre un résultat natif concluant ou une justification explicite de regroupement, d’abandon ou de maintien manuel. Retirer ensuite les commandes, les fichiers texte, les lanceurs et les branches de code devenus inutiles. Vérifier leurs autres usages avant suppression. Préserver les données de référence et les outils de compilation, de contenu et de traduction.

**Critère de clôture.** Une autre personne lance la suite courante depuis **Test Automation**, identifie un échec en ouvrant le résultat et retrouve la preuve de chaque parcours critique. Les essais manuels restants ont une justification. Le nom, le contexte et l’attente vivent dans le test. L’aide d’une commande de diagnostic reste dans sa déclaration.

[EvoPathBench.cpp L480–516](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Debug/EvoPathBench.cpp#L480-L516) · [paths.txt L1–9](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Scripts/paths.txt#L1-L9) · [planets.txt L1–14](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Scripts/planets.txt#L1-L14) · [PlayCopy.ps1 L1–23](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/PlayCopy.ps1#L1-L23)

<a id="perimetre"></a>

## Périmètre et références

### Origine et limites

L’audit du 23 décembre 2026 porte sur la branche `main` après la refonte de l’interface. Il annonce un corpus d’environ 104 000 lignes de C++ ainsi que les configurations, scripts et documents associés. Sa lecture détaillée couvrait surtout le HUD, les pages, la fiche d’animal, les options, les touches, les sauvegardes, le chargement, les photos et les portraits. Le reste a fait l’objet de recherches ciblées. Pour les 72 fichiers binaires mentionnés dans son périmètre, seules les références ont été examinées. La localisation conserve sa tâche distincte.

La revue complémentaire du 24 décembre cible notamment les formules de simulation et de génétique, les chemins de sauvegarde et les résultats archivés sur la même révision. Les deux revues restent partielles. Les décomptes de lignes, de fonctions et de composants du premier audit sont repris comme estimations. Les niveaux de gravité des points 16 à 34 synthétisent les priorités de la revue complémentaire.

**Limites communes.** Le projet déclare Unreal Engine 5.9. Le jeu n’a été ni compilé, ni empaqueté, ni lancé pendant ces revues. Les scripts PowerShell n’ont pas été exécutés et les assets n’ont pas été ouverts dans l’éditeur. Les tests à effectuer dans le jeu sont des propositions. La mise à jour du 26 décembre porte uniquement sur l’audit et les documents du dépôt. Les anciens scénarios sont conservés.

**Vérifications effectuées.** Comparaison des CSV archivés en Python, contrôle de présence et d’en-tête des fichiers de migration et exécution isolée des formules de dérive, de décroissance et de réponse thermique avec g++ en C++17. Pour ces calculs j’ai repris les expressions et les valeurs par défaut, remplacé les fonctions mathématiques d’Unreal par leurs équivalents standard et utilisé des entrées contrôlées. Les résultats numériques sont des ordres de grandeur reproductibles hors moteur. Ils n’établissent ni le comportement des assets cuits ni les performances du jeu.

Les références utilisées à cette révision sont **I34 pour les bancs, 7E2 pour les corps et articulations, V19 pour le format de simulation**. Les liens de preuve renvoient à la version auditée du code et des documents, y compris les anciennes notes de phase retirées du dépôt de travail.

[evolution.uproject L1–14](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/evolution.uproject#L1-L14) · [Archives du suivi L53–62](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Docs/PHASE_7_SUIVI.md#L53-L62) · [I34 / LISEZMOI.md L1–9](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Fixtures/Witness/I34/LISEZMOI.md#L1-L9) · [EvoSimulationTypes.h L1666–1674](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Source/evolution/Simulation/EvoSimulationTypes.h#L1666-L1674) · [Build.ps1 L1–13](https://github.com/vmillet-dev/evolution-ue5/blob/1d7ff28676456b3e9d500df0d0dc229ac3022935/Tools/Build.ps1#L1-L13)

### Documentation Epic

Les pages ci-dessous reprennent les références communiquées dans le texte d’origine. Elles peuvent évoluer avec la documentation du moteur. Le dernier lien fourni, consacré à Niagara, était tronqué. Il est remplacé ici par la [présentation officielle de Niagara](https://dev.epicgames.com/documentation/en-us/unreal-engine/creating-visual-effects-in-niagara-for-unreal-engine).

- **Interface.** [Conception UMG](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-best-practices-in-unreal-engine) · [Optimisation UMG](https://dev.epicgames.com/documentation/en-us/unreal-engine/optimization-guidelines-for-umg-in-unreal-engine) · [Common UI](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-advanced-multiplatform-user-interfaces-with-common-ui-for-unreal-engine) · [Viewmodel](https://dev.epicgames.com/documentation/en-us/unreal-engine/umg-viewmodel-for-unreal-engine)
- **Réglages et mémoire.** [Exemple Lyra](https://dev.epicgames.com/documentation/en-us/unreal-engine/scalability-and-device-profiles-in-lyra-sample-game-for-unreal-engine) · [UEnhancedInputUserSettings](https://dev.epicgames.com/documentation/unreal-engine/API/Plugins/EnhancedInput/UEnhancedInputUserSettings) · [Gestion des objets](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-object-handling-in-unreal-engine)
- **Livraison.** [Empaquetage](https://dev.epicgames.com/documentation/en-us/unreal-engine/packaging-your-project) · [Configurations de compilation](https://dev.epicgames.com/documentation/en-us/unreal-engine/build-configurations-reference-for-unreal-engine)
- **Tests.** [Automation Spec](https://dev.epicgames.com/documentation/en-us/unreal-engine/automation-spec-in-unreal-engine) · [Automation Test Framework](https://dev.epicgames.com/documentation/en-us/unreal-engine/automation-test-framework-in-unreal-engine) · [Exécuter des tests](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine)
- **Sauvegardes.** [Sauvegarde et chargement](https://dev.epicgames.com/documentation/en-us/unreal-engine/saving-and-loading-your-game-in-unreal-engine) · [AsyncSaveGameToSlot](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/Engine/UGameplayStatics/AsyncSaveGameToSlot)
- **Rendu.** [UDynamicMeshComponent](https://dev.epicgames.com/documentation/en-us/unreal-engine/API/Runtime/GeometryFramework/UDynamicMeshComponent) · [Expressions personnalisées des matériaux](https://dev.epicgames.com/documentation/en-us/unreal-engine/custom-material-expressions-in-unreal-engine)
