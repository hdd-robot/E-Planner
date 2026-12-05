// Exit codes of the e-planner command (architecture, section 8.4).
// They are part of the documented interface: never renumber them.
#ifndef EPLANNER_CLI_EXITCODE_HPP
#define EPLANNER_CLI_EXITCODE_HPP

namespace eplanner::cli {

enum class ExitCode : int {
    Success = 0,       ///< plan found (or command done)
    Unsolvable = 1,    ///< no plan exists: the whole reachable space was explored
    LimitReached = 2,  ///< a time, node or memory limit stopped the command
    InputError = 3,    ///< invalid command line, file or EPDDL/JSON input
    InternalError = 4, ///< bug in E-Planner
};

constexpr int toInt(ExitCode code) noexcept { return static_cast<int>(code); }

} // namespace eplanner::cli

#endif
