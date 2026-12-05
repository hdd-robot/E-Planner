#include "del/Action.hpp"

#include "core/Error.hpp"

#include <algorithm>

namespace eplanner::del {

AbstractAction::AbstractAction(std::string name, std::size_t numAgents, std::vector<Event> events,
                               Bitset designated, std::vector<std::string> types,
                               std::vector<Relation> relations, std::vector<FormulaId> observability)
    : name_(std::move(name)), numAgents_(numAgents), events_(std::move(events)),
      designated_(std::move(designated)), types_(std::move(types)),
      relations_(std::move(relations)), observability_(std::move(observability)) {
    EPLANNER_CHECK(!events_.empty(), "action without events");
    EPLANNER_CHECK(designated_.size() == events_.size() && designated_.any(),
                   "action without designated events");
    EPLANNER_CHECK(!types_.empty() && relations_.size() == types_.size(),
                   "one relation per observability type");
    for (const Relation& q : relations_)
        EPLANNER_CHECK(q.size() == events_.size(), "relation of the wrong size");
    EPLANNER_CHECK(observability_.size() == numAgents_ * types_.size(),
                   "one observability condition per agent and type");
    for (FormulaId f : observability_)
        EPLANNER_CHECK(f.valid(), "missing observability condition");
    for (Event& e : events_) {
        EPLANNER_CHECK(e.precondition.valid(), "event without precondition");
        auto& post = e.postconditions;
        std::sort(post.begin(), post.end(),
                  [](const auto& a, const auto& b) { return a.first < b.first; });
        for (std::size_t k = 0; k < post.size(); ++k) {
            EPLANNER_CHECK(post[k].first.valid() && post[k].second.valid(),
                           "invalid postcondition");
            EPLANNER_CHECK(k == 0 || post[k - 1].first != post[k].first,
                           "two postconditions for the same atom");
        }
    }
}

const Event& AbstractAction::event(EventId e) const {
    EPLANNER_CHECK(e.valid() && e.value() < events_.size(), "event out of range");
    return events_[e.value()];
}

const std::string& AbstractAction::typeName(ObsTypeId t) const {
    EPLANNER_CHECK(t.valid() && t.value() < types_.size(), "observability type out of range");
    return types_[t.value()];
}

const Relation& AbstractAction::relation(ObsTypeId t) const {
    EPLANNER_CHECK(t.valid() && t.value() < relations_.size(), "observability type out of range");
    return relations_[t.value()];
}

FormulaId AbstractAction::observability(AgentId i, ObsTypeId t) const {
    EPLANNER_CHECK(i.valid() && i.value() < numAgents_, "agent out of range");
    EPLANNER_CHECK(t.valid() && t.value() < types_.size(), "observability type out of range");
    return observability_[i.value() * types_.size() + t.value()];
}

} // namespace eplanner::del
