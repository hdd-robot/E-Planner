// Product update (Def. 12 and 18; architecture, section 6.2), on the
// examples of the guide.
#include "GuideExamples.hpp"

#include <catch2/catch_test_macros.hpp>

using namespace eplanner::test;

namespace {

/// s'_r of example 7: s_r (w1 and w2 designated) updated with the
/// announcement [r] not (on b1 c3).
///
/// Examples 8 and 13 apply a private move to s'_r, but by the definition of
/// applicability that precedes Def. 12 the move does not apply there: its
/// only designated event e needs [l] (on b2 b1), false in the designated
/// world v2. Figures 6 and 10 show the result from v1 alone, so those tests
/// start from v1 (`designated` = {1}) (journal, 2026-12-05).
State example7(Blocks& b, std::vector<int> designated = {1, 2},
               std::vector<std::string> extra = {}) {
    State s = b.figure3(std::move(designated), std::move(extra));
    return b.apply(s, b.announcement(b.knows(kR, b.no(b.p("on b1 c3")))));
}

/// Events e and nil of the private move of example 8 (agent l moves b2
/// from b1 to b3); `pre` is the precondition of e.
std::vector<Event> moveEvents(Blocks& b, FormulaId pre) {
    Event e{"e", pre,
            {{b.atom("on b2 b1"), b.arena.bottom()},
             {b.atom("clear b3"), b.arena.bottom()},
             {b.atom("on b2 b3"), b.arena.top()},
             {b.atom("clear b1"), b.arena.top()}}};
    Event nil{"nil", b.arena.top(), {}};
    return {e, nil};
}

FormulaId blocksReady(Blocks& b) {
    return b.knows(kL, b.all({b.p("on b2 b1"), b.p("clear b2"), b.p("clear b3")}));
}

} // namespace

TEST_CASE("example 7: public announcement", "[del][update][guide]") {
    Blocks b;
    FormulaId announced = b.knows(kR, b.no(b.p("on b1 c3")));
    State s = example7(b);
    // w3 does not satisfy the announcement: two worlds remain, both
    // designated, still linked for a and r.
    REQUIRE(s.numWorlds() == 2);
    REQUIRE(s.designated().count() == 2);
    REQUIRE(b.holds(s, b.modal(FormulaKind::CBox, {kA, kL, kR}, announced)));
    // l can now tell the two worlds apart; a and r still cannot.
    REQUIRE(b.holds(s, b.modal(FormulaKind::KwBox, {kL}, b.p("on b2 b1"))));
    REQUIRE(b.holds(s, b.modal(FormulaKind::CBox, {kA, kL, kR},
                               b.no(b.modal(FormulaKind::KwBox, {kA, kR}, b.p("on b2 b1"))))));
}

TEST_CASE("example 8: private ontic action", "[del][update][guide]") {
    Blocks b;
    State before = example7(b, {1});
    // Q_l is the identity; for the other agents, every event leads to nil.
    Relation identity = relation(2, {{0, 0}, {1, 1}});
    Relation oblivious = relation(2, {{0, 1}, {1, 1}});
    AbstractAction move = b.standard("privMove", moveEvents(b, blocksReady(b)), {0},
                                     {oblivious, identity, oblivious});
    REQUIRE_THROWS_AS(b.apply(example7(b), move), eplanner::core::ModelError);
    State s = b.apply(before, move);
    // (v1, e), (v1, nil), (v2, nil); only (v1, e) is designated.
    REQUIRE(s.numWorlds() == 3);
    REQUIRE(s.designated().count() == 1);
    REQUIRE(b.holds(s, b.p("on b2 b3")));
    REQUIRE(b.holds(s, b.knows(kL, b.p("on b2 b3"))));
    // a and r believe that nothing happened: their beliefs are those of s'_r.
    REQUIRE(b.holds(s, b.knows(kA, b.no(b.p("on b2 b3")))));
    REQUIRE(b.holds(s, b.knows(kR, b.no(b.p("on b2 b3")))));
    // The result is a KD45 state, not an S5 one.
    for (AgentId i : {kA, kL, kR})
        REQUIRE(isKD45(s.relation(i)));
    REQUIRE_FALSE(symmetric(s.relation(kA)));
    REQUIRE_FALSE(symmetric(s.relation(kR)));
}

