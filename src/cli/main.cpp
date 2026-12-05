// The e-planner command.
//
// Standard output carries only the requested result (a plan, a JSON
// document); every message goes to standard error (architecture,
// section 8.4).
#include <eplanner/EPlanner.hpp>

#include "cli/ExitCode.hpp"

#include <exception>
#include <iostream>
#include <string>
#include <string_view>

namespace {

using eplanner::cli::ExitCode;
using eplanner::cli::toInt;

constexpr std::string_view kUsage =
    "Usage: e-planner COMMAND [ARGUMENTS...]\n"
    "\n"
    "Commands:\n"
    "  solve     FILES... [-L DIR] [options]   search for a plan\n"
    "  validate  FILES... --plan PLAN          check and explain a plan\n"
    "  ground    FILES... [-o task.json]       write the ground task (EPDDL guideline, section 6)\n"
    "  check     FILES...                      analyse without grounding\n"
    "\n"
    "Options:\n"
    "  -h, --help      show this help and exit\n"
    "  -V, --version   show the version and build configuration and exit\n"
    "\n"
    "Exit codes: 0 success, 1 unsolvable, 2 limit reached, 3 input error,\n"
    "4 internal error.\n";

void printVersion() {
    const eplanner::BuildInfo info = eplanner::buildInfo();
    std::cout << "e-planner " << info.version << "\n"
              << "compiler:   " << info.compiler << "\n"
              << "build type: " << info.build_type << "\n"
              << "sanitizer:  " << (info.sanitizer.empty() ? "none" : info.sanitizer) << "\n"
              << "statistics: " << (info.stats ? "compiled" : "not compiled") << "\n"
              << "traces:     " << (info.trace ? "compiled" : "not compiled") << "\n";
}

int run(int argc, char** argv) {
    if (argc < 2) {
        std::cerr << kUsage;
        return toInt(ExitCode::InputError);
    }
    const std::string_view command = argv[1];
    if (command == "-h" || command == "--help") {
        std::cout << kUsage;
        return toInt(ExitCode::Success);
    }
    if (command == "-V" || command == "--version") {
        printVersion();
        return toInt(ExitCode::Success);
    }
    if (command == "solve" || command == "validate" || command == "ground" ||
        command == "check") {
        std::cerr << "e-planner: error: the '" << command
                  << "' command is not available yet in this version\n";
        return toInt(ExitCode::InputError);
    }
    std::cerr << "e-planner: error: unknown command '" << command
              << "' (see 'e-planner --help')\n";
    return toInt(ExitCode::InputError);
}

} // namespace

int main(int argc, char** argv) {
    try {
        return run(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "e-planner: internal error: " << e.what() << "\n";
    } catch (...) {
        std::cerr << "e-planner: internal error: unknown exception\n";
    }
    return toInt(ExitCode::InternalError);
}
