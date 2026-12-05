// Epistemic state ((W, R, L), W_d), Def. 6 (architecture, section 5.4).
//
// Invariant: a State is contracted (no two bisimilar worlds, no world
// unreachable from a designated world) and its worlds are numbered in the
// canonical order. Two states built with the same LabelTable are therefore
// equal if and only if they are bisimilar, and equality is a plain
// comparison. The only way to obtain a State is canonicalize().
#ifndef EPLANNER_DEL_STATE_HPP
#define EPLANNER_DEL_STATE_HPP

#include "core/Bitset.hpp"
#include "core/Id.hpp"
#include "del/KripkeBuilder.hpp"
#include "del/Label.hpp"
#include "del/Relation.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace eplanner::del {

class State {
public:
    std::size_t numWorlds() const noexcept { return labels_.size(); }
    std::size_t numAgents() const noexcept { return relations_.size(); }

    /// W_d, never empty.
    const Bitset& designated() const noexcept { return designated_; }
    LabelId label(std::size_t w) const noexcept { return labels_[w]; }
    /// R_i.
    const Relation& relation(AgentId i) const;

    /// Computed from the content of the labels, not from their LabelId: the
    /// same in every LabelTable and on every platform.
    std::uint64_t hash() const noexcept { return hash_; }

    /// Only meaningful for two states of the same LabelTable; see
    /// sameContent() otherwise.
    friend bool operator==(const State& a, const State& b) noexcept {
        return a.hash_ == b.hash_ && a.designated_ == b.designated_ && a.labels_ == b.labels_ &&
               a.relations_ == b.relations_;
    }
    friend bool operator!=(const State& a, const State& b) noexcept { return !(a == b); }

private:
    friend State canonicalize(const KripkeBuilder& model, const LabelTable& labels);
    State() = default;

    Bitset designated_;
    std::vector<LabelId> labels_;
    std::vector<Relation> relations_;
    std::uint64_t hash_ = 0;
};

/// Contracts the part of the model reachable from its designated worlds and
/// numbers its worlds in the canonical order (architecture, section 6.3).
/// The model must have at least one designated world.
State canonicalize(const KripkeBuilder& model, const LabelTable& labels);

/// Equality of two states whose labels may come from different tables:
/// valuations are compared by content.
bool sameContent(const State& a, const LabelTable& labelsA, const State& b,
                 const LabelTable& labelsB);

} // namespace eplanner::del

#endif
