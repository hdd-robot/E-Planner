// Model checking on the state of figure 3 (guide, examples 2 to 6;
// architecture, section 6.1).
#include "GuideExamples.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace eplanner::test;

TEST_CASE("the state of figure 3 is an S5 state with three worlds", "[del][check][guide]") {
    Blocks b;
    State s = b.figure3({1});
    REQUIRE(s.numWorlds() == 3);
    REQUIRE(s.designated().count() == 1);
    for (AgentId i : {kA, kL, kR})
        REQUIRE(isS5(s.relation(i)));
}

TEST_CASE("example 3: l knows that a and r do not know where b1 is", "[del][check][guide]") {
    Blocks b;
    State s = b.figure3({1});
    std::vector<FormulaId> ignorance;
    for (AgentId i : {kA, kR})
        for (const char* x : {"on b2 b1", "on b3 b1", "on b4 b1"})
            ignorance.push_back(b.no(b.knows(i, b.p(x))));
    REQUIRE(b.holds(s, b.knows(kL, b.all(ignorance))));
    // Example 2, for a alone.
    REQUIRE(b.holds(s, b.all({b.no(b.knows(kA, b.p("on b2 b1"))),
                              b.no(b.knows(kA, b.p("on b3 b1"))),
                              b.no(b.knows(kA, b.p("on b4 b1")))})));
}

TEST_CASE("example 4: truth in a multi-pointed state", "[del][check][guide]") {
    Blocks b;
    FormulaId psi = b.knows(kL, b.p("on b2 b1"));
    REQUIRE(b.holds(b.figure3({1}), psi));
    State local = b.figure3({1, 2}); // s_r, local for r
    REQUIRE_FALSE(b.holds(local, psi));
    REQUIRE_FALSE(b.holds(local, b.no(psi)));
}

TEST_CASE("example 6: common knowledge", "[del][check][guide]") {
    Blocks b;
    State s = b.figure3({1});
    std::vector<AgentId> all = {kA, kL, kR};
    FormulaId phi = b.all({b.p("clear b2"), b.p("clear b3"), b.p("clear b4")});
    FormulaId psi = b.all({b.p("on b1 c1"), b.p("on b2 b1")});
    REQUIRE(b.holds(s, b.modal(FormulaKind::CBox, all, phi)));
    REQUIRE_FALSE(b.holds(s, b.modal(FormulaKind::CBox, all, psi)));
    // psi is only known by l.
    REQUIRE(b.holds(s, b.knows(kL, psi)));
    REQUIRE(b.holds(s, b.modal(FormulaKind::CDiamond, all, b.no(psi))));
}

TEST_CASE("group modalities follow section 2.2.3", "[del][check][guide]") {
    Blocks b;
    State s = b.figure3({1});
    FormulaId p = b.p("on b2 b1");
    // In w1, l sees every block; a sees from above; r cannot tell w1 from w2.
    REQUIRE(b.holds(s, b.modal(FormulaKind::KwBox, {kL}, p)));
    REQUIRE_FALSE(b.holds(s, b.modal(FormulaKind::KwBox, {kA}, p)));
    REQUIRE_FALSE(b.holds(s, b.modal(FormulaKind::KwBox, {kA, kL}, p)));
    REQUIRE(b.holds(s, b.modal(FormulaKind::KwDiamond, {kA, kL}, p)));
    REQUIRE_FALSE(b.holds(s, b.modal(FormulaKind::KwDiamond, {kL}, p)));
    // [G] is "everybody", <G> is "somebody".
    REQUIRE_FALSE(b.holds(s, b.modal(FormulaKind::Box, {kA, kL}, p)));
    REQUIRE(b.holds(s, b.modal(FormulaKind::Diamond, {kA, kL}, b.no(p))));
    REQUIRE_FALSE(b.holds(s, b.modal(FormulaKind::Diamond, {kL}, b.no(p))));
    // [Kw. G] phi is [Kw. G] not phi.
    REQUIRE(b.holds(s, b.modal(FormulaKind::KwBox, {kL}, b.no(p))));
}

TEST_CASE("common knowledge uses one or more steps of R_G", "[del][check]") {
    // A chain w0 -a-> w1 -b-> w2 where p is false in w0 only: [C. {a,b}] p
    // holds in w0 (w0 itself is not reached), [a] p holds but [C. a] q does
    // not when q is false in w2 only.
    FormulaArena arena(2, 2);
    LabelTable labels(2);
    Bitset v0(2), v1(2), v2(2);
    v1.set(0);
    v2.set(0);
    v0.set(1);
    v1.set(1);
    KripkeBuilder model(2);
    WorldId w0 = model.addWorld(labels.intern(v0));
    WorldId w1 = model.addWorld(labels.intern(v1));
    WorldId w2 = model.addWorld(labels.intern(v2));
    model.addEdge(AgentId(0), w0, w1);
    model.addEdge(AgentId(1), w1, w2);
    model.designate(w0);
    State s = canonicalize(model, labels);
    ModelChecker checker(arena, labels, s);
    FormulaId p = arena.atom(AtomId(0));
    FormulaId q = arena.atom(AtomId(1));
    GroupId ab = arena.group({AgentId(0), AgentId(1)});
    GroupId a = arena.group(AgentId(0));
    REQUIRE_FALSE(checker.holds(p));
    REQUIRE(checker.holds(arena.modal(FormulaKind::CBox, ab, p)));
    REQUIRE(checker.holds(arena.modal(FormulaKind::Box, a, q)));
    REQUIRE(checker.holds(arena.modal(FormulaKind::CBox, a, q)));
    REQUIRE_FALSE(checker.holds(arena.modal(FormulaKind::CBox, ab, q)));
    REQUIRE(checker.holds(arena.modal(FormulaKind::CDiamond, ab, arena.negation(q))));
}
