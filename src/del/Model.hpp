// An epistemic state given world by world (architecture, sections 5.3, 5.4).
//
// The initial state of a task is kept in this form: the task is frozen and
// holds no LabelTable, which belongs to whoever creates states (section
// 5.6). makeState() interns the valuations in such a table and
// canonicalises the result.
#ifndef EPLANNER_DEL_MODEL_HPP
#define EPLANNER_DEL_MODEL_HPP

#include "core/Bitset.hpp"
#include "del/Label.hpp"
#include "del/Relation.hpp"
#include "del/State.hpp"

#include <vector>

namespace eplanner::del {

struct Model {
    /// One valuation per world, on the atoms of the task.
    std::vector<Bitset> valuations;
    /// One relation per agent, on the worlds.
    std::vector<Relation> relations;
    /// W_d: at least one world.
    Bitset designated;
};

/// The state of the model, canonical, with its labels in `labels`.
State makeState(const Model& model, LabelTable& labels);

} // namespace eplanner::del

#endif
