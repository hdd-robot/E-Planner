// The initial state s0 (guide, section 5.2; architecture, section 11).
#include "epddl/Analysis.hpp"
#include "ground/InitialState.hpp"

#include "../epddl/GuideListings.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <set>
#include <string>

using namespace eplanner;
using namespace eplanner::epddl;
namespace guide = eplanner::test::guide;

namespace {

struct Grounded {
    Analysis analysis;
    ground::AtomTable atoms;
    ground::AgentTable agents;
    del::FormulaArena arena;
    Expander expander;
    ground::Translator translator;
    del::Model model;

    explicit Grounded(Analysis a)
        : analysis(std::move(a)), atoms(ground::groundAtoms(analysis.symbols)),
          agents(ground::groundAgents(analysis.symbols)), arena(atoms.size(), agents.size()),
          expander(analysis.symbols, analysis.specification.problem),
          translator(analysis.symbols, analysis.specification.problem, expander, atoms, agents,
                     arena),
          model(ground::initialState(analysis.symbols, analysis.specification.problem, expander,
                                     atoms, agents, translator, arena)) {}

    /// The true atoms of world w.
    std::set<std::string> label(std::size_t w) const {
        std::set<std::string> out;
        model.valuations[w].forEach(
            [&](std::size_t p) { out.insert(atoms.name(core::AtomId(static_cast<std::uint32_t>(p)))); });
        return out;
    }
    const del::Relation& relation(const char* agent) const {
        return model.relations[agents.find(agent)->value()];
    }
};

Analysis analyse(const std::string& problem) {
    LoadResult loaded = loadSources(
        {{"p.epddl", problem}, {"d.epddl", guide::kEbwDomain}, {"l.epddl", guide::kMyLibrary}});
    for (const auto& d : loaded.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(loaded.specification.has_value());
    AnalysisResult r = analyze(std::move(*loaded.specification));
    for (const auto& d : r.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(r.analysis.has_value());
    return std::move(*r.analysis);
}

const std::string kRequirements =
    ":agent-groups :equality :modal-goals :common-knowledge :group-modalities "
    ":finitary-S5-theories :multi-pointed-models :lists :list-comprehensions";

/// Listing 4, with every requirement it needs.
std::string listing4() {
    std::string p = guide::kEbw1;
    p.replace(p.find(":agent-groups)"), 14, kRequirements + ")");
    return p;
}

/// Listing 4 with the :init of listing 5, followed by `extra` formulas.
std::string listing5(const std::string& extra) {
    const std::string theory = guide::kEbw1Theory;
    const std::size_t from = theory.find("(:init");
    std::string init = theory.substr(from, theory.find("(:facts-init") - from);
    init.insert(init.rfind(")", init.rfind(")") - 1), extra);
    std::string p = listing4();
    const std::size_t at = p.find("(:init");
    p.replace(at, p.find("(:goal") - at, init);
    return p;
}

std::size_t pairs(const del::Relation& r) {
    std::size_t count = 0;
    for (std::size_t w = 0; w < r.size(); ++w)
        count += r.successors(w).count();
    return count;
}

const std::set<std::string> kW1{"on b1 c1", "on b2 b1", "on b3 c2", "on b4 c3",
                                "clear b2", "clear b3", "clear b4"};
const std::set<std::string> kW2{"on b1 c2", "on b2 c1", "on b3 b1", "on b4 c3",
                                "clear b2", "clear b3", "clear b4"};
const std::set<std::string> kW3{"on b1 c3", "on b2 c1", "on b3 c2", "on b4 b1",
                                "clear b2", "clear b3", "clear b4"};

} // namespace

TEST_CASE("example 17: explicit initial state", "[ground][initial][guide]") {
    Grounded g(analyse(listing4()));
    const del::Model& m = g.model;
    REQUIRE(m.valuations.size() == 3);
    REQUIRE(g.label(0) == kW1);
    REQUIRE(g.label(1) == kW2);
    REQUIRE(g.label(2) == kW3);
    REQUIRE(pairs(g.relation("A")) == 9);
    const del::Relation& l = g.relation("L");
    REQUIRE(pairs(l) == 5);
    REQUIRE((l.contains(0, 0) && l.contains(1, 1) && l.contains(1, 2) && l.contains(2, 1) &&
             l.contains(2, 2)));
    const del::Relation& r = g.relation("R");
    REQUIRE(pairs(r) == 5);
    REQUIRE((r.contains(0, 0) && r.contains(0, 1) && r.contains(1, 0) && r.contains(1, 1) &&
             r.contains(2, 2)));
    REQUIRE(m.designated.count() == 2);
    REQUIRE((m.designated.test(0) && m.designated.test(1)));
}

/// [C. All] (not p) for every atom of listing 4 outside `keep`.
std::string fixFalse(const ground::AtomTable& atoms, const std::set<std::string>& keep) {
    std::string extra;
    for (const std::string& atom : atoms.names())
        if (!keep.count(atom))
            extra += "([C. All] (not (" + atom + ")))\n";
    return extra;
}

TEST_CASE("example 18: finitary S5-theory", "[ground][initial][guide]") {
    Grounded explicitState(analyse(listing4()));
    std::set<std::string> mentioned = kW1;
    mentioned.insert(kW2.begin(), kW2.end());
    mentioned.insert(kW3.begin(), kW3.end());

    // By the definition of guide 5.2, an atom that psi_worlds does not fix
    // is free in each world. Even with the 23 unmentioned atoms fixed to
    // false, each configuration leaves free the 5 on-atoms of the other
    // two: 3 x 32 - 3 x 4 + 1 = 85 worlds, not the 3 of example 18, which
    // reads the theory as a closed world (journal, 2026-12-06).
    Grounded open(analyse(listing5(fixFalse(explicitState.atoms, mentioned))));
    REQUIRE(open.model.valuations.size() == 85);

    // Stating each configuration completely gives example 18, and the state
    // of example 17.
    const auto complete = [&](const std::set<std::string>& w) {
        std::string f = "(and";
        for (const std::string& atom : mentioned)
            f += w.count(atom) ? " (" + atom + ")" : " (not (" + atom + "))";
        return f + ")";
    };
    const std::string closed = "([C. All] (or " + complete(kW1) + complete(kW2) +
                               complete(kW3) + "))\n";
    Grounded theory(analyse(listing5(fixFalse(explicitState.atoms, mentioned) + closed)));
    REQUIRE(theory.model.valuations.size() == 3);

    del::LabelTable labels(explicitState.atoms.size());
    const del::State a = del::makeState(explicitState.model, labels);
    const del::State b = del::makeState(theory.model, labels);
    REQUIRE(a == b);
}

TEST_CASE("finitary S5-theory: no world, no designated world", "[ground][initial]") {
    Grounded explicitState(analyse(listing4()));
    // Without this, the 23 unmentioned atoms are free: 2^23 times more
    // worlds, which the bound refuses (see the test below).
    std::set<std::string> mentioned = kW1;
    mentioned.insert(kW2.begin(), kW2.end());
    mentioned.insert(kW3.begin(), kW3.end());
    const std::string fixed = fixFalse(explicitState.atoms, mentioned);
    const auto code = [&](const std::string& extra) {
        try {
            Grounded g(analyse(listing5(fixed + extra)));
        } catch (const ground::GroundingError& e) {
            return e.diagnostic().code;
        }
        return std::string("none");
    };
    REQUIRE(code("([C. All] (not (clear b2)))") == "ground.no-world");
    // Every world satisfies (clear b2): a type 1 formula that denies it
    // leaves the worlds but no designated one.
    REQUIRE(code("(not (clear b2))") == "ground.no-designated-world");
}

TEST_CASE("finitary S5-theory: the number of worlds is bounded", "[ground][initial]") {
    // Listing 5 as written: 28 atoms are free, about 85 x 2^23 worlds.
    Analysis a = analyse(listing5(""));
    const auto atoms = ground::groundAtoms(a.symbols);
    const auto agents = ground::groundAgents(a.symbols);
    del::FormulaArena arena(atoms.size(), agents.size());
    Expander expander(a.symbols, a.specification.problem);
    ground::Translator translator(a.symbols, a.specification.problem, expander, atoms, agents,
                                  arena);
    try {
        ground::initialState(a.symbols, a.specification.problem, expander, atoms, agents,
                             translator, arena, 100);
        FAIL("no error");
    } catch (const ground::GroundingError& e) {
        REQUIRE(e.diagnostic().code == "ground.too-many-worlds");
    }
}

TEST_CASE("the initial states of the IPC problems", "[ground][initial][ipc]") {
    namespace fs = std::filesystem;
    const fs::path root = fs::path(EPLANNER_SOURCE_DIR) / "examples" / "e-ipc26";
    // These four describe the actual world from one agent's view only: with
    // the default of guide 4.3.2 they have no designated world (decision
    // 13.10). sc-03-04 and sc-04-05 do not pass the analysis.
    const std::set<std::string> noDesignated{"cn-2-05", "cn-2-15", "cn-2-20", "cn-3-20"};
    const std::set<std::string> refused{"sc-03-04", "sc-04-05"};
    int grounded = 0;
    for (const char* level : {"1-basic", "2-intermediate", "3-hard"}) {
        const fs::path dir = root / level;
        for (const auto& domainDir : fs::directory_iterator(dir)) {
            if (!domainDir.is_directory())
                continue;
            for (const auto& problem : fs::directory_iterator(domainDir.path() / "problems")) {
                const std::string name = problem.path().stem().string();
                if (refused.count(name))
                    continue;
                INFO(name);
                std::vector<std::string> files{problem.path().string(),
                                               (domainDir.path() / "domain.epddl").string()};
                if (domainDir.path().filename() == "cloud-scheduling")
                    files.push_back((dir / "intermediate.epddl").string());
                LoadResult loaded = loadFiles(files, LoadOptions{{dir.string()}});
                REQUIRE(loaded.specification.has_value());
                AnalysisResult r = analyze(std::move(*loaded.specification));
                REQUIRE(r.analysis.has_value());
                std::string code = "none";
                std::size_t designated = 0;
                try {
                    Grounded g(std::move(*r.analysis));
                    designated = g.model.designated.count();
                } catch (const ground::GroundingError& e) {
                    code = e.diagnostic().code;
                }
                CHECK(code == (noDesignated.count(name) ? "ground.no-designated-world" : "none"));
                // "9 children; 5 are muddy": the children not cited are clean.
                if (name == "amc-09-05-muddy")
                    CHECK(designated == 1);
                ++grounded;
            }
        }
    }
    REQUIRE(grounded == 98);
}
