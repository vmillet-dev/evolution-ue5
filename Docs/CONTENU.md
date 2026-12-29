# Créer et mettre à jour le contenu

Le module `evolutionEditor` fournit le commandlet `EvoBuildContent`. Garder sa phase de chargement à `Default`.
Utiliser PowerShell à la racine du dépôt sous Windows. Git Bash peut transformer les chemins `/Game/…`.

## Avant de toucher aux assets

1. Fermer l’éditeur et compiler avec `.\Tools\Build.ps1`. Réserver `-IgnoreLiveCoding` au cas où l’éditeur utilise une autre copie du projet.
2. Identifier qui détient la version à conserver pour chaque ressource, entre l’asset retouché et le générateur.
   Vérifier Git et LFS, préserver les modifications locales et garder une copie récupérable des fichiers manuels.
3. Pour les widgets, `.\Tools\BuildContent.ps1 "-Inspect"` écrit les arbres et les références dans `Saved/Logs/Tools/widgets.txt`.
   Comparer à une référence connue. Cette comparaison ne prouve pas l’absence de toute retouche.
4. `.\Tools\BuildContent.ps1` crée le contenu absent. Des étapes de mise à niveau peuvent aussi compléter des assets existants.
   Relire `Saved/Logs/Tools/content.log`, rechercher `FAILED to save` et contrôler les fichiers produits même si la commande réussit.
5. Pour remplacer un contenu généré, confirmer au préalable ce qui peut être écrasé. Limiter `-Force` avec `-Only=` aux catégories
   concernées. **Certaines catégories sont supprimées en entier**, les maillages peuvent être réécrits sur place.
   En cas de doute sur une retouche, s’arrêter avant le remplacement. Examiner le diff et rouvrir les assets concernés dans Unreal.

Les catégories sont `Meshes`, `Textures`, `Style`, `Materials`, `Effects`, `Data`, `Charters`, `Creatures`,
`Widgets`, `Blueprints`, `Maps` et `Settings`. Voir les [générateurs](../Source/evolutionEditor/Private).

## Trouver la bonne source

| Ressource | Où intervenir |
|---|---|
| Réglage de jeu | Modifier l’asset ou le Blueprint si le champ y est exposé. Un nouveau défaut C++ peut affecter tous les assets sans surcharge. Une valeur déjà écrite par un générateur ne change pas quand seul son code change. |
| Données | `EvoGameplayDataBuilder.cpp` définit notamment gènes, facteurs, archétypes, pouvoirs et niveaux. `EvoDataBuilder.cpp` gère aussi entrées, effets, Blueprints, cartes et réglages. |
| Interface | `EvoWidgetBuilder.cpp` fixe l’ordre. `EvoGlassBuilder.cpp` assemble le HUD. Voir aussi `EvoPagesBuilder`, `EvoBookBuilder`, `EvoMomentsBuilder` et `EvoOutsideBuilder`. |
| Style | Partir de `/Game/UI/DA_UIStyle` via `FEvoGlass` et `UEvoUIStyle::Get()`. Les valeurs copiées à la génération restent dans les widgets. Chaque pictogramme `Tools/Art/Icons/<Nom>.svg` donne `T_Icon_<Nom>`. |
| Maillages et matériaux | `EvoMeshTextureBuilder.cpp` crée les maillages et les icônes. `EvoMaterialBuilder.cpp` construit les matériaux. Les composants `UEvoGeneratedMeshComponent` doivent reconstruire leur géométrie au chargement ou à `BeginPlay`. |
| Flore | [Guide de la flore](Art/FLORE.md). Les recettes de `DA_FloraRecipes` sont versionnées. Incrémenter `CurrentDefaultsVersion` et ajouter les recettes manquantes par nom. **Generate Meshes** réécrit les maillages. |
| Animaux | [Guide des créatures](Art/CREATURES.md). Les planches servent de références. L’export Blender fournit OBJ, courbes et `manifest.json`. **Import From Blender** sur `DA_CreatureArt` met à jour les pièces et `DA_Visuals_*`. |

Les noms `BindWidget` doivent correspondre exactement. Renseigner les classes des instances filles (`TileClass`,
`SettingClass`, `EntryClass`…). Les valeurs du CDO peuvent être perdues lors de la régénération.
Pour les tableaux statiques, garder `EditAnywhere` sans exposition Blueprint. Pour les triangles procéduraux,
`cross(B-A, C-A)` pointe à l’opposé de l’observateur. Écrire les couleurs de sommets en linéaire avec `bSRGBConversion = false`.

## Déclarer une pièce, un champ ou un sens

Dans `Content/Charters`, partir d’une fiche existante, choisir un identifiant stable et conserver le statut
`Draft` jusqu’à ce que les effets et le coût aient été mesurés. Une mesure inconnue reste décochée.

| Asset | Informations à tenir à jour |
|---|---|
| `DA_PartCharter` | Courbes des gènes, ancrage, symétrie, mécanismes, bénéfice, coût, apparences, pose et rendu à distance. |
| `DA_FieldSenseCharter` | Unité, plage, sources, période, propagation, effets, lecteurs, légende et organes visibles avec leur coût énergétique. |
| `DA_FormCatalog` | Critères de classement du corps développé. Aucun objectif morphologique imposé à la simulation. |
| `DA_PathCatalog` | Étapes et [expériences témoins](TESTS.md#experiences) qui établissent l’utilité du caractère. |

Réserver `ActiveParts` et `ActiveFields` aux fiches `Ready`. Les ajouts par `DefaultsVersion` doivent préserver
les fiches existantes et les suppressions volontaires. Le validateur existant `.\Tools\BuildContent.ps1 "-ValidateEvolution"`
contrôle entre autres les références, les cycles d’ancrage, les limites, les effets annoncés et l’existence d’un témoin.

## Traduire un libellé

Utiliser `LOCTEXT` ou `NSLOCTEXT` en anglais. Compléter le fichier `translations_fr_*.json` du lot dans
[Tools/Localization](../Tools/Localization). Lancer `.\Tools\LocalizeAll.ps1` et traiter les entrées `MISSING`.
Ce raccourci existant regroupe collecte, application des traductions et recompilation. Vérifier le texte dans les deux langues.
