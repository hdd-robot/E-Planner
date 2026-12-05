# Cahier de labo

Les **données** des expériences E-Planner et le cahier qui les commente. Aucun
code ne vit ici : les mesures sont produites par la commande `e-planner` (et
ses scripts de banc d'essai, qui vivent avec le code), à qui l'on dit où
écrire.

| Chemin | Quoi |
|---|---|
| `architecture.org` | L'architecture d'E-Planner : principes, modules, API, décisions, jalons |
| `PLAN.org` | Le plan du projet, jalon par jalon, avec ses états d'avancement |
| `journal/` | Le cahier proprement dit, un fichier par mois, entrées datées |
| `campagnes/` | Les campagnes de mesure exploitables (un dossier par campagne) |
| `archive/` | Les campagnes **inexploitables**, avec la raison |

## Les deux règles du cahier

1. **Le cahier ne détient jamais un chiffre en exclusivité.** La mesure vit
   dans les fichiers produits par l'outil (JSON des résultats, CSV) ; le
   cahier cite et commente. Dès qu'un nombre n'existe que dans le cahier, il
   finit faux.
2. **On n'y réécrit pas le passé.** On ajoute une entrée qui corrige. C'est ce
   qui rend un cahier crédible devant un relecteur.

Ce qu'il doit contenir et que ni git ni les fichiers de résultats ne
captureront : pourquoi une décision a été prise, ce qui a été essayé et
abandonné, ce qui a mal tourné, et pourquoi une campagne a été écartée.

## Une campagne

Un dossier `campagnes/AAAA-MM-JJ_sujet/` contient de quoi la refaire :

- `README.md` : la question posée, la conclusion, et le renvoi à l'entrée du
  journal ;
- la commande exacte, le commit d'E-Planner, le type de build, la machine
  (processeur, mémoire), les budgets de temps et de mémoire ;
- les fichiers de résultats tels que l'outil les a écrits, jamais retouchés à
  la main.

Les campagnes de référence : les 100 instances de l'IPC 2026, et la
reproduction des résultats du papier ICAPS-27.
