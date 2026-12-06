#include "del/Model.hpp"

#include "core/Error.hpp"
#include "del/KripkeBuilder.hpp"

#include <unordered_map>

namespace eplanner::del {

State makeState(const Model& model, LabelTable& labels) {
    const std::size_t n = model.valuations.size();
    EPLANNER_CHECK(model.designated.size() == n, "designated worlds of the wrong size");
    KripkeBuilder builder(model.relations.size());
    for (const Bitset& v : model.valuations)
        builder.addWorld(labels.intern(v));
    // Worlds with the same successors share one row of the builder
    // (decision 13.12): an equivalence class is stored once.
    for (std::size_t i = 0; i < model.relations.size(); ++i) {
        const Relation& r = model.relations[i];
        EPLANNER_CHECK(r.size() == n, "relation of the wrong size");
        const AgentId agent(static_cast<std::uint32_t>(i));
        std::unordered_map<Bitset, KripkeBuilder::RowId, core::BitsetHash> rowOf;
        for (std::size_t w = 0; w < n; ++w) {
            const Bitset& successors = r.successors(w);
            if (successors.none())
                continue;
            auto it = rowOf.find(successors);
            if (it == rowOf.end()) {
                std::vector<std::uint32_t> row;
                successors.forEach(
                    [&](std::size_t v) { row.push_back(static_cast<std::uint32_t>(v)); });
                it = rowOf.emplace(successors, builder.addRow(agent, std::move(row))).first;
            }
            builder.setRow(agent, WorldId(static_cast<std::uint32_t>(w)), it->second);
        }
    }
    model.designated.forEach(
        [&](std::size_t w) { builder.designate(WorldId(static_cast<std::uint32_t>(w))); });
    return canonicalize(builder, labels);
}

} // namespace eplanner::del
