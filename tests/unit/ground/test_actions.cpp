// The abstract actions (guide, section 5.3; architecture, section 11).
#include "epddl/Analysis.hpp"
#include "ground/Grounder.hpp"

#include "../epddl/GuideListings.hpp"

#include <catch2/catch_test_macros.hpp>

#include <algorithm>
#include <filesystem>
#include <set>
#include <string>
#include <vector>

using namespace eplanner;
using namespace eplanner::epddl;
namespace guide = eplanner::test::guide;

namespace {

Analysis analyse(const std::string& problem, const std::string& domain = guide::kEbwDomain) {
    LoadResult loaded =
        loadSources({{"p.epddl", problem}, {"d.epddl", domain}, {"l.epddl", guide::kMyLibrary}});
    for (const auto& d : loaded.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(loaded.specification.has_value());
    AnalysisResult r = analyze(std::move(*loaded.specification));
    for (const auto& d : r.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(r.analysis.has_value());
    return std::move(*r.analysis);
}

/// Listing 4 with every requirement it needs.
std::string listing4() {
    std::string p = guide::kEbw1;
    p.replace(p.find(":agent-groups)"), 14,
              ":agent-groups :equality :modal-goals :common-knowledge :group-modalities "
              ":multi-pointed-models :lists :list-comprehensions)");
    return p;
}

task::Task groundTask(const Analysis& a) {
    ground::GroundResult r = ground::ground(a);
    for (const auto& d : r.diagnostics)
        UNSCOPED_INFO(d.toString());
    REQUIRE(r.task.has_value());
    return std::move(*r.task);
}

struct Names {
    const task::Task& t;
    std::string operator()(core::FormulaId f) const {
        return del::toString(
            t.arena(), f, [&](core::AtomId p) { return t.atomName(p); },
            [&](core::AgentId i) { return t.agentName(i); });
    }
    const del::AbstractAction& action(const std::string& name) const {
        for (const del::AbstractAction& a : t.actions())
            if (a.name() == name)
                return a;
        FAIL("no action " << name);
        return t.actions().front();
    }
    core::FormulaId obs(const del::AbstractAction& a, const char* agent, const char* type) const {
        for (std::uint32_t i = 0; i < t.numAgents(); ++i)
            if (t.agentName(core::AgentId(i)) == agent)
                for (std::uint32_t k = 0; k < a.numTypes(); ++k)
                    if (a.typeName(core::ObsTypeId(k)) == type)
                        return a.observability(core::AgentId(i), core::ObsTypeId(k));
        FAIL("no agent " << agent << " or type " << type);
        return {};
    }
};

std::string posts(const Names& n, const del::Event& e) {
    std::string out;
    for (const auto& [p, f] : e.postconditions)
        out += n.t.atomName(p) + " := " + n(f) + "; ";
    return out;
}

} // namespace

TEST_CASE("example 19: the actions of listings 4, 7 and 10", "[ground][actions][guide]") {
    const task::Task t = groundTask(analyse(listing4()));
    const Names n{t};
    // 3 agents, 4 blocks, 7 objects: move 3 x 4 x 6 x 5, tell and peek
    // 3 x 4 x 6 each, in the order of the declarations.
    REQUIRE(t.numActions() == 360 + 72 + 72);
    REQUIRE(t.actions().front().name() == "move_A_b1_b2_b3");
    REQUIRE(t.actions()[360].name() == "tell_A_b1_b2");
    REQUIRE(t.actions().back().name() == "peek_R_b4_c3");

    // move: private, E = {e, nil}, E_d = {e}.
    const del::AbstractAction& move = n.action("move_A_b2_b1_b3");
    REQUIRE(move.numEvents() == 2);
    const del::Event& e = move.event(core::EventId(0));
    const del::Event& nil = move.event(core::EventId(1));
    REQUIRE(e.name == "e-move_b2_b1_b3");
    REQUIRE(nil.name == "nil");
    REQUIRE((move.designated().test(0) && !move.designated().test(1)));
    // The arena sorts the operands of and (by identifier).
    REQUIRE(n(e.precondition) == "(and (clear b3) (clear b2) (on b2 b1))");
    REQUIRE(posts(n, e) ==
            "on b2 b1 := false; on b2 b3 := true; clear b1 := true; clear b3 := false; ");
    REQUIRE(n(nil.precondition) == "true");
    REQUIRE(nil.postconditions.empty());
    REQUIRE(move.typeName(core::ObsTypeId(0)) == "Fully");
    const del::Relation& fully = move.relation(core::ObsTypeId(0));
    const del::Relation& oblivious = move.relation(core::ObsTypeId(1));
    REQUIRE((fully.contains(0, 0) && !fully.contains(0, 1) && fully.contains(1, 1)));
    REQUIRE((!oblivious.contains(0, 0) && oblivious.contains(0, 1) && oblivious.contains(1, 1)));
    REQUIRE(n(n.obs(move, "A", "Fully")) == "true");
    REQUIRE(n(n.obs(move, "A", "Oblivious")) == "false");
    REQUIRE(n(n.obs(move, "L", "Fully")) == "false");
    REQUIRE(n(n.obs(move, "L", "Oblivious")) == "true");

    // tell: basic, pre(e) = [ag] on b x, default Fully.
    const del::AbstractAction& tell = n.action("tell_L_b2_b1");
    REQUIRE(tell.numEvents() == 1);
    REQUIRE(n(tell.event(core::EventId(0)).precondition) == "([L] (on b2 b1))");
    REQUIRE(n(n.obs(tell, "R", "Fully")) == "true");

    // peek: semi-private sensing, Q_Partially = E x E.
    const del::AbstractAction& peek = n.action("peek_R_b4_b1");
    REQUIRE(peek.designated().count() == 2);
    REQUIRE(n(peek.event(core::EventId(1)).precondition) == "(not (on b4 b1))");
    const del::Relation& partially = peek.relation(core::ObsTypeId(1));
    REQUIRE((partially.contains(0, 1) && partially.contains(1, 0)));
    REQUIRE(n(n.obs(peek, "R", "Fully")) == "true");
    REQUIRE(n(n.obs(peek, "A", "Partially")) == "true");
    REQUIRE(n(n.obs(peek, "A", "Fully")) == "false");
}

namespace {

/// The domain of listing 10 with `actions` instead of its actions.
std::string domainWith(const std::string& actions) {
    std::string d = guide::kEbwDomain;
    const std::size_t from = d.find("  (:action move");
    d.replace(from, d.rfind(")\n)") + 1 - from, actions);
    return d;
}

} // namespace

TEST_CASE("actions: if-then-else observability conditions", "[ground][actions]") {
    const task::Task t = groundTask(analyse(listing4(), domainWith(R"(
  (:action peek
    :parameters (?i - agent ?b - block ?x - (either block column) | (and (= ?i A) (= ?b b1) (= ?x c1)))
    :action-type (semi-private-sensing (e-peek-pos ?b ?x) (e-peek-neg ?b ?x))
    :observability-conditions (:and
      (?i Fully)
      (L (if (on b1 c1) Fully else-if (clear b1) Fully else Partially))
      (default Partially)))
)")));
    const Names n{t};
    REQUIRE(t.numActions() == 1);
    const del::AbstractAction& a = t.actions().front();
    // Fully: phi_0 or (not phi_0 and phi_1); Partially: not phi_0 and not phi_1.
    REQUIRE(n(n.obs(a, "L", "Fully")) == "(or (on b1 c1) (and (not (on b1 c1)) (clear b1)))");
    REQUIRE(n(n.obs(a, "L", "Partially")) == "(and (not (on b1 c1)) (not (clear b1)))");
    REQUIRE(n(n.obs(a, "R", "Partially")) == "true");
}

TEST_CASE("actions: rules 1 and 2 of the observability conditions", "[ground][actions]") {
    const auto code = [&](const std::string& conditions) {
        ground::GroundResult r = ground::ground(analyse(listing4(), domainWith(R"(
  (:action peek
    :parameters (?i - agent ?b - block ?x - (either block column) | (and (= ?b b1) (= ?x c1)))
    :action-type (semi-private-sensing (e-peek-pos ?b ?x) (e-peek-neg ?b ?x))
    :observability-conditions )" + conditions + ")\n")));
        REQUIRE_FALSE(r.task.has_value());
        REQUIRE(r.diagnostics.size() == 1);
        return r.diagnostics.front().code;
    };
    // Rule 1: no condition for L and R, and no default.
    REQUIRE(code("(?i Fully)") == "ground.obs-missing");
    // Rule 2: two conditions for the same agent, once ?i is bound to A.
    REQUIRE(code("(:and (?i Fully) (A Partially) (default Partially))") == "ground.obs-duplicate");
}

TEST_CASE("actions: events made impossible by the facts", "[ground][actions]") {
    // With (:fact solid ?x), an event whose precondition needs a solid
    // object that is not one is removed; the action goes if it has no
    // designated event left.
    std::string domain = domainWith(R"(
  (:event e-ok :parameters (?x - (either block column)) :precondition (solid ?x))
  (:event e-bad :parameters (?x - (either block column)) :precondition (not (solid ?x)))
  (:action check
    :parameters (?x - (either block column) | (or (= ?x c1) (= ?x c2)))
    :action-type (semi-private-sensing (e-ok ?x) (e-bad ?x))
    :observability-conditions (default Fully))
)");
    domain.replace(domain.find("(clear ?x - (either block column))"), 34,
                   "(clear ?x - (either block column)) (:fact solid ?x - (either block column))");
    domain.replace(domain.find(":typing"), 7,
                   ":typing :facts :negative-preconditions :disjunctive-list-formulas");
    std::string problem = listing4();
    problem.replace(problem.find("(:goal"), 6, "(:facts-init (solid c1)) (:goal");
    problem.replace(problem.find(":agent-groups"), 13, ":agent-groups :facts");
    const task::Task t = groundTask(analyse(problem, domain));
    // check_c1: e-bad needs (not (solid c1)), false: one event left.
    // check_c2: e-ok needs (solid c2), false: one event left.
    REQUIRE(t.numActions() == 2);
    REQUIRE(t.actions()[0].numEvents() == 1);
    REQUIRE(t.actions()[0].event(core::EventId(0)).name == "e-ok_c1");
    REQUIRE(t.actions()[1].event(core::EventId(0)).name == "e-bad_c2");
    REQUIRE(t.actions()[1].relation(core::ObsTypeId(1)).contains(0, 0));
}

TEST_CASE("actions: several effects on one atom and an add wins", "[ground][actions]") {
    // Decision 13.3. The move of b1 from c1 to c2 deletes (on b1 c2) when
    // b1 is on c2 and adds it when b1 is on c1: the conjunction of guide
    // 5.3 would make (on b1 c2) always false after the event.
    std::string domain = domainWith(R"(
  (:event e-shift
    :effects (:and
      (when (on b1 c1) (on b1 c2))
      (when (on b1 c2) (not (on b1 c2)))
      (clear b1)
      (not (clear b1))))
  (:action shift
    :parameters ()
    :action-type (public-ontic (e-shift))
    :observability-conditions (default Fully))
)");
    domain.replace(domain.find(":typing"), 7, ":typing :ontic-actions :conditional-effects");
    ground::GroundResult r = ground::ground(analyse(listing4(), domain));
    REQUIRE(r.task.has_value());
    const Names n{*r.task};
    const del::Event& e = n.action("shift").event(core::EventId(0));
    // add = (on b1 c1), del = (on b1 c2): add or (p and not p), so (on b1 c1).
    REQUIRE(posts(n, e) == "on b1 c2 := (on b1 c1); clear b1 := true; ");
    // (clear b1) and (not (clear b1)): one warning.
    REQUIRE(r.diagnostics.size() == 1);
    REQUIRE(r.diagnostics.front().code == "ground.contradictory-effects");
    REQUIRE(r.diagnostics.front().severity == core::Severity::Warning);
}

TEST_CASE("actions: an observability type given twice is kept", "[ground][actions]") {
    // Decision 13.11: (?i Fully) and (A Fully) agree when ?i is A.
    ground::GroundResult r = ground::ground(analyse(listing4(), domainWith(R"(
  (:action peek
    :parameters (?i - agent ?b - block ?x - (either block column) | (and (= ?b b1) (= ?x c1)))
    :action-type (semi-private-sensing (e-peek-pos ?b ?x) (e-peek-neg ?b ?x))
    :observability-conditions (:and (?i Fully) (A Fully) (default Partially)))
)")));
    REQUIRE(r.task.has_value());
    REQUIRE(r.task->numActions() == 3);
    REQUIRE(r.diagnostics.size() == 1);
    REQUIRE(r.diagnostics.front().code == "ground.obs-redundant");
    REQUIRE(r.diagnostics.front().severity == core::Severity::Warning);
}

TEST_CASE("actions: the memory budget stops the grounding", "[ground][actions][budget]") {
    const Analysis a = analyse(listing4());
    const ground::GroundResult full = ground::ground(a);
    REQUIRE(full.task.has_value());
    REQUIRE(full.memoryBytes > 0);
    // Half of what the 504 actions need: the initial state (3 worlds) fits,
    // the actions do not.
    ground::GroundOptions options;
    options.limits.memoryBytes = full.memoryBytes / 2;
    const ground::GroundResult r = ground::ground(a, options);
    REQUIRE_FALSE(r.task.has_value());
    REQUIRE(r.stopped == core::StopReason::MemoryLimit);
    REQUIRE(r.diagnostics.size() == 1);
    REQUIRE(r.diagnostics.front().code == "ground.memory-limit");
    REQUIRE(r.memoryBytes <= full.memoryBytes / 2);
}

TEST_CASE("the ground tasks of the IPC problems", "[ground][actions][ipc]") {
    // 94 problems ground; the 4 cn problems of decision 13.10 have no
    // designated world and sc-03-04 and sc-04-05 do not pass the analysis.
    // On the 93 problems that plank grounds, the actions are the same
    // (journal, 2026-12-06); gos-13-all, which plank does not ground, has 156.
    namespace fs = std::filesystem;
    const fs::path root = fs::path(EPLANNER_SOURCE_DIR) / "examples" / "e-ipc26";
    const std::set<std::string> noDesignated{"cn-2-05", "cn-2-15", "cn-2-20", "cn-3-20"};
    const std::set<std::string> refused{"sc-03-04", "sc-04-05"};
    int grounded = 0;
    std::size_t actions = 0;
    std::set<std::string> warnings;
    std::size_t largest = 0;
    for (const char* level : {"1-basic", "2-intermediate", "3-hard"}) {
        const fs::path dir = root / level;
        for (const auto& domainDir : fs::directory_iterator(dir)) {
            if (!domainDir.is_directory())
                continue;
            const std::string domain = domainDir.path().filename().string();
            for (const auto& problem : fs::directory_iterator(domainDir.path() / "problems")) {
                const std::string name = problem.path().stem().string();
                if (refused.count(name))
                    continue;
                INFO(name);
                std::vector<std::string> files{problem.path().string(),
                                               (domainDir.path() / "domain.epddl").string()};
                if (domain == "cloud-scheduling")
                    files.push_back((dir / "intermediate.epddl").string());
                LoadResult loaded = loadFiles(files, LoadOptions{{dir.string()}});
                REQUIRE(loaded.specification.has_value());
                AnalysisResult r = analyze(std::move(*loaded.specification));
                REQUIRE(r.analysis.has_value());
                ground::GroundResult g = ground::ground(*r.analysis);
                if (noDesignated.count(name)) {
                    REQUIRE_FALSE(g.task.has_value());
                    REQUIRE(g.diagnostics.size() == 1);
                    CHECK(g.diagnostics.front().code == "ground.no-designated-world");
                    continue;
                }
                REQUIRE(g.task.has_value());
                for (const auto& d : g.diagnostics) {
                    CHECK(d.severity == core::Severity::Warning);
                    warnings.insert(domain + " " + d.code);
                }
                // "9 children; 5 are muddy": the children not cited are clean
                // (decision 13.10).
                if (name == "amc-09-05-muddy")
                    CHECK(g.task->initial().designated.count() == 1);
                actions += g.task->numActions();
                largest = std::max(largest, g.memoryBytes);
                ++grounded;
            }
        }
    }
    REQUIRE(grounded == 94);
    REQUIRE(actions == 35788);
    // The default memory budget leaves a wide margin on every IPC task.
    INFO("largest task: " << largest << " bytes");
    CHECK(largest < ground::kDefaultMemoryBytes / 4);
    // stack b1 b1 of blocks-world makes (clear b1) true and false (decision
    // 13.3); report-to-tenant of cloud-scheduling gives reporter Fully twice
    // (decision 13.11).
    REQUIRE(warnings == std::set<std::string>{"blocks-world ground.contradictory-effects",
                                              "cloud-scheduling ground.obs-redundant"});
}
