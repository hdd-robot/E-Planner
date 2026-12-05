Utilisation
===========

.. code-block:: console

   $ e-planner COMMANDE [ARGUMENTS...]

Commandes
---------

.. code-block:: console

   $ e-planner solve    FICHIERS... [-L DIR] [options]
   $ e-planner validate FICHIERS... --plan PLAN
   $ e-planner ground   FICHIERS... [-o tache.json]
   $ e-planner check    FICHIERS...

.. note::

   Ces quatre commandes arrivent avec les jalons suivants ; pour l'instant,
   elles répondent qu'elles ne sont pas encore disponibles.

Options générales :

``-h``, ``--help``
   affiche l'aide.

``-V``, ``--version``
   affiche la version et la configuration de construction (compilateur, type
   de build, sanitizer, statistiques et traces compilées ou non).

Sorties
-------

La sortie standard ne porte que le résultat demandé (un plan, un document
JSON) ; tous les messages vont sur la sortie d'erreur. On peut donc écrire :

.. code-block:: console

   $ e-planner solve ... > plan.txt

Codes de sortie
---------------

Ils font partie de l'interface et ne changeront pas.

.. list-table::
   :header-rows: 1
   :widths: 10 90

   * - Code
     - Signification
   * - 0
     - succès (plan trouvé, commande exécutée)
   * - 1
     - insoluble : tout l'espace atteignable a été exploré sans trouver de
       plan
   * - 2
     - limite atteinte (temps, noeuds ou mémoire)
   * - 3
     - erreur dans l'entrée : ligne de commande, fichier, EPDDL ou JSON
   * - 4
     - erreur interne d'E-Planner (un bug : merci de le signaler)
