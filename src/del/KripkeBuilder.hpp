// Mutable Kripke model, without any invariant (architecture, section 5.4).
//
// Built by the product update or by the grounding of the initial state, then
// handed to canonicalize(), the only way to obtain a State.
#ifndef EPLANNER_DEL_KRIPKEBUILDER_HPP
#define EPLANNER_DEL_KRIPKEBUILDER_HPP

#include "core/Error.hpp"
#include "core/Id.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace eplanner::del {

using core::AgentId;
using core::LabelId;
using core::WorldId;

class KripkeBuilder {
public:
    explicit KripkeBuilder(std::size_t numAgents) : edges_(numAgents) {}

    std::size_t numAgents() const noexcept { return edges_.size(); }
    std::size_t numWorlds() const noexcept { return labels_.size(); }

    WorldId addWorld(LabelId label) {
        EPLANNER_CHECK(label.valid(), "world without a label");
        EPLANNER_CHECK(labels_.size() < 0xffffffffU, "too many worlds");
        WorldId w(static_cast<WorldId::value_type>(labels_.size()));
        labels_.push_back(label);
        designated_.push_back(false);
        for (auto& perWorld : edges_)
            perWorld.emplace_back();
        return w;
    }
    /// Adds w R_i v. Duplicates are allowed.
    void addEdge(AgentId i, WorldId w, WorldId v) {
        checkAgent(i);
        checkWorld(w);
        checkWorld(v);
        edges_[i.value()][w.value()].push_back(v.value());
    }
    void designate(WorldId w) {
        checkWorld(w);
        designated_[w.value()] = true;
    }

    LabelId label(WorldId w) const {
        checkWorld(w);
        return labels_[w.value()];
    }
    bool isDesignated(WorldId w) const {
        checkWorld(w);
        return designated_[w.value()];
    }
    /// The worlds v with w R_i v, possibly with duplicates.
    const std::vector<std::uint32_t>& successors(AgentId i, WorldId w) const {
        checkAgent(i);
        checkWorld(w);
        return edges_[i.value()][w.value()];
    }

private:
    void checkAgent(AgentId i) const {
        EPLANNER_CHECK(i.valid() && i.value() < edges_.size(), "agent out of range");
    }
    void checkWorld(WorldId w) const {
        EPLANNER_CHECK(w.valid() && w.value() < labels_.size(), "world out of range");
    }

    std::vector<LabelId> labels_;
    std::vector<bool> designated_;
    std::vector<std::vector<std::vector<std::uint32_t>>> edges_; // [agent][world]
};

} // namespace eplanner::del

#endif
