#include <eplanner/EPlanner.hpp>

#include <catch2/catch_test_macros.hpp>

#include <string>

TEST_CASE("the library and its headers have the same version", "[api][version]") {
    CHECK(std::string(eplanner::version()) == EPLANNER_VERSION_STRING);
    CHECK(eplanner::buildInfo().version == EPLANNER_VERSION_STRING);
    const std::string expected = std::to_string(EPLANNER_VERSION_MAJOR) + "." +
                                 std::to_string(EPLANNER_VERSION_MINOR) + "." +
                                 std::to_string(EPLANNER_VERSION_PATCH);
    CHECK(expected == EPLANNER_VERSION_STRING);
}
