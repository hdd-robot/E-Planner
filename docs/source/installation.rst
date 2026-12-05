Installation
============

Dépendances
-----------

- un compilateur C++17 (GCC 11 ou plus, ou Clang 14 ou plus) ;
- CMake 3.16 ou plus ;
- Flex 2.6 et Bison 3.5 ou plus, à la construction seulement (parseur
  EPDDL) ;
- Catch2 version 3, seulement pour les tests.

Sur Ubuntu 24.04 :

.. code-block:: console

   $ sudo apt install build-essential cmake flex bison catch2

E-Planner se construit sur Linux x86-64 et ARM64 (par exemple un Raspberry
Pi 4), avec les mêmes résultats sur les deux.

Compilation
-----------

.. code-block:: console

   $ cmake -S . -B build
   $ cmake --build build -j
   $ ctest --test-dir build

Sans type de build précisé, E-Planner se construit en ``Release``.

Options CMake
-------------

.. list-table::
   :header-rows: 1
   :widths: 30 15 55

   * - Option
     - Défaut
     - Effet
   * - ``EPLANNER_BUILD_TESTS``
     - ``ON``
     - construit les tests (demande Catch2 v3)
   * - ``BUILD_SHARED_LIBS``
     - ``OFF``
     - bibliothèque partagée au lieu de statique
   * - ``EPLANNER_STATS``
     - ``ON``
     - compile les statistiques détaillées et le chronométrage fin ;
       ``OFF`` : ce code n'est pas compilé du tout
   * - ``EPLANNER_TRACE``
     - ``ON``
     - compile le puits de traces ; ``OFF`` : ce code n'est pas compilé du
       tout
   * - ``EPLANNER_SANITIZE``
     - vide
     - ``address`` (ASan et UBSan) ou ``thread`` (TSan)
   * - ``EPLANNER_WERROR``
     - ``OFF``
     - les avertissements du compilateur deviennent des erreurs

Les statistiques et les traces servent au développement, aux tests et aux
campagnes de mesure. Pour un build de production (un robot, une compétition),
on peut les couper à la compilation :

.. code-block:: console

   $ cmake -S . -B build -DEPLANNER_STATS=OFF -DEPLANNER_TRACE=OFF

La commande ``e-planner --version`` dit comment elle a été construite.

Installation
------------

.. code-block:: console

   $ cmake --install build --prefix /usr/local

Cela installe la commande ``e-planner``, la bibliothèque ``libeplanner``,
ses en-têtes publics (``eplanner/...``) et les fichiers CMake qui permettent,
dans un autre projet :

.. code-block:: cmake

   find_package(E-Planner 0.0 REQUIRED)
   target_link_libraries(mon_programme PRIVATE eplanner::eplanner)

Avant la version 1.0, seules les versions de même numéro mineur sont
déclarées compatibles.

Documentation
-------------

Pour construire ce site :

.. code-block:: console

   $ python3 -m venv docs/venv
   $ docs/venv/bin/pip install -r docs/requirements.txt
   $ make -C docs html SPHINXBUILD=$PWD/docs/venv/bin/sphinx-build

Le site est produit dans ``docs/build/html``.
