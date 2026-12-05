// Analysis: names, scopes and types (architecture, section 10).
#include "epddl/Analysis.hpp"

#include "GuideListings.hpp"

#include <catch2/catch_test_macros.hpp>

#include <filesystem>
#include <string>
#include <vector>

using namespace eplanner::epddl;
namespace fs = std::filesystem;

namespace {

const fs::path kInstances = fs::path(EPLANNER_SOURCE_DIR) / "examples" / "e-ipc26";

std::string messages(const eplanner::core::Diagnostics& diagnostics) {
    std::string out;
    for (const auto& d : diagnostics)
        out += d.toString() + "\n";
    return out;
}

} // namespace

TEST_CASE("the 100 IPC problems pass the analysis", "[epddl][analysis][ipc]") {
    int analysed = 0;
    for (const auto& level : {"1-basic", "2-intermediate", "3-hard"}) {
        const fs::path dir = kInstances / level;
        for (const auto& domainDir : fs::directory_iterator(dir)) {
            if (!domainDir.is_directory())
                continue;
            for (const auto& problem : fs::directory_iterator(domainDir.path() / "problems")) {
                std::vector<std::string> files{problem.path().string(),
                                               (domainDir.path() / "domain.epddl").string()};
                // cloud-scheduling uses the library of its level without
                // citing it: it is given, as in the IPC.
                if (domainDir.path().filename() == "cloud-scheduling")
                    files.push_back((dir / "intermediate.epddl").string());
                LoadResult loaded = loadFiles(files, LoadOptions{{dir.string()}});
                REQUIRE(loaded.specification.has_value());
                AnalysisResult r = analyze(std::move(*loaded.specification));
                INFO(messages(r.diagnostics));
                CHECK(r.diagnostics.empty());
                ++analysed;
            }
        }
    }
    REQUIRE(analysed == 100);
}

namespace {

/// Analyses a task given by its texts; the problem may use the domain d and
/// the library l.
AnalysisResult analyse(const std::string& problem, const std::string& domain,
                       const std::string& library = "") {
    std::vector<Source> sources{{"p.epddl", problem}, {"d.epddl", domain}};
    if (!library.empty())
        sources.push_back({"l.epddl", library});
    LoadResult loaded = loadSources(sources);
    INFO(messages(loaded.diagnostics));
    REQUIRE(loaded.specification.has_value());
    return analyze(std::move(*loaded.specification));
}

std::vector<std::string> codes(const AnalysisResult& r) {
    std::vector<std::string> out;
    for (const auto& d : r.diagnostics)
        out.push_back(d.code);
    return out;
}

using Codes = std::vector<std::string>;

/// A problem with the given body, for domain d.
std::string problem(const std::string& body) {
    return "(define (problem p) (:domain d) " + body + ")";
}

/// A domain with the given body.
std::string domain(const std::string& body) { return "(define (domain d) " + body + ")"; }

const std::string kAgents = "(:agents A B) ";

} // namespace

TEST_CASE("types: hierarchy and compatibility (Definition 22)", "[epddl][analysis]") {
    AnalysisResult r = analyse(problem(kAgents + "(:objects b1 - block c1 - column)"),
                               domain("(:types block column - object vehicle car - thing "
                                      "thing - object robot - agent)"));
    INFO(messages(r.diagnostics));
    REQUIRE(r.analysis.has_value());
    const TypeTable& t = r.analysis->symbols.types;
    const TypeId block = *t.find("block"), column = *t.find("column"), car = *t.find("car"),
                 thing = *t.find("thing"), robot = *t.find("robot");
    // A type may be used before its declaration (thing).
    REQUIRE(t.parent(car) == thing);
    REQUIRE(t.parent(thing) == TypeTable::kObject);
    REQUIRE(t.isSubtype(car, TypeTable::kEntity));
    REQUIRE(t.isSubtype(robot, TypeTable::kAgent));
    REQUIRE_FALSE(t.isSubtype(block, TypeTable::kAgent));
    REQUIRE_FALSE(t.isSubtype(TypeTable::kWorld, TypeTable::kEntity));
    REQUIRE(t.compatible(makeType(block), makeType({block, column})));
    REQUIRE(t.compatible(makeType({block, column}), makeType(TypeTable::kObject)));
    REQUIRE_FALSE(t.compatible(makeType({block, robot}), makeType(TypeTable::kObject)));
    REQUIRE_FALSE(t.compatible(makeType(TypeTable::kObject), makeType(block)));
    REQUIRE(t.toString(makeType({column, block})) == "(either block column)");
}

