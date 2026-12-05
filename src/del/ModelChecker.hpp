// Model checking, bottom-up (architecture, section 6.1).
//
// For a state, the set of worlds where a formula is true is computed once per
// subformula, as a bitset, and kept: subformulas shared between several
// formulas (preconditions of all the actions, for example) are evaluated
// once per state.
#ifndef EPLANNER_DEL_MODELCHECKER_HPP
#define EPLANNER_DEL_MODELCHECKER_HPP

#include "core/Bitset.hpp"
#include "core/Id.hpp"
#include "del/Formula.hpp"
#include "del/Label.hpp"
#include "del/State.hpp"

#include <unordered_map>

namespace eplanner::del {

class ModelChecker {
public:
    /// The three objects must outlive the checker.
    ModelChecker(const FormulaArena& arena, const LabelTable& labels, const State& state);

    const FormulaArena& arena() const noexcept { return arena_; }
    const LabelTable& labels() const noexcept { return labels_; }
    const State& state() const noexcept { return state_; }

    /// The worlds of the state where f is true. The reference stays valid
    /// as long as the checker.
    const Bitset& worlds(FormulaId f);
    /// s |= f: f is true in every designated world (Def. 7).
    bool holds(FormulaId f);

private:
    Bitset compute(FormulaId f);
    /// Worlds where [i] holds for every i in g ("all") or for some i
    /// ("any"), given the worlds where the operand is true.
    Bitset boxAll(GroupId g, const Bitset& truth) const;
    Bitset diamondAny(GroupId g, const Bitset& truth) const;
    Bitset knowsWhetherAll(GroupId g, const Bitset& truth) const;
    Bitset common(GroupId g, const Bitset& truth) const;

    const FormulaArena& arena_;
    const LabelTable& labels_;
    const State& state_;
    std::unordered_map<FormulaId, Bitset, core::IdHash> cache_;
};

} // namespace eplanner::del

#endif
