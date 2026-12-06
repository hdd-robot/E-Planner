#include "del/Update.hpp"

#include "del/KripkeBuilder.hpp"

#include <unordered_map>

#include <utility>

namespace eplanner::del {

namespace {

std::string observabilityMessage(const std::string& action, AgentId agent,
                                 ObservabilityError::Reason reason) {
    std::string text = "action '" + action + "': agent " + std::to_string(agent.value());
    if (reason == ObservabilityError::Reason::NoType)
        text += " has no observability type that holds in every designated world";
    else
        text += " has several observability types that hold in the state";
    return text;
}

} // namespace

ObservabilityError::ObservabilityError(std::string action, AgentId agent, Reason reason,
                                       std::vector<ObsTypeId> candidates)
    : core::ModelError(observabilityMessage(action, agent, reason)), action_(std::move(action)),
      agent_(agent), reason_(reason), candidates_(std::move(candidates)) {}

bool isApplicable(ModelChecker& checker, const AbstractAction& action) {
    const State& s = checker.state();
    Bitset covered(s.numWorlds());
    action.designated().forEach([&](std::size_t e) {
        covered |= checker.worlds(action.event(EventId(static_cast<std::uint32_t>(e))).precondition);
    });
    return s.designated().isSubsetOf(covered);
}

std::vector<ObsTypeId> observabilityTypes(ModelChecker& checker, const AbstractAction& action) {
    EPLANNER_CHECK(action.numAgents() == checker.state().numAgents(),
                   "action and state with different numbers of agents");
    const Bitset& designated = checker.state().designated();
    std::vector<ObsTypeId> types(action.numAgents());
    for (std::uint32_t i = 0; i < action.numAgents(); ++i) {
        std::vector<ObsTypeId> holding;
        std::vector<ObsTypeId> partial;
        for (std::uint32_t t = 0; t < action.numTypes(); ++t) {
            const Bitset& truth = checker.worlds(action.observability(AgentId(i), ObsTypeId(t)));
            if (designated.isSubsetOf(truth))
                holding.push_back(ObsTypeId(t));
            else if (designated.intersects(truth))
                partial.push_back(ObsTypeId(t));
        }
        if (holding.size() == 1) {
            types[i] = holding.front();
            continue;
        }
        if (holding.empty())
            throw ObservabilityError(action.name(), AgentId(i),
                                     ObservabilityError::Reason::NoType, std::move(partial));
        throw ObservabilityError(action.name(), AgentId(i),
                                 ObservabilityError::Reason::SeveralTypes, std::move(holding));
    }
    return types;
}

State update(ModelChecker& checker, const AbstractAction& action, LabelTable& labels) {
    EPLANNER_CHECK(&labels == &checker.labels(), "labels of another table");
    if (!isApplicable(checker, action))
        throw core::ModelError("action '" + action.name() + "' is not applicable");
    // Bitset::set does not check its index: the atoms of the
    // postconditions must be atoms of the labels.
    for (std::uint32_t e = 0; e < action.numEvents(); ++e)
        for (const auto& post : action.event(EventId(e)).postconditions)
            EPLANNER_CHECK(post.first.value() < labels.numAtoms(), "postcondition atom out of range");
    const State& s = checker.state();
    const std::vector<ObsTypeId> type = observabilityTypes(checker, action);
    const std::size_t n = s.numWorlds();
    const std::size_t m = action.numEvents();

    // Worlds where each precondition holds (copies: the cache may grow).
    std::vector<Bitset> pre;
    pre.reserve(m);
    for (std::uint32_t e = 0; e < m; ++e)
        pre.push_back(checker.worlds(action.event(EventId(e)).precondition));

    KripkeBuilder model(s.numAgents());
    std::vector<std::uint32_t> index(n * m, 0xffffffffU); // pair (w, e) -> world
    std::vector<std::pair<std::uint32_t, std::uint32_t>> pairs;

    auto addPair = [&](std::uint32_t w, std::uint32_t e) {
        std::uint32_t& slot = index[w * m + e];
        if (slot != 0xffffffffU)
            return WorldId(slot);
        // p is true in (w, e) iff post(e, p) is true in w.
        Bitset valuation = labels.valuation(s.label(w)); // copy before interning
        for (const auto& [p, post] : action.event(EventId(e)).postconditions)
            valuation.set(p.value(), checker.worlds(post).test(w));
        const WorldId world = model.addWorld(labels.intern(valuation));
        slot = world.value();
        pairs.emplace_back(w, e);
        return world;
    };

    // Designated pairs: designated world, designated event, precondition.
    s.designated().forEach([&](std::size_t w) {
        action.designated().forEach([&](std::size_t e) {
            if (pre[e].test(w))
                model.designate(addPair(static_cast<std::uint32_t>(w), static_cast<std::uint32_t>(e)));
        });
    });
    // (w, e) R_i (v, f) iff w R_i v, e Q_type(i) f and v |= pre(f). The
    // successors of (w, e) depend only on R_i(w) and e: pairs whose worlds
    // have the same row in s and whose events are the same share one row
    // of the builder (decision 13.12).
    std::vector<std::vector<std::uint32_t>> rowClass(s.numAgents(), std::vector<std::uint32_t>(n));
    for (std::uint32_t i = 0; i < s.numAgents(); ++i) {
        std::unordered_map<Bitset, std::uint32_t, core::BitsetHash> classes;
        for (std::size_t w = 0; w < n; ++w)
            rowClass[i][w] =
                classes
                    .emplace(s.relation(AgentId(i)).successors(w),
                             static_cast<std::uint32_t>(classes.size()))
                    .first->second;
    }
    std::vector<std::unordered_map<std::uint64_t, KripkeBuilder::RowId>> rowOf(s.numAgents());
    std::vector<std::uint32_t> successors;
    for (std::size_t k = 0; k < pairs.size(); ++k) {
        const auto [w, e] = pairs[k];
        const WorldId from(static_cast<std::uint32_t>(k));
        for (std::uint32_t i = 0; i < s.numAgents(); ++i) {
            const std::uint64_t key = std::uint64_t{rowClass[i][w]} * m + e;
            auto it = rowOf[i].find(key);
            if (it == rowOf[i].end()) {
                const Relation& q = action.relation(type[i]);
                successors.clear();
                s.relation(AgentId(i)).successors(w).forEach([&](std::size_t v) {
                    q.successors(e).forEach([&](std::size_t f) {
                        if (pre[f].test(v))
                            successors.push_back(addPair(static_cast<std::uint32_t>(v),
                                                         static_cast<std::uint32_t>(f))
                                                     .value());
                    });
                });
                const KripkeBuilder::RowId row =
                    successors.empty() ? KripkeBuilder::kNoRow
                                       : model.addRow(AgentId(i), successors);
                it = rowOf[i].emplace(key, row).first;
            }
            if (it->second != KripkeBuilder::kNoRow)
                model.setRow(AgentId(i), from, it->second);
        }
    }
    return canonicalize(model, labels);
}

} // namespace eplanner::del
