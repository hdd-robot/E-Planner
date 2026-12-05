// The analysis runs in this order, each step on the symbols of the previous
// ones: types, entities (constants, objects, agents, agent groups),
// predicates, events, action types, actions, then the bodies (events,
// actions, problem). It reports every error it finds and avoids cascades: a
// name that is unknown is reported once, and what depends on it is not
// checked further.
#include "epddl/Analysis.hpp"

#include "epddl/Rules.hpp"

#include <algorithm>
#include <memory>
#include <utility>

namespace eplanner::epddl {

namespace {

using core::Diagnostic;
using core::Severity;

const char* kindName(Entity::Kind kind) {
    switch (kind) {
    case Entity::Kind::Object:
        return "an object";
    case Entity::Kind::Agent:
        return "an agent";
    case Entity::Kind::AgentGroup:
        return "an agent group";
    }
    return "";
}

bool contains(const std::vector<Name>& names, const std::string& text) {
    return std::any_of(names.begin(), names.end(), [&](const Name& n) { return n.text == text; });
}

/// The built-in action type of guide 4.5: one public event with trivial
/// postconditions.
ActionType makeBasic() {
    const SourceLocation loc{std::make_shared<const std::string>("<action type basic, guide 4.5>"), 0, 0};
    const Name e{"?e", loc};
    const Name fully{"Fully", loc};
    ActionType basic;
    basic.name = Name{"basic", loc};
    basic.events = {e};
    basic.observabilityTypes = {fully};
    Relation relation;
    relation.owner = fully;
    relation.pairs.element.push_back(Pair{e, e, loc});
    relation.pairs.location = loc;
    basic.relations = {relation};
    basic.designated = {e};
    basic.conditions = {EventConditions{e, {EventCondition::TrivialPostconditions}, loc}};
    basic.location = loc;
    return basic;
}

class Analyzer {
public:
    explicit Analyzer(const Specification& spec) : spec_(spec) {}

    void run() {
        symbols.basic = makeBasic();
        declareTypes();
        declareEntities();
        declarePredicates();
        declareEvents();
        declareActionTypes();
        checkEvents();
        checkActions();
        checkProblem();
    }

    SymbolTable symbols;
    core::Diagnostics diagnostics;

private:
    // -- Helpers -------------------------------------------------------------

    void error(const SourceLocation& where, std::string code, std::string message) {
        diagnostics.push_back(Diagnostic{Severity::Error, std::move(code), std::move(message), where});
    }

    TypeTable& types() { return symbols.types; }

    /// Restores the scope when it goes out of scope.
    class ScopeGuard {
    public:
        explicit ScopeGuard(Analyzer& a) : a_(a), size_(a.scope_.size()) {}
        ~ScopeGuard() { a_.scope_.resize(size_); }
        ScopeGuard(const ScopeGuard&) = delete;
        ScopeGuard& operator=(const ScopeGuard&) = delete;

    private:
        Analyzer& a_;
        std::size_t size_;
    };

    std::optional<TypeId> lookupType(const Name& name) {
        if (auto t = types().find(name.text))
            return t;
        error(name.location, "analysis.unknown-type", "unknown type '" + name.text + "'");
        return std::nullopt;
    }

    /// A type as written; empty if a primitive type is unknown (empty means
    /// "unknown" below, and is compatible with everything, to avoid
    /// cascades).
    CompositeType resolveType(const Type& type) {
        std::vector<TypeId> out;
        for (const Name& n : type.primitives) {
            auto t = lookupType(n);
            if (!t)
                return {};
            out.push_back(*t);
        }
        return makeType(std::move(out));
    }

    /// A primitive type where the grammar wants one (entities, supertypes).
    std::optional<TypeId> primitive(const std::optional<Type>& type, TypeId otherwise) {
        if (!type)
            return otherwise;
        if (type->either) {
            error(type->location, "analysis.primitive-type-expected",
                  "a primitive type is expected here, not (either ...) (guide 4.2.2)");
            return std::nullopt;
        }
        return lookupType(type->primitives.front());
    }

