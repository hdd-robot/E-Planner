// The listings of the EPDDL guide (arXiv:2601.20969, section 4) parse into
// the expected syntax trees.
#include "epddl/Parser.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace eplanner::epddl;

namespace {

template <class T>
const T& parsed(const ParseResult& result) {
    std::string messages;
    for (const auto& d : result.diagnostics)
        messages += d.toString() + "\n";
    INFO(messages);
    REQUIRE(result.diagnostics.empty());
    REQUIRE(result.file.has_value());
    REQUIRE(std::holds_alternative<T>(*result.file));
    return std::get<T>(*result.file);
}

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

} // namespace

TEST_CASE("listings 1 to 3: objects, agents, groups and group modalities", "[epddl][parser][guide]") {
    ParseResult result = parseText(kCourses, "courses.epddl");
    const Problem& p = parsed<Problem>(result);
    REQUIRE(p.name.text == "courses-1");
    REQUIRE(p.domain.text == "courses");
    REQUIRE(p.requirements.size() == 3);
    REQUIRE(p.requirements[2].text == ":agent-groups");
    REQUIRE(p.objects.size() == 1);
    // "x+ - type" (guide 4.2.2): the seven names before the first dash are
    // all of type programme, as in PDDL.
    REQUIRE(p.objects[0].size() == 2);
    REQUIRE(p.objects[0][0].names.size() == 7);
    REQUIRE(p.objects[0][0].type->primitives[0].text == "programme");
    REQUIRE(p.objects[0][1].names.size() == 3);
    REQUIRE(p.agents[0][1].names[1].text == "Jones");
    REQUIRE(p.agentGroups.size() == 2);
    REQUIRE(p.agentGroups[0].type->text == "students");
    REQUIRE(p.agentGroups[0].agents.kind == List<TermTuple>::Kind::Forall);
    REQUIRE(p.agentGroups[0].agents.params[0].condition.size() == 1);
    REQUIRE(p.agentGroups[1].agents.kind == List<TermTuple>::Kind::Concat);
    REQUIRE(p.goals.size() == 2);
    const Formula& g = p.goals[0];
    REQUIRE(g.kind == Formula::Kind::Modal);
    REQUIRE(g.modality.box);
    REQUIRE(g.modality.index == Modality::Index::Group);
    REQUIRE(p.goals[1].modality.index == Modality::Index::Single);
    REQUIRE(p.goals[1].modality.term.text == "CS-students-Smith");
}

TEST_CASE("listing 4: explicit initial state", "[epddl][parser][guide]") {
    ParseResult result = parseText(kEbw1, "ebw1.epddl");
    const Problem& p = parsed<Problem>(result);
    REQUIRE(p.inits.size() == 1);
    const auto& s = std::get<ExplicitState>(p.inits[0].state);
    REQUIRE(s.worlds.size() == 3);
    REQUIRE(s.relations.size() == 3);
    REQUIRE(s.relations[0].owner.text == "A");
    REQUIRE(s.relations[0].pairs.kind == List<Pair>::Kind::Forall);
    REQUIRE(s.relations[1].pairs.items.size() == 5);
    REQUIRE(s.relations[1].pairs.items[2].element[0].second.text == "w3");
    REQUIRE(s.labels.size() == 3);
    REQUIRE(s.labels[2].atoms.items.size() == 7);
    REQUIRE(s.designated.size() == 2);
    const Formula& goal = p.goals.at(0);
    REQUIRE(goal.modality.kind == Modality::Kind::Common);
    REQUIRE(goal.modality.index == Modality::Index::All);
    REQUIRE(goal.children[0].atom.predicate.text == "on");
    // Positions: the goal formula starts on line 25, column 7.
    REQUIRE(goal.location.line == 25);
    REQUIRE(goal.location.column == 7);
    REQUIRE(*goal.location.file == "ebw1.epddl");
}

