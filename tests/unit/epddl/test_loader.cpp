// Loading a task from its files (architecture, section 9.1).
#include "epddl/Loader.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>

using namespace eplanner::epddl;
namespace fs = std::filesystem;

namespace {

const fs::path kInstances = fs::path(EPLANNER_SOURCE_DIR) / "examples" / "e-ipc26";

std::vector<std::string> codes(const LoadResult& r) {
    std::vector<std::string> out;
    for (const auto& d : r.diagnostics)
        out.push_back(d.code);
    return out;
}

std::string messages(const LoadResult& r) {
    std::string out;
    for (const auto& d : r.diagnostics)
        out += d.toString() + "\n";
    return out;
}

const char* const kProblem = "(define (problem p) (:domain d) (:agents A) (:goal (p)))";
const char* const kDomain = "(define (domain d) (:action-type-libraries l1 l2))";
const char* const kLib1 = "(define (action-type-library l1))";
const char* const kLib2 = "(define (action-type-library l2) (:requirements :typing))";

} // namespace

TEST_CASE("the 100 IPC problems load with their domain and libraries", "[epddl][loader][ipc]") {
    int loaded = 0;
    for (const auto& level : {"1-basic", "2-intermediate", "3-hard"}) {
        const fs::path dir = kInstances / level;
        for (const auto& domainDir : fs::directory_iterator(dir)) {
            if (!domainDir.is_directory())
                continue;
            for (const auto& problem : fs::directory_iterator(domainDir.path() / "problems")) {
                // The library is found with -L, as from the command line.
                LoadResult r = loadFiles({problem.path().string(),
                                          (domainDir.path() / "domain.epddl").string()},
                                         LoadOptions{{dir.string()}});
                INFO(messages(r));
                REQUIRE(r.diagnostics.empty());
                REQUIRE(r.specification.has_value());
                REQUIRE(r.specification->libraries.size() ==
                        r.specification->domain.libraries.size());
                ++loaded;
            }
        }
    }
    REQUIRE(loaded == 100);
}

TEST_CASE("the order of the files does not matter", "[epddl][loader]") {
    LoadResult a = loadSources({{"p", kProblem}, {"d", kDomain}, {"l1", kLib1}, {"l2", kLib2}});
    LoadResult b = loadSources({{"l2", kLib2}, {"d", kDomain}, {"l1", kLib1}, {"p", kProblem}});
    REQUIRE(a.diagnostics.empty());
    REQUIRE(b.diagnostics.empty());
    // Libraries come in the order of the domain.
    REQUIRE(b.specification->libraries[0].name.text == "l1");
    REQUIRE(b.specification->libraries[1].name.text == "l2");
    // The requirements of the three levels add up.
    REQUIRE(b.specification->declared.has(Requirement::Typing));
}

TEST_CASE("without requirements, :pal is assumed", "[epddl][loader]") {
    LoadResult r = loadSources({{"p", kProblem}, {"d", "(define (domain d))"}});
    REQUIRE(r.diagnostics.empty());
    REQUIRE(r.specification->declared.list() == std::vector<Requirement>{Requirement::Pal});
}

TEST_CASE("loading errors", "[epddl][loader][errors]") {
    REQUIRE(codes(loadSources({{"d", kDomain}, {"l1", kLib1}, {"l2", kLib2}})) ==
            std::vector<std::string>{"load.no-problem"});
    const LoadResult noDomain = loadSources({{"p", kProblem}});
    REQUIRE(codes(noDomain) == std::vector<std::string>{"load.no-domain"});
    // About no source in particular: no position in the message.
    REQUIRE(noDomain.diagnostics[0].toString() == "error: no domain among the sources [load.no-domain]");
    REQUIRE(codes(loadSources({{"p", kProblem}, {"q", kProblem}, {"d", "(define (domain d))"}})) ==
            std::vector<std::string>{"load.several-problems"});
    REQUIRE(codes(loadSources({{"p", kProblem}, {"d", "(define (domain e))"}})) ==
            std::vector<std::string>{"load.domain-mismatch"});
    REQUIRE(codes(loadSources({{"p", kProblem}, {"d", kDomain}, {"l1", kLib1}})) ==
            std::vector<std::string>{"load.missing-library"});
    REQUIRE(codes(loadSources(
                {{"p", kProblem}, {"d", kDomain}, {"l1", kLib1}, {"l2", kLib2}, {"l2b", kLib2}})) ==
            std::vector<std::string>{"load.duplicate-library"});
    REQUIRE(codes(loadSources({{"p", "(define (problem p) (:domain d) (:requirements :strips))"},
                               {"d", "(define (domain d))"}})) ==
            std::vector<std::string>{"load.unknown-requirement"});
}

TEST_CASE("a library given but not cited is used, with a warning", "[epddl][loader]") {
    LoadResult r = loadSources({{"l2", kLib2}, {"p", kProblem}, {"d", "(define (domain d))"}});
    REQUIRE(r.specification.has_value());
    REQUIRE(codes(r) == std::vector<std::string>{"load.uncited-library"});
    REQUIRE(r.diagnostics[0].severity == eplanner::core::Severity::Warning);
    REQUIRE(r.specification->libraries.size() == 1);
    REQUIRE(r.specification->declared.has(Requirement::Typing));
}

TEST_CASE("libraries are searched only in the -L directories", "[epddl][loader]") {
    const std::string hard = (kInstances / "3-hard").string();
    const std::string problem =
        (kInstances / "3-hard" / "gossip" / "problems" / "gos-06-imp-deceived.epddl").string();
    const std::string domain = (kInstances / "3-hard" / "gossip" / "domain.epddl").string();
    // Without -L the library is missing, and the message says how to find it.
    LoadResult missing = loadFiles({problem, domain});
    REQUIRE(codes(missing) == std::vector<std::string>{"load.missing-library"});
    REQUIRE(missing.diagnostics[0].message.find("-L") != std::string::npos);
    // The first directory that has it wins; others are not read.
    LoadResult found = loadFiles({problem, domain}, LoadOptions{{"/nonexistent", hard}});
    REQUIRE(found.diagnostics.empty());
    REQUIRE(found.specification->libraries.at(0).name.text == "hard");
}

TEST_CASE("a library found with -L must declare its file name", "[epddl][loader][errors]") {
    const fs::path dir = fs::temp_directory_path() / "e-planner-test-loader";
    fs::create_directories(dir);
    {
        std::ofstream(dir / "l1.epddl") << "(define (action-type-library other))";
        std::ofstream(dir / "l2.epddl") << "(define (domain l2))";
    }
    LoadResult r = loadSources({{"p", kProblem}, {"d", kDomain}}, LoadOptions{{dir.string()}});
    fs::remove_all(dir);
    REQUIRE(codes(r) == std::vector<std::string>{"load.library-name", "load.not-a-library"});
}
