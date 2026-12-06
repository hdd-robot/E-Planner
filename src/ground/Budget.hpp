// The budget of one grounding (architecture, section 11): a watchdog, and
// the memory of the formula arena counted as it grows.
#ifndef EPLANNER_GROUND_BUDGET_HPP
#define EPLANNER_GROUND_BUDGET_HPP

#include "core/Control.hpp"
#include "del/Formula.hpp"

#include <cstddef>

namespace eplanner::ground {

class Budget {
public:
    Budget(core::Watchdog& watchdog, const del::FormulaArena& arena)
        : watchdog_(watchdog), arena_(arena) {}

    core::Watchdog& watchdog() noexcept { return watchdog_; }
    void tick() { watchdog_.tick(); }
    /// Bytes about to be kept, plus what the arena gained since the last
    /// call. Throws core::Stopped.
    void charge(std::size_t bytes) {
        const std::size_t now = arena_.memoryBytes();
        watchdog_.charge(bytes + (now > arenaCharged_ ? now - arenaCharged_ : 0));
        if (now > arenaCharged_)
            arenaCharged_ = now;
    }

private:
    core::Watchdog& watchdog_;
    const del::FormulaArena& arena_;
    std::size_t arenaCharged_ = 0;
};

} // namespace eplanner::ground

#endif
