// What is checked here, and what is left to the grounding:
// - requirements: every construct marked with a requirement in the EBNF of
//   the guide; each missing requirement is reported once, where it is first
//   needed;
// - list formulas (conditions of list comprehensions): facts, equality and
//   connectives only, no modality (guide 4.2.2);
// - C. with :static-common-knowledge alone: facts only (guide 4.2.2);
// - facts: initialised by :facts-init only, never changed by an effect, and
//   a world label agrees with :facts-init (guide 4.3.3, 4.5.1, 5.2);
// - event conditions of the action types, on the events an action binds
//   (guide 4.4);
// - observability conditions, rules 3 and 4 of guide 4.5.3 (an else or a
//   default, at most one default). Rules 1 and 2 (one condition per agent)
//   depend on the parameters of each action: they are checked when actions
//   are grounded;
// - the problem: one :init, at most one :facts-init; an explicit initial
//   state has one relation per agent at most, and its relations are S5
//   (KD45 with :KD45-frames, any with :general-frames; guide 4.1, 4.6, 5.2);
//   a finitary S5-theory has the forms of guide 4.3.2.
#include "epddl/Rules.hpp"

#include "epddl/Expansion.hpp"

#include <algorithm>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace eplanner::epddl {

namespace {

using core::Diagnostic;
using core::Severity;
using Ctx = FormulaContext;
using Feature = FormulaFeature;

std::string contextName(Ctx ctx) {
    switch (ctx) {
    case Ctx::Preconditions:
        return "a precondition";
    case Ctx::Postconditions:
        return "a condition of an effect";
    case Ctx::ObsConditions:
        return "an observability condition";
    case Ctx::Goals:
        return "a goal";
    case Ctx::ListFormulas:
        return "the condition of a list comprehension";
    }
    return "";
}

const char* conditionKey(EventCondition c) {
    switch (c) {
    case EventCondition::PropositionalPrecondition:
        return ":propositional-precondition";
    case EventCondition::PropositionalPostconditions:
        return ":propositional-postconditions";
    case EventCondition::PropositionalEvent:
        return ":propositional-event";
    case EventCondition::TrivialPrecondition:
        return ":trivial-precondition";
    case EventCondition::TrivialPostconditions:
        return ":trivial-postconditions";
    case EventCondition::TrivialEvent:
        return ":trivial-event";
    case EventCondition::NonTrivialPrecondition:
        return ":non-trivial-precondition";
    case EventCondition::NonTrivialPostconditions:
        return ":non-trivial-postconditions";
    case EventCondition::NonTrivialEvent:
        return ":non-trivial-event";
    }
    return "";
}

bool hasModality(const Formula& f) {
    if (f.kind == Formula::Kind::Modal)
        return true;
    return std::any_of(f.children.begin(), f.children.end(), hasModality);
}

/// An atom of f whose predicate is not a fact (the conditions of the
/// quantifiers excepted: they are list formulas, checked apart).
const Atom* firstNonFact(const Formula& f, const SymbolTable& symbols) {
    if (f.kind == Formula::Kind::Atom)
        return symbols.predicate(f.atom.predicate.text)->fact ? nullptr : &f.atom;
    for (const Formula& c : f.children)
        if (const Atom* a = firstNonFact(c, symbols))
            return a;
    return nullptr;
}

/// Every element written in a list, without expanding it.
template <class T, class F>
void forEachElement(const List<T>& list, const F& f) {
    for (const T& e : list.element)
        f(e);
    for (const List<T>& item : list.items)
        forEachElement(item, f);
}

class RuleChecker {
public:
    RuleChecker(const Specification& spec, const SymbolTable& symbols, core::Diagnostics& out)
        : spec_(spec), symbols_(symbols), out_(out), expander_(symbols, spec.problem) {}

    void run() {
        checkLibraries();
        checkDomain();
        checkProblem();
    }

private:
    void error(const SourceLocation& where, std::string code, std::string message) {
        out_.push_back(Diagnostic{Severity::Error, std::move(code), std::move(message), where});
    }

