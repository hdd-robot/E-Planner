#include <eplanner/BuildInfo.hpp>

#include "core/BuildConfig.hpp"
#include "core/BuildInfo.hpp"

namespace eplanner {

const char* version() noexcept { return EPLANNER_VERSION_STRING; }

BuildInfo buildInfo() {
    BuildInfo info;
    info.version = version();
    info.compiler = core::compilerDescription();
    info.build_type = core::buildType();
    info.sanitizer = core::sanitizer();
    info.stats = core::kStatsCompiled;
    info.trace = core::kTraceCompiled;
    return info;
}

} // namespace eplanner
