# Parties et corps témoins

Ce que la vie donnait à une date connue, pour savoir si une modification l'a changée. Ces fichiers ne se modifient pas : un changement voulu
des règles crée un nouveau dossier, et le test pointe vers lui.

| Dossier | Contenu | Lu par |
|---|---|---|
| `V20` | 30 parties (`bench_s10_m<minutes>_p<minute des chasseurs>.csv`, graines 1000 + 7919 × n) depuis le format de sauvegarde 20 | `Evolution.Regression.Parties` |
| `V20-Sens-v1` | Les mêmes 30 parties avec l’empreinte des organes sensoriels | `Evolution.Regression.Parties` et `Evolution.Regression.Temoins` |
| `7E2` | 139 corps fixes : plan du corps, physiologie, capacités (`bodies.csv`), articulations au repos (`joints.csv`) | `Evolution.Regression.Corps` |

Les 30 parties attendues sont écrites dans `EvoWitness.h`, pas déduites des fichiers : une ligne perdue, doublée, coupée ou illisible fait
échouer `Evolution.Regression.Temoins` et les dix parties de son banc.

La colonne `checksum` conserve le calcul V20. Il compte les organes sensoriels sans décrire leur disposition. Les nouveaux relevés
ajoutent `checksum_senses_v1`, qui inclut aussi l’identifiant, le type, la symétrie, la position et la hauteur de chaque organe.
Pour établir `V20-Sens-v1`, chaque partie a été rejouée deux fois avec les règles de V20. Les six compteurs et l’empreinte d’origine
ont été vérifiés contre `V20`. Le test continue de lire les deux dossiers et refuse un écart sur ces valeurs communes. Chaque partie
doit aussi retrouver la seconde empreinte. Seuls les fichiers d’origine de `V20` peuvent omettre cette colonne.

Chaque partie est jouée deux fois. Deux résultats différents sont un **défaut de reproduction**, à corriger dans le jeu. Deux résultats égaux mais
différents du témoin sont un **changement du vivant** : voulu, il demande de nouveaux témoins.

**Écrire de nouveaux témoins**, après un changement voulu d'une règle du vivant :

1. Lancer `Evolution.Regression` en entier, en une fois (menu des filtres sur **All Tests**). Quand les références sont lisibles et que les 30 parties ont été jouées et reproduites, elles sont
   écrites ensemble dans `Saved/Automation/Temoins/<date>`. Une série interrompue, incomplète ou qui ne se reproduit pas n'écrit rien.
2. Vérifier le rapport d’automatisation de cette même exécution et les 30 résultats. Sans rapport complet, ne rien reprendre.
   Lire les écarts. Rien d'autre que la règle changée ne doit les expliquer.
3. Copier les fichiers dans un nouveau dossier d'ici, faire pointer `Games` ou `Bodies` vers lui en tête d'`EvoWitness.h`, et ajouter une
   ligne au tableau des archives. Le tout dans le commit qui change la règle. `Evolution.Regression.Temoins` vérifie que rien ne manque.

Les autres dossiers sont des archives. Aucun test ne les lit, elles servent à comprendre d'où viennent les nombres actuels.

| Dossier | Ce qui a changé par rapport au précédent |
|---|---|
| `7A` | Premiers témoins, révision `7f36eec`. `conditions.json` : machine, moteur et version des données |
| `7B` | Le corps se décrit par un graphe, dont la structure peut muter |
| `7C` | Seuls les corps sans pattes changent : leur ventre repose sur le sol. `gaits.csv` : 264 allures, toutes dans les seuils de l'époque |
| `7D` | Les extrémités mutent dans un flux de hasard à part. Avec ces mutations à zéro, les 30 parties sont celles de `7B` |
| `7D1b` | Équilibre des bipèdes, membranes et palmures. Population moyenne à 10, 12 et 30 minutes : 62,1, 80,8 et 431,0 |
| `7D2` | Même vie que `7D1b`. Seule l'empreinte change : les premières de formes ajoutent des événements |
| `7E2` | Champs du monde et régulation thermique : 39,3, 41,8 et 257,6. Sur 60 graines de 30 minutes, l'écart vient surtout de la suite des tirages |
| `I34` | Même vie que `7E2`. Une première fois arrive aussi en évolution libre, dix empreintes changent |
| `V20` | Les portées ne sont plus triées par poids, et un hybride vivant empêche toujours une séparation : 454 animaux en moyenne à 30 minutes au lieu de 258 |

Dix graines détectent une régression. Elles ne suffisent pas à juger la survie ou l'équilibre : voir les [expériences](../../../Docs/TESTS.md#experiences).
