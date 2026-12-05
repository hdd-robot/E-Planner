// The listings of the EPDDL guide (arXiv:2601.20969, section 4), shared by
// the parser and analysis tests.
#ifndef EPLANNER_TESTS_GUIDE_LISTINGS_HPP
#define EPLANNER_TESTS_GUIDE_LISTINGS_HPP

namespace eplanner::test::guide {

// Listings 2 (objects, agents, agent groups), 1 and 3 (formulas).
const char* const kCourses = R"(
(define (problem courses-1)
  (:domain courses)
  (:requirements :typing :list-comprehensions :agent-groups)
  (:objects
    lecture-room1 lecture-room2 plenary-room room
    comp-science engineering economics - programme
    algorithms analysis planning - courses
  )
  (:agents
    Anne Bob Carl Daphne - student
    Smith Jones - professor
  )
  (:agent-groups
    (CS-students - students
      (:forall (?i - student | (enrolled-in ?i comp-science))
        (?i)
      )
    )
    (CS-students-Smith
      (:and (CS-students) (Smith))
    )
  )
  (:goal
    ([
      (:and
        (Smith)
         (:forall (?i - student | (enrolled-in ?i comp-science))
           (?i)
         )
      )
    ] (teaches Smith algorithms)
    )
  )
  (:goal ( [CS-students-Smith] (teaches Smith algorithms) ))
)
)";

// Listing 4: explicit initial state of example 4.
const char* const kEbw1 = R"(
(define (problem ebw1)
  (:domain epistemic-blocks-world)
    (:requirements :typing :agent-groups)
    (:objects
      b1 b2 b3 b4 - block
      c1 c2 c3 - column
    )
    (:agents A L R)
    ; (:agent-groups (All (A L R)))
    (:init
      :worlds (w1 w2 w3)
      :relations ( A (:forall (?w ?v - world) (?w ?v))
                   L (:and (w1 w1) (w2 w2) (w2 w3) (w3 w2) (w3 w3))
                   R (:and (w1 w1) (w1 w2) (w2 w1) (w2 w2) (w3 w3)) )
      :labels ( w1 (:and (on b1 c1) (on b2 b1) (on b3 c2) (on b4 c3)
                         (clear b2) (clear b3) (clear b4))
                w2 (:and (on b1 c2) (on b2 c1) (on b3 b1) (on b4 c3)
                         (clear b2) (clear b3) (clear b4))
                w3 (:and (on b1 c3) (on b2 c1) (on b3 c2) (on b4 b1)
                         (clear b2) (clear b3) (clear b4)) )
      :designated (w1 w2)
    )
    (:goal
      ([C. All] (on b2 b1))
    )
)
)";

// Listing 5: the same state as a finitary S5-theory; listing 6: facts.
const char* const kEbw1Theory = R"(
(define (problem ebw1-theory)
  (:domain epistemic-blocks-world)
  (:agents A L R)
  (:init
    (:and
      ; 0. Actual configurations of the blocks
      (and (clear b2) (clear b3) (clear b4)
        (or (and (on b1 c1) (on b2 b1) (on b3 c2) (on b4 c3))
            (and (on b1 c2) (on b2 c1) (on b3 b1) (on b4 c3)) ))
      ; 1. Only the following configurations are possible
      ([C. All] (and
        (clear b2) (clear b3) (clear b4)
        (or (and (on b1 c1) (on b2 b1) (on b3 c2) (on b4 c3))
            (and (on b1 c2) (on b2 c1) (on b3 b1) (on b4 c3))
            (and (on b1 c3) (on b2 c1) (on b3 c2) (on b4 b1)) )))
      ; 2. (implicit)
      ; (:forall (?b - block | (/= ?b b1))
      ;   ([C. All] (<Kw. A> (on ?b b1))) )
      ; 3. Agent L knows whether b2 is on b1
      ([C. All] ([Kw. L] (on b2 b1)))
      ; 4. Agent R knows whether b4 is on b1
      ([C. All] ([Kw. R] (on b4 b1)))
    )
  )
  (:facts-init
    (adj room1 room2)
    (adj room2 room3)
  )
  (:goal (true))
)
)";

