// Accessibility relation of one agent on n worlds (architecture, section 5.4).
//
// A bit matrix: row w is the set R_i(w). The rest of the kernel only uses
// this interface, so the representation can change once it is measured on
// the 100 instances (architecture, question 14.1).
#ifndef EPLANNER_DEL_RELATION_HPP
#define EPLANNER_DEL_RELATION_HPP

#include "core/Bitset.hpp"
#include "core/Error.hpp"
#include "core/Hash.hpp"

#include <cstddef>
#include <cstdint>
#include <vector>

namespace eplanner::del {

class Relation {
public:
    Relation() = default;
    explicit Relation(std::size_t n) : rows_(n, core::Bitset(n)) {}

    std::size_t size() const noexcept { return rows_.size(); }

    void add(std::size_t from, std::size_t to) noexcept { rows_[from].set(to); }
    /// R(from) := successors, a set of the same size as the relation.
    void setSuccessors(std::size_t from, const core::Bitset& successors) {
        EPLANNER_CHECK(successors.size() == rows_.size(), "row of the wrong size");
        rows_[from] = successors;
    }
    bool contains(std::size_t from, std::size_t to) const noexcept { return rows_[from].test(to); }
    /// R(w), the worlds accessible from w.
    const core::Bitset& successors(std::size_t from) const noexcept { return rows_[from]; }

    friend bool operator==(const Relation& a, const Relation& b) noexcept {
        return a.rows_ == b.rows_;
    }
    friend bool operator!=(const Relation& a, const Relation& b) noexcept { return !(a == b); }

    std::uint64_t hash() const noexcept {
        std::uint64_t h = core::mix64(rows_.size());
        for (const core::Bitset& row : rows_)
            h = core::hashCombine(h, row.hash());
        return h;
    }

private:
    std::vector<core::Bitset> rows_;
};

} // namespace eplanner::del

#endif
