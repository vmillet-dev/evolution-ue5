# Vérifier Evolution dans Unreal Engine 5.9

**Aujourd’hui**, le jeu expose des commandes de développement. Aucun test propre au projet enregistré dans
l’Automation Test Framework n’a été repéré dans `Source` à la révision `1d7ff28`.
La [réécriture des tests](AUDIT.md#dernier-chantier) viendra en dernier. Les noms `Evolution.*` ci-dessous sont des exemples de classement.

## Faire un premier contrôle aujourd’hui

1. Sur une copie de travail avec un profil jetable, ouvrir `evolution.uproject` dans l’éditeur de développement.
   Ouvrir `/Game/Maps/L_Planet` puis **Play**. Donner le focus au jeu.
2. Ouvrir la console avec `Tilde`. Si le clavier diffère, rechercher **Console Keys** dans les réglages du projet.
   Saisir `evo.` pour voir les suggestions. **Display Help in Auto-Complete** permet de consulter leur aide.
3. Exécuter uniquement `evo.TestPathStats`. Ce contrôle emploie des exemples statistiques fictifs.
   `evo.TestPath` lance, lui, des simulations longues.
4. Filtrer **Output Log** sur `LogEvolution` et retrouver la dernière ligne de cette exécution.
   Le [code du contrôle](../Source/evolution/Debug/EvoPathBench.cpp#L480-L516) prévoit ce résultat en cas de réussite.

```text
evo.TestPathStats: PASSED (7 / 7 verdicts, saturation refused)
```

En cas de `FAILED`, lire le premier écart entre résultat obtenu et attendu. Sans verdict final, le contrôle reste **non confirmé**.
Ce contrôle concerne le calcul statistique. Il ne valide pas l’équilibrage des espèces.

## Vérifier une modification avant la migration

- Consulter le [répertoire des commandes internes](COMMANDES.md) pour les arguments, les risques et les exemples.
  `evo.Stats` observe une partie. `evo.TestUI` peut effectuer une action sans vérifier son résultat.
  `evo.TestTraits` peut rester silencieux si le monde est vide.
- Utiliser uniquement les vérifications déjà disponibles. Pour un cas absent, décrire dans la tâche **état initial → action → résultat attendu**.
  Consigner la preuve manuelle ou la raison pour laquelle la vérification reste ouverte. Ne pas créer de script.
- Pour chaque exécution, relever la révision, le contexte, la graine et le pas si pertinents, les résultats attendus et les résultats obtenus.
  Vérifier la fin normale du processus pour un lancement externe. Un seul `PASSED`, une interruption, un délai dépassé, un cas obligatoire ignoré,
  une divergence ou zéro cas exécuté empêchent de valider la suite. Conserver les preuves utiles avant de relancer.
- Dans le [scénario des planètes](../Tools/Scripts/planets.txt), vérifier séparément `stops`, `full`, `import`, `damaged`,
  `turning`, `trash`, `threads` et `told`, puis la fermeture normale. Ne jamais essayer `trash` dans le profil du joueur.

### Protéger les parties

Le mode `-EvoScript` isole certains fichiers, favorise l’évolution libre et change la sauvegarde à la fermeture.
Il ne suffit donc pas pour prouver qu’un joueur retrouve sa partie. Pour une vraie fermeture, le dispositif existant
[PlayCopy](../Tools/PlayCopy.ps1) utilise `-EvoPlay` et un `-UserDir` séparé. Prendre un nom de test neuf.
Sans `-Keep`, le dossier de test portant ce nom est supprimé. Ne jamais cibler le profil réel.
Les tests de panne, de suppression, d’options ou d’import nécessitent des copies jetables.

### Choisir une référence

| Modification | Contrôle à conserver |
|---|---|
| Simulation | Rejouer les mêmes graines au même pas. Comparer aux [bancs V20](../Tools/Fixtures/Witness/V20/LISEZMOI.md). Vérifier chaque rejeu et chaque colonne utile. |
| Corps et articulations | Comparer les poses et les corps fixes aux [témoins 7E2](../Tools/Fixtures/Witness/7E2). |
| Format de sauvegarde | Préserver un témoin avant le changement. Pour chaque [témoin de V2 à V18](../Tools/Fixtures/Saves), ouvrir une copie, avancer, écrire en V19 et relire. Vérifier aussi les dispositions inversées. Signaler les étapes que le scénario actuel ne couvre pas. |
| HUD | Vérifier les interactions, le grand texte, les formats étroit et haut, le français et l’anglais. Voir les [parcours](INTERFACE.md#verification). |
| Performances | Mesurer séparément des autres essais avec Unreal Insights. Conserver les conditions de [mesure](PERFORMANCES.md). |

<a id="experiences"></a>

## Comparer des simulations

- **Rejeu.** Comparer à révision, données, commandes et pas identiques. Les séries V20 comptent dix graines chacune,
  sur 10 minutes sans prédateurs, 12 minutes avec introduction possible à la troisième et 30 minutes à partir de la cinquième.
  Contrôler chaque valeur `deterministic` et chaque empreinte. Examiner séparément le coût, la biologie, les champs et le récit.
- **Reprise.** Rejouer deux fois depuis le même état, puis comparer avec une partie ininterrompue. Inclure une action en cours,
  une durée restante, le flux aléatoire, les récompenses et les états des champs. Une empreinte identique ne couvre pas
  nécessairement toutes les données du [constat 18](AUDIT.md#c18).
- **Sélection.** Pour chaque étape du catalogue `DA_PathCatalog`, comparer deux populations isolées qui diffèrent
  uniquement par le caractère étudié. Fixer la prédiction, le milieu cible et le témoin avant l’essai. Restaurer les mêmes
  conditions de départ et les mêmes graines avant chaque variante. Séparer les graines de référence et de confirmation.
- **Interprétation.** `W` est le nombre de survivants de la lignée divisé par le nombre de fondateurs.
  Calculer `s = moyenne(W_B) / moyenne(W_A) − 1`. Rééchantillonner des graines entières pour l’intervalle à 95 %.
  Distinguer un avantage établi en cible, une neutralité dans ±2 % au témoin, un effet incertain ou défavorable.
  Si tous les A meurent, le résultat est indéterminé. Un plafond atteint invalide la comparaison.
  Les résultats détaillés du banc existant se trouvent dans `Saved/Paths`.
- **Émergence.** Prévoir dix graines de référence et dix réservées, sur 150 minutes simulées chacune.
  Une innovation doit apparaître naturellement sans favoriser ses mutations. Pour les extinctions, comparer aussi deux
  séries de trente graines, départs 1000 et 3000, sur 30 minutes avec prédateurs à la cinquième.
- **Corps.** Vérifier 1 000 génomes extrêmes, puis douze corps sur les mêmes trajectoires et à plusieurs fréquences
  d’affichage. Contrôler les ancrages, symétries, valeurs finies, appuis et changements de couche.
  Au 95ᵉ percentile, viser au plus 3 % de glissement et 2 % de pénétration. Vérifier aussi en mouvement les transitions.
  Les commandes existantes `evo.GalleryExtremes`, `evo.TestBodyGraph` et `evo.TestGaits` sont dans le [répertoire](COMMANDES.md).

## Lancer la future suite depuis l’éditeur

Après enregistrement et compilation des tests, activer **Functional Testing Editor** pour les essais fonctionnels si nécessaire.
Redémarrer si l’éditeur le demande.

1. Ouvrir **Tools → Test Automation** puis **Automation** dans **Session Frontend**. Sélectionner la bonne instance dans **My Sessions**.
2. Filtrer sur `Evolution`. Cocher la branche voulue, par exemple `Evolution.Rapide`, et vérifier la liste des cas attendus.
   Un test de carte peut être classé sous le nom de sa carte. Si un cas manque, vérifier le module, la carte, les plugins et les filtres.
3. Cliquer sur **Start Tests**. Ouvrir **Results** sur chaque échec. Conserver le nom du cas, l’attendu, la valeur obtenue et le rapport.
   Pour une exécution sans interface, Unreal permet d’exporter le rapport avec `-ReportExportPath`.

### Documenter le comportement dans le test

Par exemple, `Evolution.Sauvegardes.Meteorite.UnSeulImpactApresReprise` indique la règle à vérifier.
Le contexte précise que la météorite est déjà payée lorsque le joueur quitte. À la reprise, vérifier le nombre d’impacts et le solde d’énergie.
Utiliser `Describe` et `It` pour une Spec ou décrire la scène dans le test fonctionnel. Rendre l’attente lisible dans l’assertion.
Pour un diagnostic conservé, renseigner l’aide à l’enregistrement de la commande, avec usage, prérequis, effets, arguments, exemple et sortie.

[Exécuter les tests dans Unreal](https://dev.epicgames.com/documentation/en-us/unreal-engine/run-automation-tests-in-unreal-engine) ·
[Automation Spec](https://dev.epicgames.com/documentation/en-us/unreal-engine/automation-spec-in-unreal-engine)
