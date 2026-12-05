#include "core/BuildInfo.hpp"

namespace eplanner::core {

std::string compilerDescription() {
#if defined(__clang__)
    return "clang " __clang_version__;
#elif defined(__GNUC__)
    return "gcc " __VERSION__;
#else
    return "unknown compiler";
#endif
}

std::string buildType() { return EPLANNER_BUILD_TYPE; }

std::string sanitizer() { return EPLANNER_SANITIZER; }

} // namespace eplanner::core
