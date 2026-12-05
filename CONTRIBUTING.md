# Conventions

## Code

- C++17, sans extension du compilateur.
- Code, identifiants et commentaires en anglais ; documentation en français.
- Mise en forme : `clang-format` avec le `.clang-format` du dépôt.
- Le code compile sans avertissement avec les options de `EPLANNER_WARNINGS`
  (voir `CMakeLists.txt`) ; la CI les traite comme des erreurs.
- Les règles de conception sont dans `cahier-de-labo/architecture.org`. En
  particulier : la bibliothèque n'écrit rien sur la console et ne termine
  jamais le processus ; aucune variable globale modifiable ; identifiants
  typés (`src/core/Id.hpp`), jamais des chaînes ; aucun résultat ne dépend
  de `std::hash` ni de la plateforme.
- Seuls les symboles marqués `EPLANNER_API` sont exportés.

## Tests

- Toute fonction publique est testée avant d'apparaître dans
  `docs/source/api.rst`.
- Avant un commit : `ctest` passe, et aussi avec `-DEPLANNER_SANITIZE=address`
  pour une modification du noyau.

## Caractères

Uniquement des caractères tapables au clavier : ASCII et lettres accentuées
minuscules du français. Pas d'emoji, de flèches, de guillemets ou tirets
typographiques, de ligatures, ni de majuscules accentuées (on écrit `Etats`).
`scripts/check-characters.sh` le vérifie, et la CI aussi.

## Commits

- Un message de commit est une seule phrase, sur une ligne.
- Pas de ligne `Co-Authored-By`.
- Pas de commits en rafale : un commit regroupe un travail cohérent.

## Cahier de labo

Les décisions, essais et campagnes de mesure sont consignés dans
`cahier-de-labo/` (voir son `README.md`) : on n'y réécrit jamais le passé.
