#include "del/Model.hpp"

#include "core/Error.hpp"
#include "del/KripkeBuilder.hpp"

namespace eplanner::del {

State makeState(const Model& model, LabelTable& labels) {
    const std::size_t n = model.valuations.size();
    EPLANNER_CHECK(model.designated.size() == n, "designated worlds of the wrong size");
    KripkeBuilder builder(model.relations.size());
    for (const Bitset& v : model.valuations)
        builder.addWorld(labels.intern(v));
    for (std::size_t i = 0; i < model.relations.size(); ++i) {
        const Relation& r = model.relations[i];
        EPLANNER_CHECK(r.size() == n, "relation of the wrong size");
        for (std::size_t w = 0; w < n; ++w)
            r.successors(w).forEach([&](std::size_t v) {
                builder.addEdge(AgentId(static_cast<std::uint32_t>(i)),
                                WorldId(static_cast<std::uint32_t>(w)),
                                WorldId(static_cast<std::uint32_t>(v)));
            });
    }
    model.designated.forEach(
        [&](std::size_t w) { builder.designate(WorldId(static_cast<std::uint32_t>(w))); });
    return canonicalize(builder, labels);
}

} // namespace eplanner::del
