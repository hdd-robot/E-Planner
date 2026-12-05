// Analysis of a loaded specification (architecture, section 10): names
// resolved through scopes, types checked (Definition 22), multiple
// declarations merged.
#ifndef EPLANNER_EPDDL_ANALYSIS_HPP
#define EPLANNER_EPDDL_ANALYSIS_HPP

#include "core/Diagnostic.hpp"
#include "epddl/Loader.hpp"
#include "epddl/Symbols.hpp"

#include <optional>

namespace eplanner::epddl {

/// A specification whose every name is known and well typed.
struct Analysis {
    Specification specification;
    SymbolTable symbols;

    /// The declaration of an action type (of a library, or "basic").
    const ActionType& actionType(const ActionTypeSymbol& symbol) const {
        return symbol.library == ActionTypeSymbol::kBuiltin
                   ? symbols.basic
                   : specification.libraries[symbol.library].actionTypes[symbol.decl];
    }
};

struct AnalysisResult {
    /// Empty if there is an error.
    std::optional<Analysis> analysis;
    core::Diagnostics diagnostics;
};

AnalysisResult analyze(Specification specification);

} // namespace eplanner::epddl

#endif