TEST_CASE("listings 5 and 6: finitary S5-theory and facts", "[epddl][parser][guide]") {
    ParseResult result = parseText(kEbw1Theory, "theory.epddl");
    const Problem& p = parsed<Problem>(result);
    const auto& theory = std::get<List<Formula>>(p.inits.at(0).state);
    REQUIRE(theory.kind == List<Formula>::Kind::Concat);
    REQUIRE(theory.items.size() == 4);
    const Formula& known = theory.items[2].element[0];
    REQUIRE(known.modality.kind == Modality::Kind::Common);
    REQUIRE(known.children[0].modality.kind == Modality::Kind::KnowingWhether);
    REQUIRE(known.children[0].modality.term.text == "L");
    REQUIRE(p.factsInits.at(0).size() == 2);
    REQUIRE(p.factsInits[0][1].arguments[1].text == "room3");
    REQUIRE(p.goals.at(0).kind == Formula::Kind::True);
}

TEST_CASE("listings 7 and 9: action type library", "[epddl][parser][guide]") {
    ParseResult result = parseText(kMyLibrary, "my-library.epddl");
    const Library& lib = parsed<Library>(result);
    REQUIRE(lib.name.text == "my-library");
    REQUIRE(lib.actionTypes.size() == 5);
    const ActionType& qp = lib.actionTypes[3];
    REQUIRE(qp.name.text == "quasi-private-announcement");
    REQUIRE(qp.events.size() == 3);
    REQUIRE(qp.observabilityTypes.size() == 3);
    REQUIRE(qp.relations.size() == 3);
    REQUIRE(qp.designated.size() == 1);
    REQUIRE(qp.conditions.size() == 3);
    REQUIRE(qp.conditions[2].event.text == "?nil");
    REQUIRE(qp.conditions[2].conditions == std::vector<EventCondition>{EventCondition::TrivialEvent});
}

TEST_CASE("listings 10 to 12: domain", "[epddl][parser][guide]") {
    ParseResult result = parseText(kEbwDomain, "domain.epddl");
    const Domain& d = parsed<Domain>(result);
    REQUIRE(d.libraries.size() == 1);
    REQUIRE(d.predicates.size() == 2);
    REQUIRE(d.predicates[0].parameters[1].type->either);
    REQUIRE(d.events.size() == 5);
    const EventDecl& move = d.events[0];
    REQUIRE(move.parameters.size() == 2);
    REQUIRE(move.effects.at(0).items.size() == 4);
    REQUIRE_FALSE(move.effects[0].items[1].element[0].literal.positive);
    REQUIRE(d.events[2].precondition.empty());
    REQUIRE(d.events[2].effects.empty());
    REQUIRE(d.actions.size() == 3);
    const ActionDecl& a = d.actions[0];
    REQUIRE(a.parameters.condition.size() == 1);
    REQUIRE(a.actionType.text == "private");
    REQUIRE(a.events.size() == 2);
    REQUIRE(a.observability.at(0).items[1].kind == List<ObsCondition>::Kind::Forall);
    REQUIRE(d.actions[1].actionType.text == "basic");
    REQUIRE(d.actions[1].observability.at(0).element[0].kind == ObsCondition::Kind::Default);
}

TEST_CASE("if-then-else observability conditions", "[epddl][parser]") {
    ParseResult result = parseText(R"(
(define (domain d)
  (:action a
    :parameters (?i - agent)
    :action-type (basic (e ?i))
    :observability-conditions (:and
      (?i (if (looking ?i) Fully else-if (near ?i) Partially else Oblivious))
      (?j (if (looking ?j) Fully)) ))
))", "d.epddl");
    const Domain& d = parsed<Domain>(result);
    const auto& conds = d.actions.at(0).observability.at(0).items;
    const ObsCondition& c = conds.at(0).element.at(0);
    REQUIRE(c.kind == ObsCondition::Kind::IfThenElse);
    REQUIRE(c.branches.size() == 2);
    REQUIRE(c.branches[1].type.text == "Partially");
    REQUIRE(c.otherwise->text == "Oblivious");
    REQUIRE_FALSE(conds.at(1).element.at(0).otherwise.has_value());
}
