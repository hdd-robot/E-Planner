// Ground atoms and agents (guide, section 5.1; architecture, section 11).
//
// P is the set of the instances of the predicates that are not facts, on
// the entities whose type is compatible with each parameter (Def. 22).
// Facts are not atoms: their value is known at grounding time and they are
// replaced by true or false (architecture, section 5.3).
#ifndef EPLANNER_GROUND_ATOMS_HPP
#define EPLANNER_GROUND_ATOMS_HPP

#include "core/Id.hpp"
#include "epddl/Symbols.hpp"
#include "ground/NameTable.hpp"

#include <string>
#include <vector>

namespace eplanner::ground {

/// An atom is named by its key, "p a b" (the same key as epddl::Expander):
/// the predicate, then the arguments, separated by single spaces.
using AtomTable = NameTable<core::AtomId>;
using AgentTable = NameTable<core::AgentId>;

/// The atoms, by predicate in declaration order, then by tuple of arguments
/// in lexicographic order of the entities (in declaration order).
AtomTable groundAtoms(const epddl::SymbolTable& symbols);

/// The agents, in declaration order.
AgentTable groundAgents(const epddl::SymbolTable& symbols);

/// The entities compatible with a type, in declaration order (Def. 22).
std::vector<const epddl::Entity*> entitiesOf(const epddl::SymbolTable& symbols,
                                            const epddl::CompositeType& type);

} // namespace eplanner::ground

#endif
