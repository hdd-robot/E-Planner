// The rules of the guide checked after names and types (architecture,
// section 10): requirements of each construct, list formulas on facts,
// facts left unchanged, event conditions, observability conditions and the
// initial state.
#ifndef EPLANNER_EPDDL_RULES_HPP
#define EPLANNER_EPDDL_RULES_HPP

#include "core/Diagnostic.hpp"
#include "epddl/Loader.hpp"
#include "epddl/Symbols.hpp"

namespace eplanner::epddl {

/// Needs a specification whose names and types are correct.
void checkRules(const Specification& specification, const SymbolTable& symbols,
                core::Diagnostics& diagnostics);

} // namespace eplanner::epddl

#endif
