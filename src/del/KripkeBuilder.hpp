// Mutable Kripke model, without any invariant (architecture, section 5.4).
//
// Built by the product update or by the grounding of the initial state, then
// handed to canonicalize(), the only way to obtain a State.
//
// The successors of a world for an agent are a *row*. Worlds may share a
// row (decision 13.12): in an equivalence relation every world of a class
// has the same successors, and storing the class once instead of once per
// member turns n^2 edges into n. addEdge() writes to the row of its world
// alone (a shared row is copied first), so sharing never changes the model.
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
    using RowId = std::uint32_t;
    static constexpr RowId kNoRow = 0xffffffffU;

    explicit KripkeBuilder(std::size_t numAgents) : agents_(numAgents) {}

    std::size_t numAgents() const noexcept { return agents_.size(); }
    std::size_t numWorlds() const noexcept { return labels_.size(); }

    WorldId addWorld(LabelId label) {
        EPLANNER_CHECK(label.valid(), "world without a label");
        EPLANNER_CHECK(labels_.size() < 0xffffffffU, "too many worlds");
        WorldId w(static_cast<WorldId::value_type>(labels_.size()));
        labels_.push_back(label);
        designated_.push_back(false);
        for (Agent& a : agents_)
            a.rowOf.push_back(kNoRow);
        return w;
    }
    /// Adds w R_i v. Duplicates are allowed.
    void addEdge(AgentId i, WorldId w, WorldId v) {
        checkAgent(i);
        checkWorld(w);
        checkWorld(v);
        Agent& a = agents_[i.value()];
        RowId r = a.rowOf[w.value()];
        if (r == kNoRow) {
            r = newRow(a, {}, 1);
        } else if (a.users[r] > 1) {
            --a.users[r];
            r = newRow(a, a.rows[r], 1);
        }
        a.rowOf[w.value()] = r;
        a.rows[r].push_back(v.value());
    }
    /// A set of successors for agent i, to be shared by several worlds
    /// with setRow(). Duplicates are allowed.
    RowId addRow(AgentId i, std::vector<std::uint32_t> successors) {
        checkAgent(i);
        for (std::uint32_t v : successors)
            checkWorld(WorldId(v));
        return newRow(agents_[i.value()], std::move(successors), 0);
    }
    /// R_i(w) := the row, replacing what w had.
    void setRow(AgentId i, WorldId w, RowId row) {
        checkAgent(i);
        checkWorld(w);
        Agent& a = agents_[i.value()];
        EPLANNER_CHECK(row < a.rows.size(), "row out of range");
        RowId& r = a.rowOf[w.value()];
        if (r != kNoRow)
            --a.users[r];
        r = row;
        ++a.users[r];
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
    /// The row of w for agent i, kNoRow if w has no successor. Two worlds
    /// with the same row have the same successors.
    RowId rowOf(AgentId i, WorldId w) const {
        checkAgent(i);
        checkWorld(w);
        return agents_[i.value()].rowOf[w.value()];
    }
    std::size_t numRows(AgentId i) const {
        checkAgent(i);
        return agents_[i.value()].rows.size();
    }
    /// The successors of a row, possibly with duplicates.
    const std::vector<std::uint32_t>& row(AgentId i, RowId r) const {
        checkAgent(i);
        EPLANNER_CHECK(r < agents_[i.value()].rows.size(), "row out of range");
        return agents_[i.value()].rows[r];
    }
    /// The worlds v with w R_i v, possibly with duplicates.
    const std::vector<std::uint32_t>& successors(AgentId i, WorldId w) const {
        const RowId r = rowOf(i, w);
        return r == kNoRow ? emptyRow() : agents_[i.value()].rows[r];
    }

private:
    struct Agent {
        std::vector<RowId> rowOf;                     // [world]
        std::vector<std::vector<std::uint32_t>> rows; // [row]
        std::vector<std::uint32_t> users;             // worlds per row
    };

    static RowId newRow(Agent& a, std::vector<std::uint32_t> successors, std::uint32_t users) {
        EPLANNER_CHECK(a.rows.size() < kNoRow, "too many rows");
        a.rows.push_back(std::move(successors));
        a.users.push_back(users);
        return static_cast<RowId>(a.rows.size() - 1);
    }
    static const std::vector<std::uint32_t>& emptyRow() {
        static const std::vector<std::uint32_t> empty;
        return empty;
    }
    void checkAgent(AgentId i) const {
        EPLANNER_CHECK(i.valid() && i.value() < agents_.size(), "agent out of range");
    }
    void checkWorld(WorldId w) const {
        EPLANNER_CHECK(w.valid() && w.value() < labels_.size(), "world out of range");
    }

    std::vector<LabelId> labels_;
    std::vector<bool> designated_;
    std::vector<Agent> agents_;
};

} // namespace eplanner::del

#endif