TEST_CASE("example 9: quasi-private sensing action", "[del][update][guide]") {
    Blocks b;
    State before = example7(b);
    // a peeks under b2 (fully observant), r watches (partially observant),
    // l is distracted (oblivious). Events e, f, nil.
    Relation full = relation(3, {{0, 0}, {1, 1}, {2, 2}});
    Relation partial = relation(3, {{0, 0}, {0, 1}, {1, 0}, {1, 1}, {2, 2}});
    Relation oblivious = relation(3, {{0, 2}, {1, 2}, {2, 2}});
    FormulaId on = b.p("on b2 b1");
    FormulaId clear = b.p("clear b2");
    AbstractAction peek = b.standard(
        "quasiPrivPeek",
        {Event{"e", b.all({clear, on}), {}}, Event{"f", b.all({clear, b.no(on)}), {}},
         Event{"nil", b.arena.top(), {}}},
        {0, 1}, {full, oblivious, partial});
    State s = b.apply(before, peek);
    REQUIRE(s.numWorlds() == 4);
    REQUIRE(s.designated().count() == 2);
    REQUIRE(b.holds(s, b.modal(FormulaKind::KwBox, {kA}, on)));
    REQUIRE(b.holds(s, b.no(b.modal(FormulaKind::KwBox, {kR}, on))));
    REQUIRE(b.holds(s, b.knows(kL, b.no(b.modal(FormulaKind::KwBox, {kA, kR}, on)))));
    for (AgentId i : {kA, kL, kR})
        REQUIRE(isKD45(s.relation(i)));
    REQUIRE_FALSE(symmetric(s.relation(kL)));
}

TEST_CASE("example 10: non-deterministic action", "[del][update][guide]") {
    // The guide also puts the fresh atom "heads" (false in w) in the
    // precondition of e and "not heads" in that of f, yet states that both
    // events apply in w: we leave the coin out, which gives the result the
    // guide describes (journal, 2026-12-05).
    Blocks b;
    KripkeBuilder model(3);
    WorldId w = model.addWorld(b.label(
        {"on b1 c1", "on b3 c2", "on b2 b3", "on b4 c3", "clear b1", "clear b2", "clear b4"}));
    for (AgentId i : {kA, kL, kR})
        model.addEdge(i, w, w);
    model.designate(w);
    State s = canonicalize(model, b.labels);

    FormulaId ready = b.all({b.p("clear b1"), b.p("clear b4")});
    Event e{"e", b.all({b.p("on b1 c1"), ready}),
            {{b.atom("on b1 c1"), b.arena.bottom()},
             {b.atom("clear b4"), b.arena.bottom()},
             {b.atom("on b1 b4"), b.arena.top()},
             {b.atom("clear c1"), b.arena.top()}}};
    Event f{"f", b.all({b.p("on b4 c3"), ready}),
            {{b.atom("on b4 c3"), b.arena.bottom()},
             {b.atom("clear b1"), b.arena.bottom()},
             {b.atom("on b4 b1"), b.arena.top()},
             {b.atom("clear c3"), b.arena.top()}}};
    Relation identity = relation(2, {{0, 0}, {1, 1}});
    State t = b.apply(s, b.standard("coin", {e, f}, {0, 1}, {identity, identity, identity}));

    REQUIRE(t.numWorlds() == 2);
    REQUIRE(t.designated().count() == 2);
    for (AgentId i : {kA, kL, kR})
        REQUIRE(t.relation(i) == relation(2, {{0, 0}, {1, 1}}));
    FormulaId either = b.any({b.p("on b1 b4"), b.p("on b4 b1")});
    REQUIRE(b.holds(t, either));
    REQUIRE_FALSE(b.holds(t, b.p("on b1 b4")));
    REQUIRE_FALSE(b.holds(t, b.no(b.p("on b1 b4"))));
    // Not partial observability: everybody knows which move happened.
    REQUIRE(b.holds(t, b.modal(FormulaKind::CBox, {kA, kL, kR},
                               b.modal(FormulaKind::KwBox, {kA, kL, kR}, b.p("on b1 b4")))));
}

namespace {

/// absPrivMove(l, b2, b1, b3) of example 12, with types f (index 0) and
/// o (index 1).
AbstractAction absPrivMove(Blocks& b) {
    auto distracted = [&](AgentId i) { return b.p(std::string("distracted ") + "alr"[i.value()]); };
    std::vector<FormulaId> watchers;
    for (AgentId j : {kA, kL, kR})
        watchers.push_back(
            b.arena.implication(b.no(distracted(j)), b.knows(j, b.no(distracted(kL)))));
    FormulaId pre = b.all({b.no(distracted(kL)), blocksReady(b), b.all(watchers)});
    Relation qf = relation(2, {{0, 0}, {1, 1}});
    Relation qo = relation(2, {{0, 1}, {1, 1}});
    std::vector<FormulaId> obs; // obs_i(f), obs_i(o) for i = a, l, r
    for (AgentId i : {kA, kL, kR}) {
        if (i == kL) {
            obs.push_back(b.arena.top());
            obs.push_back(b.arena.bottom());
        } else {
            obs.push_back(b.no(distracted(i)));
            obs.push_back(distracted(i));
        }
    }
    Bitset designated(2);
    designated.set(0);
    return AbstractAction("absPrivMove", 3, moveEvents(b, pre), designated, {"f", "o"},
                          {qf, qo}, obs);
}

} // namespace

