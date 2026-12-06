// From an analysed EPDDL specification to the abstract planning task
// T = (s0, Act, phi_g) (guide, section 5; architecture, section 11).
#ifndef EPLANNER_GROUND_GROUNDER_HPP
#define EPLANNER_GROUND_GROUNDER_HPP

#include "core/Diagnostic.hpp"
#include "epddl/Analysis.hpp"
#include "ground/Actions.hpp"
#include "ground/InitialState.hpp"
#include "task/Task.hpp"

#include <cstddef>
#include <optional>

namespace eplanner::ground {

struct GroundOptions {
    std::size_t maxWorlds = kDefaultMaxWorlds;
    std::size_t maxActions = kDefaultMaxActions;
};

struct GroundResult {
    /// Empty if there is an error.
    std::optional<task::Task> task;
    /// The error, if any, and the warnings.
    core::Diagnostics diagnostics;
};

/// The task of the specification, which must have passed the analysis.
GroundResult ground(const epddl::Analysis& analysis, const GroundOptions& options = {});

} // namespace eplanner::ground

#endif
