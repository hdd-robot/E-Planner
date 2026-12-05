E-Planner
=========

**E-Planner** est un planificateur **épistémique** écrit en C++17, fondé sur la
logique épistémique dynamique (DEL). Il implémente le langage **EPDDL** tel que
défini par son guide officiel (Burigana et Fabiano, arXiv:2601.20969). Il lit
une tâche EPDDL (problème, domaine, bibliothèques de types d'action) ou une
tâche groundée au format JSON du guide, cherche un plan, le valide et
l'explique. Il s'utilise de deux façons :

- en **ligne de commande**, avec la commande ``e-planner`` ;
- comme **bibliothèque C++**, intégrée à un autre logiciel par
  ``find_package(E-Planner)``, hors ligne ou en ligne (agir, percevoir,
  replanifier).

E-Planner est développé au LISV (UVSQ, Université Paris-Saclay) et distribué
sous licence GPL-3.

.. note::

   Le projet est en cours de construction. Les pages se remplissent jalon
   après jalon. La conception et l'avancement sont suivis dans le cahier de
   labo du dépôt : ``cahier-de-labo/architecture.org`` et
   ``cahier-de-labo/PLAN.org``.

.. grid:: 2
   :gutter: 3

   .. grid-item-card:: Installer
      :link: installation
      :link-type: doc

      Dépendances, compilation, options CMake, installation de la commande et
      de la bibliothèque.

   .. grid-item-card:: Utiliser la commande
      :link: utilisation
      :link-type: doc

      Planifier à partir de fichiers EPDDL, valider un plan, produire la tâche
      groundée en JSON.

   .. grid-item-card:: Référence de l'API
      :link: api
      :link-type: doc

      Les classes et fonctions publiques, au fur et à mesure qu'elles
      existent.


.. toctree::
   :maxdepth: 2
   :caption: Découvrir

   introduction

.. toctree::
   :maxdepth: 2
   :caption: Installer

   installation

.. toctree::
   :maxdepth: 2
   :caption: Utiliser

   utilisation

.. toctree::
   :maxdepth: 2
   :caption: API C++

   api

Index et recherche
==================

* :ref:`genindex`
* :ref:`search`
