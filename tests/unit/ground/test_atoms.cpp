// Ground atoms and agents (guide, section 5.1; architecture, section 11).
#include "epddl/Analysis.hpp"
#include "ground/Atoms.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>
#include <vector>

using namespace eplanner;
using namespace eplanner::epddl;

namespace {

Analysis analyse(const std::string& problem, const std::string& domain) {
    LoadResult loaded = loadSources({{"p.epddl", problem}, {"d.epddl", domain}});
    for (const auto& d : loaded.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(loaded.specification.has_value());
    AnalysisResult r = analyze(std::move(*loaded.specification));
    for (const auto& d : r.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(r.analysis.has_value());
    return std::move(*r.analysis);
}

const std::string kDomain =
    "(define (domain d) (:requirements :typing :facts)"
    " (:types block - object)"
    " (:predicates (on ?x - block ?y - object) (lit) (sees ?i - agent ?x - block)"
    "  (:fact heavy ?x - block)))";

const std::string kProblem =
    "(define (problem p) (:domain d) (:requirements :typing :facts)"
    " (:agents R L) (:objects b1 b2 - block t)"
    " (:init :worlds (w) :relations (R (w w) L (w w)) :labels (w (lit)) :designated (w)))";

} // namespace

TEST_CASE("atoms: instances of the predicates that are not facts", "[ground][atoms]") {
    const Analysis a = analyse(kProblem, kDomain);
    const ground::AtomTable atoms = ground::groundAtoms(a.symbols);
    // Declaration order of the predicates, then lexicographic order of the
    // entities; t is an object, not a block; heavy is a fact.
    REQUIRE(atoms.names() == std::vector<std::string>{
                                 "on b1 b1", "on b1 b2", "on b1 t", "on b2 b1", "on b2 b2",
                                 "on b2 t", "lit", "sees R b1", "sees R b2", "sees L b1",
                                 "sees L b2"});
    REQUIRE(atoms.find("on b2 t").has_value());
    REQUIRE(atoms.find("on b2 t")->value() == 5);
    REQUIRE_FALSE(atoms.find("heavy b1").has_value());
    REQUIRE(atoms.name(core::AtomId(6)) == "lit");
}

TEST_CASE("agents: in declaration order", "[ground][atoms]") {
    const Analysis a = analyse(kProblem, kDomain);
    const ground::AgentTable agents = ground::groundAgents(a.symbols);
    REQUIRE(agents.names() == std::vector<std::string>{"R", "L"});
    REQUIRE(agents.find("L")->value() == 1);
    REQUIRE_FALSE(agents.find("b1").has_value());
    // On a temporary table, the names are moved out, not referenced.
    std::size_t count = 0;
    for (const std::string& name : ground::groundAgents(a.symbols).names())
        count += name.size();
    REQUIRE(count == 2);
}

TEST_CASE("names: a name is added once", "[ground][atoms]") {
    ground::AtomTable table;
    table.add("p");
    REQUIRE_THROWS_AS(table.add("p"), core::InternalError);
    REQUIRE_THROWS_AS(table.name(core::AtomId(1)), core::InternalError);
}
