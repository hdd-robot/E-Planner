// Abstract product update, Def. 18 (architecture, section 6.2).
#ifndef EPLANNER_DEL_UPDATE_HPP
#define EPLANNER_DEL_UPDATE_HPP

#include "core/Error.hpp"
#include "del/Action.hpp"
#include "del/ModelChecker.hpp"
#include "del/State.hpp"

#include <string>
#include <vector>

namespace eplanner::del {

/// No observability type, or several, hold in the state for an agent
/// (architecture, decision 13.2).
class ObservabilityError : public core::ModelError {
public:
    enum class Reason { NoType, SeveralTypes };
    ObservabilityError(std::string action, AgentId agent, Reason reason,
                       std::vector<ObsTypeId> candidates);

    const std::string& action() const noexcept { return action_; }
    AgentId agent() const noexcept { return agent_; }
    Reason reason() const noexcept { return reason_; }
    /// The types whose condition holds (several), or is true in some but
    /// not all designated worlds (none).
    const std::vector<ObsTypeId>& candidates() const noexcept { return candidates_; }

private:
    std::string action_;
    AgentId agent_;
    Reason reason_;
    std::vector<ObsTypeId> candidates_;
};

/// The action is applicable: every designated world satisfies the
/// precondition of some designated event.
bool isApplicable(ModelChecker& state, const AbstractAction& action);

/// type_{a,s}(i) for every agent i: the unique type t such that s |= obs_i(t)
/// (Def. 16). Throws ObservabilityError if there is none or several.
std::vector<ObsTypeId> observabilityTypes(ModelChecker& state, const AbstractAction& action);

/// s (x) a. Only the pairs reachable from the designated pairs are built:
/// the rest would be removed by the contraction anyway. New valuations are
/// interned in `labels`, which must be the table of the checker. Throws
/// core::ModelError if the action is not applicable.
State update(ModelChecker& state, const AbstractAction& action, LabelTable& labels);

} // namespace eplanner::del

#endif
