// Values of the grammar that are not part of the syntax tree. Internal to
// the epddl module.
#ifndef EPLANNER_EPDDL_GRAMMARTYPES_HPP
#define EPLANNER_EPDDL_GRAMMARTYPES_HPP

#include "epddl/Ast.hpp"

#include <optional>

namespace eplanner::epddl {

/// One element of a typed list as written: a name, or "- type".
struct TypedItem {
    std::optional<Name> name;
    std::optional<Type> type;
};

/// The pieces of an if-then-else observability condition.
struct IfChain {
    std::vector<ObsCondition::Branch> branches;
    std::optional<Name> otherwise;
};

class Driver;

} // namespace eplanner::epddl

#endif