    /// The variables of a typed list; untyped variables are objects.
    std::vector<Variable> variables(const TypedList& list) {
        std::vector<Variable> out;
        for (const TypedGroup& group : list) {
            const CompositeType type = group.type ? resolveType(*group.type) : makeType(TypeTable::kObject);
            for (const Name& n : group.names) {
                auto same = std::find_if(out.begin(), out.end(),
                                         [&](const Variable& v) { return v.name == n.text; });
                if (same != out.end()) {
                    error(n.location, "analysis.duplicate-variable",
                          "variable '" + n.text + "' declared twice (also " +
                              same->location.toString() + ")");
                    continue;
                }
                out.push_back(Variable{n.text, type, n.location});
            }
        }
        return out;
    }

    /// Brings the parameters into scope, then checks their condition.
    std::vector<Variable> pushParams(const FormalParams& params) {
        std::vector<Variable> vars = variables(params.variables);
        scope_.insert(scope_.end(), vars.begin(), vars.end());
        for (const Formula& condition : params.condition)
            checkFormula(condition);
        return vars;
    }

    const Variable* lookup(const std::string& name) const {
        for (auto it = scope_.rbegin(); it != scope_.rend(); ++it)
            if (it->name == name)
                return &*it;
        return nullptr;
    }

    /// The type of a term; nullopt (already reported) if it is unknown.
    std::optional<CompositeType> termType(const Term& term) {
        if (term.isVariable()) {
            if (const Variable* v = lookup(term.text))
                return v->type;
            error(term.location, "analysis.unbound-variable",
                  "variable '" + term.text + "' is not bound here");
            return std::nullopt;
        }
        if (worlds_ && contains(*worlds_, term.text))
            return makeType(TypeTable::kWorld);
        if (const Entity* e = symbols.entity(term.text))
            return makeType(e->type);
        error(term.location, "analysis.unknown-name", "unknown name '" + term.text + "'");
        return std::nullopt;
    }

    void expect(const Term& term, const CompositeType& expected, const std::string& role) {
        const std::optional<CompositeType> type = termType(term);
        if (!type || expected.empty())
            return;
        if (!types().compatible(*type, expected))
            error(term.location, "analysis.type-mismatch",
                  "'" + term.text + "' has type " + types().toString(*type) +
                      ", not compatible with type " + types().toString(expected) + " of " + role +
                      " (guide, Definition 22)");
    }

    template <class T, class F>
    void walkList(const List<T>& list, const F& onElement) {
        switch (list.kind) {
        case List<T>::Kind::Element:
            onElement(list.element.front());
            return;
        case List<T>::Kind::Concat:
            for (const List<T>& item : list.items)
                walkList(item, onElement);
            return;
        case List<T>::Kind::Forall: {
            ScopeGuard guard(*this);
            pushParams(list.params.front());
            walkList(list.items.front(), onElement);
            return;
        }
        }
    }

    // -- Declarations --------------------------------------------------------

    void declareTypes();
    void declareEntity(const Name& name, Entity::Kind kind, TypeId type, bool constant,
                       std::size_t groupDecl = 0);
    void declareEntities();
    void declarePredicates();
    void declareEvents();
    void declareActionTypes();

    // -- Bodies --------------------------------------------------------------

    const PredicateSymbol* checkAtom(const Atom& atom);
    void checkFormula(const Formula& formula);
    void checkAgents(const Term& term, const std::string& role) {
        expect(term, makeType({TypeTable::kAgent, TypeTable::kAgentGroup}), role);
    }
    void checkModality(const Modality& modality);
    void checkActionType(const ActionType& actionType);
    void checkEvents();
    void checkActions();
    void checkState(const ExplicitState& state);
    void checkProblem();

    const ActionType& declOf(const ActionTypeSymbol& symbol) const {
        return symbol.library == ActionTypeSymbol::kBuiltin
                   ? symbols.basic
                   : spec_.libraries[symbol.library].actionTypes[symbol.decl];
    }

