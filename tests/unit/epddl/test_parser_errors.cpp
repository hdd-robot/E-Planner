// Diagnostics of the parser: every error is reported with its position, and
// the parser goes on after the faulty item (architecture, section 8.3).
#include "epddl/Parser.hpp"

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include <string>
#include <thread>
#include <vector>

using namespace eplanner::epddl;
using Catch::Matchers::ContainsSubstring;

namespace {

std::vector<std::string> codes(const ParseResult& r) {
    std::vector<std::string> out;
    for (const auto& d : r.diagnostics)
        out.push_back(d.code);
    return out;
}

} // namespace

TEST_CASE("all syntax errors are reported, one per faulty item", "[epddl][parser][errors]") {
    ParseResult r = parseText(R"((define (problem p)
  (:domain d)
  (:agents A B)
  (:goal (and (p) ]))
  (:objects x y)
  (:goal (not))
  (:goal (q))
))", "p.epddl");
    REQUIRE_FALSE(r.file.has_value());
    REQUIRE(codes(r) == std::vector<std::string>{"parse.syntax", "parse.syntax"});
    REQUIRE(r.diagnostics[0].location.line == 4);
    REQUIRE(r.diagnostics[0].location.column == 19);
    REQUIRE(r.diagnostics[1].location.line == 6);
    REQUIRE_THAT(r.diagnostics[0].toString(), ContainsSubstring("p.epddl:4:19: error:"));
}

TEST_CASE("an error right before the closing parenthesis of an item", "[epddl][parser][errors]") {
    ParseResult r = parseText(R"((define (domain d)
  (:types)
  (:predicates)
  (:event e :precondition (p))
  (:event)
  (:types t)
))", "d.epddl");
    REQUIRE(codes(r) == std::vector<std::string>{"parse.syntax", "parse.syntax"});
    REQUIRE(r.diagnostics[0].location.line == 3);
    REQUIRE(r.diagnostics[1].location.line == 5);
}

TEST_CASE("lexical errors", "[epddl][parser][errors]") {
    ParseResult r = parseText("(define (problem p) (:domain d) (:agents A $ B))", "p.epddl");
    REQUIRE(codes(r) == std::vector<std::string>{"parse.character"});
    REQUIRE(r.diagnostics[0].location.column == 44);
    // Names start with a letter.
    ParseResult digit = parseText("(define (problem p) (:domain d) (:objects 1x))", "p.epddl");
    REQUIRE_FALSE(digit.diagnostics.empty());
}

TEST_CASE("names are case-sensitive, keywords are not names", "[epddl][parser][errors]") {
    ParseResult r = parseText("(define (problem p) (:domain d) (:agents a A Define))", "p.epddl");
    REQUIRE(r.diagnostics.empty());
    REQUIRE(std::get<Problem>(*r.file).agents[0][0].names.size() == 3);
    ParseResult reserved = parseText("(define (problem p) (:domain d) (:agents and))", "p.epddl");
    REQUIRE(codes(reserved) == std::vector<std::string>{"parse.syntax"});
}

TEST_CASE("errors inside items are reported by the grammar", "[epddl][parser][errors]") {
    ParseResult r = parseText(R"((define (action-type-library l)
  (:action-type t
    :events (?e)
    :observability-types (F)
    :relations (F (?e ?e))
    :designated (?e)
    :conditions (?e :trivial-evnt))
))", "l.epddl");
    REQUIRE(codes(r) == std::vector<std::string>{"parse.event-condition"});
    REQUIRE(r.diagnostics[0].location.line == 7);

    ParseResult types = parseText("(define (domain d) (:types - agent t))", "d.epddl");
    REQUIRE(codes(types) == std::vector<std::string>{"parse.typed-list"});

    ParseResult chain = parseText(R"((define (domain d)
  (:action a :parameters () :action-type (basic (e))
    :observability-conditions (?i (if (p) F else G else-if (q) H)))
))", "d.epddl");
    REQUIRE(codes(chain) == std::vector<std::string>{"parse.else-if-after-else"});
}

TEST_CASE("an unreadable file", "[epddl][parser][errors]") {
    ParseResult r = parseFile("/nonexistent/e-planner/file.epddl");
    REQUIRE(codes(r) == std::vector<std::string>{"load.unreadable"});
    REQUIRE(*r.diagnostics[0].location.file == "/nonexistent/e-planner/file.epddl");
    // A directory is not a source either.
    REQUIRE(codes(parseFile(EPLANNER_SOURCE_DIR)) == std::vector<std::string>{"load.unreadable"});
}

TEST_CASE("nesting is bounded", "[epddl][parser][errors]") {
    const auto goal = [](int depth) {
        std::string g;
        for (int k = 0; k < depth; ++k)
            g += "(not ";
        g += "(p)" + std::string(static_cast<std::size_t>(depth), ')');
        return parseText("(define (problem p) (:domain d) (:goal " + g + "))", "p.epddl");
    };
    // define and :goal take two levels, (p) one.
    REQUIRE(goal(253).diagnostics.empty());
    const ParseResult deep = goal(254);
    REQUIRE(codes(deep) == std::vector<std::string>{"parse.too-deep"});
    REQUIRE(deep.diagnostics[0].location.column > 1);
    // Far deeper: an error, not a crash, and in linear time.
    REQUIRE(codes(goal(1000000)) == std::vector<std::string>{"parse.too-deep"});
}

TEST_CASE("an empty source", "[epddl][parser][errors]") {
    ParseResult r = parseText("", "empty.epddl");
    REQUIRE(codes(r) == std::vector<std::string>{"parse.syntax"});
}

TEST_CASE("several sources are parsed at the same time", "[epddl][parser][threads]") {
    // The scanner and the parser have no global state (checked under TSan).
    const std::string text = "(define (problem p) (:domain d) (:agents A B) (:goal ([A] (p))))";
    std::vector<std::thread> threads;
    std::vector<int> ok(8, 0);
    for (int t = 0; t < 8; ++t)
        threads.emplace_back([&, t] {
            for (int k = 0; k < 50; ++k)
                ok[static_cast<std::size_t>(t)] += parseText(text, "p.epddl").diagnostics.empty();
        });
    for (auto& th : threads)
        th.join();
    for (int n : ok)
        REQUIRE(n == 50);
}