TEST_CASE("multiple declarations are merged (guide 5.1)", "[epddl][analysis]") {
    AnalysisResult r = analyse(
        problem("(:agents A) (:agents B) (:objects b1 b2) (:objects b2 b3) (:agents A)"),
        domain("(:types block) (:types block) (:predicates (p ?x)) (:predicates (p ?y) (q))"));
    INFO(messages(r.diagnostics));
    REQUIRE(r.analysis.has_value());
    const SymbolTable& s = r.analysis->symbols;
    REQUIRE(s.entities.size() == 5);
    REQUIRE(s.entity("b2")->kind == Entity::Kind::Object);
    REQUIRE(s.entity("A")->kind == Entity::Kind::Agent);
    REQUIRE(s.predicates.size() == 2);
}

TEST_CASE("default types of guide 4.3.1 and 4.5.1", "[epddl][analysis]") {
    AnalysisResult r = analyse(
        problem("(:agents A) (:objects o) (:agent-groups (G (A)))"),
        domain("(:constants k) (:constants R - agent) (:predicates (p ?x)) "
               "(:event e :parameters (?y))"));
    INFO(messages(r.diagnostics));
    REQUIRE(r.analysis.has_value());
    const SymbolTable& s = r.analysis->symbols;
    REQUIRE(s.entity("A")->type == TypeTable::kAgent);
    REQUIRE(s.entity("o")->type == TypeTable::kObject);
    REQUIRE(s.entity("G")->type == TypeTable::kAgentGroup);
    REQUIRE(s.entity("k")->type == TypeTable::kObject);
    REQUIRE(s.entity("k")->constant);
    REQUIRE(s.entity("R")->kind == Entity::Kind::Agent);
    // Untyped variables are objects.
    REQUIRE(s.predicate("p")->parameters[0].type == makeType(TypeTable::kObject));
    REQUIRE(s.event("e")->parameters[0].type == makeType(TypeTable::kObject));
    // basic is always there.
    REQUIRE(s.actionType("basic") != nullptr);
}

TEST_CASE("errors on types", "[epddl][analysis][errors]") {
    REQUIRE(codes(analyse(problem(kAgents), domain("(:types t - world)"))) ==
            Codes{"analysis.type-not-specialisable"});
    REQUIRE(codes(analyse(problem(kAgents), domain("(:types t - u)"))) == Codes{"analysis.unknown-type"});
    REQUIRE(codes(analyse(problem(kAgents), domain("(:types t - (either object agent))"))) ==
            Codes{"analysis.primitive-type-expected"});
    REQUIRE(codes(analyse(problem(kAgents), domain("(:types t - object) (:types t - agent)"))) ==
            Codes{"analysis.type-redeclared"});
    REQUIRE(codes(analyse(problem(kAgents), domain("(:types t - u u - v v - t)"))) ==
            Codes{"analysis.type-cycle"});
}

TEST_CASE("errors on entities", "[epddl][analysis][errors]") {
    REQUIRE(codes(analyse(problem("(:objects o)"), domain(""))) == Codes{"analysis.no-agent"});
    REQUIRE(codes(analyse(problem(kAgents + "(:objects A)"), domain(""))) ==
            Codes{"analysis.entity-redeclared"});
    REQUIRE(codes(analyse(problem(kAgents + "(:objects o - t) (:objects o)"), domain("(:types t)"))) ==
            Codes{"analysis.entity-redeclared"});
    REQUIRE(codes(analyse(problem(kAgents + "(:objects o - agent)"), domain(""))) ==
            Codes{"analysis.entity-type"});
    REQUIRE(codes(analyse(problem("(:agents A - block)"), domain("(:types block)"))) ==
            Codes{"analysis.entity-type", "analysis.no-agent"});
    REQUIRE(codes(analyse(problem(kAgents + "(:agent-groups (G - agent (A)))"), domain(""))) ==
            Codes{"analysis.entity-type"});
    REQUIRE(codes(analyse(problem(kAgents + "(:agent-groups (G (A)) (G (B)))"), domain(""))) ==
            Codes{"analysis.entity-redeclared"});
}

