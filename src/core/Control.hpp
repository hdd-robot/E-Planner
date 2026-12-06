// Budgets and cooperative cancellation (architecture, sections 7 and 11).
//
// A long computation (grounding, search) runs under Limits: a time, a
// number of bytes it may keep, and a cancellation token that another
// thread may raise. The computation owns a Watchdog built from them; it
// calls tick() in its inner loops and charge() before it keeps memory.
// When a limit is reached the watchdog throws Stopped, which the
// computation catches at its boundary and turns into a status: a limit is
// an outcome, never an error of the input and never a std::bad_alloc.
#ifndef EPLANNER_CORE_CONTROL_HPP
#define EPLANNER_CORE_CONTROL_HPP

#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

namespace eplanner::core {

/// A shared flag. Copies share it: the caller keeps one, gives another to
/// the computation, and may call cancel() from any thread.
class CancellationToken {
public:
    CancellationToken() : flag_(std::make_shared<std::atomic<bool>>(false)) {}

    void cancel() const noexcept { flag_->store(true, std::memory_order_relaxed); }
    bool cancelled() const noexcept { return flag_->load(std::memory_order_relaxed); }

private:
    std::shared_ptr<std::atomic<bool>> flag_;
};

/// No value: no limit.
struct Limits {
    std::optional<std::chrono::milliseconds> time;
    std::optional<std::size_t> memoryBytes;
    CancellationToken cancellation;
};

enum class StopReason : std::uint8_t { TimeLimit, MemoryLimit, Cancelled };

/// Thrown by the watchdog; caught where the computation returns.
struct Stopped {
    StopReason reason;
};

class Watchdog {
public:
    /// The clock starts here.
    explicit Watchdog(Limits limits = {})
        : limits_(std::move(limits)), start_(std::chrono::steady_clock::now()) {}

    /// Cheap enough for an inner loop: the clock and the token are read once
    /// every kPeriod calls.
    void tick() {
        if (++ticks_ >= kPeriod) {
            ticks_ = 0;
            poll();
        }
    }

    /// Reads the token and the clock now. Throws Stopped.
    void poll() const {
        if (limits_.cancellation.cancelled())
            throw Stopped{StopReason::Cancelled};
        if (limits_.time && std::chrono::steady_clock::now() - start_ > *limits_.time)
            throw Stopped{StopReason::TimeLimit};
    }

    /// Counts bytes that the computation is about to keep; throws Stopped
    /// (MemoryLimit) instead if they would pass the limit, before anything
    /// is allocated.
    void charge(std::size_t bytes) {
        if (limits_.memoryBytes && bytes > *limits_.memoryBytes - bytes_)
            throw Stopped{StopReason::MemoryLimit};
        bytes_ += bytes;
    }

    std::size_t bytesCharged() const noexcept { return bytes_; }
    std::chrono::steady_clock::duration elapsed() const {
        return std::chrono::steady_clock::now() - start_;
    }

private:
    static constexpr std::uint32_t kPeriod = 1024;

    Limits limits_;
    std::chrono::steady_clock::time_point start_;
    std::uint32_t ticks_ = 0;
    std::size_t bytes_ = 0;
};

} // namespace eplanner::core

#endif
