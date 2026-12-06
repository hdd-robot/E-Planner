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
                // Two instances give agent A two relations and agent B none
                // (a typo): B's relation is then empty (guide 5.2), not S5.
                const std::string name = problem.path().stem().string();
                if (name == "sc-03-04" || name == "sc-04-05") {
                    std::vector<std::string> found;
                    for (const auto& d : r.diagnostics)
                        found.push_back(d.code);
                    CHECK(found == std::vector<std::string>{"analysis.duplicate-relation",
                                                            "analysis.frame"});
                    CHECK(r.diagnostics.back().message.find("'B'") != std::string::npos);
                } else {
                    CHECK(r.diagnostics.empty());
                }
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

/// Every requirement the tests of names and types need: they add up with
/// those of the domain and library.
const std::string kAllRequirements =
    "(:requirements :del :agent-groups :facts :common-knowledge :knowing-whether "
    ":list-comprehensions :events-conditions :lists) ";

/// A problem with the given body, for domain d, with every requirement
/// and, if the body has none, a one-world initial state.
std::string problem(const std::string& body) {
    const std::string init = body.find(":init") == std::string::npos
                                 ? "(:init :worlds (w) :relations () :labels () :designated (w)) "
                                 : "";
    return "(define (problem p) (:domain d) " + kAllRequirements + init + body + ")";
}

/// A problem with exactly the given body.
std::string bareProblem(const std::string& body) {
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
    REQUIRE(s.entities().size() == 5);
    REQUIRE(s.entity("b2")->kind == Entity::Kind::Object);
    REQUIRE(s.entity("A")->kind == Entity::Kind::Agent);
    REQUIRE(s.predicates().size() == 2);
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
                       "(:event nil) (:event t :parameters (?x) :precondition (p ?x)) " + action + ")",
                       lib);
    };
    const std::string good = "(:action a :parameters (?i - agent ?x) "
                             ":action-type (private (e ?x) (nil)) "
                             ":observability-conditions (:and (?i Fully) (default Oblivious)))";
    REQUIRE(withAction(good).diagnostics.empty());
    // basic wants an event without effects (:trivial-postconditions).
    REQUIRE(withAction("(:action a :parameters (?x) :action-type (basic (t ?x)))").diagnostics.empty());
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
    // The listings forget requirements: listing 12 uses /= without
    // :equality, and the goal of listing 4 needs :modal-goals and
    // :common-knowledge (which gives :group-modalities, for All).
    const std::string missing = ":equality :modal-goals :common-knowledge";
    {
        LoadResult loaded = loadSources(
            {{"p.epddl", kEbw1}, {"d.epddl", kEbwDomain}, {"l.epddl", kMyLibrary}});
        AnalysisResult r = analyze(std::move(*loaded.specification));
        std::string found;
        for (const auto& d : r.diagnostics) {
            const std::size_t at = d.message.find("requires ") + 9;
            found += d.message.substr(at, d.message.find(' ', at) - at) + " ";
        }
        CHECK(found == ":equality :modal-goals :common-knowledge :group-modalities ");
    }
    std::string ebw1 = kEbw1;
    ebw1.replace(ebw1.find(":agent-groups)"), 14, ":agent-groups " + missing + ")");
    for (const std::string& problemText : {ebw1}) {
        LoadResult loaded = loadSources(
            {{"p.epddl", problemText}, {"d.epddl", kEbwDomain}, {"l.epddl", kMyLibrary}});
        INFO(messages(loaded.diagnostics));
        REQUIRE(loaded.diagnostics.empty());
        AnalysisResult r = analyze(std::move(*loaded.specification));
        INFO(messages(r.diagnostics));
        REQUIRE(r.diagnostics.empty());
        const SymbolTable& s = r.analysis->symbols;
        // Example 15 of the guide.
        REQUIRE(s.entities().size() >= 10);
        REQUIRE(s.types.isSubtype(*s.types.find("block"), TypeTable::kObject));
        // tell uses basic, peek a type of my-library (listing 12).
        REQUIRE(s.actionTypes()[s.action("tell")->actionType].library == ActionTypeSymbol::kBuiltin);
        REQUIRE(r.analysis->actionType(s.actionTypes()[s.action("peek")->actionType]).name.text ==
                "semi-private-sensing");
    }
}

// -- Rules of the guide (Rules.cpp) ---------------------------------------------

