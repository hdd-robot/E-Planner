#include "core/BuildConfig.hpp"
#include "core/BuildInfo.hpp"

#include <eplanner/BuildInfo.hpp>

#include <catch2/catch_test_macros.hpp>

TEST_CASE("the build information matches the build configuration", "[api][build]") {
    const eplanner::BuildInfo info = eplanner::buildInfo();
    CHECK(info.stats == eplanner::core::kStatsCompiled);
    CHECK(info.trace == eplanner::core::kTraceCompiled);
    CHECK(info.build_type == eplanner::core::buildType());
    CHECK(info.sanitizer == eplanner::core::sanitizer());
    CHECK_FALSE(info.compiler.empty());
    CHECK((info.sanitizer.empty() || info.sanitizer == "address" ||
           info.sanitizer == "thread"));
}
