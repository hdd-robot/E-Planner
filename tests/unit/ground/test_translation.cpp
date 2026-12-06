// Translation of formulas, tau (guide, Definition 24; architecture,
// section 11).
#include "epddl/Analysis.hpp"
#include "ground/Translation.hpp"

#include "../epddl/GuideListings.hpp"

#include <catch2/catch_test_macros.hpp>

#include <string>

using namespace eplanner;
using namespace eplanner::epddl;
namespace guide = eplanner::test::guide;

namespace {

/// A grounding context for the formulas of a specification.
struct Context {
    Analysis analysis;
    ground::AtomTable atoms;
    ground::AgentTable agents;
    del::FormulaArena arena;
    Expander expander;
    ground::Translator translator;

    explicit Context(Analysis a)
        : analysis(std::move(a)), atoms(ground::groundAtoms(analysis.symbols)),
          agents(ground::groundAgents(analysis.symbols)), arena(atoms.size(), agents.size()),
          expander(analysis.symbols, analysis.specification.problem),
          translator(analysis.symbols, analysis.specification.problem, expander, atoms, agents,
                     arena) {}

    std::string text(core::FormulaId f) const {
        return del::toString(
            arena, f, [&](core::AtomId p) { return atoms.name(p); },
            [&](core::AgentId i) { return agents.name(i); });
    }
};

Analysis analyse(std::vector<Source> sources) {
    LoadResult loaded = loadSources(sources);
    for (const auto& d : loaded.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(loaded.specification.has_value());
    AnalysisResult r = analyze(std::move(*loaded.specification));
    for (const auto& d : r.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(r.analysis.has_value());
    return std::move(*r.analysis);
}

const std::string kRequirements =
    ":agent-groups :equality :modal-goals :common-knowledge :group-modalities "
    ":knowing-whether :list-comprehensions :universal-goals :existential-goals "
    ":negative-goals :lists";

/// Listing 4 with the given goal and every requirement it may need.
Analysis ebw1(const std::string& goal, const std::string& extra = "") {
    std::string problem = guide::kEbw1;
    problem.replace(problem.find(":agent-groups)"), 14, kRequirements + ")" + extra);
    problem.replace(problem.find("([C. All] (on b2 b1))"), 21, goal);
    return analyse({{"p.epddl", problem}, {"d.epddl", guide::kEbwDomain},
                    {"l.epddl", guide::kMyLibrary}});
}

} // namespace

TEST_CASE("the goal of listing 4 (guide 5.2)", "[ground][translation][guide]") {
    Context c(ebw1("([C. All] (on b2 b1))"));
    REQUIRE(c.text(c.translator.goal()) == "([C. (A L R)] (on b2 b1))");
}

TEST_CASE("example 16: quantifiers and modality indices", "[ground][translation][guide]") {
    Context c(ebw1("([C. (:forall (?i - agent) (?i))]"
                   "  (forall (?i - agent | (/= ?i A))"
                   "    (exists (?b - block | (and (/= ?b b1) (/= ?b b2)))"
                   "      ([Kw. ?i] (on ?b b1)))))"));
    const core::FormulaId g = c.translator.goal();
    // C_{A,L,R} ((Kw L on b3 b1 or Kw L on b4 b1) and (Kw R on b3 b1 or
    // Kw R on b4 b1)); the arena sorts the operands of and and or.
    del::FormulaArena& a = c.arena;
    const auto on = [&](const char* key) { return a.atom(*c.atoms.find(key)); };
    const auto kw = [&](const char* agent, core::FormulaId f) {
        return a.modal(del::FormulaKind::KwBox, a.group(*c.agents.find(agent)), f);
    };
    const core::FormulaId expected = a.modal(
        del::FormulaKind::CBox,
        a.group({*c.agents.find("A"), *c.agents.find("L"), *c.agents.find("R")}),
        a.conjunction(a.disjunction(kw("L", on("on b3 b1")), kw("L", on("on b4 b1"))),
                      a.disjunction(kw("R", on("on b3 b1")), kw("R", on("on b4 b1")))));
    INFO(c.text(g));
    REQUIRE(g == expected);
}

TEST_CASE("translation: equality, connectives, empty groups", "[ground][translation]") {
    Context c(ebw1("(and (= b1 b1) (not (/= b1 b2)) (imply (on b1 b2) (on b2 b1))"
                   "     ([(:forall (?i - agent | (= ?i b1)) (?i))] (on b1 b2))"
                   "     (or (false) (<(:forall (?i - agent | (= ?i b1)) (?i))> (true))))"));
    // (= b1 b1) and (not (/= b1 b2)) are true; [] phi is true; <> phi is
    // false, so the or is false, and so is the whole goal.
    REQUIRE(c.translator.goal() == c.arena.bottom());
}

TEST_CASE("translation: agent groups", "[ground][translation]") {
    Context c(ebw1("(and ([G] (on b1 b2)) ([(:and (A) (H))] (on b1 b2)))",
                   " (:agent-groups (G (:and (L) (R))) (H (:and (G) (R))))"));
    REQUIRE(c.text(c.translator.goal()) ==
            "(and ([(L R)] (on b1 b2)) ([(A L R)] (on b1 b2)))");
}

TEST_CASE("translation: a group that contains itself through :forall",
          "[ground][translation]") {
    // The analysis cannot see this cycle: G contains every agent group.
    Context c(ebw1("([G] (on b1 b2))",
                   " (:agent-groups (G (:forall (?g - agent-group) (?g))))"));
    try {
        c.translator.goal();
        FAIL("no error");
    } catch (const ground::GroundingError& e) {
        REQUIRE(e.diagnostic().code == "ground.group-cycle");
    }
}
