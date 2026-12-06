#include "ground/Grounder.hpp"

#include "ground/Actions.hpp"
#include "ground/Atoms.hpp"
#include "ground/Budget.hpp"
#include "ground/InitialState.hpp"
#include "ground/Translation.hpp"

#include <utility>

namespace eplanner::ground {

namespace {

core::Diagnostic stopDiagnostic(core::StopReason reason, const core::Watchdog& watchdog) {
    core::Diagnostic d;
    switch (reason) {
    case core::StopReason::TimeLimit:
        d.code = "ground.time-limit";
        d.message = "the grounding reached its time limit";
        break;
    case core::StopReason::MemoryLimit:
        d.code = "ground.memory-limit";
        d.message = "the grounding reached its memory limit (" +
                    std::to_string(watchdog.bytesCharged()) + " bytes counted)";
        break;
    case core::StopReason::Cancelled:
        d.code = "ground.cancelled";
        d.message = "the grounding was cancelled";
        break;
    }
    return d;
}

} // namespace

GroundResult ground(const epddl::Analysis& analysis, const GroundOptions& options) {
    GroundResult result;
    const epddl::SymbolTable& symbols = analysis.symbols;
    const epddl::Problem& problem = analysis.specification.problem;
    core::Watchdog watchdog(options.limits);
    try {
        watchdog.poll();
        AtomTable atoms = groundAtoms(symbols);
        AgentTable agents = groundAgents(symbols);
        del::FormulaArena arena(atoms.size(), agents.size());
        Budget budget(watchdog, arena);
        epddl::Expander expander(symbols, problem);
        expander.setWatchdog(&watchdog);
        Translator translator(symbols, problem, expander, atoms, agents, arena);
        del::Model initial =
            initialState(symbols, problem, expander, atoms, agents, translator, arena, budget);
        std::vector<del::AbstractAction> actions = groundActions(
            analysis, expander, atoms, agents, translator, arena, result.diagnostics, budget);
        const core::FormulaId goal = translator.goal();
        budget.charge(0);
        result.task.emplace(std::move(atoms).names(), std::move(agents).names(),
                            std::move(arena), std::move(initial), std::move(actions), goal);
    } catch (const GroundingError& e) {
        result.diagnostics.push_back(e.diagnostic());
    } catch (const core::Stopped& s) {
        result.stopped = s.reason;
        result.diagnostics.push_back(stopDiagnostic(s.reason, watchdog));
    }
    result.memoryBytes = watchdog.bytesCharged();
    return result;
}

} // namespace eplanner::ground