    bool has(Requirement r) const { return spec_.requirements.has(r); }

    /// Reports a missing requirement once, where it is first needed.
    void need(Requirement r, const SourceLocation& where, const std::string& what) {
        if (has(r) || !reported_.insert(r).second)
            return;
        error(where, "analysis.missing-requirement",
              what + " requires " + std::string(keyOf(r)) + " (guide 4.6)");
    }

    // -- Types and lists -----------------------------------------------------

    /// Only reserved types without :typing (guide 4.2.2).
    void checkTypeName(const Name& name) {
        auto t = symbols_.types.find(name.text);
        if (t && t->value() > TypeTable::kObsType.value())
            need(Requirement::Typing, name.location, "type '" + name.text + "'");
    }
    void checkType(const Type& type) {
        if (type.either)
            need(Requirement::Typing, type.location, "a composite type");
        else
            checkTypeName(type.primitives.front());
    }
    void checkTypedList(const TypedList& list) {
        for (const TypedGroup& g : list)
            if (g.type)
                checkType(*g.type);
    }
    void checkParams(const FormalParams& params) {
        checkTypedList(params.variables);
        for (const Formula& condition : params.condition) {
            need(Requirement::ListComprehensions, params.location, "a list comprehension");
            checkFormula(condition, Ctx::ListFormulas);
        }
    }
    template <class T, class F>
    void checkList(const List<T>& list, const F& onElement) {
        switch (list.kind) {
        case List<T>::Kind::Element:
            onElement(list.element.front());
            return;
        case List<T>::Kind::Concat:
            need(Requirement::Lists, list.location, "a list (:and)");
            for (const List<T>& item : list.items)
                checkList(item, onElement);
            return;
        case List<T>::Kind::Forall:
            need(Requirement::Lists, list.location, "a list (:forall)");
            checkParams(list.params.front());
            checkList(list.items.front(), onElement);
            return;
        }
    }

    // -- Formulas ------------------------------------------------------------

    void feature(Feature f, Ctx ctx, const SourceLocation& where, const std::string& what) {
        if (auto r = epddl::feature(f, ctx))
            need(*r, where, what + " in " + contextName(ctx));
    }

    void checkModality(const Formula& f) {
        const Modality& m = f.modality;
        if (m.kind == Modality::Kind::KnowingWhether)
            need(Requirement::KnowingWhether, m.location, "Kw.");
        if (m.kind == Modality::Kind::Common && !has(Requirement::CommonKnowledge)) {
            if (!has(Requirement::StaticCommonKnowledge)) {
                need(Requirement::CommonKnowledge, m.location, "C.");
            } else if (const Atom* a = firstNonFact(f.children.front(), symbols_)) {
                error(a->location, "analysis.static-common-knowledge",
                      "'" + a->predicate.text +
                          "' is not a fact: with :static-common-knowledge alone, C. applies to "
                          "facts only (guide 4.2.2)");
            }
        }
        switch (m.index) {
        case Modality::Index::Single:
            break;
        case Modality::Index::All:
            need(Requirement::GroupModalities, m.location, "the modality index All");
            break;
        case Modality::Index::Group:
            need(Requirement::GroupModalities, m.location, "a group modality");
            checkList(m.group.front(), [](const TermTuple&) {});
            break;
        }
    }

