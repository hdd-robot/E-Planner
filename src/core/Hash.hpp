// Deterministic hashing (architecture, section 6.3).
//
// Never std::hash, whose results may differ between platforms: every hash in
// E-Planner is built from mix64, so that hash table orders, and therefore the
// search, are the same on x86-64 and ARM64.
#ifndef EPLANNER_CORE_HASH_HPP
#define EPLANNER_CORE_HASH_HPP

#include <cstdint>

namespace eplanner::core {

/// SplitMix64 finaliser.
constexpr std::uint64_t mix64(std::uint64_t x) noexcept {
    x += 0x9e3779b97f4a7c15ULL;
    x = (x ^ (x >> 30)) * 0xbf58476d1ce4e5b9ULL;
    x = (x ^ (x >> 27)) * 0x94d049bb133111ebULL;
    return x ^ (x >> 31);
}

/// Combines a hash with one more value; order matters.
constexpr std::uint64_t hashCombine(std::uint64_t seed, std::uint64_t value) noexcept {
    return mix64(seed ^ (value + 0x9e3779b97f4a7c15ULL + (seed << 6) + (seed >> 2)));
}

} // namespace eplanner::core

#endif