TEST_CASE("example 13: abstract product update", "[del][update][guide]") {
    Blocks b;
    State before = example7(b, {1}, {"distracted a"});
    AbstractAction move = absPrivMove(b);
    ModelChecker checker(b.arena, b.labels, before);
    REQUIRE(observabilityTypes(checker, move) ==
            std::vector<ObsTypeId>{ObsTypeId(1), ObsTypeId(0), ObsTypeId(0)});
    State s = update(checker, move, b.labels);
    REQUIRE(s.numWorlds() == 3);
    REQUIRE(b.holds(s, b.knows(kL, b.p("on b2 b3"))));
    REQUIRE(b.holds(s, b.knows(kR, b.p("on b2 b3"))));
    REQUIRE(b.holds(s, b.knows(kA, b.no(b.p("on b2 b3")))));

    // Example 14 and proposition 1: the abstract update equals the update
    // with the induced standard action.
    Relation qf = relation(2, {{0, 0}, {1, 1}});
    Relation qo = relation(2, {{0, 1}, {1, 1}});
    AbstractAction induced = b.standard("induced", moveEvents(b, move.event(EventId(0)).precondition),
                                        {0}, {qo, qf, qf});
    REQUIRE(b.apply(before, induced) == s);
}

TEST_CASE("an ambiguous observability type is an error", "[del][update][decision]") {
    // Decision 13.2: a is distracted in one designated world only, so no
    // type of a holds in the state.
    Blocks b;
    LabelId base = b.label({"clear b1"});
    KripkeBuilder model(3);
    WorldId w0 = model.addWorld(base);
    WorldId w1 = model.addWorld(b.withAtom(base, "distracted a"));
    for (AgentId i : {kA, kL, kR})
        for (WorldId x : {w0, w1})
            for (WorldId y : {w0, w1})
                model.addEdge(i, x, y);
    model.designate(w0);
    model.designate(w1);
    State s = canonicalize(model, b.labels);

    Relation q = relation(1, {{0, 0}});
    auto action = [&](FormulaId f, FormulaId o) {
        std::vector<FormulaId> obs;
        for (AgentId i : {kA, kL, kR}) {
            obs.push_back(i == kA ? f : b.arena.top());
            obs.push_back(i == kA ? o : b.arena.bottom());
        }
        Bitset d(1);
        d.set(0);
        return AbstractAction("look", 3, {Event{"e", b.arena.top(), {}}}, d, {"f", "o"}, {q, q},
                              obs);
    };
    ModelChecker checker(b.arena, b.labels, s);
    FormulaId distracted = b.p("distracted a");
    try {
        observabilityTypes(checker, action(b.no(distracted), distracted));
        FAIL("no error");
    } catch (const ObservabilityError& error) {
        REQUIRE(error.reason() == ObservabilityError::Reason::NoType);
        REQUIRE(error.agent() == kA);
        REQUIRE(error.action() == "look");
        REQUIRE(error.candidates() == std::vector<ObsTypeId>{ObsTypeId(0), ObsTypeId(1)});
    }
    try {
        observabilityTypes(checker, action(b.arena.top(), b.arena.top()));
        FAIL("no error");
    } catch (const ObservabilityError& error) {
        REQUIRE(error.reason() == ObservabilityError::Reason::SeveralTypes);
    }
}

TEST_CASE("an action that is not applicable is refused", "[del][update]") {
    Blocks b;
    State s = b.figure3({1});
    AbstractAction a = b.announcement(b.p("on b1 c3")); // false in w1
    ModelChecker checker(b.arena, b.labels, s);
    REQUIRE_FALSE(isApplicable(checker, a));
    REQUIRE_THROWS_AS(update(checker, a, b.labels), eplanner::core::ModelError);
    // Applicable when some designated event fits every designated world.
    REQUIRE(isApplicable(checker, b.announcement(b.p("on b2 b1"))));
}

TEST_CASE("the null action leaves the state unchanged", "[del][update]") {
    Blocks b;
    State s = b.figure3({1, 2});
    REQUIRE(b.apply(s, b.announcement(b.arena.top())) == s);
}

TEST_CASE("a postcondition on an unknown atom is an internal error", "[del][update]") {
    Blocks b;
    State s = b.figure3({1});
    Relation q(1);
    q.add(0, 0);
    const AtomId outside(static_cast<AtomId::value_type>(b.labels.numAtoms()));
    AbstractAction a = b.standard("bad", {Event{"e", b.arena.top(), {{outside, b.arena.top()}}}},
                                  {0}, {q, q, q});
    ModelChecker checker(b.arena, b.labels, s);
    REQUIRE_THROWS_AS(update(checker, a, b.labels), eplanner::core::InternalError);
}
