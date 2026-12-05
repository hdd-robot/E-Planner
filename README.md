# E-Planner

Planificateur **épistémique** en C++17, fondé sur la logique épistémique
dynamique (DEL). Il implémente le langage EPDDL tel que défini par son guide
officiel (Burigana et Fabiano, arXiv:2601.20969) : il lit directement les
fichiers EPDDL avec son propre parseur, cherche un plan, le valide et
l'explique. Il s'utilise en ligne de commande (`e-planner`) et comme
bibliothèque C++ (`find_package(E-Planner)`), hors ligne ou en ligne.

Le projet est en construction ; l'avancement est suivi dans
[`cahier-de-labo/PLAN.org`](cahier-de-labo/PLAN.org).

## Construire

```
cmake -S . -B build
cmake --build build -j
ctest --test-dir build
```

Dépendances : compilateur C++17, CMake 3.16, Flex et Bison à la
construction, Catch2 v3 pour les tests. Les
options et l'installation sont décrites dans la documentation
(`docs/source/installation.rst`).

## Contenu du dépôt

| Chemin | Quoi |
|---|---|
| `include/eplanner/` | en-têtes publics |
| `src/` | code : `core`, puis `del`, `task`, `epddl`, `ground`, `search`, `api`, `cli` |
| `tests/` | tests unitaires et projet témoin qui utilise E-Planner installé |
| `docs/` | documentation Sphinx (utilisateur et API) |
| `cahier-de-labo/` | architecture, plan, journal et campagnes de mesure |
| `examples/e-ipc26/` | les 100 instances de la piste épistémique de l'IPC 2026 |

## Licence

GPL-3, voir `LICENSE`. Les instances de `examples/e-ipc26` sont sous licence
MIT (voir leur `LICENSE`).

Développé au LISV (UVSQ, Université Paris-Saclay).
