// e-planner-ground-stats: measures of the grounding on a set of instances
// (architecture, question 14.1; campaigns of the lab notebook).
//
// Usage: e-planner-ground-stats ROOT
// ROOT holds the levels of the IPC (1-basic, 2-intermediate, 3-hard), each
// a search directory for the libraries (option -L) and one directory per
// domain:
// DOMAIN/domain.epddl and DOMAIN/problems/*.epddl. Writes one CSV line per
// problem on standard output, in a stable order; messages go to standard
// error.
//
// Columns:
// - level, domain, problem; status: ok, or the code that stopped it;
// - load_ms, analysis_ms, ground_ms, state_ms (canonical form of s0);
// - atoms, agents, actions, events (in all actions), max_events;
// - worlds, designated: s0 as the grounding gives it; canonical_worlds: s0
//   after canonicalization;
// - edges: pairs in all the relations of s0; equivalence_agents: agents
//   whose relation is an equivalence; max_classes: the most classes of an
//   equivalence relation; dense_agents: agents whose relation holds more
//   than half of the n^2 pairs;
// - memory_bytes: the memory counted by the budget of the grounding;
// - applicable: actions applicable in s0; ambiguous: among them, those
//   where some agent has no observability type whose condition holds in s0
//   (decision 13.2).
#include "del/Formula.hpp"
#include "del/Label.hpp"
#include "del/Model.hpp"
#include "del/ModelChecker.hpp"
#include "epddl/Analysis.hpp"
#include "epddl/Loader.hpp"
#include "ground/Grounder.hpp"

#include <algorithm>
#include <chrono>
#include <cstddef>
#include <filesystem>
#include <iostream>
#include <set>
#include <string>
#include <vector>

namespace {

using namespace eplanner;
namespace fs = std::filesystem;
using Clock = std::chrono::steady_clock;

double ms(Clock::time_point from) {
    return std::chrono::duration<double, std::milli>(Clock::now() - from).count();
}

struct Row {
    std::string level, domain, problem, status = "ok";
    double loadMs = 0, analysisMs = 0, groundMs = 0, stateMs = 0;
    std::size_t atoms = 0, agents = 0, actions = 0, events = 0, maxEvents = 0;
    std::size_t worlds = 0, designated = 0, canonicalWorlds = 0, edges = 0;
    std::size_t equivalenceAgents = 0, maxClasses = 0, denseAgents = 0, memoryBytes = 0;
    std::size_t applicable = 0, ambiguous = 0;
};

bool isEquivalence(const del::Relation& r) {
    const std::size_t n = r.size();
    for (std::size_t w = 0; w < n; ++w) {
        if (!r.contains(w, w))
            return false;
        bool ok = true;
        r.successors(w).forEach([&](std::size_t v) {
            // Symmetric, and v sees exactly what w sees (transitive).
            ok = ok && r.contains(v, w) && r.successors(v) == r.successors(w);
        });
        if (!ok)
            return false;
    }
    return true;
}

void relations(const del::Model& m, Row& row) {
    const std::size_t n = m.valuations.size();
    for (const del::Relation& r : m.relations) {
        std::size_t edges = 0;
        for (std::size_t w = 0; w < n; ++w)
            edges += r.successors(w).count();
        row.edges += edges;
        if (2 * edges > n * n)
            ++row.denseAgents;
        if (isEquivalence(r)) {
            ++row.equivalenceAgents;
            std::set<std::vector<std::size_t>> classes;
            for (std::size_t w = 0; w < n; ++w) {
                std::vector<std::size_t> members;
                r.successors(w).forEach([&](std::size_t v) { members.push_back(v); });
                classes.insert(std::move(members));
            }
            row.maxClasses = std::max(row.maxClasses, classes.size());
        }
    }
}

/// Applicable actions in s0, and those with an ambiguous observability
/// type (decision 13.2).
void observability(const task::Task& t, const del::State& s, const del::LabelTable& labels,
                   Row& row) {
    del::ModelChecker checker(t.arena(), labels, s);
    for (const del::AbstractAction& a : t.actions()) {
        core::Bitset covered(s.numWorlds());
        a.designated().forEach([&](std::size_t e) {
            covered |= checker.worlds(a.event(core::EventId(static_cast<std::uint32_t>(e)))
                                          .precondition);
        });
        bool applicable = true;
        s.designated().forEach([&](std::size_t w) { applicable = applicable && covered.test(w); });
        if (!applicable)
            continue;
        ++row.applicable;
        for (std::uint32_t i = 0; i < t.numAgents(); ++i) {
            bool some = false;
            for (std::uint32_t k = 0; k < a.numTypes() && !some; ++k)
                some = checker.holds(a.observability(core::AgentId(i), core::ObsTypeId(k)));
            if (!some) {
                ++row.ambiguous;
                break;
            }
        }
    }
}

Row measure(const fs::path& levelDir, const fs::path& domainDir, const fs::path& problem) {
    Row row;
    row.level = levelDir.filename().string();
    row.domain = domainDir.filename().string();
    row.problem = problem.stem().string();
    // The library of the level is given too: cloud-scheduling uses it
    // without citing it.
    std::vector<std::string> files{problem.string(), (domainDir / "domain.epddl").string(),
                                   (levelDir / (row.level.substr(row.level.find('-') + 1) +
                                                ".epddl"))
                                       .string()};

    auto start = Clock::now();
    epddl::LoadResult loaded = epddl::loadFiles(files, epddl::LoadOptions{{levelDir.string()}});
    row.loadMs = ms(start);
    if (!loaded.specification) {
        row.status = loaded.diagnostics.empty() ? "load" : loaded.diagnostics.front().code;
        return row;
    }
    start = Clock::now();
    epddl::AnalysisResult analysed = epddl::analyze(std::move(*loaded.specification));
    row.analysisMs = ms(start);
    if (!analysed.analysis) {
        for (const core::Diagnostic& d : analysed.diagnostics)
            if (d.severity == core::Severity::Error) {
                row.status = d.code;
                break;
            }
        return row;
    }
    start = Clock::now();
    ground::GroundResult g = ground::ground(*analysed.analysis);
    row.groundMs = ms(start);
    row.memoryBytes = g.memoryBytes;
    if (!g.task) {
        for (const core::Diagnostic& d : g.diagnostics)
            if (d.severity == core::Severity::Error) {
                row.status = d.code;
                break;
            }
        return row;
    }
    const task::Task& t = *g.task;
    row.atoms = t.numAtoms();
    row.agents = t.numAgents();
    row.actions = t.numActions();
    for (const del::AbstractAction& a : t.actions()) {
        row.events += a.numEvents();
        row.maxEvents = std::max(row.maxEvents, a.numEvents());
    }
    row.worlds = t.initial().valuations.size();
    row.designated = t.initial().designated.count();
    relations(t.initial(), row);

    del::LabelTable labels(t.numAtoms());
    start = Clock::now();
    const del::State s = del::makeState(t.initial(), labels);
    row.stateMs = ms(start);
    row.canonicalWorlds = s.numWorlds();
    observability(t, s, labels, row);
    return row;
}

} // namespace

