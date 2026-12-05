// Formula arena (architecture, section 5.2).
#include "GuideExamples.hpp"

#include "core/Error.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace eplanner::test;

TEST_CASE("identical formulas share one node", "[del][formula]") {
    Blocks b;
    FormulaId f = b.knows(kA, b.all({b.p("on b2 b1"), b.p("clear b2")}));
    FormulaId g = b.knows(kA, b.all({b.p("clear b2"), b.p("on b2 b1")}));
    REQUIRE(f == g);
    REQUIRE(b.p("on b2 b1") == b.p("on b2 b1"));
}

TEST_CASE("normalisation keeps the meaning", "[del][formula]") {
    Blocks b;
    FormulaArena& a = b.arena;
    FormulaId p = b.p("on b2 b1");
    FormulaId q = b.p("clear b2");
    FormulaId r = b.p("clear b3");

    REQUIRE(a.negation(a.negation(p)) == p);
    REQUIRE(a.negation(a.top()) == a.bottom());
    REQUIRE(a.conjunction(p, a.top()) == p);
    REQUIRE(a.conjunction(p, a.bottom()) == a.bottom());
    REQUIRE(a.disjunction(p, a.top()) == a.top());
    REQUIRE(a.disjunction(p, a.bottom()) == p);
    REQUIRE(a.conjunction(p, a.negation(p)) == a.bottom());
    REQUIRE(a.disjunction(p, a.negation(p)) == a.top());
    REQUIRE(a.conjunction({}) == a.top());
    REQUIRE(a.disjunction({}) == a.bottom());
    REQUIRE(a.conjunction(p, p) == p);
    // Flattened and sorted: (p and (q and r)) = ((r and p) and q).
    REQUIRE(a.conjunction(p, a.conjunction(q, r)) == a.conjunction(a.conjunction(r, p), q));
    REQUIRE(a.children(a.conjunction(p, a.conjunction(q, r))).size() == 3);
    REQUIRE(a.implication(p, q) == a.disjunction(a.negation(p), q));
}

TEST_CASE("modal constants are simplified on every frame only", "[del][formula]") {
    Blocks b;
    FormulaArena& a = b.arena;
    GroupId g = b.group({kA, kL});
    REQUIRE(a.modal(FormulaKind::Box, g, a.top()) == a.top());
    REQUIRE(a.modal(FormulaKind::CBox, g, a.top()) == a.top());
    REQUIRE(a.modal(FormulaKind::Diamond, g, a.bottom()) == a.bottom());
    REQUIRE(a.modal(FormulaKind::CDiamond, g, a.bottom()) == a.bottom());
    REQUIRE(a.modal(FormulaKind::KwBox, g, a.bottom()) == a.top());
    REQUIRE(a.modal(FormulaKind::KwDiamond, g, a.top()) == a.bottom());
    // [G] false is not false: R_i may be empty.
    REQUIRE(a.kind(a.modal(FormulaKind::Box, g, a.bottom())) == FormulaKind::Box);
    REQUIRE(a.kind(a.modal(FormulaKind::Diamond, g, a.top())) == FormulaKind::Diamond);
}

TEST_CASE("each node knows its modal depth and its agents", "[del][formula]") {
    Blocks b;
    FormulaId p = b.p("on b2 b1");
    FormulaId f = b.knows(kL, b.all({b.knows(kA, p), b.knows(kR, p)}));
    REQUIRE(b.arena.modalDepth(p) == 0);
    REQUIRE(b.arena.modalDepth(f) == 2);
    REQUIRE_FALSE(b.arena.agentsOf(p).valid());
    REQUIRE(b.arena.agents(b.arena.agentsOf(f)) == std::vector<AgentId>{kA, kL, kR});
}

TEST_CASE("groups are sets of agents", "[del][formula]") {
    Blocks b;
    REQUIRE(b.group({kR, kA, kR}) == b.group({kA, kR}));
    REQUIRE(b.arena.agents(b.group({kR, kA})) == std::vector<AgentId>{kA, kR});
    REQUIRE_THROWS_AS(b.group({}), eplanner::core::InternalError);
    REQUIRE_THROWS_AS(b.group({AgentId(3)}), eplanner::core::InternalError);
}

TEST_CASE("formulas print in EPDDL syntax", "[del][formula]") {
    Blocks b;
    auto atom = [](AtomId p) { return Blocks::atomNames()[p.value()]; };
    auto agent = [](AgentId i) { return std::string(1, "alr"[i.value()]); };
    FormulaId f = b.modal(FormulaKind::KwBox, {kA, kR}, b.no(b.p("on b2 b1")));
    REQUIRE(toString(b.arena, f, atom, agent) == "([Kw. (a r)] (not (on b2 b1)))");
    FormulaId g = b.modal(FormulaKind::CDiamond, {kL}, b.knows(kA, b.p("clear b2")));
    REQUIRE(toString(b.arena, g, atom, agent) == "(<C. l> ([a] (clear b2)))");
}

TEST_CASE("a frozen arena refuses new formulas", "[del][formula]") {
    Blocks b;
    FormulaId p = b.p("on b2 b1");
    b.arena.freeze();
    REQUIRE(b.p("on b2 b1") == p);
    REQUIRE_THROWS_AS(b.p("clear b2"), eplanner::core::InternalError);
}
