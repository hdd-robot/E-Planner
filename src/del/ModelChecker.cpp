#include "del/ModelChecker.hpp"

#include "core/Error.hpp"

namespace eplanner::del {

ModelChecker::ModelChecker(const FormulaArena& arena, const LabelTable& labels, const State& state)
    : arena_(arena), labels_(labels), state_(state) {
    EPLANNER_CHECK(arena.numAgents() == state.numAgents(),
                   "formulas and state with different numbers of agents");
    EPLANNER_CHECK(arena.numAtoms() == labels.numAtoms(),
                   "formulas and labels with different numbers of atoms");
}

const Bitset& ModelChecker::worlds(FormulaId f) {
    auto it = cache_.find(f);
    if (it != cache_.end())
        return it->second;
    Bitset truth = compute(f);
    // References into an unordered_map stay valid when it grows.
    return cache_.emplace(f, std::move(truth)).first->second;
}

bool ModelChecker::holds(FormulaId f) { return state_.designated().isSubsetOf(worlds(f)); }

Bitset ModelChecker::compute(FormulaId f) {
    const std::size_t n = state_.numWorlds();
    switch (arena_.kind(f)) {
    case FormulaKind::True:
        return Bitset(n, true);
    case FormulaKind::False:
        return Bitset(n);
    case FormulaKind::Atom: {
        const std::size_t p = arena_.atomOf(f).value();
        Bitset truth(n);
        for (std::size_t w = 0; w < n; ++w)
            truth.set(w, labels_.valuation(state_.label(w)).test(p));
        return truth;
    }
    case FormulaKind::Not:
        return worlds(arena_.operand(f)).complement();
    case FormulaKind::And: {
        Bitset truth(n, true);
        for (FormulaId c : arena_.children(f))
            truth &= worlds(c);
        return truth;
    }
    case FormulaKind::Or: {
        Bitset truth(n);
        for (FormulaId c : arena_.children(f))
            truth |= worlds(c);
        return truth;
    }
    default:
        break;
    }
    const GroupId g = arena_.groupOf(f);
    const Bitset operand = worlds(arena_.operand(f)); // copy: the cache may grow
    switch (arena_.kind(f)) {
    case FormulaKind::Box:
        return boxAll(g, operand);
    case FormulaKind::Diamond:
        return diamondAny(g, operand);
    case FormulaKind::KwBox:
        return knowsWhetherAll(g, operand);
    case FormulaKind::KwDiamond:
        // <Kw. G> phi = not [Kw. G] not phi = not [Kw. G] phi.
        return knowsWhetherAll(g, operand).complement();
    case FormulaKind::CBox:
        return common(g, operand);
    case FormulaKind::CDiamond:
        // <C. G> phi = not [C. G] not phi.
        return common(g, operand.complement()).complement();
    default:
        break;
    }
    EPLANNER_CHECK(false, "unknown formula kind");
    return Bitset();
}

// [G] phi iff [i] phi for every i in G (guide, section 2.2.3);
// [i] phi holds in w iff R_i(w) is a subset of the worlds of phi.
Bitset ModelChecker::boxAll(GroupId g, const Bitset& truth) const {
    const std::size_t n = state_.numWorlds();
    Bitset result(n, true);
    for (AgentId i : arena_.agents(g)) {
        const Relation& r = state_.relation(i);
        for (std::size_t w = 0; w < n; ++w)
            if (result.test(w) && !r.successors(w).isSubsetOf(truth))
                result.reset(w);
    }
    return result;
}

// <G> phi iff <i> phi for some i in G; <i> phi holds in w iff R_i(w) meets
// the worlds of phi.
Bitset ModelChecker::diamondAny(GroupId g, const Bitset& truth) const {
    const std::size_t n = state_.numWorlds();
    Bitset result(n);
    for (AgentId i : arena_.agents(g)) {
        const Relation& r = state_.relation(i);
        for (std::size_t w = 0; w < n; ++w)
            if (!result.test(w) && r.successors(w).intersects(truth))
                result.set(w);
    }
    return result;
}

// [Kw. G] phi iff, for every i in G, [i] phi or [i] not phi.
Bitset ModelChecker::knowsWhetherAll(GroupId g, const Bitset& truth) const {
    const std::size_t n = state_.numWorlds();
    const Bitset falsity = truth.complement();
    Bitset result(n, true);
    for (AgentId i : arena_.agents(g)) {
        const Relation& r = state_.relation(i);
        for (std::size_t w = 0; w < n; ++w)
            if (result.test(w) && !r.successors(w).isSubsetOf(truth) &&
                !r.successors(w).isSubsetOf(falsity))
                result.reset(w);
    }
    return result;
}

// [C. G] phi holds in w iff phi holds in every world reachable from w in one
// or more steps of R_G, the union of the R_i for i in G (guide, section
// 2.2.3). Greatest fixed point: X = [G] (phi and X), from X = W.
Bitset ModelChecker::common(GroupId g, const Bitset& truth) const {
    Bitset x(state_.numWorlds(), true);
    while (true) {
        Bitset target = truth;
        target &= x;
        Bitset next = boxAll(g, target);
        if (next == x)
            return x;
        x = std::move(next);
    }
}

} // namespace eplanner::del