    void checkFormula(const Formula& f, Ctx ctx) {
        switch (f.kind) {
        case Formula::Kind::True:
        case Formula::Kind::False:
            return;
        case Formula::Kind::Atom:
            if (ctx == Ctx::ListFormulas && !symbols_.predicate(f.atom.predicate.text)->fact)
                error(f.atom.location, "analysis.list-formula-fact",
                      "'" + f.atom.predicate.text +
                          "' is not a fact: the condition of a list comprehension is on facts only "
                          "(guide 4.2.2)");
            return;
        case Formula::Kind::Equal:
        case Formula::Kind::NotEqual:
            need(Requirement::Equality, f.location, "an equality");
            return;
        case Formula::Kind::Not:
            feature(Feature::Negative, ctx, f.location, "a negation");
            break;
        case Formula::Kind::And:
            break;
        case Formula::Kind::Or:
            feature(Feature::Disjunctive, ctx, f.location, "a disjunction");
            break;
        case Formula::Kind::Imply:
            // The EBNF asks for disjunctive-req; the text of 4.2.1 for
            // negative-req, which implies it.
            feature(Feature::Disjunctive, ctx, f.location, "an implication");
            break;
        case Formula::Kind::Forall:
            feature(Feature::Universal, ctx, f.location, "forall");
            checkParams(f.params.front());
            break;
        case Formula::Kind::Exists:
            feature(Feature::Existential, ctx, f.location, "exists");
            checkParams(f.params.front());
            break;
        case Formula::Kind::Modal:
            if (ctx == Ctx::ListFormulas) {
                error(f.location, "analysis.list-formula-modal",
                      "no modality in the condition of a list comprehension (guide 4.2.2)");
                return;
            }
            feature(Feature::Modal, ctx, f.location, "a modality");
            checkModality(f);
            break;
        }
        for (const Formula& c : f.children)
            checkFormula(c, ctx);
    }

    // -- Libraries (guide 4.4) -----------------------------------------------

    void checkLibraries() {
        for (const Library& library : spec_.libraries) {
            for (const ActionType& at : library.actionTypes) {
                checkDesignated(at.designated, "event");
                if (!at.conditions.empty())
                    need(Requirement::EventsConditions, at.conditions.front().location,
                         "event conditions");
                for (const Relation& r : at.relations)
                    checkList(r.pairs, [](const Pair&) {});
            }
        }
    }

    // -- Domain (guide 4.5) --------------------------------------------------

    void checkDomain() {
        const Domain& d = spec_.domain;
        if (!d.libraries.empty())
            need(Requirement::PartialObservability, d.libraries.front().location,
                 "action type libraries");
        for (const TypedList& types : d.types)
            if (!types.empty() && !types.front().names.empty())
                need(Requirement::Typing, types.front().names.front().location, "a type declaration");
        for (const TypedList& constants : d.constants)
            checkTypedList(constants);
        for (const PredicateDecl& p : d.predicates) {
            if (p.fact)
                need(Requirement::Facts, p.location, "a fact");
            checkTypedList(p.parameters);
        }
        for (const EventDecl& e : d.events)
            checkEvent(e);
        for (const ActionDecl& a : d.actions)
            checkAction(a);
    }

    void checkLiteral(const Literal& l) {
        if (symbols_.predicate(l.atom.predicate.text)->fact)
            error(l.atom.location, "analysis.fact-effect",
                  "'" + l.atom.predicate.text + "' is a fact: no effect can change it (guide 4.2.2)");
    }

    void checkEvent(const EventDecl& e) {
        checkTypedList(e.parameters);
        for (const Formula& pre : e.precondition)
            checkFormula(pre, Ctx::Preconditions);
        for (const List<Effect>& effects : e.effects) {
            need(Requirement::OnticActions, effects.location, "an effect");
            checkList(effects, [&](const Effect& effect) {
                // A negative literal needs no requirement: <literal> has no
                // annotation, and listing 11 uses one without any.
                if (effect.kind == Effect::Kind::Literal) {
                    checkLiteral(effect.literal);
                    return;
                }
                need(Requirement::ConditionalEffects, effect.location,
                     effect.kind == Effect::Kind::When ? "a when-effect" : "an iff-effect");
                checkFormula(effect.condition.front(), Ctx::Postconditions);
                checkList(effect.literals.front(), [&](const Literal& l) { checkLiteral(l); });
            });
        }
    }