int main(int argc, char** argv) {
    if (argc != 2) {
        std::cerr << "usage: e-planner-ground-stats ROOT\n";
        return 3;
    }
    const fs::path root = argv[1];
    std::cout << "level,domain,problem,status,load_ms,analysis_ms,ground_ms,state_ms,atoms,"
                 "agents,actions,events,max_events,worlds,designated,canonical_worlds,edges,"
                 "equivalence_agents,max_classes,dense_agents,memory_bytes,applicable,"
                 "ambiguous\n";
    std::vector<fs::path> levels;
    for (const auto& e : fs::directory_iterator(root))
        if (e.is_directory())
            levels.push_back(e.path());
    std::sort(levels.begin(), levels.end());
    for (const fs::path& level : levels) {
        std::vector<fs::path> domains;
        for (const auto& e : fs::directory_iterator(level))
            if (e.is_directory())
                domains.push_back(e.path());
        std::sort(domains.begin(), domains.end());
        for (const fs::path& domain : domains) {
            std::vector<fs::path> problems;
            for (const auto& e : fs::directory_iterator(domain / "problems"))
                problems.push_back(e.path());
            std::sort(problems.begin(), problems.end());
            for (const fs::path& p : problems) {
                std::cerr << p.stem().string() << "\n";
                const Row r = measure(level, domain, p);
                std::cout << r.level << ',' << r.domain << ',' << r.problem << ',' << r.status
                          << ',' << r.loadMs << ',' << r.analysisMs << ',' << r.groundMs << ','
                          << r.stateMs << ',' << r.atoms << ',' << r.agents << ',' << r.actions
                          << ',' << r.events << ',' << r.maxEvents << ',' << r.worlds << ','
                          << r.designated << ',' << r.canonicalWorlds << ',' << r.edges << ','
                          << r.equivalenceAgents << ',' << r.maxClasses << ',' << r.denseAgents
                          << ',' << r.memoryBytes << ',' << r.applicable << ',' << r.ambiguous
                          << std::endl;
            }
        }
    }
    return 0;
}
