// Build configuration of the library, as seen from the inside.
#ifndef EPLANNER_CORE_BUILDINFO_HPP
#define EPLANNER_CORE_BUILDINFO_HPP

#include <string>

namespace eplanner::core {

/// Name and version of the compiler that built the library.
std::string compilerDescription();

/// CMake build type ("Release", "Debug", ...) of the library.
std::string buildType();

/// Sanitizer the library was built with: "", "address" or "thread".
std::string sanitizer();

} // namespace eplanner::core

#endif
