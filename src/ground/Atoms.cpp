#include "ground/Atoms.hpp"

namespace eplanner::ground {

using epddl::Entity;
using epddl::SymbolTable;

std::vector<const Entity*> entitiesOf(const SymbolTable& symbols,
                                      const epddl::CompositeType& type) {
    std::vector<const Entity*> out;
    for (const Entity& e : symbols.entities())
        if (symbols.types.compatible(epddl::makeType(e.type), type))
            out.push_back(&e);
    return out;
}

AtomTable groundAtoms(const SymbolTable& symbols) {
    AtomTable atoms;
    for (const epddl::PredicateSymbol& p : symbols.predicates()) {
        if (p.fact)
            continue;
        std::vector<std::vector<const Entity*>> values;
        bool empty = false;
        for (const epddl::Variable& v : p.parameters) {
            values.push_back(entitiesOf(symbols, v.type));
            empty = empty || values.back().empty();
        }
        if (empty)
            continue;
        // Odometer over the tuples, last argument fastest.
        std::vector<std::size_t> digit(values.size(), 0);
        while (true) {
            std::string key = p.name;
            for (std::size_t k = 0; k < values.size(); ++k)
                key += " " + values[k][digit[k]]->name;
            atoms.add(std::move(key));
            std::size_t k = values.size();
            while (k > 0 && ++digit[k - 1] == values[k - 1].size())
                digit[--k] = 0;
            if (k == 0)
                break;
        }
    }
    return atoms;
}

AgentTable groundAgents(const SymbolTable& symbols) {
    AgentTable agents;
    for (const Entity& e : symbols.entities())
        if (e.kind == Entity::Kind::Agent)
            agents.add(e.name);
    return agents;
}

} // namespace eplanner::ground
