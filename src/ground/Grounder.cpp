#include "ground/Grounder.hpp"

#include "ground/Atoms.hpp"
#include "ground/Translation.hpp"

namespace eplanner::ground {

GroundResult ground(const epddl::Analysis& analysis, const GroundOptions& options) {
    GroundResult result;
    const epddl::SymbolTable& symbols = analysis.symbols;
    const epddl::Problem& problem = analysis.specification.problem;
    AtomTable atoms = groundAtoms(symbols);
    AgentTable agents = groundAgents(symbols);
    del::FormulaArena arena(atoms.size(), agents.size());
    epddl::Expander expander(symbols, problem);
    Translator translator(symbols, problem, expander, atoms, agents, arena);
    try {
        del::Model initial = initialState(symbols, problem, expander, atoms, agents, translator,
                                          arena, options.maxWorlds);
        std::vector<del::AbstractAction> actions =
            groundActions(analysis, expander, atoms, agents, translator, arena,
                          result.diagnostics, options.maxActions);
        const core::FormulaId goal = translator.goal();
        result.task.emplace(std::move(atoms).names(), std::move(agents).names(),
                            std::move(arena), std::move(initial), std::move(actions), goal);
    } catch (const GroundingError& e) {
        result.diagnostics.push_back(e.diagnostic());
    }
    return result;
}

} // namespace eplanner::ground
