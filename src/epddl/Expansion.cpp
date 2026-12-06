#include "epddl/Expansion.hpp"

#include "core/Error.hpp"

#include <algorithm>

namespace eplanner::epddl {

Expander::Expander(const SymbolTable& symbols, const Problem& problem) : symbols_(symbols) {
    const Binding none;
    for (const std::vector<Atom>& facts : problem.factsInits)
        for (const Atom& atom : facts)
            facts_.insert(key(atom, none));
}

std::string Expander::value(const Term& term, const Binding& binding) const {
    if (!term.isVariable())
        return term.text;
    for (auto it = binding.rbegin(); it != binding.rend(); ++it)
        if (it->first == term.text)
            return it->second;
    EPLANNER_CHECK(false, "unbound variable in an expansion");
    return {};
}

std::string Expander::key(const Atom& atom, const Binding& binding) const {
    std::string out = atom.predicate.text;
    for (const Term& t : atom.arguments)
        out += " " + value(t, binding);
    return out;
}

std::vector<std::string> Expander::valuesOf(const CompositeType& type) const {
    std::vector<std::string> out;
    const TypeTable& types = symbols_.types;
    if (types.compatible(makeType(TypeTable::kWorld), type))
        out.insert(out.end(), worlds_.begin(), worlds_.end());
    if (types.compatible(makeType(TypeTable::kEvent), type))
        out.insert(out.end(), events_.begin(), events_.end());
    for (const Entity& e : symbols_.entities())
        if (types.compatible(makeType(e.type), type))
            out.push_back(e.name);
    return out;
}

std::vector<Expander::Var> Expander::variables(const FormalParams& params) const {
    std::vector<Var> out;
    for (const TypedGroup& group : params.variables) {
        CompositeType type = makeType(TypeTable::kObject);
        if (group.type) {
            std::vector<TypeId> ids;
            for (const Name& n : group.type->primitives) {
                auto t = symbols_.types.find(n.text);
                EPLANNER_CHECK(t.has_value(), "unknown type in an expansion");
                ids.push_back(*t);
            }
            type = makeType(std::move(ids));
        }
        const std::vector<std::string> values = valuesOf(type);
        for (const Name& n : group.names)
            out.push_back(Var{n.text, values});
    }
    return out;
}

bool Expander::holds(const Formula& f, Binding& binding) const {
    switch (f.kind) {
    case Formula::Kind::True:
        return true;
    case Formula::Kind::False:
        return false;
    case Formula::Kind::Atom:
        return isTrueFact(key(f.atom, binding));
    case Formula::Kind::Equal:
        return value(f.terms[0], binding) == value(f.terms[1], binding);
    case Formula::Kind::NotEqual:
        return value(f.terms[0], binding) != value(f.terms[1], binding);
    case Formula::Kind::Not:
        return !holds(f.children[0], binding);
    case Formula::Kind::And:
        return std::all_of(f.children.begin(), f.children.end(),
                           [&](const Formula& c) { return holds(c, binding); });
    case Formula::Kind::Or:
        return std::any_of(f.children.begin(), f.children.end(),
                           [&](const Formula& c) { return holds(c, binding); });
    case Formula::Kind::Imply:
        return !holds(f.children[0], binding) || holds(f.children[1], binding);
    case Formula::Kind::Forall: {
        bool all = true;
        forEachTuple(f.params.front(), binding,
                     [&](Binding& b) { all = all && holds(f.children.front(), b); });
        return all;
    }
    case Formula::Kind::Exists: {
        bool any = false;
        forEachTuple(f.params.front(), binding,
                     [&](Binding& b) { any = any || holds(f.children.front(), b); });
        return any;
    }
    case Formula::Kind::Modal:
        break;
    }
    EPLANNER_CHECK(false, "modal formula in a list formula");
    return false;
}

} // namespace eplanner::epddl