namespace {

const std::string kS5Init =
    "(:init :worlds (w) :relations (A (w w) B (w w)) :labels (w (p)) :designated (w)) ";

/// A task with exactly the given requirements (declared in the problem),
/// domain items and problem items; a two-world S5 initial state is added if
/// the problem has none.
AnalysisResult rules(const std::string& requirements, const std::string& domainBody,
                     const std::string& problemBody, const std::string& library = "") {
    const std::string req = requirements.empty() ? "" : "(:requirements " + requirements + ") ";
    const std::string init = problemBody.find(":init") == std::string::npos ? kS5Init : "";
    return analyse(bareProblem(req + "(:agents A B) (:objects o1 o2) " + init + problemBody),
                   domain("(:predicates (p) (q ?x) (:fact f ?x)) " + domainBody), library);
}

/// The requirements reported missing, in order.
std::vector<std::string> missing(const AnalysisResult& r) {
    std::vector<std::string> out;
    for (const auto& d : r.diagnostics) {
        if (d.code != "analysis.missing-requirement")
            continue;
        const std::size_t at = d.message.find("requires ") + 9;
        out.push_back(d.message.substr(at, d.message.find(' ', at) - at));
    }
    return out;
}

} // namespace

TEST_CASE("each construct needs its requirement (guide 4.6)", "[epddl][analysis][rules]") {
    const std::string facts = ":facts ";
    const auto goal = [&](const std::string& req, const std::string& g) {
        return rules(facts + req, "", "(:goal " + g + ")");
    };
    REQUIRE(goal("", "(and (p) (true))").diagnostics.empty());
    REQUIRE(missing(goal("", "(not (p))")) == Codes{":negative-goals"});
    REQUIRE(goal(":negative-goals", "(not (p))").diagnostics.empty());
    // Implied requirements (lattice): negation gives disjunction.
    REQUIRE(goal(":negative-goals", "(or (p) (q o1))").diagnostics.empty());
    REQUIRE(missing(goal("", "(or (p) (imply (p) (p)))")) == Codes{":disjunctive-goals"});
    REQUIRE(missing(goal("", "(forall (?x) (q ?x))")) == Codes{":universal-goals"});
    REQUIRE(missing(goal("", "(exists (?x) (q ?x))")) == Codes{":existential-goals"});
    REQUIRE(missing(goal(":modal-goals", "(= o1 o2)")) == Codes{":equality"});
    REQUIRE(missing(goal("", "([A] (p))")) == Codes{":modal-goals"});
    REQUIRE(missing(goal(":modal-goals", "([Kw. A] (p))")) == Codes{":knowing-whether"});
    REQUIRE(missing(goal(":modal-goals", "([C. All] (p))")) ==
            Codes{":common-knowledge", ":group-modalities"});
    REQUIRE(missing(goal(":modal-goals :group-modalities", "([(:and (A) (B))] (p))")).empty());
    REQUIRE(missing(goal(":modal-goals", "([(A B)] (p))")) == Codes{":group-modalities"});
    // The context decides: a negation in a precondition.
    REQUIRE(missing(rules(facts, "(:event e :precondition (not (p))) (:action a :parameters () "
                                 ":action-type (basic (e)))",
                          "")) == Codes{":negative-preconditions"});
    // A list formula.
    REQUIRE(missing(rules(facts + ":equality :lists", "", "(:goal (forall (?x | (/= ?x o1)) (q ?x)))")) ==
            Codes{":universal-goals", ":list-comprehensions"});
    REQUIRE(missing(rules(facts + ":universal-goals :list-comprehensions", "",
                          "(:goal (forall (?x | (not (f ?x))) (q ?x)))")) ==
            Codes{":negative-list-formulas"});
    // Each missing requirement is reported once.
    REQUIRE(missing(goal("", "(and (not (p)) (not (q o1)))")) == Codes{":negative-goals"});
}

TEST_CASE("requirements of declarations", "[epddl][analysis][rules]") {
    REQUIRE(missing(rules("", "(:types t)", "")) == Codes{":typing", ":facts"});
    REQUIRE(missing(rules(":facts", "(:predicates (r ?x - (either object agent)))", "")) ==
            Codes{":typing"});
    REQUIRE(missing(rules(":facts", "(:event e :effects (p))", "")) == Codes{":ontic-actions"});
    REQUIRE(missing(rules(":facts :ontic-actions", "(:event e :effects (when (p) (q o1)))", "")) ==
            Codes{":conditional-effects"});
    REQUIRE(missing(rules(":facts", "(:event e :effects ())", "")).empty());
    REQUIRE(missing(rules(":facts", "", "(:agent-groups (G (A)))")) == Codes{":agent-groups"});
    const std::string twoWorlds =
        "(:init :worlds (w v) :relations (A (:and (w w) (v v)) B (:and (w w) (v v))) :labels () ";
    REQUIRE(missing(rules(":facts :lists", "", twoWorlds + ":designated (w v))")) ==
            Codes{":multi-pointed-models"});
    // A world designated twice is one world, and an error.
    REQUIRE(codes(rules(":facts :lists", "", twoWorlds + ":designated (w w))")) ==
            Codes{"analysis.duplicate-designated"});
    REQUIRE(missing(rules("", "", "(:facts-init (f o1))")) == Codes{":facts"});
    REQUIRE(missing(rules(":facts", "(:action a :parameters () :action-type (basic (e)) "
                                    ":observability-conditions (default Fully)) (:event e)",
                          "")) == Codes{":partial-observability"});
}

