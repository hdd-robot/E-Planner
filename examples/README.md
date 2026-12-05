# Exemples

## e-ipc26

Les 100 instances de la piste épistémique de l'IPC 2026 : 11 domaines
répartis en trois niveaux, avec leurs bibliothèques de types d'action.

| Niveau | Bibliothèque | Domaines |
|---|---|---|
| `1-basic` | `basic.epddl` | active-muddy-child, blocks-world, consecutive-numbers, gossip |
| `2-intermediate` | `intermediate.epddl` | blocks-world, cloud-scheduling, gossip, search-and-rescue, selective-communication |
| `3-hard` | `hard.epddl` | blocks-world, gossip |

Chaque domaine contient `domain.epddl` et un dossier `problems/`. Seul
`2-intermediate/cloud-scheduling` n'importe aucune bibliothèque (type
`basic` implicite).

**Provenance.** Copie exacte du dépôt officiel
<https://github.com/ipc2026-epistemic/benchmarks>, commit `24b173b`
("Fixed cn-5-20"), sans son `.git` ni son `.gitignore`. Licence MIT,
reproduite dans `e-ipc26/LICENSE`.

**Exception à la règle des caractères.** Les commentaires de
`2-intermediate/cloud-scheduling/domain.epddl` contiennent des tirets longs.
Le fichier est gardé tel quel : une copie exacte garantit qu'on teste
exactement ce que testent l'IPC et plank.

**Règle.** Ces fichiers ne sont jamais modifiés à la main : ce sont des
données de référence pour les tests. Une mise à jour remplace tout le
dossier par une nouvelle copie du dépôt officiel, change le commit
ci-dessus et s'accompagne d'une entrée dans le cahier de labo.

Exemple, une fois la commande disponible :

```
e-planner solve examples/e-ipc26/1-basic/gossip/domain.epddl \
                examples/e-ipc26/1-basic/gossip/problems/<instance>.epddl \
                -L examples/e-ipc26/1-basic
```