// Listing 7, plus the basic action type of listing 9.
const char* const kMyLibrary = R"(
(define (action-type-library my-library)
  (:requirements
    :partial-observability :multi-pointed-models :events-conditions
  )
  (:action-type public-ontic
    :events     (?e)
    :observability-types (Fully)
    :relations (Fully (?e ?e))
    :designated (?e)
    :conditions (?e :non-trivial-postconditions)
  )
  (:action-type private
    :events     (?e ?nil)
    :observability-types (Fully Oblivious)
    :relations (Fully      (:and (?e ?e ) (?nil ?nil))
                 Oblivious (:and (?e ?nil) (?nil ?nil)) )
    :designated (?e)
    :conditions (?nil :trivial-event)
  )
  (:action-type semi-private-sensing
    :events     (?e ?f)
    :observability-types (Fully Partially)
    :relations (Fully      (:and (?e ?e) (?f ?f))
                 Partially (:forall (?x ?y - event) (?x ?y)) )
    :designated (?e ?f)
    :conditions (?e :trivial-postconditions
                 ?f :trivial-postconditions )
  )
  (:action-type quasi-private-announcement
    :events     (?e ?f ?nil)
    :observability-types (Fully Partially Oblivious)
    :relations (Fully      (:forall (?x    - event) (?x ?x))
                 Partially (:forall (?x ?y - event) (?x ?y))
                 Oblivious (:forall (?x    - event) (?x ?nil)) )
    :designated (?e)
        :conditions (?e   :trivial-postconditions
                     ?f   :trivial-postconditions
                     ?nil :trivial-event )
    )
  (:action-type my-basic
    :events     (?e)
    :observability-types (Fully)
    :relations (Fully (?e ?e))
    :designated (?e)
    :conditions (?e :trivial-postconditions)
  )
)
)";

// Listings 10, 11 and 12 assembled into one domain.
const char* const kEbwDomain = R"(
(define (domain epistemic-blocks-world)
  (:action-type-libraries my-library)
  (:requirements
    :typing :list-comprehensions :partial-observability
    :ontic-actions :negative-preconditions :modal-preconditions
  )
  (:types block column)
  (:predicates
    (on ?b - block ?x - (either block column))
    (clear ?x - (either block column))
  )
  (:event e-move
    :parameters (?b - block ?x ?y - (either block column))
    :precondition (and (on ?b ?x) (clear ?b) (clear ?y))
    :effects (:and
           (on ?b ?y)
      (not (on ?b ?x))
           (clear ?x)
      (not (clear ?y)) )
  )
  (:event e-tell
    :parameters (?ag - agent ?b - block ?x - (either block column))
    :precondition ([?ag] (on ?b ?x))
    ; :effects ()
  )
  (:event nil
    ; :parameters ()
    ; :precondition (true)
    ; :effects ()
  )
  (:event e-peek-pos
    :parameters (?b - block ?x - (either block column))
    :precondition (on ?b ?x)
  )
  (:event e-peek-neg
    :parameters (?b - block ?x - (either block column))
    :precondition (not (on ?b ?x))
  )
  (:action move
    :parameters (?i    - agent
                 ?b    - block
                 ?x ?y - (either block column)
                   | (and (/= ?b ?x) (/= ?b ?y) (/= ?x ?y)) )
    :action-type (private (e-move ?b ?x ?y) (nil))
    :observability-conditions (:and
      (?i Fully)
      (:forall (?j - agent | (/= ?i ?j)) (?j Oblivious)) )
  )
  (:action tell
    :parameters (?i - agent
                 ?b - block
                 ?x - (either block column) | (/= ?b ?x) )
    :action-type (basic (e-tell ?i ?b ?x))
    :observability-conditions (default Fully)
  )
  (:action peek
    :parameters (?i - agent
                 ?b - block
                 ?x - (either block column) | (/= ?b ?x) )
    :action-type (semi-private-sensing (e-peek-pos ?b ?x)
                                       (e-peek-neg ?b ?x))
    :observability-conditions (:and
      (?i Fully)
      (default Partially) )
  )
)
)";

} // namespace eplanner::test::guide

#endif
