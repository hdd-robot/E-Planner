// Version and build configuration of the E-Planner library.
#ifndef EPLANNER_BUILDINFO_HPP
#define EPLANNER_BUILDINFO_HPP

#include <eplanner/Export.hpp>
#include <eplanner/Version.hpp>

#include <string>

namespace eplanner {

/// How the running library was built. Every result that is meant to be
/// reproduced carries it (architecture, section 8.5).
struct BuildInfo {
    std::string version;    ///< "MAJOR.MINOR.PATCH"
    std::string compiler;   ///< compiler name and version
    std::string build_type; ///< CMake build type, for example "Release"
    std::string sanitizer;  ///< "", "address" or "thread"
    bool stats = false;     ///< detailed statistics compiled in (EPLANNER_STATS)
    bool trace = false;     ///< trace sink compiled in (EPLANNER_TRACE)
};

/// Version of the running library, "MAJOR.MINOR.PATCH". It may differ from
/// EPLANNER_VERSION_STRING if a program runs with another shared library
/// than the one it was compiled against.
EPLANNER_API const char* version() noexcept;

/// Build configuration of the running library.
EPLANNER_API BuildInfo buildInfo();

} // namespace eplanner

#endif
