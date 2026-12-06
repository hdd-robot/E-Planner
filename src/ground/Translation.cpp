#include "ground/Translation.hpp"

#include "core/Error.hpp"

#include <algorithm>

namespace eplanner::ground {

using core::AgentId;
using core::FormulaId;
using epddl::Binding;
using epddl::Entity;
using epddl::Formula;
using epddl::Modality;

Translator::Translator(const epddl::SymbolTable& symbols, const epddl::Problem& problem,
                       const epddl::Expander& expander, const AtomTable& atoms,
                       const AgentTable& agents, del::FormulaArena& arena)
    : symbols_(symbols), problem_(problem), expander_(expander), atoms_(atoms), agents_(agents),
      arena_(arena), expanding_(problem.agentGroups.size(), false) {
    EPLANNER_CHECK(arena.numAtoms() == atoms.size() && arena.numAgents() == agents.size(),
                   "arena of another task");
}

FormulaId Translator::formula(const Formula& f, Binding& binding) {
    switch (f.kind) {
    case Formula::Kind::True:
        return arena_.top();
    case Formula::Kind::False:
        return arena_.bottom();
    case Formula::Kind::Atom: {
        const std::string key = expander_.key(f.atom, binding);
        const epddl::PredicateSymbol* p = symbols_.predicate(f.atom.predicate.text);
        EPLANNER_CHECK(p != nullptr, "unknown predicate in a translation");
        if (p->fact)
            return expander_.isTrueFact(key) ? arena_.top() : arena_.bottom();
        const auto atom = atoms_.find(key);
        EPLANNER_CHECK(atom.has_value(), "atom '" + key + "' is not ground");
        return arena_.atom(*atom);
    }
    case Formula::Kind::Equal:
    case Formula::Kind::NotEqual: {
        const bool equal =
            expander_.value(f.terms[0], binding) == expander_.value(f.terms[1], binding);
        return equal == (f.kind == Formula::Kind::Equal) ? arena_.top() : arena_.bottom();
    }
    case Formula::Kind::Not:
        return arena_.negation(formula(f.children[0], binding));
    case Formula::Kind::And:
    case Formula::Kind::Or: {
        std::vector<FormulaId> parts;
        parts.reserve(f.children.size());
        for (const Formula& c : f.children)
            parts.push_back(formula(c, binding));
        return f.kind == Formula::Kind::And ? arena_.conjunction(std::move(parts))
                                            : arena_.disjunction(std::move(parts));
    }
    case Formula::Kind::Imply: {
        const FormulaId a = formula(f.children[0], binding);
        return arena_.implication(a, formula(f.children[1], binding));
    }
    case Formula::Kind::Forall:
    case Formula::Kind::Exists: {
        std::vector<FormulaId> parts;
        expander_.forEachTuple(f.params.front(), binding,
                               [&](Binding& b) { parts.push_back(formula(f.children.front(), b)); });
        return f.kind == Formula::Kind::Forall ? arena_.conjunction(std::move(parts))
                                               : arena_.disjunction(std::move(parts));
    }
    case Formula::Kind::Modal:
        return modal(f, binding);
    }
    EPLANNER_CHECK(false, "unknown formula kind");
    return {};
}

FormulaId Translator::modal(const Formula& f, Binding& binding) {
    const Modality& m = f.modality;
    const FormulaId operand = formula(f.children.front(), binding);
    const std::vector<AgentId> group = agents(m, binding);
    // An empty group: [] phi holds everywhere (no agent to check), <> phi
    // nowhere; the same for Kw. and C. (no successor at all).
    if (group.empty())
        return m.box ? arena_.top() : arena_.bottom();
    del::FormulaKind kind = del::FormulaKind::Box;
    switch (m.kind) {
    case Modality::Kind::Plain:
        kind = m.box ? del::FormulaKind::Box : del::FormulaKind::Diamond;
        break;
    case Modality::Kind::KnowingWhether:
        kind = m.box ? del::FormulaKind::KwBox : del::FormulaKind::KwDiamond;
        break;
    case Modality::Kind::Common:
        kind = m.box ? del::FormulaKind::CBox : del::FormulaKind::CDiamond;
        break;
    }
    return arena_.modal(kind, arena_.group(group), operand);
}

std::vector<AgentId> Translator::agents(const Modality& m, Binding& binding) {
    std::vector<AgentId> out;
    switch (m.index) {
    case Modality::Index::All:
        for (std::size_t i = 0; i < agents_.size(); ++i)
            out.push_back(AgentId(static_cast<AgentId::value_type>(i)));
        return out;
    case Modality::Index::Single:
        addEntity(expander_.value(m.term, binding), m.term.location, out);
        break;
    case Modality::Index::Group:
        addList(m.group.front(), binding, out);
        break;
    }
    std::sort(out.begin(), out.end());
    out.erase(std::unique(out.begin(), out.end()), out.end());
    return out;
}

void Translator::addList(const epddl::List<epddl::TermTuple>& list, Binding& binding,
                         std::vector<AgentId>& out) {
    expander_.expand(list, binding, [&](const epddl::TermTuple& tuple, Binding& b) {
        for (const epddl::Term& t : tuple.terms)
            addEntity(expander_.value(t, b), t.location, out);
    });
}

// An agent is itself; an agent group is the agents of its declaration,
// expanded without the variables of the place where it is used.
void Translator::addEntity(const std::string& name, const core::SourceLocation& where,
                           std::vector<AgentId>& out) {
    const Entity* e = symbols_.entity(name);
    EPLANNER_CHECK(e != nullptr, "unknown entity '" + name + "' in a modality index");
    if (e->kind == Entity::Kind::Agent) {
        out.push_back(*agents_.find(name));
        return;
    }
    EPLANNER_CHECK(e->kind == Entity::Kind::AgentGroup,
                   "'" + name + "' in a modality index is not an agent");
    if (expanding_[e->groupDecl]) {
        core::Diagnostic d;
        d.code = "ground.group-cycle";
        d.message = "agent group '" + name +
                    "' contains itself through a :forall (guide 4.3.1)";
        d.location = where;
        throw GroundingError(std::move(d));
    }
    expanding_[e->groupDecl] = true;
    Binding none;
    try {
        addList(problem_.agentGroups[e->groupDecl].agents, none, out);
    } catch (...) {
        expanding_[e->groupDecl] = false;
        throw;
    }
    expanding_[e->groupDecl] = false;
}

FormulaId Translator::goal() {
    std::vector<FormulaId> goals;
    Binding none;
    for (const Formula& g : problem_.goals)
        goals.push_back(formula(g, none));
    return arena_.conjunction(std::move(goals));
}

} // namespace eplanner::ground
