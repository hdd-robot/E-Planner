#include "core/Bitset.hpp"

#include <catch2/catch_test_macros.hpp>

#include <vector>

using eplanner::core::Bitset;

TEST_CASE("a bitset keeps its bits beyond one word", "[core][bitset]") {
    Bitset b(130);
    REQUIRE(b.none());
    b.set(0);
    b.set(64);
    b.set(129);
    REQUIRE(b.count() == 3);
    REQUIRE(b.test(64));
    REQUIRE_FALSE(b.test(65));
    std::vector<std::size_t> seen;
    b.forEach([&](std::size_t i) { seen.push_back(i); });
    REQUIRE(seen == std::vector<std::size_t>{0, 64, 129});
    REQUIRE(b.findNext(1) == 64);
    REQUIRE(b.findNext(130) == Bitset::npos);
    b.reset(64);
    REQUIRE(b.findNext(1) == 129);
}

TEST_CASE("the complement stays within the size", "[core][bitset]") {
    Bitset b(70, true);
    REQUIRE(b.count() == 70);
    REQUIRE(b.complement().none());
    Bitset c(70);
    c.set(3);
    REQUIRE(c.complement().count() == 69);
}

TEST_CASE("set operations", "[core][bitset]") {
    Bitset a(10), b(10);
    a.set(1);
    a.set(2);
    b.set(2);
    REQUIRE(b.isSubsetOf(a));
    REQUIRE_FALSE(a.isSubsetOf(b));
    REQUIRE(a.intersects(b));
    Bitset c = a;
    c.subtract(b);
    REQUIRE(c.count() == 1);
    REQUIRE(c.test(1));
    c |= b;
    REQUIRE(c == a);
    c &= b;
    REQUIRE(c == b);
}

TEST_CASE("bitsets compare and hash by content", "[core][bitset]") {
    Bitset a(100), b(100);
    a.set(99);
    b.set(99);
    REQUIRE(a == b);
    REQUIRE(a.hash() == b.hash());
    b.set(0);
    REQUIRE(a != b);
    REQUIRE((a < b) != (b < a));
    REQUIRE(Bitset(3) < Bitset(4)); // size first
}
