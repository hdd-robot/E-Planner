// Abstract epistemic actions, Def. 16 (architecture, section 5.5).
//
// ((E, Q, pre, post, obs), E_d) on a set of observability types:
// - events E, with their precondition and postconditions (post(e, p) = p
//   for the atoms that are not listed);
// - for each observability type t, an abstract relation Q_t on E;
// - designated events E_d, not empty;
// - for each agent i and type t, the observability condition obs_i(t).
//
// A standard action (Def. 10) is the case with one type per agent and
// obs_i(t_i) = true.
#ifndef EPLANNER_DEL_ACTION_HPP
#define EPLANNER_DEL_ACTION_HPP

#include "core/Bitset.hpp"
#include "core/Id.hpp"
#include "del/Relation.hpp"

#include <cstddef>
#include <string>
#include <utility>
#include <vector>

namespace eplanner::del {

using core::AgentId;
using core::AtomId;
using core::Bitset;
using core::EventId;
using core::FormulaId;
using core::ObsTypeId;

struct Event {
    std::string name;
    FormulaId precondition;
    /// (p, post(e, p)) for the atoms whose postcondition is not p itself.
    std::vector<std::pair<AtomId, FormulaId>> postconditions;
};

class AbstractAction {
public:
    /// `observability` holds obs_i(t) at index i * types.size() + t. The
    /// postconditions are sorted by atom; an atom listed twice is an
    /// internal error (the grounding merges them, guide 5.3).
    AbstractAction(std::string name, std::size_t numAgents, std::vector<Event> events,
                   Bitset designated, std::vector<std::string> types, std::vector<Relation> relations,
                   std::vector<FormulaId> observability);

    const std::string& name() const noexcept { return name_; }
    std::size_t numAgents() const noexcept { return numAgents_; }
    std::size_t numEvents() const noexcept { return events_.size(); }
    std::size_t numTypes() const noexcept { return types_.size(); }

    const Event& event(EventId e) const;
    const Bitset& designated() const noexcept { return designated_; }
    const std::string& typeName(ObsTypeId t) const;
    /// Q_t.
    const Relation& relation(ObsTypeId t) const;
    /// obs_i(t).
    FormulaId observability(AgentId i, ObsTypeId t) const;

private:
    std::string name_;
    std::size_t numAgents_;
    std::vector<Event> events_;
    Bitset designated_;
    std::vector<std::string> types_;
    std::vector<Relation> relations_;
    std::vector<FormulaId> observability_;
};

} // namespace eplanner::del

#endif
