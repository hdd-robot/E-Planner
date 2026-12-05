Référence de l'API
==================

Cette page décrit l'API **réellement disponible**. Elle se remplit à chaque
jalon, en même temps que le code : une classe ou une fonction n'y figure que
lorsqu'elle existe et qu'elle est testée. L'API prévue est décrite dans
``cahier-de-labo/architecture.org`` (section 8).

Tout est dans l'espace de noms ``eplanner``. Un seul en-tête suffit :

.. code-block:: cpp

   #include <eplanner/EPlanner.hpp>

.. cpp:namespace:: eplanner

Version et construction
-----------------------

En-têtes ``eplanner/Version.hpp`` et ``eplanner/BuildInfo.hpp``.

.. c:macro:: EPLANNER_VERSION_MAJOR
             EPLANNER_VERSION_MINOR
             EPLANNER_VERSION_PATCH
             EPLANNER_VERSION_STRING

   Version des en-têtes avec lesquels un programme est compilé, par exemple
   ``"0.0.1"``. Avant 1.0, un changement de version mineure peut casser
   l'API.

.. cpp:function:: const char* version() noexcept

   Version de la bibliothèque avec laquelle le programme s'exécute. Elle
   peut différer de :c:macro:`EPLANNER_VERSION_STRING` si le programme
   s'exécute avec une autre bibliothèque partagée que celle de sa
   compilation.

.. cpp:struct:: BuildInfo

   Comment la bibliothèque a été construite. Tout résultat destiné à être
   reproduit la porte.

   .. cpp:member:: std::string version

      ``"MAJOR.MINOR.PATCH"``.

   .. cpp:member:: std::string compiler

      Nom et version du compilateur.

   .. cpp:member:: std::string build_type

      Type de build CMake, par exemple ``"Release"``.

   .. cpp:member:: std::string sanitizer

      ``""``, ``"address"`` ou ``"thread"``.

   .. cpp:member:: bool stats

      Statistiques détaillées compilées (option ``EPLANNER_STATS``).

   .. cpp:member:: bool trace

      Puits de traces compilé (option ``EPLANNER_TRACE``).

.. cpp:function:: BuildInfo buildInfo()

   Configuration de construction de la bibliothèque en cours d'exécution.

Chargement d'une tâche
----------------------

A venir (jalons 2, 4 et 5).

Etats
-----

A venir (jalon 2).

Recherche
---------

A venir (jalon 3).

Validation et explication
-------------------------

A venir (jalon 6).

Exécution en ligne
------------------

A venir (jalon 7).

Diagnostics, erreurs et traces
------------------------------

A venir.
