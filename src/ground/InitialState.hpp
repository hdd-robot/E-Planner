// The initial state s0 (guide, section 5.2; architecture, section 11).
//
// - Explicit: the declared worlds; R_i is the expansion of the pairs of i
//   (empty without a declaration); a label is the expansion of its atoms
//   (facts are not atoms, section 5.3); the declared designated worlds.
// - Finitary S5-theory: the worlds are the valuations that satisfy
//   psi_worlds, the conjunction of the formulas of type 2; R_i is W x W
//   minus the pairs that disagree on a formula of a type 3 formula for i;
//   the designated worlds satisfy psi_design, the conjunction of the type 1
//   formulas and of the negation of every atom that no type 1 formula
//   mentions (guide 4.3.2). The worlds are enumerated as the models of
//   psi_worlds, never by going through the 2^|P| valuations.
#ifndef EPLANNER_GROUND_INITIALSTATE_HPP
#define EPLANNER_GROUND_INITIALSTATE_HPP

#include "del/Model.hpp"
#include "ground/Translation.hpp"

#include <cstddef>

namespace eplanner::ground {

/// The most worlds a theory may have. Each relation takes n^2 bits per
/// agent: 16384 worlds are 32 MB per agent. The budgets of LoadOptions
/// (architecture, section 11) will replace this bound.
constexpr std::size_t kDefaultMaxWorlds = 16384;

/// s0 of the problem. Formulas of a theory are translated into `arena`
/// (the arena of the translator). Throws GroundingError if a theory has no
/// world, no designated world, or more than maxWorlds worlds
/// (ground.too-many-worlds), so that a large theory never exhausts the
/// memory of the host.
del::Model initialState(const epddl::SymbolTable& symbols, const epddl::Problem& problem,
                        epddl::Expander& expander, const AtomTable& atoms,
                        const AgentTable& agents, Translator& translator,
                        del::FormulaArena& arena, std::size_t maxWorlds = kDefaultMaxWorlds);

} // namespace eplanner::ground

#endif
