// The abstract actions Act (guide, section 5.3; architecture, section 11).
//
// For each action declaration and each tuple of its induced power set, an
// abstract epistemic action (Def. 16):
// - the events bound to the event variables of its action type, with
//   pre(e) = tau(precondition) and post(e, p) from the literal, when and
//   iff effects (decision 13.3: the guide when one effect touches p, an add
//   wins when several do);
// - Q_t, the expansion of the pairs of event variables of each
//   observability type, and the designated events;
// - obs_i(t) from the static, if-then-else and default conditions.
//
// Facts never change: an event whose precondition is false once the facts
// are replaced by their value is removed, and an action left without a
// designated event is not kept (architecture, section 11). Actions come in
// the order of their declarations, then of their tuples (section 2).
#ifndef EPLANNER_GROUND_ACTIONS_HPP
#define EPLANNER_GROUND_ACTIONS_HPP

#include "core/Diagnostic.hpp"
#include "del/Action.hpp"
#include "epddl/Analysis.hpp"
#include "ground/Translation.hpp"

#include <cstddef>
#include <vector>

namespace eplanner::ground {

/// The most ground actions a task may have, until the budgets of
/// LoadOptions (architecture, section 11).
constexpr std::size_t kDefaultMaxActions = 1000000;

/// Act. Warnings (contradictory effects, decision 13.3; an observability
/// type given twice, decision 13.11) go to `warnings`.
/// Throws GroundingError when an observability condition is missing or
/// given twice for an agent (guide 4.5.3, rules 1 and 2), or past
/// maxActions actions (ground.too-many-actions).
std::vector<del::AbstractAction> groundActions(const epddl::Analysis& analysis,
                                               epddl::Expander& expander,
                                               const AtomTable& atoms, const AgentTable& agents,
                                               Translator& translator, del::FormulaArena& arena,
                                               core::Diagnostics& warnings,
                                               std::size_t maxActions = kDefaultMaxActions);

} // namespace eplanner::ground

#endif