    /// The event conditions of guide 4.4, on the event bound to a variable.
    void checkEventConditions(const ActionDecl& a, const ActionType& type) {
        if (a.events.size() != type.events.size())
            return; // reported by the analysis of names
        for (std::size_t k = 0; k < a.events.size(); ++k) {
            const EventDecl& e = spec_.domain.events[symbols_.event(a.events[k].event.text)->decl];
            const bool trivialPre = e.precondition.empty() ||
                                    e.precondition.front().kind == Formula::Kind::True;
            const bool trivialPost = e.effects.empty();
            const bool propositionalPre =
                e.precondition.empty() || !hasModality(e.precondition.front());
            bool propositionalPost = true;
            for (const List<Effect>& effects : e.effects)
                forEachElement(effects, [&](const Effect& effect) {
                    for (const Formula& c : effect.condition)
                        propositionalPost = propositionalPost && !hasModality(c);
                });
            for (const EventConditions& c : type.conditions) {
                if (c.event.text != type.events[k].text)
                    continue;
                for (EventCondition cond : c.conditions) {
                    bool ok = true;
                    switch (cond) {
                    case EventCondition::PropositionalPrecondition:
                        ok = propositionalPre;
                        break;
                    case EventCondition::PropositionalPostconditions:
                        ok = propositionalPost;
                        break;
                    case EventCondition::PropositionalEvent:
                        ok = propositionalPre && propositionalPost;
                        break;
                    case EventCondition::TrivialPrecondition:
                        ok = trivialPre;
                        break;
                    case EventCondition::TrivialPostconditions:
                        ok = trivialPost;
                        break;
                    case EventCondition::TrivialEvent:
                        ok = trivialPre && trivialPost;
                        break;
                    case EventCondition::NonTrivialPrecondition:
                        ok = !trivialPre;
                        break;
                    case EventCondition::NonTrivialPostconditions:
                        ok = !trivialPost;
                        break;
                    case EventCondition::NonTrivialEvent:
                        ok = !trivialPre && !trivialPost;
                        break;
                    }
                    if (!ok)
                        error(a.events[k].location, "analysis.event-condition",
                              "event '" + e.name.text + "', bound to " + type.events[k].text +
                                  " of action type '" + type.name.text + "', does not satisfy " +
                                  conditionKey(cond) + " (guide 4.4)");
                }
            }
        }
    }

    void checkAction(const ActionDecl& a) {
        checkParams(a.parameters);
        const ActionSymbol* symbol = symbols_.action(a.name.text);
        const ActionTypeSymbol& typeSymbol = symbols_.actionTypes()[symbol->actionType];
        const ActionType& type = symbols_.declaration(typeSymbol, spec_.libraries);
        if (typeSymbol.library != ActionTypeSymbol::kBuiltin)
            need(Requirement::PartialObservability, a.actionType.location,
                 "action type '" + a.actionType.text + "'");
        checkEventConditions(a, type);

        if (a.observability.empty()) {
            if (type.observabilityTypes.size() > 1)
                error(a.name.location, "analysis.obs-missing",
                      "action '" + a.name.text + "' has no observability conditions, but its type '" +
                          type.name.text + "' has several observability types (guide 4.5.3)");
            return;
        }
        need(Requirement::PartialObservability, a.observability.front().location,
             "observability conditions");
        std::vector<const ObsCondition*> defaults;
        std::vector<const ObsCondition*> withoutElse;
        bool defaultInForall = false;
        std::size_t forallDepth = 0;
        const auto walk = [&](const auto& self, const List<ObsCondition>& list) -> void {
            switch (list.kind) {
            case List<ObsCondition>::Kind::Element: {
                const ObsCondition& c = list.element.front();
                if (c.kind == ObsCondition::Kind::Default) {
                    defaults.push_back(&c);
                    defaultInForall = defaultInForall || forallDepth > 0;
                }
                if (c.kind == ObsCondition::Kind::IfThenElse) {
                    for (const ObsCondition::Branch& b : c.branches)
                        checkFormula(b.condition, Ctx::ObsConditions);
                    if (!c.otherwise)
                        withoutElse.push_back(&c);
                }
                return;
            }
            case List<ObsCondition>::Kind::Concat:
                need(Requirement::Lists, list.location, "a list (:and)");
                for (const List<ObsCondition>& item : list.items)
                    self(self, item);
                return;
            case List<ObsCondition>::Kind::Forall:
                need(Requirement::Lists, list.location, "a list (:forall)");
                checkParams(list.params.front());
                ++forallDepth;
                self(self, list.items.front());
                --forallDepth;
                return;
            }
        };
        walk(walk, a.observability.front());
        // Rule 4: at most one default.
        if (defaults.size() > 1 || defaultInForall)
            error(defaults.back()->location, "analysis.obs-defaults",
                  "action '" + a.name.text +
                      "' has more than one default observability condition (guide 4.5.3, rule 4)");
        // Rule 3: an else, unless there is a default.
        if (defaults.empty())
            for (const ObsCondition* c : withoutElse)
                error(c->location, "analysis.obs-else",
                      "this if-then-else condition needs an else, as action '" + a.name.text +
                          "' has no default observability condition (guide 4.5.3, rule 3)");
    }

