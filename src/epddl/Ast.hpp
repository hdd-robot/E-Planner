// Syntax tree of EPDDL files (guide, section 4; architecture, section 9).
//
// One structure per construct of the EBNF of the guide, with the position of
// each element in its source. The tree records what is written and nothing
// more: names are not resolved, requirements not checked, multiple
// declarations not merged. That is the job of the analysis (section 10).
#ifndef EPLANNER_EPDDL_AST_HPP
#define EPLANNER_EPDDL_AST_HPP

#include "core/Diagnostic.hpp"

#include <cstdint>
#include <optional>
#include <string>
#include <variant>
#include <vector>

namespace eplanner::epddl {

using core::SourceLocation;

/// A name or a variable (guide 4.2.1); a variable keeps its leading '?'.
struct Name {
    std::string text;
    SourceLocation location;

    bool isVariable() const noexcept { return !text.empty() && text.front() == '?'; }
};

/// A term is a name or a variable.
using Term = Name;

/// A requirement key, with its leading ':' (guide 4.6).
using Requirement = Name;

/// <type>: a primitive type, or (either t1 ... tk) (guide 4.2.2).
struct Type {
    std::vector<Name> primitives; ///< one element unless `either`
    bool either = false;
    SourceLocation location;
};

/// One group of a typed list: names followed by an optional "- type".
struct TypedGroup {
    std::vector<Name> names;
    std::optional<Type> type;
};
/// <typed-list(x, type)>, kept as written.
using TypedList = std::vector<TypedGroup>;

struct Formula;

/// <formal-params>: typed variables, optionally followed by "| condition"
/// (a list comprehension, guide 4.2.2).
struct FormalParams {
    TypedList variables;
    std::vector<Formula> condition; ///< empty, or one formula
    SourceLocation location;
};

/// <list(x)> (guide 4.2.2): an element, a concatenation (:and), or a
/// quantified list (:forall).
template <class T>
struct List {
    enum class Kind : std::uint8_t { Element, Concat, Forall };
    Kind kind = Kind::Element;
    std::vector<T> element;        ///< Element: exactly one
    std::vector<List<T>> items;    ///< Concat: the lists; Forall: the body
    std::vector<FormalParams> params; ///< Forall: exactly one
    SourceLocation location;
};

/// <predicate(x)>: (name x*).
struct Atom {
    Name predicate;
    std::vector<Term> arguments;
    SourceLocation location;
};

/// ( term+ ): an element of an agent group.
struct TermTuple {
    std::vector<Term> terms;
    SourceLocation location;
};

/// <modality> (guide 4.2.1): [index], <index>, with Kw. or C.
struct Modality {
    enum class Kind : std::uint8_t { Plain, KnowingWhether, Common };
    enum class Index : std::uint8_t { Single, Group, All };
    Kind kind = Kind::Plain;
    bool box = true; ///< [..] if true, <..> if false
    Index index = Index::Single;
    Term term;                       ///< Index::Single
    std::vector<List<TermTuple>> group; ///< Index::Group: exactly one
    SourceLocation location;
};

/// <formula> (guide 4.2.1).
struct Formula {
    enum class Kind : std::uint8_t {
        True,
        False,
        Atom,      ///< atom
        Equal,     ///< (= t1 t2): terms[0], terms[1]
        NotEqual,  ///< (/= t1 t2)
        Not,       ///< children[0]
        And,       ///< children
        Or,        ///< children
        Imply,     ///< children[0] implies children[1]
        Forall,    ///< params[0], children[0]
        Exists,    ///< params[0], children[0]
        Modal,     ///< modality, children[0]
    };
    Kind kind = Kind::True;
    epddl::Atom atom;
    std::vector<Term> terms;
    std::vector<Formula> children;
    std::vector<FormalParams> params;
    Modality modality;
    SourceLocation location;
};

/// <literal>: a predicate or its negation.
struct Literal {
    bool positive = true;
    epddl::Atom atom;
    SourceLocation location;
};

/// <cond-effect> (guide 4.5.2).
struct Effect {
    enum class Kind : std::uint8_t { Literal, When, Iff };
    Kind kind = Kind::Literal;
    epddl::Literal literal;           ///< Kind::Literal
    std::vector<Formula> condition;   ///< When, Iff: exactly one
    std::vector<List<epddl::Literal>> literals; ///< When, Iff: exactly one
    SourceLocation location;
};

/// ( x y ): a pair of a relation.
struct Pair {
    Term first;
    Term second;
    SourceLocation location;
};

/// <agent-relation(x)>: an agent (or observability type) and its pairs.
struct Relation {
    Name owner;
    List<Pair> pairs;
};

/// <world-label>: a world and the atoms true in it.
struct WorldLabel {
    Name world;
    List<Atom> atoms;
};

/// <epistemic-state> (guide 4.3.2).
struct ExplicitState {
    std::vector<Name> worlds;
    std::vector<Relation> relations;
    std::vector<WorldLabel> labels;
    std::vector<Name> designated;
    SourceLocation location;
};

/// <init>: an explicit state or a finitary S5-theory.
struct Init {
    std::variant<ExplicitState, List<Formula>> state;
    SourceLocation location;
};

/// <agent-group-decl>.
struct AgentGroupDecl {
    Name name;
    std::optional<Name> type;
    List<TermTuple> agents;
};

/// <problem> (guide 4.3). Items may repeat: they are merged by the analysis.
struct Problem {
    Name name;
    Name domain;
    std::vector<Requirement> requirements;
    std::vector<TypedList> objects;
    std::vector<TypedList> agents;
    std::vector<AgentGroupDecl> agentGroups;
    std::vector<Init> inits;                ///< exactly one, checked later
    std::vector<std::vector<Atom>> factsInits; ///< at most one, checked later
    std::vector<Formula> goals;
    SourceLocation location;
};

/// <event-cond> keywords (guide 4.4).
enum class EventCondition : std::uint8_t {
    PropositionalPrecondition,
    PropositionalPostconditions,
    PropositionalEvent,
    TrivialPrecondition,
    TrivialPostconditions,
    TrivialEvent,
    NonTrivialPrecondition,
    NonTrivialPostconditions,
    NonTrivialEvent,
};

struct EventConditions {
    Name event; ///< an event variable
    std::vector<EventCondition> conditions;
    SourceLocation location;
};

/// <action-type-decl> (guide 4.4).
struct ActionType {
    Name name;
    std::vector<Name> events;
    std::vector<Name> observabilityTypes;
    std::vector<Relation> relations;
    std::vector<Name> designated;
    std::vector<EventConditions> conditions;
    SourceLocation location;
};

/// <library> (guide 4.4).
struct Library {
    Name name;
    std::vector<Requirement> requirements;
    std::vector<ActionType> actionTypes;
    SourceLocation location;
};

/// <predicate-decl> (guide 4.5.1).
struct PredicateDecl {
    bool fact = false;
    Name name;
    TypedList parameters;
    SourceLocation location;
};

/// <event-decl> (guide 4.5.2). A missing precondition is true; missing
/// effects are trivial.
struct EventDecl {
    Name name;
    TypedList parameters;
    std::vector<Formula> precondition;      ///< empty or one
    std::vector<List<Effect>> effects;      ///< empty, or one (maybe empty)
    bool emptyEffects = false;              ///< written ":effects ()"
    SourceLocation location;
};

/// <action-event>: an event name and its actual parameters.
struct ActionEvent {
    Name event;
    std::vector<Term> arguments;
    SourceLocation location;
};

/// <obs-cond> (guide 4.5.3).
struct ObsCondition {
    enum class Kind : std::uint8_t { Static, IfThenElse, Default };
    struct Branch {
        Formula condition;
        Name type;
    };
    Kind kind = Kind::Static;
    Term agent;                   ///< Static, IfThenElse
    Name type;                    ///< Static, Default
    std::vector<Branch> branches; ///< IfThenElse: if, then else-if
    std::optional<Name> otherwise; ///< IfThenElse: else
    SourceLocation location;
};

/// <action-decl> (guide 4.5.3).
struct ActionDecl {
    Name name;
    FormalParams parameters;
    Name actionType; ///< "basic" or a library action type
    std::vector<ActionEvent> events;
    std::vector<List<ObsCondition>> observability; ///< empty or one
    SourceLocation location;
};

/// <domain> (guide 4.5).
struct Domain {
    Name name;
    std::vector<Name> libraries;
    std::vector<Requirement> requirements;
    std::vector<TypedList> types;
    std::vector<PredicateDecl> predicates;
    std::vector<TypedList> constants;
    std::vector<EventDecl> events;
    std::vector<ActionDecl> actions;
    SourceLocation location;
};

/// The content of one EPDDL file.
using File = std::variant<Problem, Domain, Library>;

} // namespace eplanner::epddl

#endif
