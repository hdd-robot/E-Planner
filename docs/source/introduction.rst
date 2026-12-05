Introduction
============

Planification épistémique
-------------------------

Un planificateur classique raisonne sur l'état du monde. Un planificateur
**épistémique** raisonne aussi sur ce que savent et croient les agents : ce
que sait le robot, ce qu'il sait que l'humain ignore, ce que l'humain croit
que le robot a vu. Le but peut porter sur ces connaissances, par exemple
"tous les agents savent que la boîte est vide".

E-Planner repose sur la logique épistémique dynamique (DEL) :

- un **état** est un modèle de Kripke multi-pointé : des mondes possibles,
  pour chaque agent une relation qui dit quels mondes il ne distingue pas,
  et les mondes désignés ;
- une **action** est un modèle d'événements : ce qui peut se passer, et ce
  que chaque agent en perçoit ;
- appliquer une action est une **mise à jour par produit**.

EPDDL
-----

Une tâche EPDDL se compose de trois sortes de fichiers :

``action-type-library``
   Les types d'action : la forme de l'observation (événements, types
   d'observateurs, qui distingue quoi), réutilisable d'un domaine à l'autre.

``domain``
   Les types, prédicats, événements et actions ; chaque action est liée à un
   type d'action et dit quel agent l'observe de quelle façon.

``problem``
   Les objets, les agents, l'état initial et le but.

Le guide officiel d'EPDDL fait foi pour la syntaxe et la sémantique.

.. A completer au fil des jalons : un exemple commente de bout en bout.
