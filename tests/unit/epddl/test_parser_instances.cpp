// The parser reads every file of the IPC 2026 epistemic track
// (examples/e-ipc26) without any diagnostic.
#include "epddl/Parser.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <string>
#include <vector>

using namespace eplanner::epddl;
namespace fs = std::filesystem;

namespace {

std::vector<std::string> instanceFiles() {
    std::vector<std::string> files;
    for (const auto& entry :
         fs::recursive_directory_iterator(fs::path(EPLANNER_SOURCE_DIR) / "examples" / "e-ipc26"))
        if (entry.is_regular_file() && entry.path().extension() == ".epddl")
            files.push_back(entry.path().string());
    std::sort(files.begin(), files.end());
    return files;
}

} // namespace

TEST_CASE("every file of the IPC 2026 instances parses", "[epddl][parser][ipc]") {
    const std::vector<std::string> files = instanceFiles();
    REQUIRE(files.size() == 114);
    int problems = 0, domains = 0, libraries = 0;
    for (const std::string& path : files) {
        ParseResult result = parseFile(path);
        std::string messages;
        for (const auto& d : result.diagnostics)
            messages += d.toString() + "\n";
        INFO(messages);
        REQUIRE(result.diagnostics.empty());
        REQUIRE(result.file.has_value());
        problems += std::holds_alternative<Problem>(*result.file);
        domains += std::holds_alternative<Domain>(*result.file);
        libraries += std::holds_alternative<Library>(*result.file);
    }
    REQUIRE(problems == 100);
    REQUIRE(domains == 11);
    REQUIRE(libraries == 3);
}
