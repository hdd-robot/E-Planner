// Translation of EPDDL formulas into L^C_{P,Ag}: the function tau of the
// guide (Definition 24; architecture, section 11).
//
// - atoms become ground atoms; a fact becomes true or false, after its
//   value in :facts-init (architecture, section 5.3);
// - = and /= are evaluated;
// - forall and exists become conjunctions and disjunctions over the induced
//   power set of their list comprehension;
// - a modality index becomes a group of agents: a single agent, the agents
//   of an agent group, the expansion of a list of entities, or Ag for All.
//
// The specification must have passed the analysis: names and types are
// resolved. The only error left is a group that contains itself through a
// :forall, which the analysis cannot see (GroundingError).
#ifndef EPLANNER_GROUND_TRANSLATION_HPP
#define EPLANNER_GROUND_TRANSLATION_HPP

#include "core/Diagnostic.hpp"
#include "del/Formula.hpp"
#include "epddl/Expansion.hpp"
#include "ground/Atoms.hpp"

#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace eplanner::ground {

/// An error found while grounding a specification that passed the analysis.
class GroundingError : public std::runtime_error {
public:
    explicit GroundingError(core::Diagnostic diagnostic)
        : std::runtime_error(diagnostic.toString()), diagnostic_(std::move(diagnostic)) {}
    const core::Diagnostic& diagnostic() const noexcept { return diagnostic_; }

private:
    core::Diagnostic diagnostic_;
};

/// A GroundingError with the given code, message and position.
inline GroundingError groundingError(std::string code, std::string message,
                                     core::SourceLocation where) {
    core::Diagnostic d;
    d.code = std::move(code);
    d.message = std::move(message);
    d.location = std::move(where);
    return GroundingError(std::move(d));
}

class Translator {
public:
    /// The objects must outlive the translator. New formulas go to `arena`.
    Translator(const epddl::SymbolTable& symbols, const epddl::Problem& problem,
               const epddl::Expander& expander, const AtomTable& atoms, const AgentTable& agents,
               del::FormulaArena& arena);

    /// tau(formula), under the binding of the variables in scope.
    core::FormulaId formula(const epddl::Formula& formula, epddl::Binding& binding);
    /// The agents denoted by a modality index, sorted, without duplicates;
    /// empty if the index denotes no agent.
    std::vector<core::AgentId> agents(const epddl::Modality& modality, epddl::Binding& binding);
    /// phi_g: the conjunction of the translations of all the goals (guide 5.2).
    core::FormulaId goal();

private:
    void addEntity(const std::string& name, const core::SourceLocation& where,
                   std::vector<core::AgentId>& out);
    void addList(const epddl::List<epddl::TermTuple>& list, epddl::Binding& binding,
                 std::vector<core::AgentId>& out);
    core::FormulaId modal(const epddl::Formula& formula, epddl::Binding& binding);

    const epddl::SymbolTable& symbols_;
    const epddl::Problem& problem_;
    const epddl::Expander& expander_;
    const AtomTable& atoms_;
    const AgentTable& agents_;
    del::FormulaArena& arena_;
    std::vector<bool> expanding_; ///< agent groups being expanded
};

} // namespace eplanner::ground

#endif
