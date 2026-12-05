// The listings of the EPDDL guide (arXiv:2601.20969, section 4) parse into
// the expected syntax trees.
#include "epddl/Parser.hpp"

#include "GuideListings.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace eplanner::epddl;
using namespace eplanner::test::guide;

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