    /// Designated worlds or events: no duplicate, and more than one needs
    /// :multi-pointed-models (guide 4.3.2, 4.4).
    void checkDesignated(const std::vector<Name>& designated, const std::string& what) {
        std::vector<const Name*> distinct;
        for (const Name& d : designated) {
            const auto same = std::find_if(distinct.begin(), distinct.end(),
                                           [&](const Name* n) { return n->text == d.text; });
            if (same != distinct.end()) {
                error(d.location, "analysis.duplicate-designated",
                      what + " '" + d.text + "' designated twice");
                continue;
            }
            distinct.push_back(&d);
        }
        if (distinct.size() > 1)
            need(Requirement::MultiPointedModels, distinct[1]->location, "several designated " + what + "s");
    }

    // -- Problem (guide 4.3, 5.2) --------------------------------------------

    /// An agent group cannot contain itself, directly or through other
    /// groups: its expansion would not end. Groups named in a group are the
    /// edges; one error per cycle, at the first group declared on it.
    void checkGroupCycles() {
        const std::vector<AgentGroupDecl>& groups = spec_.problem.agentGroups;
        std::vector<std::vector<std::size_t>> edges(groups.size());
        for (std::size_t k = 0; k < groups.size(); ++k)
            forEachElement(groups[k].agents, [&](const TermTuple& tuple) {
                for (const Term& t : tuple.terms) {
                    const Entity* e = symbols_.entity(t.text);
                    if (!t.isVariable() && e && e->kind == Entity::Kind::AgentGroup)
                        edges[k].push_back(e->groupDecl);
                }
            });
        for (std::vector<std::size_t>& e : edges) {
            std::sort(e.begin(), e.end());
            e.erase(std::unique(e.begin(), e.end()), e.end());
        }
        // Depth-first search: 0 not seen, 1 on the path, 2 done. A cycle is
        // reported at the first group declared on it.
        std::vector<int> state(groups.size(), 0);
        std::vector<std::size_t> path;
        const auto visit = [&](const auto& self, std::size_t g) -> void {
            state[g] = 1;
            path.push_back(g);
            for (std::size_t h : edges[g]) {
                if (state[h] == 1) {
                    const auto from = std::find(path.begin(), path.end(), h);
                    const std::size_t first = *std::min_element(from, path.end());
                    error(groups[first].name.location, "analysis.group-cycle",
                          "agent group '" + groups[first].name.text +
                              "' contains itself, directly or through other groups");
                } else if (state[h] == 0) {
                    self(self, h);
                }
            }
            path.pop_back();
            state[g] = 2;
        };
        for (std::size_t k = 0; k < groups.size(); ++k)
            if (state[k] == 0)
                visit(visit, k);
    }

