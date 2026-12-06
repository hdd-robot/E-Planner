// Names of the ground symbols (atoms, agents, later actions), in a fixed
// order (architecture, sections 2 and 11).
//
// Identifiers are positions in the table: the order of insertion is the
// order of the identifiers, hence part of the determinism of the planner.
#ifndef EPLANNER_GROUND_NAMETABLE_HPP
#define EPLANNER_GROUND_NAMETABLE_HPP

#include "core/Error.hpp"

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <unordered_map>
#include <utility>
#include <vector>

namespace eplanner::ground {

template <class Id>
class NameTable {
public:
    std::size_t size() const noexcept { return names_.size(); }
    /// On a temporary table, the names are moved out: a reference into it
    /// would dangle, for example in `for (auto& n : table().names())`.
    const std::vector<std::string>& names() const& noexcept { return names_; }
    std::vector<std::string> names() && noexcept { return std::move(names_); }

    /// Adds a new name; adding a name twice is an internal error.
    Id add(std::string name) {
        EPLANNER_CHECK(names_.size() < 0xffffffffU, "too many names");
        const Id id(static_cast<typename Id::value_type>(names_.size()));
        const bool added = index_.emplace(name, id).second;
        EPLANNER_CHECK(added, "name added twice: " + name);
        names_.push_back(std::move(name));
        return id;
    }
    std::optional<Id> find(std::string_view name) const {
        auto it = index_.find(std::string(name));
        if (it == index_.end())
            return std::nullopt;
        return it->second;
    }
    const std::string& name(Id id) const {
        EPLANNER_CHECK(id.valid() && id.value() < names_.size(), "identifier out of range");
        return names_[id.value()];
    }

private:
    std::vector<std::string> names_;
    std::unordered_map<std::string, Id> index_;
};

} // namespace eplanner::ground

#endif