    const Specification& spec_;
    std::vector<Variable> scope_;
    /// The worlds of the explicit state being checked, if any.
    const std::vector<Name>* worlds_ = nullptr;
};

// -- Types (guide 4.5.1) ------------------------------------------------------

void Analyzer::declareTypes() {
    struct Declared {
        TypeId type;
        const Name* name;
        const std::optional<Type>* parent;
    };
    std::vector<Declared> declared;
    for (const TypedList& list : spec_.domain.types) {
        for (const TypedGroup& group : list) {
            for (const Name& n : group.names) {
                // Reserved types are tokens: the parser refuses them here.
                std::optional<TypeId> t = types().find(n.text);
                if (!t)
                    t = types().add(n.text, n.location);
                declared.push_back(Declared{*t, &n, &group.type});
            }
        }
    }
    // Supertypes, once every type is known (a type may be used before its
    // declaration). A type declared twice keeps the same supertype.
    std::vector<std::optional<TypeId>> chosen(types().size());
    for (const Declared& d : declared) {
        const std::optional<TypeId> parent = primitive(*d.parent, TypeTable::kObject);
        if (!parent)
            continue;
        if (*parent == TypeTable::kEntity || *parent == TypeTable::kWorld ||
            *parent == TypeTable::kEvent || *parent == TypeTable::kObsType) {
            error((*d.parent)->location, "analysis.type-not-specialisable",
                  "type '" + types().name(*parent) +
                      "' cannot be specialised; only object, agent, agent-group and their subtypes "
                      "can (guide 4.5.1)");
            continue;
        }
        std::optional<TypeId>& slot = chosen[d.type.value()];
        if (slot && *slot != *parent) {
            error(d.name->location, "analysis.type-redeclared",
                  "type '" + d.name->text + "' declared as a subtype of '" + types().name(*slot) +
                      "' and of '" + types().name(*parent) + "'");
            continue;
        }
        slot = parent;
    }
    for (const Declared& d : declared)
        if (chosen[d.type.value()])
            types().setParent(d.type, *chosen[d.type.value()]);
    // Cycles: each one is reported at its first type, and broken there.
    for (const Declared& d : declared) {
        TypeId t = types().parent(d.type);
        for (std::size_t steps = 0; t.valid() && steps < types().size(); ++steps) {
            if (t == d.type) {
                error(d.name->location, "analysis.type-cycle",
                      "type '" + d.name->text + "' is its own supertype");
                types().setParent(d.type, TypeTable::kObject);
                break;
            }
            t = types().parent(t);
        }
    }
}

// -- Entities (guide 4.3.1, 4.5.1, 5.1) ---------------------------------------

void Analyzer::declareEntity(const Name& name, Entity::Kind kind, TypeId type, bool constant,
                             std::size_t groupDecl) {
    auto it = symbols.entityIndex.find(name.text);
    if (it != symbols.entityIndex.end()) {
        const Entity& first = symbols.entities[it->second];
        // Multiple declarations are merged (guide 5.1), if they agree.
        if (first.kind == kind && first.type == type && kind != Entity::Kind::AgentGroup)
            return;
        error(name.location, "analysis.entity-redeclared",
              "'" + name.text + "' is already declared as " + kindName(first.kind) + " of type '" +
                  types().name(first.type) + "' (" + first.location.toString() + ")");
        return;
    }
    symbols.entityIndex.emplace(name.text, symbols.entities.size());
    symbols.entities.push_back(Entity{name.text, kind, type, constant, name.location, groupDecl});
}

void Analyzer::declareEntities() {
    struct Rule {
        Entity::Kind kind;
        TypeId root;
        const char* what;
    };
    const auto declareList = [&](const TypedList& list, TypeId otherwise, bool constant,
                                 const std::vector<Rule>& rules) {
        for (const TypedGroup& group : list) {
            const std::optional<TypeId> type = primitive(group.type, otherwise);
            if (!type)
                continue;
            const Rule* rule = nullptr;
            for (const Rule& r : rules)
                if (types().isSubtype(*type, r.root))
                    rule = &r;
            if (!rule) {
                error(group.type->location, "analysis.entity-type",
                      std::string(rules.front().what) + " cannot have type '" + types().name(*type) +
                          "' (guide 4.3.1 and 4.5.1)");
                continue;
            }
            for (const Name& n : group.names)
                declareEntity(n, rule->kind, *type, constant);
        }
    };
    const Rule object{Entity::Kind::Object, TypeTable::kObject, "an object"};
    const Rule agent{Entity::Kind::Agent, TypeTable::kAgent, "an agent"};
    const Rule constant{Entity::Kind::Object, TypeTable::kObject, "a constant"};
    const Rule agentConstant{Entity::Kind::Agent, TypeTable::kAgent, "a constant"};

    for (const TypedList& list : spec_.domain.constants)
        declareList(list, TypeTable::kObject, true, {constant, agentConstant});
    for (const TypedList& list : spec_.problem.objects)
        declareList(list, TypeTable::kObject, false, {object});
    for (const TypedList& list : spec_.problem.agents)
        declareList(list, TypeTable::kAgent, false, {agent});
    for (std::size_t k = 0; k < spec_.problem.agentGroups.size(); ++k) {
        const AgentGroupDecl& g = spec_.problem.agentGroups[k];
        std::optional<TypeId> type = TypeTable::kAgentGroup;
        if (g.type)
            type = lookupType(*g.type);
        if (!type)
            continue;
        if (!types().isSubtype(*type, TypeTable::kAgentGroup)) {
            error(g.type->location, "analysis.entity-type",
                  "an agent group cannot have type '" + types().name(*type) + "' (guide 4.3.1)");
            continue;
        }
        declareEntity(g.name, Entity::Kind::AgentGroup, *type, false, k);
    }
    const bool anyAgent = std::any_of(symbols.entities.begin(), symbols.entities.end(),
                                      [](const Entity& e) { return e.kind == Entity::Kind::Agent; });
    if (!anyAgent)
        error(spec_.problem.name.location, "analysis.no-agent",
              "problem '" + spec_.problem.name.text + "' declares no agent (guide 4.3.1)");
}

// -- Predicates, events, action types ------------------------------------------

void Analyzer::declarePredicates() {
    for (const PredicateDecl& decl : spec_.domain.predicates) {
        std::vector<Variable> params = variables(decl.parameters);
        for (const Variable& v : params) {
            for (TypeId t : v.type) {
                if (!types().isSubtype(t, TypeTable::kEntity)) {
                    error(v.location, "analysis.predicate-type",
                          "a predicate argument cannot have type '" + types().name(t) +
                              "' (guide 4.5.1)");
                    break;
                }
            }
        }
        auto it = symbols.predicateIndex.find(decl.name.text);
        if (it != symbols.predicateIndex.end()) {
            const PredicateSymbol& first = symbols.predicates[it->second];
            const bool same =
                first.fact == decl.fact && first.parameters.size() == params.size() &&
                std::equal(params.begin(), params.end(), first.parameters.begin(),
                           [](const Variable& a, const Variable& b) { return a.type == b.type; });
            if (!same)
                error(decl.name.location, "analysis.predicate-redeclared",
                      "predicate '" + decl.name.text + "' is declared differently at " +
                          first.location.toString());
            continue;
        }
        symbols.predicateIndex.emplace(decl.name.text, symbols.predicates.size());
        symbols.predicates.push_back(
            PredicateSymbol{decl.name.text, decl.fact, std::move(params), decl.name.location});
    }
}

void Analyzer::declareEvents() {
    for (std::size_t k = 0; k < spec_.domain.events.size(); ++k) {
        const EventDecl& decl = spec_.domain.events[k];
        std::vector<Variable> params = variables(decl.parameters);
        if (const EventSymbol* first = symbols.event(decl.name.text)) {
            error(decl.name.location, "analysis.event-redeclared",
                  "event '" + decl.name.text + "' declared twice (also " +
                      spec_.domain.events[first->decl].name.location.toString() + ")");
            continue;
        }
        symbols.eventIndex.emplace(decl.name.text, symbols.events.size());
        symbols.events.push_back(EventSymbol{decl.name.text, std::move(params), k});
    }
}

void Analyzer::declareActionTypes() {
    const auto add = [&](const std::string& name, std::size_t library, std::size_t decl) {
        symbols.actionTypeIndex.emplace(name, symbols.actionTypes.size());
        symbols.actionTypes.push_back(ActionTypeSymbol{name, library, decl});
    };
    // basic can always be used: grammar of guide 4.5.3 and listing 12. Section
    // 5.3 has it only without libraries, but its own listing 12 uses it with
    // one.
    add("basic", ActionTypeSymbol::kBuiltin, 0);
    for (std::size_t l = 0; l < spec_.libraries.size(); ++l) {
        const Library& library = spec_.libraries[l];
        for (std::size_t k = 0; k < library.actionTypes.size(); ++k) {
            const ActionType& at = library.actionTypes[k];
            checkActionType(at);
            if (at.name.text == "basic") {
                error(at.name.location, "analysis.reserved-action-type",
                      "'basic' is the reserved name of the built-in action type (guide 4.5)");
                continue;
            }
            if (const ActionTypeSymbol* first = symbols.actionType(at.name.text)) {
                error(at.name.location, "analysis.action-type-redeclared",
                      "action type '" + at.name.text + "' declared twice (also " +
                          declOf(*first).name.location.toString() + ")");
                continue;
            }
            add(at.name.text, l, k);
        }
    }
}

// -- Formulas (guide 4.2.1) ----------------------------------------------------

const PredicateSymbol* Analyzer::checkAtom(const Atom& atom) {
    const PredicateSymbol* p = symbols.predicate(atom.predicate.text);
    if (!p) {
        error(atom.predicate.location, "analysis.unknown-predicate",
              "unknown predicate '" + atom.predicate.text + "'");
        return nullptr;
    }
    if (atom.arguments.size() != p->parameters.size()) {
        error(atom.location, "analysis.arity",
              "predicate '" + p->name + "' takes " + std::to_string(p->parameters.size()) +
                  " argument(s), not " + std::to_string(atom.arguments.size()));
        return nullptr;
    }
    for (std::size_t k = 0; k < atom.arguments.size(); ++k)
        expect(atom.arguments[k], p->parameters[k].type,
               "argument " + std::to_string(k + 1) + " of '" + p->name + "'");
    return p;
}

void Analyzer::checkModality(const Modality& modality) {
    switch (modality.index) {
    case Modality::Index::Single:
        checkAgents(modality.term, "a modality index");
        return;
    case Modality::Index::Group:
        walkList(modality.group.front(), [&](const TermTuple& tuple) {
            for (const Term& t : tuple.terms)
                checkAgents(t, "an agent group");
        });
        return;
    case Modality::Index::All:
        return;
    }
}

void Analyzer::checkFormula(const Formula& f) {
    switch (f.kind) {
    case Formula::Kind::True:
    case Formula::Kind::False:
        return;
    case Formula::Kind::Atom:
        checkAtom(f.atom);
        return;
    case Formula::Kind::Equal:
    case Formula::Kind::NotEqual:
        for (const Term& t : f.terms)
            termType(t);
        return;
    case Formula::Kind::Not:
    case Formula::Kind::And:
    case Formula::Kind::Or:
    case Formula::Kind::Imply:
        for (const Formula& child : f.children)
            checkFormula(child);
        return;
    case Formula::Kind::Forall:
    case Formula::Kind::Exists: {
        ScopeGuard guard(*this);
        pushParams(f.params.front());
        checkFormula(f.children.front());
        return;
    }
    case Formula::Kind::Modal:
        checkModality(f.modality);
        checkFormula(f.children.front());
        return;
    }
}

// -- Libraries (guide 4.4) -----------------------------------------------------

void Analyzer::checkActionType(const ActionType& at) {
    ScopeGuard guard(*this);
    // The event variables are in scope, with type event.
    TypedList events{TypedGroup{at.events, Type{{Name{"event", at.name.location}}, false, {}}}};
    for (Variable& v : variables(events))
        scope_.push_back(std::move(v));
    std::vector<Name> obsTypes;
    for (const Name& t : at.observabilityTypes) {
        if (contains(obsTypes, t.text)) {
            error(t.location, "analysis.duplicate-obs-type",
                  "observability type '" + t.text + "' declared twice");
            continue;
        }
        obsTypes.push_back(t);
    }
    const CompositeType event = makeType(TypeTable::kEvent);
    for (const Relation& r : at.relations) {
        if (!contains(obsTypes, r.owner.text))
            error(r.owner.location, "analysis.unknown-obs-type",
                  "'" + r.owner.text + "' is not an observability type of '" + at.name.text + "'");
        walkList(r.pairs, [&](const Pair& p) {
            expect(p.first, event, "a pair of events");
            expect(p.second, event, "a pair of events");
        });
    }
    for (const Name& d : at.designated)
        expect(d, event, "a designated event");
    for (const EventConditions& c : at.conditions)
        expect(c.event, event, "event conditions");
}

// -- Domain bodies (guide 4.5.2, 4.5.3) ------------------------------------------

void Analyzer::checkEvents() {
    for (const EventSymbol& symbol : symbols.events) {
        const EventDecl& decl = spec_.domain.events[symbol.decl];
        ScopeGuard guard(*this);
        scope_.insert(scope_.end(), symbol.parameters.begin(), symbol.parameters.end());
        for (const Formula& pre : decl.precondition)
            checkFormula(pre);
        for (const List<Effect>& effects : decl.effects) {
            walkList(effects, [&](const Effect& e) {
                if (e.kind == Effect::Kind::Literal) {
                    checkAtom(e.literal.atom);
                    return;
                }
                checkFormula(e.condition.front());
                walkList(e.literals.front(), [&](const Literal& l) { checkAtom(l.atom); });
            });
        }
    }
}

void Analyzer::checkActions() {
    for (std::size_t k = 0; k < spec_.domain.actions.size(); ++k) {
        const ActionDecl& a = spec_.domain.actions[k];
        if (const ActionSymbol* first = symbols.action(a.name.text)) {
            error(a.name.location, "analysis.action-redeclared",
                  "action '" + a.name.text + "' declared twice (also " +
                      spec_.domain.actions[first->decl].name.location.toString() + ")");
            continue;
        }
        ScopeGuard guard(*this);
        std::vector<Variable> params = pushParams(a.parameters);

        const ActionTypeSymbol* typeSymbol = symbols.actionType(a.actionType.text);
        const ActionType* type = typeSymbol ? &declOf(*typeSymbol) : nullptr;
        if (!type) {
            std::string message = "unknown action type '" + a.actionType.text + "'";
            if (spec_.libraries.empty())
                message += ": the domain imports no library (guide 4.5)";
            error(a.actionType.location, "analysis.unknown-action-type", message);
        } else if (a.events.size() != type->events.size()) {
            error(a.actionType.location, "analysis.event-count",
                  "action type '" + type->name.text + "' has " + std::to_string(type->events.size()) +
                      " event(s), but action '" + a.name.text + "' gives " +
                      std::to_string(a.events.size()) + " (guide 4.5.3)");
        }
        for (const ActionEvent& ev : a.events) {
            const EventSymbol* event = symbols.event(ev.event.text);
            if (!event) {
                error(ev.event.location, "analysis.unknown-event", "unknown event '" + ev.event.text + "'");
                continue;
            }
            if (ev.arguments.size() != event->parameters.size()) {
                error(ev.location, "analysis.arity",
                      "event '" + event->name + "' takes " + std::to_string(event->parameters.size()) +
                          " argument(s), not " + std::to_string(ev.arguments.size()));
                continue;
            }
            for (std::size_t j = 0; j < ev.arguments.size(); ++j)
                expect(ev.arguments[j], event->parameters[j].type,
                       "argument " + std::to_string(j + 1) + " of event '" + event->name + "'");
        }

        const auto checkObsType = [&](const Name& name) {
            if (type && !contains(type->observabilityTypes, name.text))
                error(name.location, "analysis.unknown-obs-type",
                      "'" + name.text + "' is not an observability type of '" + type->name.text + "'");
        };
        for (const List<ObsCondition>& conditions : a.observability) {
            walkList(conditions, [&](const ObsCondition& c) {
                if (c.kind != ObsCondition::Kind::Default)
                    expect(c.agent, makeType(TypeTable::kAgent), "an observability condition");
                switch (c.kind) {
                case ObsCondition::Kind::Static:
                case ObsCondition::Kind::Default:
                    checkObsType(c.type);
                    return;
                case ObsCondition::Kind::IfThenElse:
                    for (const ObsCondition::Branch& b : c.branches) {
                        checkFormula(b.condition);
                        checkObsType(b.type);
                    }
                    if (c.otherwise)
                        checkObsType(*c.otherwise);
                    return;
                }
            });
        }
        if (typeSymbol) {
            symbols.actionIndex.emplace(a.name.text, symbols.actions.size());
            symbols.actions.push_back(ActionSymbol{a.name.text, std::move(params), k,
                                                   symbols.actionTypeIndex.at(typeSymbol->name)});
        }
    }
}

// -- Problem (guide 4.3) -------------------------------------------------------

void Analyzer::checkState(const ExplicitState& state) {
    std::vector<Name> worlds;
    for (const Name& w : state.worlds) {
        if (contains(worlds, w.text)) {
            error(w.location, "analysis.duplicate-world", "world '" + w.text + "' declared twice");
            continue;
        }
        worlds.push_back(w);
    }
    worlds_ = &worlds;
    const auto checkWorld = [&](const Name& w) {
        if (!contains(worlds, w.text))
            error(w.location, "analysis.unknown-world", "unknown world '" + w.text + "'");
    };
    const CompositeType world = makeType(TypeTable::kWorld);
    for (const Relation& r : state.relations) {
        const Entity* owner = symbols.entity(r.owner.text);
        if (!owner || owner->kind != Entity::Kind::Agent)
            error(r.owner.location, "analysis.unknown-agent",
                  "'" + r.owner.text + "' is not an agent of the problem");
        walkList(r.pairs, [&](const Pair& p) {
            expect(p.first, world, "a pair of worlds");
            expect(p.second, world, "a pair of worlds");
        });
    }
    for (const WorldLabel& label : state.labels) {
        checkWorld(label.world);
        walkList(label.atoms, [&](const Atom& atom) { checkAtom(atom); });
    }
    for (const Name& d : state.designated)
        checkWorld(d);
    worlds_ = nullptr;
}

void Analyzer::checkProblem() {
    const Problem& p = spec_.problem;
    for (const AgentGroupDecl& g : p.agentGroups)
        walkList(g.agents, [&](const TermTuple& tuple) {
            for (const Term& t : tuple.terms)
                checkAgents(t, "an agent group");
        });
    for (const Init& init : p.inits) {
        if (const auto* state = std::get_if<ExplicitState>(&init.state))
            checkState(*state);
        else
            walkList(std::get<List<Formula>>(init.state), [&](const Formula& f) { checkFormula(f); });
    }
    for (const std::vector<Atom>& facts : p.factsInits)
        for (const Atom& atom : facts)
            checkAtom(atom);
    for (const Formula& goal : p.goals)
        checkFormula(goal);
}

} // namespace

AnalysisResult analyze(Specification specification) {
    Analyzer analyzer(specification);
    analyzer.run();
    // The rules need correct names and types.
    if (!core::hasErrors(analyzer.diagnostics))
        checkRules(specification, analyzer.symbols, analyzer.diagnostics);
    AnalysisResult result;
    if (!core::hasErrors(analyzer.diagnostics))
        result.analysis = Analysis{std::move(specification), std::move(analyzer.symbols)};
    result.diagnostics = std::move(analyzer.diagnostics);
    return result;
}

} // namespace eplanner::epddl
