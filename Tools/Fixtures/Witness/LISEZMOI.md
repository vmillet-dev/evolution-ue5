# Parties et corps témoins

Ce que la vie donnait à une date connue, pour savoir si une modification l'a changée. Ces fichiers ne se modifient pas : un changement voulu
des règles crée un nouveau dossier, et le test pointe vers lui.

| Dossier | Contenu | Lu par |
|---|---|---|
| `V20` | 30 parties (`bench_s10_m<minutes>_p<minute des chasseurs>.csv`, graines 1000 + 7919 × n) depuis le format de sauvegarde 20 | `Evolution.Regression.Parties` |
| `7E2` | 139 corps fixes : plan du corps, physiologie, capacités (`bodies.csv`), articulations au repos (`joints.csv`) | `Evolution.Regression.Corps` |

**Écrire de nouveaux témoins**, après un changement voulu d'une règle du vivant :

1. Lancer `Evolution.Regression` en entier (menu des filtres sur **All Tests**). Chaque test écrit ce qu'il obtient dans `Saved/Automation/Temoins`.
2. Lire les écarts. Rien d'autre que la règle changée ne doit les expliquer.
3. Copier les fichiers dans un nouveau dossier d'ici, faire pointer `Games` ou `Bodies` vers lui en tête d'`EvoWitnessTests.cpp`, et ajouter une
   ligne au tableau des archives. Le tout dans le commit qui change la règle.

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