TEST_CASE("errors on predicates and terms", "[epddl][analysis][errors]") {
    const std::string d = domain("(:types block column) (:predicates (on ?b - block ?x - (either block column)))");
    const std::string objects = kAgents + "(:objects b1 b2 - block c1 - column) ";
    const auto goal = [&](const std::string& g) { return analyse(problem(objects + "(:goal " + g + ")"), d); };
    REQUIRE(goal("(on b1 c1)").diagnostics.empty());
    REQUIRE(goal("(forall (?b - block) (on ?b b2))").diagnostics.empty());
    REQUIRE(codes(goal("(in b1 c1)")) == Codes{"analysis.unknown-predicate"});
    REQUIRE(codes(goal("(on b1)")) == Codes{"analysis.arity"});
    REQUIRE(codes(goal("(on c1 b1)")) == Codes{"analysis.type-mismatch"});
    REQUIRE(codes(goal("(on b1 x)")) == Codes{"analysis.unknown-name"});
    REQUIRE(codes(goal("(on ?b b1)")) == Codes{"analysis.unbound-variable"});
    // A variable of a wider type than the argument (Definition 22).
    REQUIRE(codes(goal("(forall (?x - object) (on ?x b1))")) == Codes{"analysis.type-mismatch"});
    REQUIRE(codes(goal("(forall (?x ?x - block) (on ?x b1))")) == Codes{"analysis.duplicate-variable"});
    // The scope of a quantifier ends with it.
    REQUIRE(codes(goal("(and (exists (?b - block) (on ?b b1)) (on ?b b1))")) ==
            Codes{"analysis.unbound-variable"});
    // Modality indexes are agents or agent groups.
    REQUIRE(goal("([A] (on b1 c1))").diagnostics.empty());
    REQUIRE(codes(goal("([b1] (on b1 c1))")) == Codes{"analysis.type-mismatch"});
    REQUIRE(codes(goal("([(:and (A) (b1))] (on b1 c1))")) == Codes{"analysis.type-mismatch"});
    REQUIRE(codes(analyse(problem(kAgents), domain("(:predicates (p ?w - world))"))) ==
            Codes{"analysis.predicate-type"});
    REQUIRE(codes(analyse(problem(kAgents), domain("(:predicates (p ?x) (p ?x ?y))"))) ==
            Codes{"analysis.predicate-redeclared"});
}

TEST_CASE("errors in an explicit initial state", "[epddl][analysis][errors]") {
    const std::string d = domain("(:predicates (p))");
    const auto init = [&](const std::string& state) {
        return analyse(problem(kAgents + "(:init " + state + ")"), d);
    };
    REQUIRE(init(":worlds (w v) :relations (A (:forall (?w - world) (?w ?w)) B (w v)) "
                 ":labels (w (p) v (p)) :designated (w)")
                .diagnostics.empty());
    REQUIRE(codes(init(":worlds (w w) :relations (A (w w)) :labels (w (p)) :designated (w)")) ==
            Codes{"analysis.duplicate-world"});
    REQUIRE(codes(init(":worlds (w) :relations (C (w w)) :labels (w (p)) :designated (w)")) ==
            Codes{"analysis.unknown-agent"});
    REQUIRE(codes(init(":worlds (w) :relations (A (w x)) :labels (x (p)) :designated (x)")) ==
            Codes{"analysis.unknown-name", "analysis.unknown-world", "analysis.unknown-world"});
    REQUIRE(codes(init(":worlds (w) :relations (A (w A)) :labels (w (p)) :designated (w)")) ==
            Codes{"analysis.type-mismatch"});
}

