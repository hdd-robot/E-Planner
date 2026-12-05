// Labels: valuations of worlds, interned (architecture, section 5.3).
//
// A world carries a LabelId; the valuation itself is stored once in a
// LabelTable. The table belongs to whoever creates states (a StateStore in
// a search, section 5.6), never to the task, which stays frozen.
#ifndef EPLANNER_DEL_LABEL_HPP
#define EPLANNER_DEL_LABEL_HPP

#include "core/Bitset.hpp"
#include "core/Id.hpp"

#include <cstddef>
#include <deque>
#include <unordered_map>

namespace eplanner::del {

using core::Bitset;
using core::LabelId;

class LabelTable {
public:
    explicit LabelTable(std::size_t numAtoms) : numAtoms_(numAtoms) {}

    std::size_t numAtoms() const noexcept { return numAtoms_; }
    std::size_t size() const noexcept { return labels_.size(); }

    /// The identifier of this valuation, created if needed.
    LabelId intern(const Bitset& valuation);
    /// Stays valid as long as the table exists.
    const Bitset& valuation(LabelId label) const;

private:
    struct BitsetHash {
        std::size_t operator()(const Bitset& b) const noexcept {
            return static_cast<std::size_t>(b.hash());
        }
    };

    std::size_t numAtoms_;
    std::deque<Bitset> labels_; // a deque: references stay valid
    std::unordered_map<Bitset, LabelId, BitsetHash> index_;
};

} // namespace eplanner::del

#endif
