// Internal error types (architecture, section 8.3).
//
// The public API turns them into the eplanner::Error hierarchy; inside the
// library they keep the kernel free of any dependency on the API.
#ifndef EPLANNER_CORE_ERROR_HPP
#define EPLANNER_CORE_ERROR_HPP

#include <stdexcept>
#include <string>

namespace eplanner::core {

/// A bug in E-Planner: an invariant of the kernel is violated. Never an
/// assert: the host process must not be stopped.
class InternalError : public std::logic_error {
public:
    using std::logic_error::logic_error;
};

/// The model does not allow the requested operation, for example an
/// observability type that is not the same in all designated worlds
/// (architecture, decision 13.2).
class ModelError : public std::runtime_error {
public:
    using std::runtime_error::runtime_error;
};

} // namespace eplanner::core

/// Checks an invariant; throws InternalError with the given message if it
/// does not hold. Always active (cheap checks only).
#define EPLANNER_CHECK(condition, message)                                                    \
    do {                                                                                      \
        if (!(condition))                                                                     \
            throw ::eplanner::core::InternalError(std::string("invariant violated: ") +       \
                                                  (message));                                 \
    } while (false)

#endif