    void checkProblem() {
        const Problem& p = spec_.problem;
        for (const TypedList& list : p.objects)
            checkTypedList(list);
        for (const TypedList& list : p.agents)
            checkTypedList(list);
        for (const AgentGroupDecl& g : p.agentGroups) {
            need(Requirement::AgentGroups, g.name.location, "an agent group");
            if (g.type)
                checkTypeName(*g.type);
            checkList(g.agents, [](const TermTuple&) {});
        }
        checkGroupCycles();
        if (p.inits.size() != 1)
            error(p.inits.empty() ? p.name.location : p.inits[1].location, "analysis.init-count",
                  "a problem has exactly one :init (guide 4.3)");
        if (p.factsInits.size() > 1)
            error(p.location, "analysis.facts-init-count",
                  "a problem has at most one :facts-init (guide 4.3)");
        for (const std::vector<Atom>& facts : p.factsInits) {
            if (!facts.empty())
                need(Requirement::Facts, facts.front().location, ":facts-init");
            for (const Atom& atom : facts)
                if (!symbols_.predicate(atom.predicate.text)->fact)
                    error(atom.location, "analysis.facts-init",
                          "'" + atom.predicate.text +
                              "' is not a fact; :facts-init initialises facts only (guide 4.3.3)");
        }
        for (const Init& init : p.inits) {
            if (const auto* state = std::get_if<ExplicitState>(&init.state))
                checkState(*state);
            else
                checkTheory(std::get<List<Formula>>(init.state), init.location);
        }
        for (const Formula& goal : p.goals)
            checkFormula(goal, Ctx::Goals);
    }

    void checkState(const ExplicitState& s) {
        checkDesignated(s.designated, "world");
        std::vector<std::string> worlds;
        for (const Name& w : s.worlds)
            worlds.push_back(w.text);
        expander_.setWorlds(worlds);
        std::map<std::string, std::size_t> index;
        for (std::size_t k = 0; k < worlds.size(); ++k)
            index.emplace(worlds[k], k);

        // Relations: one per agent at most, expanded.
        std::map<std::string, const Relation*> relations;
        std::map<std::string, std::set<std::pair<std::size_t, std::size_t>>> edges;
        for (const Relation& r : s.relations) {
            checkList(r.pairs, [](const Pair&) {});
            auto [it, inserted] = relations.emplace(r.owner.text, &r);
            if (!inserted) {
                error(r.owner.location, "analysis.duplicate-relation",
                      "agent '" + r.owner.text + "' has two relations (the first one at " +
                          it->second->owner.location.toString() + ")");
                continue;
            }
            auto& e = edges[r.owner.text];
            expander_.expand(r.pairs, binding_, [&](const Pair& pair, const Binding& b) {
                e.emplace(index.at(expander_.value(pair.first, b)),
                          index.at(expander_.value(pair.second, b)));
            });
        }
        // Labels: facts agree with :facts-init.
        for (const WorldLabel& label : s.labels) {
            checkList(label.atoms, [](const Atom&) {});
            expander_.expand(label.atoms, binding_, [&](const Atom& atom, const Binding& b) {
                if (symbols_.predicate(atom.predicate.text)->fact &&
                    !expander_.isTrueFact(expander_.key(atom, b)))
                    error(atom.location, "analysis.label-fact",
                          "fact (" + expander_.key(atom, b) + ") in the label of world '" +
                              label.world.text + "' is not in :facts-init (guide 4.3.3)");
            });
        }
        // Frames (guide 4.1, 4.6).
        if (!has(Requirement::GeneralFrames)) {
            for (const Entity& agent : symbols_.entities())
                if (agent.kind == Entity::Kind::Agent)
                    checkFrame(agent.name, edges[agent.name], worlds,
                               relations.count(agent.name) ? relations[agent.name]->owner.location
                                                           : s.location);
        }
        expander_.setWorlds({});
    }

