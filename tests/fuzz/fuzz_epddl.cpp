// Robustness test of the EPDDL front end (architecture, section 12).
//
// Takes the IPC 2026 instances, damages them at random (cuts, deletions,
// insertions, swaps, copied pieces) and runs each version through loading
// and analysis. Whatever the input, the front end must report diagnostics:
// an exception (internal error), a crash or a sanitizer report is a bug.
// Build with -DEPLANNER_BUILD_FUZZ=ON, preferably with
// -DEPLANNER_SANITIZE=address.
//
// Usage: e-planner-fuzz-epddl INSTANCES_DIR CASES SEED
// Exit status 1 if a case failed; the failing sources are written to
// fuzz-failure-<case>.epddl in the current directory.
#include "epddl/Analysis.hpp"

#include <array>
#include <cstdlib>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <random>
#include <sstream>
#include <string>
#include <vector>

namespace fs = std::filesystem;
using namespace eplanner::epddl;

namespace {

std::string slurp(const fs::path& path) {
    std::ifstream in(path, std::ios::binary);
    std::ostringstream content;
    content << in.rdbuf();
    return content.str();
}

/// Problem, domain and library of each IPC instance.
using Task = std::array<std::string, 3>;

std::vector<Task> loadTasks(const fs::path& root) {
    std::vector<Task> tasks;
    for (const char* level : {"1-basic", "2-intermediate", "3-hard"}) {
        const fs::path dir = root / level;
        const std::string library = slurp(dir / (std::string(level).substr(2) + ".epddl"));
        for (const auto& domain : fs::directory_iterator(dir)) {
            if (!domain.is_directory())
                continue;
            const std::string domainText = slurp(domain.path() / "domain.epddl");
            for (const auto& problem : fs::directory_iterator(domain.path() / "problems"))
                tasks.push_back({slurp(problem.path()), domainText, library});
        }
    }
    return tasks;
}

void damage(std::string& text, std::mt19937& rng) {
    static const std::string alphabet = "()[]<>?-|=: \nabAB?xC.Kw.";
    const auto pick = [&](std::size_t n) { return static_cast<std::size_t>(rng() % n); };
    const std::size_t edits = 1 + pick(3);
    for (std::size_t e = 0; e < edits && !text.empty(); ++e) {
        const std::size_t at = pick(text.size());
        switch (pick(5)) {
        case 0:
            text.erase(at, 1 + pick(8));
            break;
        case 1:
            text.insert(at, 1, alphabet[pick(alphabet.size())]);
            break;
        case 2:
            text.resize(at);
            break;
        case 3:
            std::swap(text[at], text[pick(text.size())]);
            break;
        default:
            text.insert(at, text.substr(pick(text.size()), 1 + pick(40)));
            break;
        }
    }
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 4) {
        std::cerr << "usage: " << argv[0] << " INSTANCES_DIR CASES SEED\n";
        return 2;
    }
    const std::vector<Task> tasks = loadTasks(argv[1]);
    if (tasks.empty()) {
        std::cerr << "no instance found in " << argv[1] << "\n";
        return 2;
    }
    const long cases = std::atol(argv[2]);
    std::mt19937 rng(static_cast<std::mt19937::result_type>(std::atol(argv[3])));
    long accepted = 0;
    long failures = 0;
    for (long k = 0; k < cases; ++k) {
        Task task = tasks[rng() % tasks.size()];
        damage(task[rng() % 3], rng);
        try {
            LoadResult loaded = loadSources({{"p.epddl", task[0]}, {"d.epddl", task[1]},
                                             {"l.epddl", task[2]}});
            if (loaded.specification && analyze(std::move(*loaded.specification)).analysis)
                ++accepted;
        } catch (const std::exception& e) {
            ++failures;
            std::cout << "case " << k << ": " << e.what() << "\n";
            std::ofstream("fuzz-failure-" + std::to_string(k) + ".epddl")
                << task[0] << "\n;;;; domain\n" << task[1] << "\n;;;; library\n" << task[2];
        }
    }
    std::cout << cases << " cases, " << accepted << " accepted, " << failures << " failed\n";
    return failures == 0 ? 0 : 1;
}