TEST_CASE("list formulas, static common knowledge and facts", "[epddl][analysis][rules]") {
    const std::string req = ":facts :lists :list-comprehensions :universal-goals :modal-goals ";
    REQUIRE(codes(rules(req, "", "(:goal (forall (?x | (q ?x)) (q ?x)))")) ==
            Codes{"analysis.list-formula-fact"});
    REQUIRE(codes(rules(req, "", "(:goal (forall (?x | ([A] (f ?x))) (q ?x)))")) ==
            Codes{"analysis.list-formula-modal"});
    REQUIRE(rules(req, "", "(:goal (forall (?x | (f ?x)) (q ?x)))").diagnostics.empty());
    // C. with :static-common-knowledge alone: facts only.
    REQUIRE(rules(req + ":static-common-knowledge", "", "(:goal ([C. All] (f o1)))").diagnostics.empty());
    REQUIRE(codes(rules(req + ":static-common-knowledge", "", "(:goal ([C. All] (p)))")) ==
            Codes{"analysis.static-common-knowledge"});
    REQUIRE(rules(req + ":common-knowledge", "", "(:goal ([C. All] (p)))").diagnostics.empty());
    // Facts.
    REQUIRE(codes(rules(":facts :ontic-actions", "(:event e :effects (not (f o1)))", "")) ==
            Codes{"analysis.fact-effect"});
    REQUIRE(codes(rules(":facts", "", "(:facts-init (q o1))")) == Codes{"analysis.facts-init"});
    REQUIRE(codes(rules(":facts", "", "(:facts-init (f o1)) (:facts-init (f o2))")) ==
            Codes{"analysis.facts-init-count"});
    const std::string init = "(:init :worlds (w) :relations (A (w w) B (w w)) :labels (w (f o1)) "
                             ":designated (w)) ";
    REQUIRE(rules(":facts", "", init + "(:facts-init (f o1))").diagnostics.empty());
    REQUIRE(codes(rules(":facts", "", init)) == Codes{"analysis.label-fact"});
    REQUIRE(codes(rules(":facts", "", kS5Init + kS5Init)) == Codes{"analysis.init-count"});
    REQUIRE(codes(analyse(bareProblem("(:agents A)"), domain(""))) == Codes{"analysis.init-count"});
}

TEST_CASE("event conditions and observability conditions", "[epddl][analysis][rules]") {
    const std::string lib = R"((define (action-type-library l)
        (:action-type private
          :events (?e ?nil) :observability-types (Fully Oblivious)
          :relations (Fully (:and (?e ?e) (?nil ?nil)) Oblivious (:and (?e ?nil) (?nil ?nil)))
          :designated (?e)
          :conditions (?e :non-trivial-postconditions :propositional-precondition
                       ?nil :trivial-event))))";
    const std::string req = ":facts :partial-observability :events-conditions :ontic-actions "
                            ":modal-preconditions :lists ";
    const std::string events = "(:event move :effects (p)) (:event nil) (:event look :precondition ([A] (p))) ";
    const auto action = [&](const std::string& binding, const std::string& obs) {
        return rules(req, "(:action-type-libraries l) " + events +
                              "(:action a :parameters (?i - agent) :action-type (private " +
                              binding + ") " + obs + ")",
                     "", lib);
    };
    const std::string obs = ":observability-conditions (:and (?i Fully) (default Oblivious))";
    REQUIRE(action("(move) (nil)", obs).diagnostics.empty());
    // ?nil must be trivial, ?e must have effects and a propositional precondition.
    REQUIRE(codes(action("(move) (move)", obs)) == Codes{"analysis.event-condition"});
    REQUIRE(codes(action("(nil) (nil)", obs)) == Codes{"analysis.event-condition"});
    REQUIRE(codes(action("(look) (nil)", obs)) ==
            Codes{"analysis.event-condition", "analysis.event-condition"});
    // Rule 3: an else unless there is a default.
    REQUIRE(codes(action("(move) (nil)", ":observability-conditions (?i (if (p) Fully))")) ==
            Codes{"analysis.obs-else"});
    REQUIRE(action("(move) (nil)", ":observability-conditions (?i (if (p) Fully else Oblivious))")
                .diagnostics.empty());
    REQUIRE(action("(move) (nil)",
                   ":observability-conditions (:and (?i (if (p) Fully)) (default Oblivious))")
                .diagnostics.empty());
    // Rule 4: one default at most, and not under :forall.
    REQUIRE(codes(action("(move) (nil)",
                         ":observability-conditions (:and (default Fully) (default Oblivious))")) ==
            Codes{"analysis.obs-defaults"});
    REQUIRE(codes(action("(move) (nil)", ":observability-conditions (:forall (?j - agent) "
                                         "(default Oblivious))")) ==
            Codes{"analysis.obs-defaults"});
    // basic is purely epistemic: ?e has :trivial-postconditions.
    REQUIRE(codes(rules(req, events + "(:action b :parameters () :action-type (basic (move)))", "")) ==
            Codes{"analysis.event-condition"});
    // Several observability types and no condition.
    REQUIRE(codes(action("(move) (nil)", "")) == Codes{"analysis.obs-missing"});
}

