// The abstract planning task (s0, Act, phi_g) of Definition 19
// (architecture, sections 3 and 4).
//
// The only contract between the input and the engine: the engine knows
// nothing of EPDDL. A Task is frozen once built: its formula arena accepts
// no new formula, and nothing created by a search is written into it.
#ifndef EPLANNER_TASK_TASK_HPP
#define EPLANNER_TASK_TASK_HPP

#include "core/Error.hpp"
#include "core/Id.hpp"
#include "del/Action.hpp"
#include "del/Formula.hpp"
#include "del/Model.hpp"

#include <string>
#include <utility>
#include <vector>

namespace eplanner::task {

class Task {
public:
    /// atoms[p] and agents[i] are the names of atom p and agent i; the
    /// arena is frozen here.
    Task(std::vector<std::string> atoms, std::vector<std::string> agents, del::FormulaArena arena,
         del::Model initial, std::vector<del::AbstractAction> actions, core::FormulaId goal)
        : atoms_(std::move(atoms)), agents_(std::move(agents)), arena_(std::move(arena)),
          initial_(std::move(initial)), actions_(std::move(actions)), goal_(goal) {
        EPLANNER_CHECK(arena_.numAtoms() == atoms_.size() && arena_.numAgents() == agents_.size(),
                       "arena of another task");
        EPLANNER_CHECK(initial_.relations.size() == agents_.size(), "one relation per agent");
        for (const del::AbstractAction& a : actions_)
            EPLANNER_CHECK(a.numAgents() == agents_.size(), "action of another task");
        EPLANNER_CHECK(goal_.valid(), "task without a goal");
        arena_.freeze();
    }

    std::size_t numAtoms() const noexcept { return atoms_.size(); }
    std::size_t numAgents() const noexcept { return agents_.size(); }
    std::size_t numActions() const noexcept { return actions_.size(); }

    const std::string& atomName(core::AtomId p) const {
        EPLANNER_CHECK(p.valid() && p.value() < atoms_.size(), "atom out of range");
        return atoms_[p.value()];
    }
    const std::string& agentName(core::AgentId i) const {
        EPLANNER_CHECK(i.valid() && i.value() < agents_.size(), "agent out of range");
        return agents_[i.value()];
    }

    const del::FormulaArena& arena() const noexcept { return arena_; }
    /// s0, world by world; del::makeState() gives the canonical state.
    const del::Model& initial() const noexcept { return initial_; }
    const std::vector<del::AbstractAction>& actions() const noexcept { return actions_; }
    const del::AbstractAction& action(core::ActionId a) const {
        EPLANNER_CHECK(a.valid() && a.value() < actions_.size(), "action out of range");
        return actions_[a.value()];
    }
    /// phi_g.
    core::FormulaId goal() const noexcept { return goal_; }

private:
    std::vector<std::string> atoms_;
    std::vector<std::string> agents_;
    del::FormulaArena arena_;
    del::Model initial_;
    std::vector<del::AbstractAction> actions_;
    core::FormulaId goal_;
};

} // namespace eplanner::task

#endif
