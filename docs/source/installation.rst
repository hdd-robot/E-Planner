Installation
============

.. note::

   A venir avec le jalon 1 (squelette CMake).

Prévu : un compilateur C++17, CMake, Flex et Bison ; construction sur Linux
x86-64 et ARM64 ; installation de la commande ``e-planner`` et de la
bibliothèque, utilisable par ``find_package(E-Planner)``.

Documentation
-------------

Pour construire ce site :

.. code-block:: console

   $ python3 -m venv docs/venv
   $ docs/venv/bin/pip install -r docs/requirements.txt
   $ make -C docs html SPHINXBUILD=$PWD/docs/venv/bin/sphinx-build

Le site est produit dans ``docs/build/html``.
