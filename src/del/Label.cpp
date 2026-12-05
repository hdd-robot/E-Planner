#include "del/Label.hpp"

#include "core/Error.hpp"

namespace eplanner::del {

LabelId LabelTable::intern(const Bitset& valuation) {
    EPLANNER_CHECK(valuation.size() == numAtoms_, "valuation of the wrong size");
    auto it = index_.find(valuation);
    if (it != index_.end())
        return it->second;
    EPLANNER_CHECK(labels_.size() < 0xffffffffU, "too many labels");
    LabelId id(static_cast<LabelId::value_type>(labels_.size()));
    labels_.push_back(valuation);
    index_.emplace(valuation, id);
    return id;
}

const Bitset& LabelTable::valuation(LabelId label) const {
    EPLANNER_CHECK(label.valid() && label.value() < labels_.size(), "unknown label");
    return labels_[label.value()];
}

} // namespace eplanner::del
