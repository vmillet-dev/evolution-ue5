# Travailler sur Evolution

Evolution est un laboratoire d’évolution sur une planète sphérique. Le joueur agit sur le milieu.
Il doit pouvoir comprendre comment une forme de vie imprévue est apparue.

## Commencer une tâche

1. Lire [la feuille de route](ROADMAP.md) pour le travail en cours et les arbitrages, sauf demande différente du propriétaire.
2. Trouver le guide concerné dans [le sommaire du projet](README.md#documentation). Lire uniquement les sections utiles.
   La [vision](Docs/VISION.md) décrit le jeu. Les décisions actées dans la feuille de route priment en cas d’écart.
3. Vérifier les hypothèses dans le code et les données de la révision utilisée. Les constats de l’audit et les
   commandes inventoriées sont datés. Corriger un défaut reproduit ou démontré, jamais une simple hypothèse.

## Entretenir la documentation

- Une information a un emplacement de référence. Corriger le guide du sujet et faire un lien depuis les autres pages.
  Ne créer ni fichier par phase ou session, ni compte rendu de passation, ni journal parallèle à Git.
- Garder dans la feuille de route les décisions, le prochain travail et les questions ouvertes. À la clôture, retirer
  la tâche vérifiée et intégrer uniquement les règles durables au guide concerné. Supprimer les pages devenues inutiles
  après mise à jour des références. Toute nouvelle page durable doit être accessible depuis le sommaire.
- Pour le code, compiler et vérifier avant clôture. Garder une tâche incomplète ouverte avec ce qui manque.
  Consigner les résultats et les limites dans le commit ou la revue. Distinguer lecture, exécution et mesure.
  Regrouper code et documentation dans le même commit. Utiliser Git LFS pour les `.uasset` et `.umap`.

## Tests automatisés

- **La réécriture est le dernier chantier de l’[audit](Docs/AUDIT.md#dernier-chantier).** Jusque-là, réutiliser les contrôles
  existants dans un profil jetable. Pour un cas absent, décrire les conditions, l’action et le résultat attendu dans la tâche.
  Vérifier manuellement si possible. Garder la tâche ouverte tant qu’une vérification requise manque.
- Dès maintenant, ne plus ajouter de scénario `Tools/Scripts/*.txt`, de lanceur PowerShell ou Python, de commande de test
  `evo.*`, d’analyseur de logs ni de système d’assertions maison. Ne pas étendre le dispositif historique.
- Au dernier chantier, réécrire les comportements utiles dans l’**Automation Test Framework** d’Unreal.
  Privilégier les tests fonctionnels en Blueprint pour les parcours en jeu. Pour les calculs, utiliser un test simple ou une Automation Spec.
  Utiliser les assertions et rapports du moteur. Ne pas encapsuler les anciens scripts ou commandes dans des tests Unreal.
- Regrouper les cas équivalents. Ne viser aucun quota. Retirer un ancien contrôle seulement après preuve de couverture
  ou justification de son abandon. Suivre le [guide des tests](Docs/TESTS.md) pour l’exécution, l’isolation et les résultats.
- Décrire chaque comportement dans le test lui-même. Pour une [commande interne](Docs/COMMANDES.md) conservée,
  documenter l’usage, les paramètres, les effets de bord et la sortie dans son aide C++.

## Règles du jeu et du code

- Aucune mutation orientée par son utilité, aucune diversité entretenue artificiellement. Chaque adaptation a un coût,
  chaque innovation est visible. Les pouvoirs changent les pressions de sélection. Une extinction peut être un résultat valable.
- Logique du jeu en C++. Exposer réglages, apparence et mise en page via Blueprint, Widget Blueprint et Data Asset
  (`EditAnywhere`). Ajouter gènes, facteurs, espèces, pouvoirs et flore par données ou petit Blueprint.
- Simulation à pas fixe, indépendante de la caméra et du rendu, sans acteur par animal. À graine égale, mêmes résultats.
  Utiliser le flux aléatoire du sous-système, jamais `FMath::Rand`. Mesurer avant d’optimiser ou d’ajouter des niveaux de détail.
- Conserver les modules `evolution` et `evolutionEditor`, organiser par dossiers. Voir l’[architecture](Docs/ARCHITECTURE.md).
- Sauvegardes différentielles. Ne jamais changer le défaut d’un champ sauvegardé (`Version` reste à 2 par défaut).
  Avant tout changement de format, garder un témoin de la version précédente. Incrémenter la version écrite par
  `CaptureSnapshot`. Prévoir pour les nouveaux champs une valeur par défaut qui signifie « inconnu » dans les anciennes parties.
- Textes visibles via `LOCTEXT` ou `NSLOCTEXT` en anglais avec traduction française. Lire les [règles de contenu](Docs/CONTENU.md)
  avant toute génération. **`-Force` supprime des dossiers entiers.** Inspecter et protéger les retouches manuelles.
  Pour l’interface, lire aussi [INTERFACE.md](Docs/INTERFACE.md).

## Environnement

Unreal Engine 5.9 sous Windows. Installation par défaut dans `%USERPROFILE%\Epic Games\UE_5.9`, surcharge par `$env:UE_ROOT`.
Depuis la racine en PowerShell, éditeur fermé, `.\Tools\Build.ps1` compile la cible éditeur uniquement.
Pour les mesures, voir [PERFORMANCES.md](Docs/PERFORMANCES.md). Pour le jeu et ses commandes, voir [README.md](README.md).
