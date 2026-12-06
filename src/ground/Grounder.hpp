// From an analysed EPDDL specification to the abstract planning task
// T = (s0, Act, phi_g) (guide, section 5; architecture, section 11).
#ifndef EPLANNER_GROUND_GROUNDER_HPP
#define EPLANNER_GROUND_GROUNDER_HPP

#include "core/Control.hpp"
#include "core/Diagnostic.hpp"
#include "epddl/Analysis.hpp"
#include "task/Task.hpp"

#include <cstddef>
#include <optional>

namespace eplanner::ground {

/// The memory a grounding may keep unless the caller says otherwise: the
/// largest IPC task needs far less (journal, 2026-12-06), and a theory with
/// too many worlds then stops instead of exhausting the memory of the host.
constexpr std::size_t kDefaultMemoryBytes = std::size_t{1} << 30;

struct GroundOptions {
    /// Time, memory and cancellation; no time limit by default. The memory
    /// is an estimate of what the task and the grounding keep (worlds,
    /// relations, actions, formulas): the process may hold up to about
    /// twice as much, through the growth of vectors and the allocator.
    core::Limits limits = [] {
        core::Limits l;
        l.memoryBytes = kDefaultMemoryBytes;
        return l;
    }();
};

struct GroundResult {
    /// Empty if there is an error or a limit was reached.
    std::optional<task::Task> task;
    /// Set if a limit was reached or the grounding was cancelled; the
    /// diagnostics then hold ground.time-limit, ground.memory-limit or
    /// ground.cancelled. A limit is an outcome, not an error of the input.
    std::optional<core::StopReason> stopped;
    /// The error or the limit, if any, and the warnings.
    core::Diagnostics diagnostics;
    /// The memory counted against the budget (an estimate, see
    /// GroundOptions), up to where the grounding ended.
    std::size_t memoryBytes = 0;
};

/// The task of the specification, which must have passed the analysis.
GroundResult ground(const epddl::Analysis& analysis, const GroundOptions& options = {});

} // namespace eplanner::ground

#endif