TEST_CASE("frames of an explicit initial state (guide 4.1, 4.6)", "[epddl][analysis][rules]") {
    const auto state = [&](const std::string& req, const std::string& relations) {
        return rules(":facts :lists " + req, "",
                     "(:init :worlds (w v) :relations (" + relations +
                         ") :labels (w (p)) :designated (w))");
    };
    const std::string s5 = "A (:forall (?x ?y - world) (?x ?y)) B (:and (w w) (v v))";
    REQUIRE(state("", s5).diagnostics.empty());
    REQUIRE(codes(state("", "A (w w) B (:and (w w) (v v))")) == Codes{"analysis.frame"});
    REQUIRE(codes(state("", "A (:and (w w) (v v) (w v)) B (:and (w w) (v v))")) ==
            Codes{"analysis.frame"});
    // An agent without relation has the empty relation (guide 5.2).
    REQUIRE(codes(state("", "A (:and (w w) (v v))")) == Codes{"analysis.frame"});
    REQUIRE(codes(state("", s5 + " A (w w)")) ==
            Codes{"analysis.duplicate-relation"});
    // KD45: serial, transitive, euclidean; not reflexive.
    const std::string kd45 = "A (:and (w v) (v v)) B (:and (w w) (v v))";
    REQUIRE(codes(state("", kd45)) == Codes{"analysis.frame"});
    REQUIRE(state(":KD45-frames", kd45).diagnostics.empty());
    REQUIRE(codes(state(":KD45-frames", "A (v v) B (:and (w w) (v v))")) == Codes{"analysis.frame"});
    REQUIRE(state(":general-frames", "A (v v)").diagnostics.empty());
}

TEST_CASE("finitary S5-theories (guide 4.3.2)", "[epddl][analysis][rules]") {
    const auto theory = [&](const std::string& req, const std::string& formulas) {
        return rules(":facts :lists " + req, "", "(:init (:and " + formulas + "))");
    };
    const std::string fs5 = ":finitary-S5-theories";
    REQUIRE(theory(fs5, "(p) (or (p) (not (q o1))) ([C. All] (p)) ([C. All] ([A] (p))) "
                        "([C. All] ([Kw. B] (q o1))) ([C. All] (<Kw. A> (p)))")
                .diagnostics.empty());
    REQUIRE(missing(theory("", "(p)")) == Codes{":finitary-S5-theories"});
    for (const char* bad : {"([A] (p))", "([C. All] (<A> (p)))", "([C. A] (p))", "(true)",
                            "([C. All] (= o1 o2))", "([C. All] ([A] ([B] (p))))"})
        REQUIRE(codes(theory(fs5 + " :equality", bad)) == Codes{"analysis.finitary-s5-formula"});
}

TEST_CASE("agent groups cannot contain themselves", "[epddl][analysis][rules]") {
    const auto groups = [&](const std::string& decls) {
        return rules(":facts :agent-groups :lists", "", "(:agent-groups " + decls + ")");
    };
    REQUIRE(groups("(G (A)) (H (:and (G) (B)))").diagnostics.empty());
    REQUIRE(codes(groups("(G (:and (G) (G)))")) == Codes{"analysis.group-cycle"});
    // K leads to the cycle of H and I, but is not on it.
    const AnalysisResult r = groups("(K (H)) (H (I)) (I (:and (H) (A)))");
    REQUIRE(codes(r) == Codes{"analysis.group-cycle"});
    REQUIRE(r.diagnostics[0].message.find("'H'") != std::string::npos);
}

TEST_CASE("quantifiers of a finitary S5-theory have list formulas", "[epddl][analysis][rules]") {
    const std::string req = ":facts :lists :list-comprehensions :finitary-S5-theories ";
    REQUIRE(rules(req, "", "(:init (:and (forall (?x | (f ?x)) (q ?x))))").diagnostics.empty());
    REQUIRE(codes(rules(req, "", "(:init (:and (forall (?x | (q ?x)) (q ?x))))")) ==
            Codes{"analysis.list-formula-fact"});
}
