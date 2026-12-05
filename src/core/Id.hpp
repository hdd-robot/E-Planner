// Typed integer identifiers (architecture, section 5.1).
//
// AtomId, AgentId, WorldId, ... are all 32-bit integers, each in its own
// type: an AgentId never converts to a WorldId, nor to or from a plain
// integer, without an explicit call.
#ifndef EPLANNER_CORE_ID_HPP
#define EPLANNER_CORE_ID_HPP

#include "core/Hash.hpp"

#include <cstdint>
#include <limits>

namespace eplanner::core {

template <class Tag>
class Id {
public:
    using value_type = std::uint32_t;

    /// The invalid identifier, distinct from every valid one.
    constexpr Id() noexcept = default;
    constexpr explicit Id(value_type value) noexcept : value_(value) {}

    static constexpr Id invalid() noexcept { return Id(); }

    constexpr value_type value() const noexcept { return value_; }
    constexpr bool valid() const noexcept { return value_ != kInvalid; }

    friend constexpr bool operator==(Id a, Id b) noexcept { return a.value_ == b.value_; }
    friend constexpr bool operator!=(Id a, Id b) noexcept { return a.value_ != b.value_; }
    friend constexpr bool operator<(Id a, Id b) noexcept { return a.value_ < b.value_; }
    friend constexpr bool operator<=(Id a, Id b) noexcept { return a.value_ <= b.value_; }
    friend constexpr bool operator>(Id a, Id b) noexcept { return a.value_ > b.value_; }
    friend constexpr bool operator>=(Id a, Id b) noexcept { return a.value_ >= b.value_; }

private:
    static constexpr value_type kInvalid = std::numeric_limits<value_type>::max();
    value_type value_ = kInvalid;
};

/// Deterministic hash of an identifier (never std::hash, whose results may
/// differ between platforms: architecture, section 6.3).
struct IdHash {
    template <class Tag>
    constexpr std::uint64_t operator()(Id<Tag> id) const noexcept { return mix64(id.value()); }
};

using AtomId = Id<struct AtomTag>;
using AgentId = Id<struct AgentTag>;
using WorldId = Id<struct WorldTag>;
using EventId = Id<struct EventTag>;
using ObsTypeId = Id<struct ObsTypeTag>;
using ActionId = Id<struct ActionTag>;
using FormulaId = Id<struct FormulaTag>;
using GroupId = Id<struct GroupTag>;
using LabelId = Id<struct LabelTag>;
using StateId = Id<struct StateTag>;

} // namespace eplanner::core

#endif
