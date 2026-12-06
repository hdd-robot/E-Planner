# Grounding des 100 instances de l'IPC 2026

## Question

Combien de mondes, quelle forme de relations et quel coût de grounding sur
les 100 instances (architecture, question 14.1) ? Le cas du type
d'observabilité ambigu (décision 13.2) se présente-t-il ?

## Conclusion

- 94 instances sont groundées ; 4 cn n'ont pas de monde désigné (décision
  13.10) ; sc-03-04 et sc-04-05 sont refusées par l'analyse. 35788 actions
  en tout, au plus 8192 mondes (gos-13-all).
- Dans s0, *toutes* les relations de *tous* les agents sont des équivalences
  (94 instances sur 94), jusqu'à 2048 classes (amc-12-12-muddy).
- Aucune action applicable dans s0 n'a de type d'observabilité ambigu
  (0 sur 4001) ; la vérification complète, sur les états atteints, revient
  à la recherche (jalon 5).
- La forme canonique de s0 coûtait 30 s et 5,4 Go sur gos-13-all : le
  builder et la canonicalisation lisaient une arête par monde, soit
  436 millions d'arêtes. Avec les lignes partagées (décision 13.12), elle
  prend 0,25 s et la campagne entière tient en 241 Mo, avec des résultats
  identiques colonne par colonne hors temps (`avant/` et `apres/`).
- Reste lent : l'énumération des mondes de cn-5-20 (2,2 s pour 2022 mondes
  sur 105 atomes), renvoyée au jalon 8.

Journal : entrée du 2026-12-06, "Jalon 4, étape 6".

## Refaire

Build Release, programme de mesure activé :

    cmake -S . -B build-rel -DCMAKE_BUILD_TYPE=Release -DEPLANNER_BUILD_TESTS=OFF \
          -DEPLANNER_BUILD_BENCH=ON
    cmake --build build-rel --target e-planner-ground-stats
    /usr/bin/time -v build-rel/e-planner-ground-stats examples/e-ipc26 \
        > ground-stats.csv 2> stderr.log

- `avant/` : le code du commit 5885121 avec `bench/ground_stats.cpp` et
  l'option `EPLANNER_BUILD_BENCH` de cette campagne.
- `apres/` : l'arbre du commit qui ajoute cette campagne (lignes partagées,
  décision 13.12).
- Machine : Intel Xeon E5-2695 v4 (36 coeurs), 125 Go, Ubuntu 22.04,
  g++ 11.4.0. Un seul processus, séquentiel ; mémoire virtuelle bornée à
  60 Go (`ulimit -v`).
- Budgets du grounding : les défauts (pas de limite de temps, 1 Gio).

Les colonnes du CSV sont décrites en tête de `bench/ground_stats.cpp`.
`stderr.log` contient les noms des instances au fil de l'eau et la sortie de
`/usr/bin/time -v` (temps total et mémoire maximale du processus).