    void checkFrame(const std::string& agent, const std::set<std::pair<std::size_t, std::size_t>>& r,
                    const std::vector<std::string>& worlds, const SourceLocation& where) {
        const bool kd45 = has(Requirement::KD45Frames);
        const std::string frame = kd45 ? "KD45" : "S5";
        const std::string because = kd45 ? " (:KD45-frames; guide 4.6)"
                                         : " (no :KD45-frames or :general-frames; guide 4.1, 4.6)";
        const auto fail = [&](const std::string& why) {
            error(where, "analysis.frame",
                  "the relation of agent '" + agent + "' is not " + frame + ": " + why + because);
        };
        const std::size_t n = worlds.size();
        const auto in = [&](std::size_t a, std::size_t b) { return r.count({a, b}) != 0; };
        for (std::size_t w = 0; w < n; ++w) {
            if (!kd45 && !in(w, w))
                return fail("world '" + worlds[w] + "' does not see itself");
            bool serial = false;
            for (std::size_t v = 0; v < n; ++v)
                serial = serial || in(w, v);
            if (!serial)
                return fail("world '" + worlds[w] + "' sees no world");
        }
        for (const auto& [w, v] : r) {
            if (!kd45 && !in(v, w))
                return fail("'" + worlds[w] + "' sees '" + worlds[v] + "' but not the converse");
            for (std::size_t u = 0; u < n; ++u) {
                if (in(v, u) && !in(w, u))
                    return fail("it is not transitive ('" + worlds[w] + "', '" + worlds[v] + "', '" +
                                worlds[u] + "')");
                if (kd45 && in(w, u) && !in(v, u))
                    return fail("it is not euclidean ('" + worlds[w] + "', '" + worlds[v] + "', '" +
                                worlds[u] + "')");
            }
        }
    }

    /// A predicate formula: propositional, without (in)equality or
    /// true/false (guide 4.3.2).
    bool predicateFormula(const Formula& f) {
        switch (f.kind) {
        case Formula::Kind::True:
        case Formula::Kind::False:
        case Formula::Kind::Equal:
        case Formula::Kind::NotEqual:
        case Formula::Kind::Modal:
            return false;
        case Formula::Kind::Atom:
            return true;
        default:
            return std::all_of(f.children.begin(), f.children.end(),
                               [&](const Formula& c) { return predicateFormula(c); });
        }
    }

    /// The conditions of the quantifiers of a formula whose context has no
    /// requirement of its own (finitary S5-theories) are still list
    /// formulas.
    void checkQuantifiers(const Formula& f) {
        if (f.kind == Formula::Kind::Forall || f.kind == Formula::Kind::Exists)
            checkParams(f.params.front());
        for (const Formula& c : f.children)
            checkQuantifiers(c);
    }

    void checkTheory(const List<Formula>& theory, const SourceLocation& where) {
        need(Requirement::FinitaryS5Theories, where, "a finitary S5-theory");
        const auto isCAll = [](const Formula& f) {
            return f.kind == Formula::Kind::Modal && f.modality.kind == Modality::Kind::Common &&
                   f.modality.box && f.modality.index == Modality::Index::All;
        };
        checkList(theory, [&](const Formula& f) {
            bool ok = predicateFormula(f);
            if (!ok && isCAll(f)) {
                const Formula& inner = f.children.front();
                ok = predicateFormula(inner);
                if (!ok && inner.kind == Formula::Kind::Modal &&
                    inner.modality.index == Modality::Index::Single) {
                    const Modality& m = inner.modality;
                    const bool plainBox = m.kind == Modality::Kind::Plain && m.box;
                    const bool kw = m.kind == Modality::Kind::KnowingWhether;
                    ok = (plainBox || kw) && predicateFormula(inner.children.front());
                }
            }
            checkQuantifiers(f);
            if (!ok)
                error(f.location, "analysis.finitary-s5-formula",
                      "not a formula of a finitary S5-theory: phi, ([C. All] phi), "
                      "([C. All] ([i] phi)), ([C. All] ([Kw. i] phi)) or ([C. All] (<Kw. i> phi)), "
                      "phi propositional without (in)equality, true or false (guide 4.3.2)");
        });
    }

    const Specification& spec_;
    const SymbolTable& symbols_;
    core::Diagnostics& out_;
    Expander expander_;
    Binding binding_;
    std::set<Requirement> reported_;
};

} // namespace

void checkRules(const Specification& specification, const SymbolTable& symbols,
                core::Diagnostics& diagnostics) {
    RuleChecker(specification, symbols, diagnostics).run();
}

} // namespace eplanner::epddl