TEST_CASE("errors in events, action types and actions", "[epddl][analysis][errors]") {
    const std::string lib = R"((define (action-type-library l)
        (:action-type private
          :events (?e ?nil)
          :observability-types (Fully Oblivious)
          :relations (Fully (:and (?e ?e) (?nil ?nil)) Oblivious (:forall (?x - event) (?x ?nil)))
          :designated (?e)
          :conditions (?nil :trivial-event))))";
    const auto withAction = [&](const std::string& action) {
        return analyse(problem(kAgents + "(:objects o)"),
                       "(define (domain d) (:action-type-libraries l) (:predicates (p ?x)) "
                       "(:event e :parameters (?x) :precondition (p ?x) :effects (not (p ?x))) "
                       "(:event nil) " + action + ")",
                       lib);
    };
    const std::string good = "(:action a :parameters (?i - agent ?x) "
                             ":action-type (private (e ?x) (nil)) "
                             ":observability-conditions (:and (?i Fully) (default Oblivious)))";
    REQUIRE(withAction(good).diagnostics.empty());
    REQUIRE(withAction("(:action a :parameters (?x) :action-type (basic (e ?x)))").diagnostics.empty());
    REQUIRE(codes(withAction(good + good)) == Codes{"analysis.action-redeclared"});
    REQUIRE(codes(withAction("(:action a :parameters (?x) :action-type (public (e ?x)))")) ==
            Codes{"analysis.unknown-action-type"});
    REQUIRE(codes(withAction("(:action a :parameters (?x) :action-type (private (e ?x)))")) ==
            Codes{"analysis.event-count"});
    REQUIRE(codes(withAction("(:action a :parameters (?x) :action-type (basic (f ?x)))")) ==
            Codes{"analysis.unknown-event"});
    REQUIRE(codes(withAction("(:action a :parameters (?x) :action-type (basic (e)))")) ==
            Codes{"analysis.arity"});
    REQUIRE(codes(withAction("(:action a :parameters (?i - agent) :action-type (basic (e ?i)))")) ==
            Codes{"analysis.type-mismatch"});
    REQUIRE(codes(withAction("(:action a :parameters (?x) :action-type (basic (e ?x)) "
                             ":observability-conditions (default Partially))")) ==
            Codes{"analysis.unknown-obs-type"});
    REQUIRE(codes(withAction("(:action a :parameters (?x) :action-type (basic (e ?x)) "
                             ":observability-conditions (?x Fully))")) ==
            Codes{"analysis.type-mismatch"});
    // Errors inside an event.
    REQUIRE(codes(analyse(problem(kAgents), domain("(:event e :parameters (?x) :effects (q ?y))"))) ==
            Codes{"analysis.unknown-predicate"});
    REQUIRE(codes(analyse(problem(kAgents), domain("(:event e) (:event e)"))) ==
            Codes{"analysis.event-redeclared"});
}

TEST_CASE("errors in action type libraries", "[epddl][analysis][errors]") {
    const auto withType = [&](const std::string& body) {
        return analyse(problem(kAgents), "(define (domain d) (:action-type-libraries l))",
                       "(define (action-type-library l) (:action-type t " + body + "))");
    };
    REQUIRE(withType(":events (?e) :observability-types (F) :relations (F (?e ?e)) :designated (?e)")
                .diagnostics.empty());
    REQUIRE(codes(withType(":events (?e ?e) :observability-types (F) :relations (F (?e ?e)) "
                           ":designated (?e)")) == Codes{"analysis.duplicate-variable"});
    REQUIRE(codes(withType(":events (?e) :observability-types (F F) :relations (F (?e ?e)) "
                           ":designated (?e)")) == Codes{"analysis.duplicate-obs-type"});
    REQUIRE(codes(withType(":events (?e) :observability-types (F) :relations (G (?e ?e)) "
                           ":designated (?e)")) == Codes{"analysis.unknown-obs-type"});
    REQUIRE(codes(withType(":events (?e) :observability-types (F) :relations (F (?e ?f)) "
                           ":designated (?f)")) ==
            Codes{"analysis.unbound-variable", "analysis.unbound-variable"});
    REQUIRE(codes(analyse(problem(kAgents), "(define (domain d) (:action-type-libraries l))",
                          "(define (action-type-library l) (:action-type basic :events (?e) "
                          ":observability-types (F) :relations (F (?e ?e)) :designated (?e)))")) ==
            Codes{"analysis.reserved-action-type"});
}

TEST_CASE("the epistemic blocks world of the guide passes the analysis", "[epddl][analysis][guide]") {
    using namespace eplanner::test::guide;
    // Listing 5 is an excerpt (no objects, facts of another example): only
    // listing 4 is a whole problem.
    for (const char* problemText : {kEbw1}) {
        LoadResult loaded = loadSources(
            {{"p.epddl", problemText}, {"d.epddl", kEbwDomain}, {"l.epddl", kMyLibrary}});
        INFO(messages(loaded.diagnostics));
        REQUIRE(loaded.diagnostics.empty());
        AnalysisResult r = analyze(std::move(*loaded.specification));
        INFO(messages(r.diagnostics));
        REQUIRE(r.diagnostics.empty());
        const SymbolTable& s = r.analysis->symbols;
        // Example 15 of the guide.
        REQUIRE(s.entities.size() >= 10);
        REQUIRE(s.types.isSubtype(*s.types.find("block"), TypeTable::kObject));
        // tell uses basic, peek a type of my-library (listing 12).
        REQUIRE(s.actionTypes[s.action("tell")->actionType].library == ActionTypeSymbol::kBuiltin);
        REQUIRE(r.analysis->actionType(s.actionTypes[s.action("peek")->actionType]).name.text ==
                "semi-private-sensing");
    }
}
