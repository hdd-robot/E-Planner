#include "core/Id.hpp"

#include <catch2/catch_test_macros.hpp>

#include <type_traits>

using namespace eplanner::core;

TEST_CASE("an identifier is invalid by default", "[core][id]") {
    constexpr AtomId none;
    STATIC_REQUIRE_FALSE(none.valid());
    STATIC_REQUIRE(none == AtomId::invalid());
    STATIC_REQUIRE(AtomId(0).valid());
}

TEST_CASE("identifiers of different kinds do not mix", "[core][id]") {
    STATIC_REQUIRE_FALSE(std::is_convertible_v<AgentId, WorldId>);
    STATIC_REQUIRE_FALSE(std::is_convertible_v<WorldId, AgentId>);
    STATIC_REQUIRE_FALSE(std::is_convertible_v<std::uint32_t, AtomId>);
    STATIC_REQUIRE_FALSE(std::is_convertible_v<AtomId, std::uint32_t>);
    STATIC_REQUIRE(std::is_constructible_v<AtomId, std::uint32_t>);
    STATIC_REQUIRE(sizeof(AtomId) == 4);
    STATIC_REQUIRE(std::is_trivially_copyable_v<AtomId>);
}

TEST_CASE("identifiers compare by value", "[core][id]") {
    STATIC_REQUIRE(WorldId(1) == WorldId(1));
    STATIC_REQUIRE(WorldId(1) != WorldId(2));
    STATIC_REQUIRE(WorldId(1) < WorldId(2));
    STATIC_REQUIRE(WorldId(2) >= WorldId(2));
    STATIC_REQUIRE(WorldId(7).value() == 7);
}

TEST_CASE("the identifier hash is fixed on every platform", "[core][id]") {
    constexpr IdHash hash;
    // Reference values of the SplitMix64 finaliser: a change here changes
    // every hash table order, and therefore determinism across versions.
    STATIC_REQUIRE(hash(AtomId(0)) == 0xe220a8397b1dcdafULL);
    STATIC_REQUIRE(hash(AtomId(1)) == 0x910a2dec89025cc1ULL);
    STATIC_REQUIRE(hash(AtomId(0)) != hash(AtomId(1)));
}
